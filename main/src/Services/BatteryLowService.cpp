#include "BatteryLowService.h"
#include <LEDService.h>
#include <ServiceLocator.h>
#include "Devices/Battery.h"
#include "Util/stdafx.h"

BatteryLowService::BatteryLowService() : Threaded("BattLowService", 2 * 1024), queue(6), audio(*Services.get<Audio>(Service::Audio)){
	Events::listen(Facility::Battery, &queue);

	if(const Battery* battery = Services.get<Battery>(Service::Battery)){
		const Battery::Level level = battery->getLevel();

		if(level == Battery::VeryLow){
			audio.play("/spiffs/General/BattLowRover.aac", true);
		}
	}

	start();
}

BatteryLowService::~BatteryLowService(){
	stop(0);
	queue.unblock();

	while(running()){
		delayMillis(1);
	}

	Events::unlisten(&queue);
}

void BatteryLowService::loop(){
	if(g_shuttingDown.load(std::memory_order_acquire)) return;

	Event event{};
	if(!queue.get(event, portMAX_DELAY)) return;

	if(event.facility == Facility::Battery && event.data != nullptr){
		auto* data = (Battery::Event*) event.data;
		if(data->action == Battery::Event::LevelChange){
			if(data->level == Battery::VeryLow){
				audio.play("/spiffs/General/BattLowRover.aac", true);
			}
		}
	}

	Events::free(event);
}
