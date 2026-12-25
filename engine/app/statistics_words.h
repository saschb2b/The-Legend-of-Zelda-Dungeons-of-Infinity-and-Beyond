// The words in which the statistics tell of a device and of how the game ran on it: few for each thing, so that the lists in Umami stay short, and
// none that belong to a single device or player.
#pragma once

#include <initializer_list>
#include <string>

#include "app/arrival.h"
#include "app/statistics_queue.h"
#include "library/pace.h"
#include "system/download.h"

namespace beyond {

// What every event says: this version on this device, with a window of this size.
StatisticsQueue::Sender this_sender(const std::string& chip, int width, int height);

// "ROCKNIX" for "ROCKNIX 20250517", "Chrome on Windows" for "Chrome 131 on Windows".
std::string system_without_numbers(const std::string& system);
// "GeForce RTX 3070" for "NVIDIA GeForce RTX 3070 Laptop GPU". Umami takes no more than 20 letters.
std::string chip_in_short(const std::string& chip);

// "flat", "low", "medium", "high" or "best" for "High, automatic".
std::string view_in_short(const std::string& looks);
// "network", "server", "missing", "certificate", "broken-off", "no-way", or "none".
const char* word_of(Download::Problem problem);

// How a place was shown, as an object in JSON. Empty if nobody was there for longer than a moment.
std::string describe_stay(const Pace::Place& stay);
// How the original came to the device, or did not come yet.
std::string describe_arrival(const Arrival::Story& story);

// One of a few numbers: the nearest one, or the first that is not smaller.
int nearest(double number, std::initializer_list<int> steps);
int rounded_up(double number, std::initializer_list<int> steps);
int seconds_in_steps(double seconds);
int minutes_in_steps(double seconds);

}  // namespace beyond
