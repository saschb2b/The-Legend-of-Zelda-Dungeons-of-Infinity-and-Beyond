// Home finds a host by broadcast on this port. Loop stays on this computer.
// Neither opens a socket until invite or join.
#pragma once

#include "net/meeting.h"

namespace beyond {

std::unique_ptr<Meeting> home_meeting(uint16_t port, uint32_t rules = 0);
std::unique_ptr<Meeting> loop_meeting(uint32_t rules = 0);

}  // namespace beyond
