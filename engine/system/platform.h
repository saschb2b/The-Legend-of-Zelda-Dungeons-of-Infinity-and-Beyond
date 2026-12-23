// What scripts want to know from the system besides window, input, files and sound.
#pragma once

#include <string>
#include <string_view>

namespace beyond {

// The player's language in two small letters ("en") and the country in two large ones ("US"). Empty if the system does not say.
std::string system_language();
std::string system_region();

// An environment variable, empty if there is none.
std::string environment(const std::string& name);

std::string clipboard();
void set_clipboard(const std::string& text);

// Whether the player probably has nothing but fingers: a phone, a tablet, or the browser on one.
bool made_for_fingers();

// Fills in how much of each edge of the display a notch or round corners cover, and whether the player wants less movement. Nothing
// changes where the system says nothing of that.
struct TouchScreen;
void look_at_screen(TouchScreen& screen);

// Shakes the phone once, the longer the larger `strength` is, from 0 to 1. 0 ends it. Other devices do nothing.
void pulse(double strength);

// One line on the standard output, right away. That belongs to show_debug_message(), all other messages go to log_line().
void print_line(std::string_view text);

}  // namespace beyond
