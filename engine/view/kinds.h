// What every pixel of a picture belongs to. With the option --kinds the program draws a moment a second time, and then each of these kinds
// has one plain colour, without light, blur or fog. tools/kinds.py measures with both pictures how well everything in an area belongs together.
//
// The scene is drawn as always, by shaders that decide as always what is there and what is hidden. Only what they paint is exchanged. In the
// flat view (flat_kinds.h) everything that the game draws is painted by itself. Nothing of this is there without the option.
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "data/game.h"
#include "draw/graphics.h"
#include "view/camera.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

struct PixelKind {
    enum Kind : uint8_t { kAround, kGround, kWall, kTop, kDoor, kThing, kPlant, kLiquid, kFlame, kFigure, kEnemy, kItem, kShot, kKinds, kNone = kKinds };
    const char* name;
    uint8_t red, green, blue;
};
// The tool reads them here. Every other colour in such a picture is of the game's own text and hearts, which lie over it.
constexpr PixelKind kPixelKinds[PixelKind::kKinds] = {
    {"around", 14, 18, 34},
    {"ground", 150, 118, 82},
    {"wall", 88, 104, 146},
    {"top", 46, 56, 92},
    {"door", 206, 122, 46},
    {"thing", 196, 178, 128},
    {"plant", 58, 146, 66},
    {"liquid", 34, 118, 214},
    {"flame", 253, 158, 26},
    {"figure", 246, 250, 254},
    {"enemy", 236, 42, 62},
    {"item", 254, 234, 66},
    {"shot", 250, 84, 222},
};

class Kinds {
public:
    Kinds(Graphics& graphics, ShaderSet& shaders, const Game& game);

    // Between these two the shaders of the scene are the painting ones.
    void begin() { exchange(true); }
    void end() { exchange(false); }
    // What the present shader draws from now on is this, if it does not know that by itself.
    void put(PixelKind::Kind kind) const;
    void put(const Stand& stand) const { put(kind_of(stand.object, *stand.type)); }
    void put_scenery(const TiltedCamera& camera, const RoomModels& rooms) const;
    // A part of the scene as it is, from 0 to 1, over a part of the room.
    void show(int scene, const Rectangle& to, const Rectangle& part) const;

    PixelKind::Kind kind_of(int object, const ThingType& type) const;
    bool knows(int object) const { return objects_[static_cast<size_t>(object)] != kUnknown; }

    // A shader that paints. What was the main function of its fragments only says any more whether something is there. `what` is the code of
    // `vec4 what_is_it()`: a colour, and in alpha 0 for nothing, 1 for all that is there and 2 for everything. Without it that is what put() says.
    static std::string painting(std::string_view fragments, const char* what = nullptr);

private:
    static constexpr int kScene = 37;  // so many shaders draw it
    static constexpr uint8_t kUnknown = 255;
    void exchange(bool begins);
    int make(ShaderSet::Kind kind, const char* what);

    Graphics& graphics_;
    ShaderSet& shaders_;
    std::vector<uint8_t> objects_;    // what every object of the game is
    int others_[2 * kQualities][kScene];  // the painting shaders, and those for an eye behind the player. While they are used, those in whose place they are. -1 for none
    std::deque<std::string> texts_;   // Graphics only keeps views of them
};

}  // namespace beyond
