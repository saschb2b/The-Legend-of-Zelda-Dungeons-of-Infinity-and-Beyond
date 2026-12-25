// What everything that stands still keeps from the lamps, as seen from straight above like the flat pictures: a channel for each lamp, for both floors.
// It says up to which height nothing of its light arrives there (fire_shade.h).
//
// Most lamps stand still, too. So the canvas stays as it is until a lamp is another one or the camera has gone some way, and shows more
// of the room than the picture. What moves throws its shadows in moving_shade.h.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/fire_shade.h"
#include "view/lamps.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/wall_map.h"

namespace beyond {

// The maps of the walls of all rooms in the picture, which the graphics processor has.
class WallMaps {
public:
    WallMaps(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void update();  // with the rooms of a picture
    void close();
    struct Map {
        int serial = 0;   // of its room
        int texture = 0;  // 0: it has no walls
        WallMap walls;
    };
    const Map& of(const RoomModel& room) const;

private:
    Graphics& graphics_;
    const RoomModels& rooms_;
    const Map none_;
    std::vector<Map> maps_;
};

class LampShade {
public:
    LampShade(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void open(Quality quality);
    void close();
    void draw(const Frame& frame);
    int canvas() const { return canvas_; }
    // A place in the room times the last two plus the first two is its place on the canvas, from 0 to 1. The pictures of the last four lamps lie
    // half of that further to the right.
    FloorPair::Mapping mapping(bool upper) const;
    ShadeOfLamps at(double x, double y, bool lower) const;
    // For the present shader, which lights somebody who stands there (kKeptFromHim in floor_light_shaders.h).
    void put(double x, double y, bool lower) const;
    void put_none() const;
    // Draws what these four of the lamps have of a part of a floor over a rectangle.
    void show(bool upper, bool second, const Rectangle& seen, const Rectangle& to) const;

private:
    static constexpr int kGoes = 32;   // pixels that the camera may go until it is drawn anew
    static constexpr int kWidth = Atlas::kWidth + 2 * kGoes, kHeight = Atlas::kHeight + 2 * kGoes;  // that each of its four pictures shows
    static constexpr int kPictures = 4;
    // What it shows.
    struct Known {
        float left = 0, top = 0;
        float lamps[Lamps::kMost][4] = {};
        int rooms = 0;
        bool operator==(const Known& other) const;
    };
    // The map of one of them, for one of the floors.
    struct Map {
        float x = 0, y = 0, z = 0, reach = 0;  // of the lamp
        int serial = 0;                        // of its room
        bool upper = false, wanted = true;
        int texture = 0;
        FireShade shade;
    };
    Known look_around(const Frame& frame) const;
    const Map& map_of(const RoomModel& room, const float (&lamp)[4], bool upper);
    void draw_lamp(const RoomModel& room, int number, bool upper);

    Graphics& graphics_;
    const RoomModels& rooms_;
    int canvas_ = 0;
    int coarse_ = 2;  // so many pixels of the room are one of it, and one place of a map
    Known known_;
    std::vector<Map> maps_;
    FireRays rays_;
};

}  // namespace beyond
