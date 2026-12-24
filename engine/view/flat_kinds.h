// The picture of kinds.h in the flat view. The game draws as always, and what every tile map and every thing draws is painted by itself.
#pragma once

#include <string>
#include <vector>

#include "draw/drawing.h"
#include "view/kinds.h"
#include "view/things.h"
#include "world/picture.h"

namespace beyond {

class World;

class FlatKinds {
public:
    FlatKinds(World& world, Drawing& drawing, Picture& picture, const Things& things, const Kinds& kinds);

    // To be in Picture::other for such a picture.
    Picture::Other other();

private:
    bool begin();
    bool paint(Layer& layer, const Element& element);
    PixelKind::Kind kind_of(const Layer& layer, const Element& element) const;

    World& world_;
    Drawing& drawing_;
    Graphics& graphics_;
    Picture& picture_;
    const Things& things_;
    const Kinds& kinds_;
    std::string texts_[2];
    int shader_ = -1, game_shader_ = -1;  // in place of normal drawing, and of the game's own shader
    bool inside_ = false;                 // something is being drawn
};

}  // namespace beyond
