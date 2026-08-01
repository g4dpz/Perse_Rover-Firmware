#include "HeadlightsController.h"
#include "Services/Comm.h"
#include <ServiceLocator.h>
#include <LEDService.h>
#include "Services/Audio.h"

HeadlightsController::HeadlightsController() : DeviceController("Headlights Controller", false){
	setControl(DeviceControlType::Local);
	setLocally(HeadlightsState{});
	setControl(DeviceControlType::Remote);
}

void HeadlightsController::write(const HeadlightsState& state){
	LEDService* ledService = Services.get<LEDService>(Service::LED);
	if(ledService == nullptr){
		return;
	}

	if(state.Mode == HeadlightsMode::Off){
		ledService->off(LED::HeadlightLeft);
		ledService->off(LED::HeadlightsRight);
	}else{
		ledService->on(LED::HeadlightLeft);
		ledService->on(LED::HeadlightsRight);
	}
}

HeadlightsState HeadlightsController::getDefaultState() const{
	return HeadlightsState{};
}

void HeadlightsController::sendState(const HeadlightsState& state, bool local) const{
	auto comm = Services.get<Comm>(Service::Comm);
	if(comm == nullptr){
		return;
	}

	comm->sendHeadlightsState(state.Mode, local);
}

void HeadlightsController::processEvent(const Event& event){
	auto* commEvent = (Comm::Event*) event.data;
	if(commEvent == nullptr){
		return;
	}

	if(commEvent->type != CommType::Headlights){
		return;
	}

	HeadlightsState state = {
			.Mode = commEvent->headlights
	};

	Audio* audio = Services.get<Audio>(Service::Audio);

	if(getCurrentState().Mode != state.Mode){
		if(commEvent->headlights == HeadlightsMode::On){
			audio->play("/spiffs/Systems/LightOn.aac");
		}else if(commEvent->headlights == HeadlightsMode::Off){
			audio->play("/spiffs/Systems/LightOff.aac");
		}
	}

	setRemotely(state);
}