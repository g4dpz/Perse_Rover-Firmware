#pragma once

#include <cstdint>

enum class Service : uint8_t {
	TCP,
	WiFi,
	Audio,
	Comm,
	StateMachine,
	LED,
	Feed,
	Input,
	Modules,
	Battery,
	HeadLightsController,
	ArmController,
	CameraController,
	MotorDriveController,
	LowBattery,
	Settings,
	COUNT
};
