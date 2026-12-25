// What stands still in the rooms keeps light from their floors (room_shade.h): the pictures of that which the graphics processor has, one for each floor
// of a room, and a copy for whoever asks for a single place.
//
// They are made in many small steps, before the player comes to a room, and the workshop says for which room and when (workshop.h). If something
// in a room is changed, a door or a hole in a wall, the old ones stay until the new ones are done, and then they turn into these.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/room_shade.h"
#include "view/rooms.h"

namespace beyond {

class Lighting;

class ShadeMaps {
public:
    ShadeMaps(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void close();
    void begin(bool are_hidden) { are_hidden_ = are_hidden; }  // before a picture: whether it shows none of the rooms

    // --- For the workshop --------------------------------------------------------------------------------------------
    // Before a picture, once its rooms are known: some are gone, and in some the light falls another way. The lighting has to stay. So many steps have
    // passed since the last one.
    void look_at_rooms(const Lighting& lighting, int passed = 1);
    uint32_t falls() const { return falls_; }    // another number whenever it does so in a room in the picture
    // Whether a room has none, or only old ones, or only those without what stands beside it, and whether one can make them by now. Not in the rain
    // (storm_shade.h)
    bool needs(const RoomModel& room) const;
    bool has(const RoomModel& room) const { return number_of(room) > 0; }
    // Goes on with it, for so long, but at least one step. It is counted in what that takes on a PC, in thousandths of a millisecond (spare_time.h).
    // Gives what it took.
    float work_on(const RoomModel& room, float time);
    static float next_takes(const RoomModel& room);  // the next step
    // For rooms that nobody sees yet, and that nobody chooses among: goes on with any of them. False if all have theirs.
    bool prepare(const Lighting& lighting);
    size_t bytes_of(const RoomModel& room) const;

    // --- For the picture ---------------------------------------------------------------------------------------------
    // For the present shader (kStill in shade_shaders.h).
    void put(const RoomModel& room, bool upper) const;
    void put_at(double x, double y, bool lower) const;
    void put_none() const;
    int texture(const RoomModel& room, bool upper) const;  // 0: there is none yet
    void show(const RoomModel& room, bool upper, const Rectangle& place) const;  // draws what of it is dark in this place, where that room lies
    int number_of(const RoomModel& room) const;            // another one whenever they have changed. 0: there is none yet

    // How much of the main light nothing keeps from a place, so high above its floor.
    float light_at(double x, double y, bool lower, float high) const;
    // How much of that somebody lacks who stands there, all of him together.
    float kept_from(double x, double y, bool lower) const;

private:
    struct Floor {
        int texture = 0;
        RoomShade shade;
        std::unique_ptr<HeightMap> heights;  // in the open: of the room and of what stands right beside it, as long as the next one needs them
        std::unique_ptr<RoomShadeBuilder> builder;
        int width = 0, height = 0;    // of the texture
        // It still shows some of this, from that row on, and so much of the new one by now
        std::vector<uint8_t> before;
        int first = 0;
        float turned = 1;
    };
    struct Map {
        int index = -1, floor = -1;  // of the room
        int serial = 0;              // of its model that this was made from, or is being made from,
        Slant fall, wanted;          // for light that falls so, and how it falls there by now
        std::vector<int> beside;     // the same numbers of those beside it whose shadows are in it
        uint64_t sum = 0;            // another one for other heights of what stands there
        Floor floors[2];             // the lower one and the upper one
        bool is_done = false, rains = false;
        int number = 0;
        int bare = 0;                // so many pictures were going to show the room without any
    };
    bool rains_in(const RoomModel& room) const;
    Slant fall_in(const RoomModel& room) const;
    bool is_right(const Map& map, const RoomModel& room) const;
    // The rooms that touch one in the open and have a shape by now, and whether that is all of them, and all of those in the picture
    struct Beside {
        std::vector<const RoomModel*> rooms;
        bool all = true, seen = true;
    };
    Beside find_beside(const RoomModel& room) const;
    const Map* find(const RoomModel& room) const;
    Map& look_at(const RoomModel& room);
    void begin(Map& map, const RoomModel& room);
    bool step(Floor& floor, bool is_bare);
    void show_new(Floor& floor, std::vector<uint8_t> before);
    void turn(Floor& floor, float much);
    void remove(Map& map);
    const Floor* floor_at(double x, double y, bool lower) const;

    Graphics& graphics_;
    const RoomModels& rooms_;
    const Lighting* lighting_ = nullptr;
    std::vector<Map> maps_;
    std::vector<uint8_t> mixed_;
    bool are_hidden_ = false;
    int last_ = 0;  // number of one
    uint32_t falls_ = 0;
};

}  // namespace beyond
