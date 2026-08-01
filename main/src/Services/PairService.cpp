#include "PairService.h"
#include <esp_log.h>
#include <ServiceLocator.h>
#include "Events.h"
#include "Util/stdafx.h"

PairService::PairService() : Threaded("PairService", 2 * 1024),
							 wifi(*Services.get<WiFiAP>(Service::WiFi)),
							 tcp(*Services.get<TCPServer>(Service::TCP)){
	wifi.setHidden(false);
	start();
}

PairService::~PairService(){
	stop();
}

void PairService::loop(){
	if(!wifi.isHidden()){
		delayMillis(500);
		return;
	}

	const bool accepted = tcp.accept();

	if(accepted){
		state = State::Success;

		Event evt{ true };
		if(!Events::post(Facility::Pair, evt)){
			ESP_LOGW("PairService", "Event pool exhausted, pair event dropped");
		}
		stop(0);

		return;
	}
	
	delayMillis(500);
}

PairService::State PairService::getState() const{
	return state;
}
