// The game's own drawings of its things, from the player's game and our additions.
#pragma once

#include <map>
#include <string>

#include "catalogue/bodies.h"
#include "core/png.h"
#include "data/game.h"

namespace beyond {

class Sources {
public:
    // False with a reason if the game cannot be read.
    bool open(const std::string& game_file, const std::string& pack_file, std::string& error);
    // Nothing if the game has no such drawing.
    Pixels picture(const GameDrawing& drawing);
    // What the corners of that body show: its drawing, or what the view has painted instead
    Pixels paints(const GameDrawing& drawing);

private:
    const Pixels& page(int number);
    Pixels sprite(int number, int frame);

    Game game_;
    std::map<int, Pixels> pages_;
    Pixels sheet_;  // with all tiles beside each other, without their borders
    Pixels painted_;
};

}  // namespace beyond
