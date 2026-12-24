// What scripts want to know from the system besides window, input, files and sound.
#pragma once

#include <cstdio>
#include <string>
#include <string_view>

namespace beyond {

// The player's language in two small letters ("en") and the country in two large ones ("US"). Empty if the system does not say.
std::string system_language();
std::string system_region();

// What the program runs on, for messages: "Linux", "Windows", "Android".
std::string system_name();
// A box with a message, for when there is no window yet or none any more. The program waits until the player has read it. Nothing happens
// where there are no such boxes, as on handhelds.
void show_box(const std::string& title, const std::string& text);

// Shows a page in the player's browser.
void open_page(const std::string& address);

// An environment variable, empty if there is none.
std::string environment(const std::string& name);

std::string clipboard();
void set_clipboard(const std::string& text);

// Whether the player probably has nothing but fingers: a phone, a tablet, or the browser on one.
bool made_for_fingers();

// Whether a game can have a window here: on computers. On handhelds, phones and in the browser the picture always fills the display.
// Known when the window is open.
bool has_windows();

// Fills in how much of each edge of the display a notch or round corners cover, and whether the player wants less movement. Nothing
// changes where the system says nothing of that.
struct TouchScreen;
void look_at_screen(TouchScreen& screen);

// Shakes the phone once, the longer the larger `strength` is, from 0 to 1. 0 ends it. Other devices do nothing.
void pulse(double strength);

// One line on the standard output, right away. That belongs to show_debug_message(), all other messages go to log_line().
void print_line(std::string_view text);

// The standard output for bytes instead of lines. From then on print_line() writes to the error output. nullptr if that fails.
FILE* take_standard_output();

}  // namespace beyond
