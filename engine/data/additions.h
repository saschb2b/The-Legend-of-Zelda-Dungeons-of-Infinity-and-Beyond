// What our version adds to the original game besides scripts: pictures, sounds, shaders, objects, rooms. tools/additions.py packs it
// into one file, beyond.pack. docs/ADDITIONS.md describes it.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "data/game.h"

namespace beyond {

// Puts everything of a pack into a game that load_game has read. The pack then belongs to it, see Game::pack.
// False with a reason if something in the pack is wrong. If it is in additions.txt, the reason begins with that and the line's
// number. The game is not to be used then.
bool add_additions(std::vector<uint8_t> pack, Game& game, std::string& error);

// Whether the game file already has our additions, as those of the recorded cases do. Then it needs no pack.
bool has_additions(const Game& game);

// Reads a file that the program itself needs, those that `file` names in additions.txt. False with a reason if it is not there.
bool read_added_file(Bytes pack, std::string_view name, std::vector<uint8_t>& contents, std::string& error);

}  // namespace beyond
