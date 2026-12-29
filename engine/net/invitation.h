// One code at home and, with permission, on the internet. Look at home first.
#pragma once

#include "net/meeting.h"

namespace beyond {

std::unique_ptr<Meeting> invitation(std::unique_ptr<Meeting> home, std::unique_ptr<Meeting> internet);

}  // namespace beyond
