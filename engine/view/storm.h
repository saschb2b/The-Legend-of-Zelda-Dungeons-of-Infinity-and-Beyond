// The storm in front of the castle: rain (rain.h) on everything that is there, with the light of lamps and lightning in it. The game's own
// drops and rings are left out for it, and it ends when those do.
//
// And the showers of the village (hours.h). They begin and end softly, hardly any wind goes with them, and roofs and crowns drip for as long as they are wet.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/heroes.h"
#include "view/lighting.h"
#include "view/quality.h"
#include "view/rain.h"
#include "view/rings.h"
#include "view/rooms.h"
#include "view/things.h"

namespace beyond {

class Storm {
public:
    explicit Storm(const RoomModels& rooms) : rooms_(rooms) {}

    // `noise` is the picture that the shaders have.
    void open(Quality quality, const Pixels& noise);
    void clear();

    // What there is in a picture. `time` counts the steps of the game as in the shaders, and `steps` are those since the last picture.
    struct Now {
        const TiltedCamera& camera;
        float time = 0;
        int steps = 1;
        const Lighting& lighting;
        const std::vector<Stand>& stands;
        int hero = -1;        // the object of the heroes,
        int heroes = 1;       // how many places they have (world/party.h),
        std::array<int, Heroes::kMost> facing = {};  // and where each of them looks, as the game counts it
    };
    void step(const Now& now);
    bool falls() const { return falls_; }  // whether whoever stands there gets wet
    // Where water drips from the player: from the tip of his hat, or from an elbow. In the pixels of his picture, beside his middle and over
    // his foot. The numbers are from 0 to 1.
    struct Tip {
        float aside = 0, up = 0;
    };
    static Tip find_tip(int facing, float chance, float side);
    float wind() const { return wind_; }  // how strong it is in the storm
    static float shaken_at(float x, float y, float time);  // how much water a gust that has passed there still makes the crowns lose, from 0 to 1

    // Multipliers for the four loops, before the game's fades and the player's volume.
    struct Sound {
        float trees = 1, leaves = 1, grass = 1, ground = 1;
    };
    static Sound listen(const Rain& rain, float x, float y, float time, bool storm = true);
    static Sound under_roof() { return {1, 0.22f, 0.10f, 0.14f}; }

    const Rain& rain() const { return rain_; }
    void look_back(float early) { rain_.look_back(stands_still_ ? 0 : early); }  // to a picture between two steps

private:
    static Cover find_cover(const void* self, float x, float y);
    Cover cover_beside(float x, float y) const;
    bool rains_at(double x, double y) const;
    void find_bodies(const Now& now);
    void wet(const Rain::Body& hero, int facing);
    void send_to_rings(const Rain::Sky& sky);
    void drip_from_crowns(const Rain::Sky& sky, float much, bool is_around);
    void drip_from_eaves(const Rain::Sky& sky, float wet);
    bool is_roof(float x, float y) const;

    const RoomModels& rooms_;
    const Lighting* lighting_ = nullptr;  // while something is worked out
    Rain rain_;
    Rings rings_;
    bool draws_rings_ = false;            // the shader does that, all but the smallest one
    Quality quality_ = Quality::kSmallest;
    Dice dice_;
    std::vector<Rain::Body> bodies_;      // in this picture. The first ones are the heroes
    bool there_ = false;                  // in the last picture there was some of it, if only a drop from a roof
    bool falls_ = false, stands_still_ = false;
    float wind_ = 0, time_ = 0;
    double x_ = 0, y_ = 0;                // the camera in the last picture,
    TiltedCamera::Way eye_{};             // and where its eye is
    float ahead_x_ = 0, ahead_y_ = 0;     // and how far it moves in one step
};

}  // namespace beyond
