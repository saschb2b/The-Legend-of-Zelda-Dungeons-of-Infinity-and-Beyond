// The ground around the player for an eye behind him: a mesh of every part of it that lies a few steps around him (ground_cast.h). They are made in short steps while he
// walks, and those that he leaves behind are given back. A little before the last ones the ground sinks into the painted floor, so nobody sees where they end.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/ground_cast.h"

namespace beyond {

class RoomModels;
class TiltedCamera;

class NearGround {
public:
    // So many pixels away from him it begins to sink, and there nothing is left of it.
    static constexpr float kFrom = 118, kTill = 160;

    explicit NearGround(Graphics& graphics) : graphics_(graphics) {}
    ~NearGround() { clear(); }
    NearGround(const NearGround&) = delete;
    NearGround& operator=(const NearGround&) = delete;

    void clear();
    // Before a picture: he is here now, and so many steps have passed since the last one.
    void go_to(const RoomModels& rooms, double x, double y, int passed);
    void let_go(const RoomModels& rooms);  // instead of that while nobody looks from behind him: what belongs to no room any more
    bool lacks() const { return next_.part >= 0 || made_; }  // whether something is missing around him
    bool step();                           // makes a little of that, which takes less than half a millisecond on a PC. False if nothing was left to do
    size_t bytes() const;

    struct Part {
        std::shared_ptr<const GroundCast> of;
        int part = -1;
        int mesh = 0;
        uint32_t until[GroundCast::kLayers] = {};  // so many quads there are with each layer
        float risen = 0;                   // from 0 to 1: one that comes late rises out of the floor
    };
    // One layer of all parts that this eye sees, with the present shader (kReliefVertex)
    void draw(const GroundCast& ground, const TiltedCamera& camera, GroundCast::Layer layer, int picture) const;

private:
    struct Wanted {
        std::shared_ptr<const GroundCast> of;
        int part = -1;
    };
    static Rectangle place_of(const GroundCast& ground, int part);  // in the engine's room
    float away(const GroundCast& ground, int part) const;           // how far he is from that
    bool has(const GroundCast& ground, int part) const;
    void remove(size_t number);
    void find_next(const RoomModels& rooms);

    Graphics& graphics_;
    float x_ = 0, y_ = 0;
    std::vector<Part> parts_;
    Wanted next_;                          // the nearest one that is missing
    std::unique_ptr<GroundCast::Making> made_;  // the one in hand,
    std::shared_ptr<const GroundCast> of_;      // and of which ground it is
};

}  // namespace beyond
