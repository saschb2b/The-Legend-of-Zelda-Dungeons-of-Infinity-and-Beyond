#include "view/weather.h"

#include <algorithm>
#include <cmath>

#include "view/clearing.h"
#include "view/embers.h"
#include "view/wind.h"

namespace beyond {

namespace {

constexpr float kRate[kQualities] = {26, 46, 130, 140};      // drops that begin to fall in a step while the storm is at its worst
constexpr float kAnswers[kQualities] = {0.6f, 0.8f, 1, 1};
constexpr float kHalf = 6.5f, kTall = 21, kUpright = 1.65f;  // the hero, as in storm.cpp
constexpr float kAround = 14;                                // so far beside the picture it rains, too

float ground(const void*, float x, float y, bool&) {
    if (y < Clearing::kBank) return y < 48 ? 36 : kLowerFloor;
    return static_cast<float>(Clearing::ground(x, y));
}

}  // namespace

void Weather::open(Quality quality, const Pixels& noise) {
    quality_ = quality;
    rings_.read(is_full(quality) || quality == Quality::kLight ? &noise : nullptr);
    clear();
}

void Weather::clear() {
    rain_.clear();
    leaves_.clear();
    last_ = -1;
}

// Places of the camera's picture, not of the room: it rains as hard in all of it.
Cover Weather::find(const void* self, float across, float down) {
    const Weather& weather = *static_cast<const Weather*>(self);
    const Rain::Body& hero = weather.bodies_[0];
    const TiltedCamera::Point feet = weather.camera_->project(hero.x, hero.y, hero.z);
    const double aside = (across - feet.x) / feet.size, up = (feet.y - down) / feet.size;
    if (std::fabs(aside) < kHalf && up > 1 && up < kTall) return {Cover::kStone, static_cast<float>(hero.x + aside), static_cast<float>(hero.foot - up), hero.z};
    Cover cover = Clearing::seen(*weather.camera_, across, down);
    if (cover.on == Cover::kEarth && weather.rings_.is_puddle(cover.x, cover.y)) cover.on = Cover::kPuddle;
    return cover;
}

void Weather::step(const Now& now) {
    camera_ = &now.camera;
    Rain::Body hero;
    hero.x = static_cast<float>(now.hero_x);
    hero.y = hero.foot = static_cast<float>(now.hero_y);
    hero.z = static_cast<float>(Clearing::ground(now.hero_x, now.hero_y));
    hero.half = kHalf;
    hero.tall = kTall;
    bodies_.assign(1, hero);
    // After a pause it has been raining for a while.
    constexpr int kFalls = 30, kMost = 4;
    const double passed = now.time - last_;
    if (last_ < 0 || passed < 0 || passed > kFalls) {
        clear();
        for (int i = kFalls; i > 0; i--) rain_once(now, now.time - i);
    } else if (!now.still) {
        const int steps = std::min(static_cast<int>(passed), kMost);
        for (int i = steps - 1; i >= 0; i--) rain_once(now, now.time - i);
    }
    last_ = now.time;
    camera_ = nullptr;
}

void Weather::rain_once(const Now& now, double time) {
    const float storm = static_cast<float>(now.storm);
    Rain::Sky sky;
    sky.left = -kAround;
    sky.top = -kAround;
    sky.wide = static_cast<float>(now.camera.width()) + 2 * kAround;
    sky.high = static_cast<float>(now.camera.height()) + 2 * kAround;
    sky.time = static_cast<float>(std::fmod(time, 100000));
    sky.wind = static_cast<float>(now.wind);
    sky.cover = &find;
    sky.self = this;
    sky.bodies = &bodies_;
    sky.draws_rings = rings_.ready();
    // A wide picture needs more of them.
    constexpr float kUsual = 400 * 300;
    rain_.allow(kRate[static_cast<int>(quality_)] * storm * storm * sky.wide * sky.high / kUsual, kAnswers[static_cast<int>(quality_)]);
    rain_.step(sky);
    if (rings_.ready() && storm > 0) send_to_rings(sky, now);
    if (dice_.roll() < storm) drip(now);
    blow(now, time);
    if (now.lamps) rise_embers(*now.lamps, 1, dice_, leaves_);
}

// A drop for every ring that the shader of the ground opens on puddles and on the moat.
void Weather::send_to_rings(const Rain::Sky& sky, const Now& now) {
    constexpr float kRoad = 46;
    const float middle = static_cast<float>(Clearing::kMiddle), half = sky.wide / 2;
    const Rectangle road{middle - kRoad, static_cast<float>(Clearing::kBank), middle + kRoad, static_cast<float>(now.camera.south())}, moat{middle - half, 48, middle + half, 80};
    for (const Rectangle& part : {road, moat}) {
        const bool is_low = part.top < Clearing::kBank;
        rings_.each_due(part, sky.time, [&](float x, float y, float left, float own) {
            const TiltedCamera::Point at = now.camera.project(x, y, is_low ? kLowerFloor : Clearing::ground(x, y));
            const Cover cover = find(this, static_cast<float>(at.x), static_cast<float>(at.y));
            if (cover.on == (is_low ? Cover::kWater : Cover::kPuddle)) rain_.aim(sky, cover, left, own);
        });
    }
}

// Water that has gathered falls from the hero's hat and elbows, from the edge of the wall and from the lowest leaves.
void Weather::drip(const Now& now) {
    const Rain::Body& hero = bodies_[0];
    if (dice_.roll() < 0.30f) {
        const float part = dice_.around(0, 1);
        rain_.spray(hero, part * kHalf, kTall - 1 - 7 * part * part);
    }
    if (dice_.roll() < 0.05f) rain_.drip(hero.x + dice_.around(0, kHalf), hero.y + 1, hero.z + 9 * kUpright, hero.z, Cover::kEarth, 0.4f);
    const float x = static_cast<float>(now.camera.x + now.camera.width() * dice_.roll());
    if (dice_.roll() < 0.5f) rain_.drip(x, 48.6f, 35, kLowerFloor, Cover::kWater, dice_.between(0.35f, 0.6f));
    const Cover rim = Clearing::rim(dice_.roll(), dice_.roll());
    if (rim.on == Cover::kLeaves) rain_.drip(rim.x, rim.y, rim.z, static_cast<float>(Clearing::ground(rim.x, rim.y)), Cover::kGrass, dice_.between(0.4f, 0.7f));
}

// Leaves fly with the gusts. Some come with the wind from beyond the picture, others from the crowns in it.
void Weather::blow(const Now& now, double time) {
    leaves_.step({&ground, this}, {static_cast<float>(now.wind), static_cast<float>(std::fmod(time, 100000))});
    const TiltedCamera& camera = now.camera;
    constexpr float kMany[kQualities] = {0.3f, 0.5f, 1, 1};
    Particle leaf;
    leaf.shape = Particle::kLeaf;
    leaf.x = static_cast<float>(camera.x + camera.width() * dice_.between(0.9f, 1.15f));
    leaf.y = dice_.between(static_cast<float>(Clearing::kBank), static_cast<float>(std::min(camera.south(), 330.0)));
    leaf.z = dice_.between(20, 130);
    if (dice_.roll() < 0.5f) {
        const Cover rim = Clearing::rim(dice_.roll(), dice_.roll());
        leaf.x = rim.x;
        leaf.y = rim.y;
        leaf.z = rim.z + 25 * dice_.roll();
    }
    const float blow = Wind::gust(leaf.x, leaf.y, static_cast<float>(std::fmod(time, 100000)));
    if (dice_.roll() > (0.004f + 0.20f * blow * blow * static_cast<float>(0.25 + 0.75 * now.storm)) * kMany[static_cast<int>(quality_)]) return;
    constexpr Colour kGreen{0.24f, 0.52f, 0.30f}, kOld{0.52f, 0.44f, 0.18f};
    leaf.size = dice_.between(2.0f, 3.4f);
    leaf.across = dice_.between(-1.6f, -0.6f);
    leaf.up = dice_.between(0.3f, 1.1f);
    leaf.weight = 0.024f;
    leaf.drag = 0.035f;
    leaf.wind = dice_.between(1.1f, 1.7f);
    leaf.sways = dice_.between(0.3f, 0.8f);
    leaf.flips = dice_.between(0.10f, 0.26f);
    leaf.spin = dice_.around(0, 0.11f);
    leaf.turn = dice_.between(0, 6.28f);
    leaf.bounce = 0;
    leaf.life = static_cast<int>(dice_.between(220, 420));
    leaf.opens = 6;
    leaf.fades = 0.25f;
    leaf.seed = static_cast<uint8_t>(dice_.roll() * 255);
    leaf.colour = leaf.last = (dice_.roll() < 0.8f ? kGreen : kOld) * dice_.between(0.8f, 1.2f);
    leaves_.add(leaf);
}

}  // namespace beyond
