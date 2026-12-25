// Steam's own list of games. Whatever is started from there gets a gamepad for every controller that Steam knows, also for one that this program may not
// read itself (system/steam_pads.h).
#pragma once

namespace beyond {

// Whether there seems to be a Steam on this computer.
bool has_steam();
// Asks it to take this program into its list. On Linux it does so at once, elsewhere it opens a page on which the player chooses the program. False if
// that cannot be asked.
bool add_to_steam();

}  // namespace beyond
