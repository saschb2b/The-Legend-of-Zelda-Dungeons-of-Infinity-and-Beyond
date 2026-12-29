// One meeting for the life of the program. Keep stepping it after leave() so the lobby can go away.
#pragma once

#include "net/meeting.h"

namespace beyond {

// Show the internet choices even when installation or settings need repair.
bool epic_compiled();

// An empty path uses the settings supplied at build time. Neither of these loads the library or starts the network.
bool epic_available(const std::string& file = {});
std::unique_ptr<Meeting> epic_meeting(const std::string& file = {}, uint32_t rules = 0);

// For --online alone. Print the result without initializing the SDK. Exit immediately with the returned code.
int check_epic();

// AppImage test only. Load the library without starting it. Call again after losing the mount to read every page.
bool test_epic_pages(bool read_pages);

}  // namespace beyond
