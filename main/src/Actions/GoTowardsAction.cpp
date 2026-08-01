#include "GoTowardsAction.h"
#include "Devices/MotorDriveController.h"
#include <ServiceLocator.h>

GoTowardsAction::GoTowardsAction(){
	controller = Services.get<MotorDriveController>(Service::MotorDriveController);

	if (controller == nullptr){
		return;
	}

	controller->setControl(DeviceControlType::Local);
}

GoTowardsAction::~GoTowardsAction(){
	if (controller == nullptr){
		return;
	}

	controller->setLocally({});
	controller->setControl(DeviceControlType::Remote);
}

void GoTowardsAction::loop(){
	PlayAudioAction::loop();

	if (controller == nullptr){
		markForDestroy();
		return;
	}

	const MotorDriveState motorDriveState{.DriveDirection = {0, 0.6f}};
	controller->setLocally(motorDriveState);
}
