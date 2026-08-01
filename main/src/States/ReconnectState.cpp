#include "ReconnectState.h"
#include <ServiceLocator.h>
#include <LEDService.h>
#include "Services/TCPServer.h"
#include "Services/Audio.h"
#include "Services/StateMachine.h"
#include "Devices/MotorDriveController.h"
#include "States/DriveState/DriveState.h"
#include "States/PairState.h"
#include "Util/stdafx.h"

ReconnectState::ReconnectState() : State() {
	audio = Services.get<Audio>(Service::Audio);

	// Stop motors for safety
	if(auto* motors = Services.get<MotorDriveController>(Service::MotorDriveController)){
		motors->setControl(Local);
		motors->setLocally({});
	}

	// Blink StatusYellow to indicate waiting for reconnection
	if(LEDService* led = Services.get<LEDService>(Service::LED)){
		led->off(LED::StatusGreen);
		led->blink(LED::StatusYellow, 0);
	}

	// Play signal lost audio
	if(audio){
		audio->play("/spiffs/General/SignalLost.aac", true);
	}

	startTime = millis();
}

ReconnectState::~ReconnectState(){
	if(LEDService* led = Services.get<LEDService>(Service::LED)){
		led->off(LED::StatusYellow);
	}

	// Restore motor remote control
	if(auto* motors = Services.get<MotorDriveController>(Service::MotorDriveController)){
		motors->setControl(Remote);
	}
}

void ReconnectState::loop(){
	TCPServer* tcp = Services.get<TCPServer>(Service::TCP);
	if(tcp == nullptr){
		// No TCP server, go to PairState
		if(auto* sm = Services.get<StateMachine>(Service::StateMachine)){
			sm->transition<PairState>();
		}
		return;
	}

	// Check if timeout has expired
	if(millis() - startTime >= ReconnectTimeout){
		// Timeout expired — full re-pair required
		if(auto* sm = Services.get<StateMachine>(Service::StateMachine)){
			sm->transition<PairState>();
		}
		return;
	}

	// Try to accept a new client connection (non-blocking with short delay)
	if(tcp->accept()){
		// Client reconnected successfully
		if(audio){
			audio->play("/spiffs/General/PairSuccess.aac", true);
		}

		if(auto* sm = Services.get<StateMachine>(Service::StateMachine)){
			sm->transition<DriveState>();
		}
		return;
	}

	// No connection yet — sleep briefly before retrying
	delayMillis(AcceptPollMs);
}
