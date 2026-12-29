// The stair between two floors: a round well that goes down into the dark, with steps along its wall. The game shows nothing of the way
// from one floor to the next. Here one sees the hero walk it, for as long as that takes anyway, and while the next floor is being made.
//
// It is no place of the game, so it has a camera, a light and a stage of its own. In his own room he goes out of sight to the left if the
// stair is in the north, and to the right if it is in the south, and he comes into the next one from the other side. So he walks here.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/lighting.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/stage.h"
#include "view/things.h"

namespace beyond {

class World;
struct Frame;

class Stairwell {
public:
    Stairwell(Graphics& graphics, const ShaderSet& shaders, World& world, const RoomModels& rooms)
        : graphics_(graphics), shaders_(shaders), lighting_(world, rooms) {}

    void close();

    // Before a picture: what the stage of the rooms says about it, and what stands there, the hero among them. The camera of the rooms shows so much more
    // on its sides.
    void look(const Stage& rooms, const std::vector<Stand>& stands, int64_t time, bool steady, const TiltedCamera::Sides& more);
    const TiltedCamera& camera() const { return camera_; }
    const Lighting& lighting() const { return lighting_; }
    const Stage& stage() const { return stage_; }
    std::vector<Stand>& stands() { return stands_; }  // only he, or all who go down with him, and what they have on them
    // Everything but them.
    void draw(const Frame& frame);

    // Where he is after so many pixels of the game. The middle of the well is 0, and the steps lead down to the left (-1) or to the right (1).
    static Place place_of(float walked, float side);

    // What one sees of the way, each from 0 to 1: how dark his room is, how much light is on the stair, and how far he has come.
    struct Passage {
        float dark = 0, light = 0, next = 0;
    };
    // The game makes the next floor within one step, after the last picture of the hero going down. On a small handheld that takes up to 0.7 s, in
    // which the picture before it stands still, and such a device leaves out up to three of four pictures. So the last ones are all black.
    static constexpr float kLastPicture = 21, kPicturesInStep = 0.2f;
    // From the one of these pictures to the other one sees him on the stair. That are 47 steps, in which nobody sees much of it. So the view lingers
    // there (linger.h), and he goes on walking.
    static constexpr float kBegins = 10.5f, kEnds = 19.9f;
    static constexpr int kSeen = 90, kLingers = kSeen - 47;  // sixtieths of a second
    static Passage leaving(float picture, float seen);  // by the hero's pictures on the way down, and by how long one sees him on the stair
    static Passage arriving(float since);               // by the steps since the next floor is there

private:
    void build();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    TiltedCamera camera_;
    Lighting lighting_;
    Stage stage_;
    std::vector<Stand> stands_;
    Stage::Stair stair_;
    Place hero_;
    int mesh_ = 0;
    uint32_t quads_ = 0;
};

}  // namespace beyond
