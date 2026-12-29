// What only Nintendo's Switch needs. The game is homebrew there: one file, which the Homebrew Menu opens. docs/PLATFORMS.md,
// "The Switch".
#pragma once

#if defined(__SWITCH__)

#include <string>

namespace beyond {

// Everything that belongs to the game lies here. The program lies where the player has put it.
constexpr const char* kSwitchFolder = "sdmc:/switch/dungeons-of-infinity-and-beyond";

// Downloads and invitations share the console's sockets.
bool switch_network();

// The file of this program, as whoever opened it has called it. Otherwise that of the release, where most players have it.
std::string switch_program();

// The language of the console, "fr" or "es-419". Empty if it does not say.
std::string switch_language();

// How it was opened, and how much memory it got for that: a line for the log. And that memory in megabytes.
std::string switch_start();
int switch_memory();

// The window always has the pixels of a television. For every other size SDL would open a new one, which takes 40 MB that never come back, or even ends
// the program. So in the hands the system only shows a part of it: the pixels that OpenGL counts from 0, as large as the display.
constexpr int kSwitchWidth = 1920, kSwitchHeight = 1080;
// Shows this many of them. With 0 it is as many as the console's own display has, or all of them in the dock, and it says how many.
void fit_switch(int& width, int& height);

// The buttons of all controllers there for SDL, by what is written on them. SDL's own list goes by their places.
extern const char* const kSwitchButtons;
// Whether this player, counted from 0, holds nothing but the right one of the two halves, on its side. Then even the letters have turned.
bool holds_right_half(int player);
// Lets this player's controller shake with these strengths, 0 to 1, until something else is said.
void shake_switch(int player, double strong, double weak);

// From the first to the second the system says when the player looks away, and waits when the player closes the game, until everything is
// stored. For at most 15 seconds. Until the first one all dates are those of Greenwich.
void hold_switch();
void let_switch_go();
// 1785 instead of 1020 MHz, and the graphics chip as slow as it can be.
void hurry_switch(bool much_to_do);

}  // namespace beyond

#endif
