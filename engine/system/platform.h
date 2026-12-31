// What scripts want to know from the system besides window, input, files and sound.
#pragma once

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace beyond {

// Every language that the player understands, the best one first, by its name of BCP 47 or that of Linux: "es-MX", "de_DE.UTF-8". Some systems know only
// one, handhelds often none.
std::vector<std::string> system_languages();
// The first of them in two small letters ("en"), and the country in two large ones ("US"). Empty if the system does not say.
std::string system_language();
std::string system_region();

// A box with a message, for when there is no window yet or none any more. The program waits until the player has read it. False where there
// are no such boxes, as on handhelds, on which no controller could press the button of one.
bool show_box(const std::string& title, const std::string& text, bool is_mistake = true);

// What draws the picture, where OpenGL is not told: a browser gives an own name for it and says the right one when it is asked twice.
// Empty everywhere else.
std::string hidden_chip_name();

// The host of the page around the program in the browser: "example.org". Empty everywhere else.
std::string host_of_page();

// Tells that page whether the player would lose something now by closing it, so that it asks then: calls Module.onUnsaved, if the page has it. Whoever
// says yes there also gives up this file of the save folder, if it has a name.
void tell_unsaved(bool unsaved, const std::string& file);

// Tells that page whether the glass belongs to the buttons of the game now, so that its own one for the full screen goes: calls Module.onInGame, if the page has it.
void tell_in_game(bool in_game);

// Shows a page in the player's browser.
void open_page(const std::string& address);
bool open_app_settings();

// An environment variable, empty if there is none.
std::string environment(const std::string& name);
void set_environment(const std::string& name, const std::string& value);

std::string clipboard();
// False if the system did not take it. The browser only does right after a tap or a key.
bool set_clipboard(const std::string& text);
// Whether the player can paste it somewhere: not on a handheld, where nothing else runs beside the game.
bool has_clipboard();

// Whether the player probably has nothing but fingers: a phone, a tablet, or the browser on one.
bool made_for_fingers();

// Whether the device always has buttons beside its touch screen, so that none have to be drawn on that: the Switch, and phones with letters on real keys.
bool has_buttons_beside_screen();

// Android only. Lock the direction on screen (-1), follow the sensor (0), or restore a saved direction (1 to 4).
// Returns the choice to remember, or -1 where there is no such option.
int set_rotation(int direction);

// Whether a game can have a window here: on computers. On handhelds, phones and in the browser the picture always fills the display.
// Known when the window is open.
bool has_windows();

// First launch only. 1 for reduced motion, 2 for dimmed flashes, or both bits.
int calm_picture();

// Whether the game offers to end the program: not on an iPhone or iPad, where nobody looks for that, and an app that ends by itself seems to have
// crashed. BEYOND_CAN_QUIT=0 in the environment says so elsewhere, for tests.
bool can_quit();

// Fills in how much of each edge of the display a notch or round corners cover, and whether the player wants less movement. Nothing
// changes where the system says nothing of that.
struct TouchScreen;
void look_at_screen(TouchScreen& screen);

// For gamepads that SDL does not take for one on Android (engine/android/GameActivity.java), in each step: tells it of new ones that only have keys, and gives the keys that
// came without a device since the last time, below 0 for those that were let go.
std::vector<int> take_pad_keys();

// Shakes the phone once, the longer the larger `strength` is, from 0 to 1. 0 ends it. Other devices do nothing.
void pulse(double strength);

// One line on the standard output, right away. That belongs to show_debug_message(), all other messages go to log_line().
void print_line(std::string_view text);

// The standard output for bytes instead of lines. From then on print_line() writes to the error output. nullptr if that fails.
FILE* take_standard_output();

}  // namespace beyond
