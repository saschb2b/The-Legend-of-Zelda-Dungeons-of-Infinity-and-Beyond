// The first minutes: the storm in front of the castle, the lightning that shows it, the frog, the wall that is blown open, and the way in.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/lighting.h"
#include "view/staging.h"

namespace beyond {

namespace {
enum { kFrogLight = 20, kLightFromInside, kLightOfTheStorm };  // see Stage::add
constexpr Colour kFire{1.0f, 0.62f, 0.28f};
}  // namespace

bool Staging::is_flash() const {
    constexpr int kDead = 4;
    return find(kIntro) && global("GlobalLighting", 1) < 0.5 && state() != kDead;
}

// The picture opens around the hero, who comes out of the dark with his lamp. While the eye gets used to the night the forest appears, and
// the camera goes back to its place. When the player can move him, the way is to be seen already.
void Staging::begin_adventure() {
    constexpr int kFades = 2;           // the game's number for the pictures in which it comes out of the black
    constexpr float kOpens = 190;
    Instance* const intro = find(kIntro);
    // Who has seen the flight from the menu has seen a beginning already.
    if (!intro || global("NovaFlown", 0) > 0.5) {
        opens_.part = 1;
        return;
    }
    if (static_cast<int>(read(intro, "State")) == kFades) opens_.part = 0;
    opens_.go(true, kOpens, 1);
    if (opens_.part >= 1) return;
    const float open = softly(std::sqrt(opens_.part)), closed = 1 - open;
    stage_.near = std::max(stage_.near, 1 + 0.17f * (1 - opens_.soft()));
    // A lightning shows everything, for as long as its light is there (night.h).
    constexpr float kFlashFades = 22;
    if (is_flash()) strikes_.part = static_cast<float>(global("NovaFlashes", 10) / 10);
    else strikes_.go(false, 1, kFlashFades);
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 6, hero_.z + 6};
    spot.reach = mix(62, 460, open);
    spot.edge = 0.92f;
    spot.outside = mix(Colour{0.05f, 0.08f, 0.14f}, {1, 1, 1}, std::max(open, strikes_.soft()));
    spot.blur = 0.85f * closed * (1 - strikes_.soft());
    spot.warm = 0.4f * closed;
    stage_.show(spot);
}

// The puddles show what stands behind the forest. He walks towards it from the first field into the second one.
void Staging::show_castle() {
    constexpr float kFirst = 1480, kLast = 640;
    if (find(kIntro)) stage_.castle = mix(0.40f, 0.60f, part_of(hero_.y, kFirst, kLast));
}

// Under a tree somebody small has a light of his own. Glimmers that hide from the rain there show the way to him.
void Staging::meet_frog() {
    constexpr float kSeen = 136;
    Instance* const frog = find(kFrog);
    if (!frog) {
        near_frog_ = {};
        return;
    }
    const Place at = place_of(*frog);
    near_frog_.go(std::hypot(at.x - hero_.x, at.y - hero_.y) < kSeen, 80, 120);
    if (near_frog_.part <= 0) return;
    const float there = near_frog_.soft(), time = static_cast<float>(time_ % 100000);
    const float breath = 0.90f + 0.10f * std::sin(time * 0.031f);
    stage_.add(kFrogLight, {at.x + 1, at.y + 7, at.z}, 15, 60, Colour{0.96f, 1.0f, 0.56f} * (0.95f * there * breath), 0.12f);
    constexpr int kGlimmers = 6;
    for (int i = 0; i < kGlimmers; i++) {
        const float other = static_cast<float>(i), pace = 0.0105f + 0.0023f * static_cast<float>((i * 3) % kGlimmers);
        const float turn = time * pace + other * 2.4f;
        Glow glimmer;
        glimmer.shape = Glow::kSpark;
        glimmer.at.x = at.x + 6 + 25 * std::sin(turn) + 7 * std::sin(turn * 2.3f + other);
        glimmer.at.y = at.y + 7 + 6 * std::cos(turn * 0.8f + other);
        glimmer.at.z = at.z + 13 + 1.6f * other + 6 * std::sin(turn * 1.7f + other * 1.7f);
        glimmer.wide = 5.5f;
        const float pulse = 0.5f + 0.5f * std::sin(time * (0.043f + 0.004f * other) + other * 1.9f);
        glimmer.colour = Colour{0.86f, 1.0f, 0.40f} * (there * (0.18f + 0.82f * pulse * pulse));
        stage_.glows.push_back(glimmer);
    }
}

// Who speaks and who listens stay as they are, and everything around them steps back a little.
void Staging::talk() {
    Instance *const message = find(kMessage), *const frog = find(kFrog);
    const bool talks = message && frog && read(message, "Script", -1) == read(frog, "DB_Script", -2);
    talks_.go(talks, 40, 46);
    if (talks) speaker_ = place_of(*frog);
    if (talks_.part <= 0) return;
    const float there = talks_.soft();
    Spotlight spot;
    spot.at = {(hero_.x + speaker_.x) / 2, (hero_.y + speaker_.y) / 2 - 2, speaker_.z + 6};
    spot.reach = mix(440, 112, there);
    spot.edge = 0.72f;
    spot.outside = mix(Colour{1, 1, 1}, {0.44f, 0.50f, 0.64f}, there);
    spot.blur = 0.8f * there;
    spot.warm = 0.2f * there;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + 0.14f * there);
}

// Behind the castle's wall burns a fire. A little of it is to be seen through the crack, and when the wall is open, it falls on the grass.
void Staging::open_wall() {
    Instance* const door = find(kWallDoor);
    is_open_ = door && read(door, "Opened") > 0.5;
    double deep = 0;
    const Door* const way = is_open_ ? rooms_.find_way(hero_.x, hero_.y, deep) : nullptr;
    in_wall_ = way && way->hole ? static_cast<float>(deep) : 0;
    if (!door) {
        shines_ = {};
        return;
    }
    constexpr float kHalf = 16, kDeep = 24;  // of its picture
    const float x = static_cast<float>(door->x), y = static_cast<float>(door->y), time = static_cast<float>(time_ % 100000);
    const float flicker = lighting_.burning().steady() ? 1 : 1 + 0.05f * std::sin(time * 0.11f) + 0.05f * std::sin(time * 0.071f + 1) + 0.03f * std::sin(time * 0.23f + 2);
    hole_ = {x + kHalf, y + kDeep, 0};
    if (!is_open_) {
        shines_ = {};
        Glow crack{Glow::kSpark, {x + 13, y + 16, 0}, 17, 0, kFire * (0.34f * flicker)};
        crack.on = door->id;
        stage_.glows.push_back(crack);
        return;
    }
    // Dust hides it at first.
    shines_.go(true, 70, 1);
    // Whoever goes in fills the opening and keeps the light from it. So he goes into the dark, and not in front of light stones.
    const float dark = static_cast<float>(Door::dark_in_hole(in_wall_)), strong = shines_.soft() * flicker * (1 - dark);
    const Colour fire = Colour{2.3f, 1.08f, 0.44f} * strong;
    stage_.add(kLightFromInside, {hole_.x, hole_.y - 20, 0}, 15, 112, fire, 0.10f, Stage::kThroughWalls);
    Glow carpet{Glow::kCarpet, {hole_.x, hole_.y + 1, 0}, 30, 74, Colour{1.20f, 0.60f, 0.24f} * strong};
    carpet.light = kLightFromInside;
    stage_.glows.push_back(carpet);
    Glow inside{Glow::kInside, {hole_.x, hole_.y - 1, 0}, 10, 15, kFire * (0.95f * strong)};
    inside.on = door->id;
    stage_.glows.push_back(inside);
    if (dark <= 0) return;
    Glow mouth{Glow::kMouth, {hole_.x, hole_.y, 0}, 17, 27, Colour{1, 1, 1} * dark};
    mouth.on = door->id;
    stage_.glows.push_back(mouth);
}

// The first room of the castle. The night looks in through the hole behind him: cold light on the floor, and his shadow goes before him.
void Staging::arrive() {
    constexpr float kFades = 620, kStays = 0.22f;  // and so much of it stays there
    if (find(kIntro)) {
        from_storm_ = true;
        storm_ = {};
        return;
    }
    if (from_storm_ && floor() == 1) {
        double deep = 0;
        const Door* const way = rooms_.find_way(hero_.x, hero_.y, deep);
        leads_ = way && way->down < 0 ? 1.0f : -1.0f;
        hole_ = way ? Place{static_cast<float>(way->x) + 16, static_cast<float>(way->y) + (leads_ < 0 ? 0 : static_cast<float>(Door::kDeep)), 0} : hero_;
        storm_.part = 1;
    }
    from_storm_ = false;
    if (floor() != 1) storm_ = {};
    if (storm_.part <= 0) return;
    storm_.go(false, 1, kFades);
    storm_.part = std::max(storm_.part, 0.001f);
    const float strong = mix(kStays, 1, softly(storm_.part));
    const Colour night = Colour{0.80f, 1.00f, 1.34f} * strong;  // as through the windows
    stage_.add(kLightOfTheStorm, {hole_.x, hole_.y - leads_ * 24, hole_.z}, 9, 124, night, 0.12f, Stage::kThroughWalls);
    Glow carpet{Glow::kCarpet, {hole_.x, hole_.y, hole_.z}, 36, leads_ * 96, Colour{0.42f, 0.51f, 0.62f} * strong};
    carpet.light = kLightOfTheStorm;
    stage_.glows.push_back(carpet);
}

}  // namespace beyond
