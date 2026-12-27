// What everything that stands still keeps from the lamps, as seen from straight above like the flat pictures: a channel for each lamp, for both floors.
// It says up to which height nothing of its light arrives there (fire_shade.h).
//
// Most lamps stand still, too. So the canvas stays as it is until a lamp is another one or the camera has gone some way, and shows more
// of the room than the picture. For lamps that do not stand still it is found anew in every picture (roaming_shade.h). What moves throws its shadows in fire_shadows.h, and in
// the lighter qualities in moving_shade.h.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/fire_shade.h"
#include "view/lamps.h"
#include "view/look.h"
#include "view/roaming_shade.h"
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
    LampShade(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms), roaming_(graphics, shaders, rooms) {}

    void open(Quality quality, const Size& part);  // that of the flat pictures
    void close();
    void draw(const Frame& frame);
    void find_roaming(const Frame& frame);  // before that, and also where no walls are. Only the two best qualities know these lamps
    const RoamingShade& roaming() const { return roaming_; }
    int canvas() const { return canvas_; }
    // A place in the room times the last two plus the first two is its place on the canvas, from 0 to 1. The pictures of the last four lamps lie
    // half of that further to the right.
    FloorPair::Mapping mapping(bool upper) const;
    ShadeOfLamps at(double x, double y, bool lower) const;
    // How much of the light of one falls on a floor.
    struct Fallen {
        float pixels = 0;     // where it is as light as at its foot,
        float still = 0;      // and so much of that things keep from there, from 0 to 1
        // What is kept from a floor is not lost: it is so much lighter beside the shadows there. `taken` is what those take who move (FireShadows::taken).
        float beside(float taken) const;
    };
    Fallen fallen(int lamp, Lamps::Floors floors) const;
    // Draws what these four of the lamps have of a part of a floor over all of the view, which shows that. Their flames have strayed so far.
    void show(bool upper, bool second, const Rectangle& seen, const Lamps& lamps) const;

private:
    static constexpr int kGoes = 32;   // pixels that the camera may go until it is drawn anew
    static constexpr int kPictures = 4;
    // What it shows.
    struct Known {
        float left = 0, top = 0;
        float lamps[Lamps::kMost][4] = {};
        bool leans[Lamps::kMost] = {};  // whether its light wanders
        float around[Lamps::kMost] = {};
        uint32_t rooms = 0;             // a number for the models of all of them, which may run over
        bool operator==(const Known& other) const;
    };
    // The map of one of them, for one of the floors.
    struct Map {
        float x = 0, y = 0, z = 0, reach = 0;  // of the lamp
        int serial = 0;                        // of its room
        bool upper = false, wanted = true;
        int texture = 0;
        FireShade shade;
        float falls = 0, kept = 0;             // how much of its light falls on this floor, and how much of that things keep from there
        int pictures() const { return shade.leaning[0].empty() ? 1 : 3; }  // in its texture, one below the other
    };
    Known look_around(const Frame& frame) const;
    const Map& map_of(const RoomModel& room, int number, bool upper);
    void find_kept(const RoomModel& room, Map& map) const;
    void draw_lamp(const RoomModel& room, int number, bool upper);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int canvas_ = 0;
    int width_ = 0, height_ = 0;  // of the room, that each of its pictures shows,
    int coarse_ = 2;              // so many of which are one of it, and one place of a map
    bool is_wide_ = true;         // whether it looks for shadows as far as a flame lights a room at all (Lamp::wide), or only as far as its own light gets
    int leans_ = 3;               // So many pictures lie below each other: the flames as they are, as they lean to the right and to the front (FireShade::leaning)
    Known known_;
    std::vector<Map> maps_;
    FireRays rays_;
    RoamingShade roaming_;
};

}  // namespace beyond
