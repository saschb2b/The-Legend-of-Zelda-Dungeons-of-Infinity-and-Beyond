// Draws the castle far behind the forest as the water on the ground shows it: upside down, black before the clouds, with a few lit windows.
// It lies on the picture of what is mirrored, under everything that stands near.
//
// Nobody sees it before lightning, or its glow behind the clouds, shows it for the first time. From then on it is there for whoever looks
// for it. What is so far away does not move with the camera, so the puddles pass over it. Whenever light comes into the dark it gets a new
// place, where water shows as much of it as possible.
#pragma once

#include <cstdint>
#include <vector>

#include "core/png.h"
#include "draw/graphics.h"

namespace beyond {

class RoomModels;
struct Frame;

// How well the ground shows the sky, for all parts of the picture: water does, and in lightning wet earth, too.
class Pools {
public:
    enum Shows : uint8_t { kNothing, kInLightning, kAlways };

    Pools(float width, float height);
    void set(float x, float y, Shows shows);
    Shows at(float x, float y) const;
    float width() const { return width_; }

    static constexpr float kCell = 6;  // so large is a part

private:
    int index_of(float x, float y) const;  // -1 outside

    float width_;
    int columns_, rows_;
    std::vector<Shows> cells_;
};

class FarCastle {
public:
    FarCastle(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    // It is as large as the stage says, 0 for none. `noise` is the picture that the shaders have: the puddles are where it says.
    void draw(const Frame& frame, const Pixels& noise);

    // Its middle and the ground that it stands on, in the picture, and on which side of it lightning goes down. What is high lies further
    // down.
    struct Place {
        float middle = 0, foot = 0, side = 1;
    };
    static Place find_place(const Pools& pools, float size);

private:
    Pools find_pools(const Frame& frame, const Pixels& noise) const;

    Graphics& graphics_;
    const RoomModels& rooms_;
    Place place_;
    bool is_lit_ = false;
};

}  // namespace beyond
