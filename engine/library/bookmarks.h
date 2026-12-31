// A pause or a room entrance, captured between steps just like a game sent to a friend.
// Each player has one current adventure. A manual save must never replace its safe retry point.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "script/value.h"

namespace beyond {

struct Engine;

struct Bookmarks {
    enum class Action { kNone, kSave, kLoad };
    Action action = Action::kNone;
    uint32_t rules = 0;
    std::string file, card;
    std::vector<uint8_t> game;
    Value local;  // the players and settings of today stay with the device
    bool consume = false;

    bool write(Engine& engine, std::string& error);
};

}  // namespace beyond
