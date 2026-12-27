// What everything that stands still keeps from the lamps that do not: the one that Link carries in the dark, fire that flies, what a wizard throws, and rockets over
// the village. For those that stand still, too, lamp_shade.h knows it, which takes its time for each of them.
//
// Here the graphics processor finds it anew in every picture: for each place it goes along the way from the lamp and looks at the heights of the room there
// (height_map.h). So a lamp that moves by a part of a pixel moves its shadows no further.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/fire_shade.h"
#include "view/lamps.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class RoamingShade {
public:
    RoamingShade(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    void find(const Lamps& lamps);  // those that go about, and what stands around them
    bool has_any() const { return !roamers_.empty(); }
    bool has(int lamp) const { return reach_of(lamp) > 0; }
    float reach_of(int lamp) const;  // 0 if it is none of these
    // Of this part of both floors into the four pictures on the canvas that is set, which lie side by side in `to` (Shadows::add_walls). What is there and is more stays.
    void draw(const Rectangle& seen, const Area& to) const;
    // As much for somebody who stands there. `all` has what is known already.
    void add(ShadeOfLamps& all, double x, double y, bool lower) const;

private:
    static constexpr int kCoarse = 2;  // pixels of a room for one of its heights
    // One floor of a room: how far up what stands there goes, and how far down, two numbers of four for each place.
    struct Page {
        int serial = 0;                // of the room
        bool upper = false;
        bool open = false;             // without its walls
        float left = 0, top = 0;
        int columns = 0, rows = 0, texture = 0;
        std::vector<uint8_t> ends;
        bool has(float x, float y) const;
        float at(float x, float y, int which) const;  // between the four places around, in pixels
    };
    struct Roamer {
        int lamp = 0;
        bool upper = false;
        float x = 0, y = 0, high = 0, reach = 0;  // over that floor
        float begins = 0;                         // so close to it nothing is in its way
        int page = 0;
    };
    int page_of(const RoomModel& room, bool upper, bool open);
    void add_lamp(int number, const Lamp& lamp, const RoomModel& room, bool inside);
    float until(const Roamer& roamer, float x, float y) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<Page> pages_;
    std::vector<Roamer> roamers_;
};

}  // namespace beyond
