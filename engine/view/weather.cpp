#include "view/weather.h"

#include <algorithm>
#include <cmath>

#include "view/embers.h"
#include "view/wind.h"

namespace beyond {

namespace {

constexpr float kRate[kQualities] = {26, 46, 130, 140};      // drops that begin to fall in a step while the storm is at its worst
constexpr float kAnswers[kQualities] = {0.6f, 0.8f, 1, 1};
constexpr float kHalf = 6.5f, kTall = 21, kUpright = 1.65f;  // the hero, as in storm.cpp
constexpr float kAround = 14;                                // so far beside the picture it rains, too

float ground(const void*, float x, float y, bool&) { return static_cast<float>(Valley::ground(x, y)); }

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

void Weather::look_back(float early) {
    rain_.look_back(early);
    if (early == 0) return;
    earlier_.clear();
    for (const Particle& leaf : leaves_.all()) earlier_.push_back(leaf.before(early));
}

// Places of the camera's picture, not of the room: it rains as hard in all of it. Only a crown right before the lens would get far too many drops
// for its size.
Cover Weather::find(const void* self, float across, float down) {
    const Weather& weather = *static_cast<const Weather*>(self);
    const Rain::Body& hero = weather.bodies_[0];
    const TiltedCamera::Point feet = weather.now_->camera.project(hero.x, hero.y, hero.z);
    const double aside = (across - feet.x) / feet.size, up = (feet.y - down) / feet.size;
    if (std::fabs(aside) < kHalf && up > 1 && up < kTall) return {Cover::kStone, static_cast<float>(hero.x + aside), static_cast<float>(hero.foot - up), hero.z};
    Cover cover = Valley::seen(weather.now_->crowns, weather.now_->camera, across, down);
    if (cover.on == Cover::kEarth && weather.rings_.is_puddle(cover.x, cover.y)) cover.on = Cover::kPuddle;
    if (cover.on == Cover::kLeaves) {
        const double size = weather.now_->camera.project(cover.x, cover.y, cover.z).size, dice = across * 7.31 + down * 3.17;
        if ((dice - std::floor(dice)) * size * size > 1) return {};
    }
    return cover;
}

void Weather::step(const Now& now) {
    now_ = &now;
    Rain::Body hero;
    hero.x = static_cast<float>(now.hero_x);
    hero.y = hero.foot = static_cast<float>(now.hero_y);
    hero.z = static_cast<float>(Valley::ground(now.hero_x, now.hero_y));
    hero.half = kHalf;
    hero.tall = kTall;
    bodies_.assign(1, hero);
    // At the beginning it has been raining for a while. After a pause everything goes on from where it was, because so many steps at once would
    // be seen as one.
    constexpr int kFalls = 30, kMost = 4;
    const double passed = now.time - last_;
    if (last_ < 0 || passed < 0) {
        clear();
        for (int i = kFalls; i > 0; i--) rain_once(now, now.time - i);
    } else if (!now.still) {
        const int steps = std::min(static_cast<int>(passed), kMost);
        for (int i = steps - 1; i >= 0; i--) rain_once(now, now.time - i);
    }
    last_ = now.time;
    now_ = nullptr;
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

// A drop for every ring that the shader of the ground opens on the puddles near the hero.
void Weather::send_to_rings(const Rain::Sky& sky, const Now& now) {
    constexpr float kAside = 70, kNorth = 260, kSouth = 60;
    const float x = bodies_[0].x, y = bodies_[0].y;
    rings_.each_due({x - kAside, y - kNorth, x + kAside, y + kSouth}, sky.time, [&](float at_x, float at_y, float left, float own) {
        const TiltedCamera::Point at = now.camera.project(at_x, at_y, 0);
        const Cover cover = find(this, static_cast<float>(at.x), static_cast<float>(at.y));
        if (cover.on == Cover::kPuddle) rain_.aim(sky, cover, left, own);
    });
}

// Water that has gathered falls from the hero's hat and elbows, and from the lowest leaves.
void Weather::drip(const Now& now) {
    const Rain::Body& hero = bodies_[0];
    if (dice_.roll() < 0.30f) {
        const float part = dice_.around(0, 1);
        rain_.spray(hero, part * kHalf, kTall - 1 - 7 * part * part);
    }
    if (dice_.roll() < 0.05f) rain_.drip(hero.x + dice_.around(0, kHalf), hero.y + 1, hero.z + 9 * kUpright, hero.z, Cover::kEarth, 0.4f);
    const Cover rim = Valley::rim(now.crowns, dice_.roll(), dice_.roll());
    if (rim.on == Cover::kLeaves) rain_.drip(rim.x, rim.y, rim.z, static_cast<float>(Valley::ground(rim.x, rim.y)), Cover::kGrass, dice_.between(0.4f, 0.7f));
}

// Leaves fly with the gusts. Some come with the wind from beyond the picture, others from the crowns in it.
void Weather::blow(const Now& now, double time) {
    leaves_.step({&ground, this}, {static_cast<float>(now.wind), static_cast<float>(std::fmod(time, 100000))});
    const TiltedCamera& camera = now.camera;
    constexpr float kMany[kQualities] = {0.3f, 0.5f, 1, 1};
    Particle leaf;
    leaf.shape = Particle::kLeaf;
    leaf.x = static_cast<float>(camera.x + camera.width() * dice_.between(0.9f, 1.15f));
    leaf.y = dice_.between(static_cast<float>(bodies_[0].y) - 300, static_cast<float>(camera.south()));
    leaf.z = dice_.between(20, 130);
    if (dice_.roll() < 0.5f) {
        const Cover rim = Valley::rim(now.crowns, dice_.roll(), dice_.roll());
        if (rim.on == Cover::kLeaves) {
            leaf.x = rim.x;
            leaf.y = rim.y;
            leaf.z = rim.z + 25 * dice_.roll();
        }
    }
    const float blow = Wind::gust(leaf.x, leaf.y, static_cast<float>(std::fmod(time, 100000)));
    if (dice_.roll() > (0.004f + 0.20f * blow * blow * static_cast<float>(0.25 + 0.75 * now.storm)) * kMany[static_cast<int>(quality_)]) return;
    // They get the light that falls on a figure, which is more than there is over this forest in the night.
    constexpr Colour kGreen{0.13f, 0.28f, 0.19f}, kOld{0.24f, 0.22f, 0.12f};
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
    constexpr Colour kGolden{0.46f, 0.32f, 0.11f}, kRusty{0.38f, 0.19f, 0.08f}, kPetal{0.50f, 0.44f, 0.47f};
    if (now.season.is(Season::kAutumn)) leaf.colour = leaf.last = (dice_.roll() < 0.7f ? kGolden : kRusty) * dice_.between(0.8f, 1.2f);
    else if (now.season.is(Season::kSpring) && dice_.roll() < 0.25f) leaf.colour = leaf.last = kPetal, leaf.size *= 0.42f;
    leaves_.add(leaf);
}

}  // namespace beyond
