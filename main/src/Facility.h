#pragma once

#include <cstdint>

enum class Facility : uint8_t {
	WiFiAP,
	Comm,
	TCP,
	Pair,
	Input,
	Battery,
	Feed,
	Modules
};
