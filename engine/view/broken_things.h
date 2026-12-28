// What has broken in the rooms of a floor of the game, and lies there in pieces (kept_shards.h). It lasts as long as the player is on that floor, like all that the
// rooms remember (remembered.h): whoever goes out and comes back finds the pieces of a pot where they were. Nothing of it gets into the game or into what it saves.
//
// Here is what a room answers to a piece: where walls and furniture stand, how high the floor is, and that nothing may lie on a stair, on a switch, on a floor
// that moves, in a door, or where something is that came out of the pot.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "view/body_cuts.h"
#include "view/feet.h"
#include "view/happenings.h"
#include "view/kept_shards.h"
#include "view/pot_shards.h"
#include "view/matter.h"
#include "view/rooms.h"
#include "view/things.h"

namespace beyond {

class BrokenThings {
public:
    explicit BrokenThings(const RoomModels& rooms) : rooms_(rooms) {}

    void open(bool fine) { fine_ = fine, cuts_.open(fine), bodies_.open(fine); }  // so many pieces a pot breaks into from now on, and those that lie there stay
    void clear() { kept_.clear(), cuts_.clear(); }                                // All rooms are clean again.

    // A part of the floor that moves or does something. For the next step
    void keep_off(const Rectangle& part) { moving_.push_back(part); }
    // After so many steps of the game, with what has happened in them and all that stands there. What breaks now is still seen as it was.
    void step(const std::vector<BrokenPot>& pots, const std::vector<Happening>& happenings, const std::vector<Feet>& feet, const std::vector<Stand>& stands, int passed);

    // What one hears of them: the number of a sound, how loud and how high it is. False if there is nothing in this step. Few of all that land are heard: what is loud
    // hides what is softer for a moment, and the game's own crash hides nearly all in the beginning.
    struct Clink {
        enum Which { kLargest, kLarge, kSmall, kChip };
        int which = kLargest;
        float loud = 0, pitch = 1;
    };
    bool hear(Clink& clink);
    const std::vector<KeptShards::Sunk>& sunk() const { return sunk_; }  // and what has fallen into water in the last call of `step`

    struct Room {
        int index = -1;                     // the game's number for it
        KeptShards shards;
        std::vector<int> treasures;         // the instances of what was in its pots and still lies there
        // What is on one of its tiles: nothing but level floor, a plate on that, or other scenery. Or every place in it has to be asked.
        struct Tile {
            enum Kind : uint8_t { kUnknown, kAnything, kFloor, kPlate, kThings } kind = kUnknown;
            bool is_low = false;
            bool has_bodies = false;      // Something touches it that is no part of the room itself, as the foot of a wall is, and no plate.
            uint8_t aside = 0, foot = 0;  // The plate that is there begins so many tiles further to the west, and its foot is so many further to the south. 0: there is none
            float high = 0;               // and its top
            static constexpr uint8_t kNotAsked = 255;
            uint8_t rings = kNotAsked;    // so many tiles to each side are like this one
            bool is_like(const Tile& other) const { return kind == other.kind && is_low == other.is_low; }
        };
        std::vector<Tile> tiles;  // as far as anybody has asked, and the model that this is about (RoomModel::serial)
        Tile beyond;              // what lies outside of them
        int serial = 0;
    };
    const std::vector<Room>& rooms() const { return kept_; }
    template <typename Visit> void each_seen(Visit&& visit) const {  // Calls `visit(shards)` for those in the picture.
        for (const Room& room : kept_) {
            if (rooms_.is_in_picture(room.index)) visit(room.shards);
        }
    }
    // The pictures of clay that these show: each number once
    template <typename Act> void each_picture(Act&& act) const {
        uint32_t seen = 0;
        const auto look = [&](const FlyingShard& piece) { seen |= piece.shows == FlyingShard::kClay ? 1u << piece.picture : 0; };
        each_seen([&](const KeptShards& shards) {
            for (const Breakage& broken : shards.flying()) std::for_each(broken.pieces.begin(), broken.pieces.end(), look);
            std::for_each(shards.woken().pieces.begin(), shards.woken().pieces.end(), look);
            for (const KeptShards::Lying& one : shards.lying()) look(one.piece);
        });
        for (int number = 0; seen >> number; number++) {
            if (seen >> number & 1) act(number);
        }
    }

private:
    // Something solid that is no part of the room, or a part of the floor on which nothing may lie
    struct Obstacle {
        double x = 0, y = 0, wide = 0, deep = 0, high = 0;  // its middle, half of its size, and how high it is. 0: one can go over it
        double rises = 0;                   // It is a button so high. Something may fall onto that, and does not stay there.
        bool is_round = false, is_low = false;
        bool has(double at_x, double at_y) const;
    };
    Room& room_of(int index);
    void find_obstacles(const RoomModel& room, const std::vector<Stand>& stands);
    void find_treasures(Room& kept, const std::vector<Stand>& stands) const;
    void go_on(BrokenPot& pot) const;
    void find_ways_out(Room& kept, const RoomModel& room, BrokenPot& pot) const;
    Breakage::Spot answer(Room& kept, const RoomModel& room, const FlyingShard& piece, double x, double y) const;
    Room::Tile& tile_at(Room& kept, const RoomModel& room, int column, int row) const;
    Room::Tile find_tile(const RoomModel& room, int column, int row) const;
    void find_plate(const RoomModel& room, double left, double top, Room::Tile& tile) const;
    bool has_bodies(const RoomModel& room, double left, double top, bool is_low) const;
    double find_room(Room& kept, const RoomModel& room, double x, double y) const;
    void find_scenery(Room& kept, const RoomModel& room, const FlyingShard& piece, double x, double y, Breakage::Spot& spot) const;
    void leave_door(double x, double y, Breakage::Spot& spot) const;
    void leave_obstacle(const Obstacle& one, double x, double y, Breakage::Spot& spot) const;

    const RoomModels& rooms_;
    bool fine_ = true, around_ = false;     // and whether an eye goes around him
    int floor_ = -1;                        // of the game, that all of this is about
    std::vector<Room> kept_;
    PotCuts cuts_;                          // of pots that are whole,
    BodyCuts bodies_;                       // and of all else that breaks into itself
    std::vector<Rectangle> moving_;
    std::vector<Obstacle> obstacles_;       // of one room, while its pieces move
    KeptShards::Landing landing_;           // in his room since somebody has listened
    std::vector<KeptShards::Sunk> sunk_;
    double loud_ = 0;                       // What is not as hard as that is not heard at the moment.
    int since_ = 0, heard_ = 0;             // so many steps since the last one, and how many there have been
};

}  // namespace beyond
