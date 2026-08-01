#include <esp_log.h>
#include <climits>
#include "InactivityService.h"
#include "Util/stdafx.h"
#include "Comm.h"
#include "PairService.h"
#include "Audio.h"
#include "Util/Services.h"
#include "Devices/MotorDriveController.h"
#include <LEDService.h>

static const char* TAG = "InactivityService";

InactivityService::InactivityService() : Threaded("Inactivity", 2 * 1024), queue(24){
	Events::listen(Facility::Input, &queue);
	Events::listen(Facility::Pair, &queue);
	Events::listen(Facility::Comm, &queue);
	Events::listen(Facility::TCP, &queue);
	Events::listen(Facility::Modules, &queue);
	timer = millis();
	start();
}

void InactivityService::notifyActivity(){
	TaskHandle_t taskHandle = getTaskHandle();
	if(taskHandle != nullptr){
		xTaskNotify(taskHandle, 0, eNoAction);
	}
}

void InactivityService::loop(){
	// Register task notification on first loop iteration (task handle is now valid)
	if(!notifyRegistered){
		queue.setNotifyTask(getTaskHandle());
		notifyRegistered = true;
	}

	// Process any pending events (non-blocking) to update paired state and reset timer
	processEvents();

	// Calculate how long to sleep until the next timeout expiry
	TickType_t sleepTicks = calculateRemainingTicks();

	if(sleepTicks == 0){
		// Timeout already expired
		onInactive();
		return;
	}

	// Block on task notification with calculated timeout.
	// If notified (activity occurred), loop restarts and processes events.
	// If timeout expires, we check for inactivity.
	uint32_t notifyValue = 0;
	if(xTaskNotifyWait(0, ULONG_MAX, &notifyValue, sleepTicks) == pdTRUE){
		// Woken by activity notification — process events and recalculate
		processEvents();
	}
	// If xTaskNotifyWait returned pdFALSE, the timeout expired.
	// The next loop iteration will re-check remaining time and fire onInactive() if needed.
}

TickType_t InactivityService::calculateRemainingTicks() const{
	uint32_t timeout = paired ? PairedTimeout : UnpairedTimeout;
	uint32_t elapsed = millis() - timer;

	if(elapsed >= timeout){
		return 0;
	}

	uint32_t remaining = timeout - elapsed;
	return pdMS_TO_TICKS(remaining);
}

void InactivityService::processEvents(){
	Event e{};
	// Drain all pending events non-blocking
	while(queue.get(e, 0)){
		if(e.data == nullptr){
			continue;
		}

		bool action = false;
		switch(e.facility){
			case Facility::Comm:{
				auto* commData = (Comm::Event*) e.data;
				if(commData->type != CommType::None && commData->type != CommType::ControllerBatteryCritical && commData->type != CommType::ConnectionStrength){
					action = true;
					ESP_LOGD(TAG, "Comm action reset");
				}
				break;
			}
			case Facility::TCP:{
				auto* tcpData = (TCPServer::Event*) e.data;
				action = true;
				paired = tcpData->status == TCPServer::Event::Status::Connected;
				ESP_LOGD(TAG, "TCP action reset");
				break;
			}
			case Facility::Pair:{
				auto* pairData = (PairService::Event*) e.data;
				action = true;
				paired = pairData->success;
				ESP_LOGD(TAG, "Pair action reset");
				break;
			}
			case Facility::Input:{
				action = true;
				ESP_LOGD(TAG, "Input action reset");
				break;
			}
			case Facility::Modules:{
				action = true;
				ESP_LOGD(TAG, "Modules action reset");
				break;
			}
			default:
				break;
		}
		Events::free(e);

		if(action){
			timer = millis();
		}
	}
}

void InactivityService::onInactive(){
	g_shuttingDown.store(true, std::memory_order_release);

	Events::unlisten(&queue);
	ESP_LOGI(TAG, "Inactivity shutdown!");

	Audio* audio = Services.get<Audio>(Service::Audio);
	delete audio;

	extern void shutdown();

	if(MotorDriveController* motors = Services.get<MotorDriveController>(Service::MotorDriveController)){
		motors->setControl(Local);
		motors->setLocally({});
	}

	if(LEDService* led = Services.get<LEDService>(Service::LED)){
		for(int i = 0; i < (uint8_t) LED::COUNT; i++){
			led->off((LED) i);
		}
	}

	delayMillis(1000);

	shutdown();
}
