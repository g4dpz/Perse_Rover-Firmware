#pragma once

#include <cstdint>

enum class LED : uint8_t {
	Camera,
	Rear,
	MotorLeft,
	MotorRight,
	Arm,
	HeadlightLeft,
	HeadlightsRight,
	StatusGreen,
	StatusYellow,
	StatusRed,
	COUNT
};
