// What our version adds to the original game besides scripts: pictures, sounds, shaders, objects, rooms. tools/additions.py packs it
// into one file, beyond.pack. docs/ADDITIONS.md describes it.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "core/archive.h"
#include "core/bytes.h"
#include "data/game.h"

namespace beyond {

// Puts everything of a pack into a game that load_game has read. The bytes of the pack have to stay as long as the game.
// False with a reason if something in the pack is wrong. If it is in additions.txt, the reason begins with that and the line's
// number. The game is not to be used then. The pictures take a while, so `meanwhile` is called after each of them.
bool add_additions(Bytes pack, Game& game, std::string& error, const std::function<void()>& meanwhile = {});
bool add_additions(uint64_t pack_size, Archive::Read pack_read, Game& game, std::string& error, const std::function<void()>& meanwhile = {});
// The same with a pack that then belongs to the game, see Game::pack.
bool add_additions(std::vector<uint8_t> pack, Game& game, std::string& error);

// What the texts of our shaders do not say themselves, and what has to stand before each (docs/ADDITIONS.md).
extern const std::string_view kBeforeVertexShader, kBeforeFragmentShader;

// Whether the game file already has our additions, as those of the recorded cases do. Then it needs no pack.
bool has_additions(const Game& game);

}  // namespace beyond
