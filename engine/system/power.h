// Whether the device has a cable in it, for what needs more power than the game does by itself (app/between_steps.cpp).
#pragma once

#include <string>

namespace beyond {

enum class Power { kUnknown, kCable, kBattery };

// A device without a battery has a cable. This takes up to a millisecond, so once in some seconds is often enough.
Power power_of_device();

// What a folder like Linux's /sys/class/power_supply says about it. With a cable in it a computer may still take something from its battery: because it needs more
// than the cable gives, or because the system does not want to keep it full. SDL takes that for a device without a cable, so it is only asked where there is no
// such folder.
Power read_power(const std::string& folder);

}  // namespace beyond
