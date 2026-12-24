// Water, blood and lava. This view takes the shape of the game's own tiles of them and finds how far every place in it is from the shore.
// Water lies on a floor, whose relief paints its surface and the bed below it (water_shaders.h). Lava is drawn before the lower floor and
// shines through where that is open. The tiles themselves are never seen.
//
// The canvas shows more of the room than the picture, so it stays as it is until the camera has gone some way.
#pragma once

#include <bitset>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/sheet.h"

namespace beyond {

struct LiquidLook {
    float deep[4];     // its colour far from the shore, and how much it shines by itself
    float shallow[4];  // that near the shore, and how clear it is
    float web[4];      // the light on its bed, and how much there is of it. 1 more if it is a net without gaps
    float stream[4];   // so far it runs in a step to the east and to the south, how rough it is, and how much foam it has
    float bed[4];      // whether stones and plants lie on it, whether its edge is of hewn stone, and how soon one loses sight of it
    float on;          // how much brighter it is than the floor around it where the room is dark
};
// Every place has a water of its own, also that of the title, which is on no floor of the game.
constexpr int kTitlePlace = -1;
const LiquidLook& look_of(Liquid liquid, int floor, bool outdoors);

class Water {
public:
    // Side by side on the canvas, each of them like a picture of the atlas: what lies on both floors, and the lava below them.
    enum Place { kOnLower, kOnUpper, kLava, kPlaces };

    Water(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open();
    void close();

    // At the beginning of a picture. `version` is another one whenever a room has changed.
    void begin(const Atlas& atlas, uint32_t version);
    // Whether the shapes are wanted in this picture, and those that a map shows (RoomTiles::Map).
    bool wants_shapes() const { return stale_; }
    void add(int map, const Graphics::Recording& tiles) { shapes_.push_back({place_of(map), tiles}); }
    // Water that is not made of tiles, like the pond of the village's caves.
    void add_pond(bool upper, const Rectangle& place, Liquid liquid);
    void draw();
    // The lava of all rooms in the picture.
    void draw_lava(const Frame& frame) const;

    // What lies on a floor of a room, and how it looks there.
    Liquid liquid_of(const RoomModel& room, bool upper) const;
    const LiquidLook& look_in(const RoomModel& room, bool upper) const;
    int canvas() const { return canvases_[kShores]; }
    // A place in the room times the last two plus the first two is its place there, from 0 to 1.
    FloorPair::Mapping mapping(Place place) const;

private:
    // The shape, the same with soft and with very soft edges, which need fewer pixels, and what is made of all three.
    enum Canvas { kShapes, kWideAcross, kWide, kSoftAcross, kSoft, kShores, kCanvases };
    static constexpr int kWidth = kPlaces * Atlas::kWidth, kHeight = Atlas::kHeight;
    static constexpr int kCoarse[kCanvases] = {1, 4, 4, 2, 2, 1};  // so many pixels of the room are one of it
    // The parts of the canvas that a liquid reaches. Most rooms have little of it.
    static constexpr int kPart = 32, kColumns = Atlas::kWidth / kPart, kRows = (Atlas::kHeight + kPart - 1) / kPart;
    using Parts = std::bitset<kPlaces * kRows * kColumns>;
    static Place place_of(int map) { return map == RoomTiles::kLava || map == RoomTiles::kFloorLower ? kLava : map == RoomTiles::kWaterLower ? kOnLower : kOnUpper; }
    Parts find_parts() const;
    void draw_shapes();
    void draw_parts(const Parts& parts, Canvas from, Canvas to);
    struct Shape {
        Place place;
        Graphics::Recording tiles;
    };
    struct Pond {
        bool upper = false;
        Rectangle place;
        Liquid liquid = Liquid::kNone;
        bool operator==(const Pond& other) const {
            return upper == other.upper && liquid == other.liquid && place.left == other.place.left && place.top == other.place.top &&
                place.right == other.place.right && place.bottom == other.place.bottom;
        }
    };

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int canvases_[kCanvases] = {};
    Atlas atlas_;                // the part of the room on them
    uint32_t version_ = 0;
    bool stale_ = true, clear_ = false;
    std::vector<Shape> shapes_;  // of this picture
    Pond pond_, drawn_pond_;
};

}  // namespace beyond
