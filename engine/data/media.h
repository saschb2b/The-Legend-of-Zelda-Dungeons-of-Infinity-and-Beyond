// PortMaster supplies the pictures, masks, sounds and controller lists. The pack supplies the game.
#pragma once

#include "core/archive.h"
#include "data/game.h"

namespace beyond {

bool load_tables(Bytes pack, const Archive::Read& read, size_t size, Game& game, std::string& error);
bool load_tables(uint64_t pack_size, const Archive::Read& pack_read, const Archive::Read& read, size_t size, Game& game, std::string& error);
bool check_media(std::string_view name, Bytes data, std::string& error);

}  // namespace beyond
