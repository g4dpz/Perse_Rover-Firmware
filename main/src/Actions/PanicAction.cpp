#include "PanicAction.h"
#include "Devices/HeadlightsController.h"
#include "Devices/MotorDriveController.h"
#include "Devices/CameraController.h"
#include "Devices/ArmController.h"
#include <ServiceLocator.h>
#include "Util/stdafx.h"
#include "Services/Comm.h"
#include "Services/TCPServer.h"
#include <LEDService.h>
#include "Services/Audio.h"
#include "Services/Feed.h"

PanicAction::PanicAction() : startTime(millis()), lastPlay(startTime), eventQueue(10){
	if(auto feed = Services.get<Feed>(Service::Feed)){
		feed->disableScanning();
	}

	Events::listen(Facility::Comm, &eventQueue);
	Events::listen(Facility::TCP, &eventQueue);

	armController = Services.get<ArmController>(Service::ArmController);
	if(armController != nullptr){
		armController->setControl(DeviceControlType::Local);
	}

	headlightsController = Services.get<HeadlightsController>(Service::HeadLightsController);
	if(headlightsController != nullptr){
		headlightsController->setControl(DeviceControlType::Local);
	}

	cameraController = Services.get<CameraController>(Service::CameraController);
	if(cameraController != nullptr){
		cameraController->setControl(DeviceControlType::Local);
	}

	motorDriveController = Services.get<MotorDriveController>(Service::MotorDriveController);
	if(motorDriveController != nullptr){
		motorDriveController->setControl(DeviceControlType::Local);
	}

	auto audio = Services.get<Audio>(Service::Audio);
	if (audio != nullptr) {
		audio->play("/spiffs/Systems/PanicOn.aac", true);
	}
}

PanicAction::~PanicAction(){
	Events::unlisten(&eventQueue);

	if(armController != nullptr){
		armController->setControl(DeviceControlType::Remote);
	}

	if(headlightsController != nullptr){
		headlightsController->setLocally({});
		headlightsController->setControl(DeviceControlType::Remote);
	}

	if(cameraController != nullptr){
		cameraController->setControl(DeviceControlType::Remote);
	}

	if(motorDriveController != nullptr){
		motorDriveController->setControl(DeviceControlType::Remote);
	}

	LEDService* led = Services.get<LEDService>(Service::LED);
	if (led == nullptr){
		return;
	}

	Audio* audio = Services.get<Audio>(Service::Audio);
	if (audio != nullptr) {
		audio->play("/spiffs/Systems/PanicOff.aac", true);
	}

	led->off(LED::StatusYellow);
	led->off(LED::StatusRed);
	led->breathe(LED::Rear);
}

void PanicAction::loop(){
	for(Event event{}; eventQueue.get(event, 0); ){
		if(event.facility == Facility::Comm){
			const Comm::Event* commEvent = (Comm::Event*) event.data;
			if(commEvent->type == CommType::Emergency && !commEvent->emergency){
				markForDestroy();
			}

			Events::free(event);
		}else if(event.facility == Facility::TCP){
			const TCPServer::Event* tcpEvent = (TCPServer::Event*) event.data;
			if (tcpEvent->status == TCPServer::Event::Status::Disconnected){
				markForDestroy();
			}
		}
	}

	const uint64_t deltaTime = millis() - startTime;

	const uint32_t iteration = deltaTime / DelayBetweenMovements;

	if(iteration == 0){
		armController->setLocally({.Position = 100, .Pinch = 100});
	}else if(iteration == 1){
		cameraController->setLocally({.Rotation = 0});
	}else if(iteration == 2){
		cameraController->setLocally({.Rotation = 100});
	}else if(iteration == 3){
		cameraController->setLocally({.Rotation = 50});
	}else if(iteration >= 4 && iteration <= 6){
		motorDriveController->setLocally({.DriveDirection = {.dir = 4, .speed = 0.4f}});
	}else if(iteration == 7){
		motorDriveController->setLocally({.DriveDirection = {.dir = 0, .speed = 0.0f}});

		LEDService* led = Services.get<LEDService>(Service::LED);
		if (led == nullptr){
			return;
		}

		led->blink(LED::StatusRed, 0, 2 * DelayBetweenMovements);
		led->blink(LED::Rear, 0, DelayBetweenMovements);
		led->blink(LED::HeadlightLeft, 0, DelayBetweenMovements);
		led->blink(LED::HeadlightsRight, 0, DelayBetweenMovements);
	}else if(iteration == 8){
		LEDService* led = Services.get<LEDService>(Service::LED);
		if (led == nullptr){
			return;
		}

		led->blink(LED::StatusYellow, 0, 2 * DelayBetweenMovements);
	}

	if(iteration >= 4 && millis() - lastPlay >= DelayBetweenBeeps){
		lastPlay = millis();

		if(auto audio = Services.get<Audio>(Service::Audio)){
			if(audio->getCurrentPlayingFile().empty()){
				audio->play("/spiffs/Beep3.aac");
			}
		}
	}
}

bool PanicAction::readyToTransition() const{
	return false;
}
