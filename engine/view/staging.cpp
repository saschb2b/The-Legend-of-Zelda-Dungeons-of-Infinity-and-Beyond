#include "view/staging.h"

#include <cmath>
#include <iterator>

#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr const char* kNames[] = {"oLink", "oLinkDeath", "oLinkRevive", "oIntro", "oFrog", "oDialogueBox", "oCastleWallDoor"};

// The light that comes up or down a stair from each floor, by the game's number. The last one is that of the rooms between two floors.
constexpr Colour kLightOfFloor[] = {
    {0.80f, 0.90f, 0.70f}, {1.00f, 0.72f, 0.42f}, {0.50f, 0.55f, 1.00f}, {0.42f, 0.74f, 0.86f}, {0.72f, 0.46f, 1.00f},
    {0.34f, 0.92f, 0.62f}, {1.00f, 0.86f, 0.56f}, {1.00f, 0.66f, 0.34f}, {0.98f, 0.82f, 0.50f}, {0.34f, 0.70f, 1.00f},
    {1.00f, 0.50f, 0.20f}, {0.74f, 0.86f, 1.00f}, {0.74f, 0.40f, 1.00f}, {1.00f, 0.32f, 0.52f}, {1.00f, 0.68f, 0.36f},
};
constexpr int kFloors = static_cast<int>(std::size(kLightOfFloor)) - 1;

// Before these floors lies a room in which the game saves.
bool has_camp(int floor) { return floor >= 4 && floor <= 12 && floor % 2 == 0; }
const Colour& light_of_floor(int floor, bool camp) { return kLightOfFloor[camp ? kFloors : std::clamp(floor, 0, kFloors - 1)]; }

}  // namespace

Staging::Staging(World& world, const RoomModels& rooms) : world_(world), rooms_(rooms) {
    static_assert(std::size(kNames) == kActors);
    for (int actor = 0; actor < kActors; actor++) objects_[actor] = find_object(world.game, kNames[actor]);
}

void Staging::clear() {
    stage_.clear();
    arrives_ = hurt_ = lives_ = near_frog_ = talks_ = shines_ = storm_ = strikes_ = {};
    opens_.part = 1;
    dying_ = {};
}

void Staging::update(bool jumped) {
    time_++;
    if (jumped && !find(kDeath)) hurt_ = {};
    stage_.clear();
    Instance* const link = find(kLink);
    if (!link) return;
    hero_ = place_of(*link);
    stage_.spot.at = hero_;
    begin_adventure();
    show_castle();
    meet_frog();
    talk();
    open_wall();
    arrive();
    go_down();
    close_circle();
    die();
}

// --- What the game says ----------------------------------------------------------------------------------------------

Instance* Staging::find(Actor actor) const { return objects_[actor] >= 0 ? world_.first(objects_[actor]) : nullptr; }
double Staging::read(Instance* of, std::string_view name, double otherwise) { return read_number(of ? of->find(name) : nullptr, otherwise); }
double Staging::global(std::string_view name, double otherwise) const {
    return read_number(world_.scripts.globals().find(world_.memory.names.number(name)), otherwise);
}

int Staging::state() const { return static_cast<int>(read(find(kLink), "State", -1)); }
bool Staging::saves() const { return global("SaveLevel") > 0.5; }
int Staging::floor() const {
    return read_whole(read_member(world_.scripts.globals().find(world_.memory.names.number("Level")), world_.memory.names.number("Index")), 1);
}

Place Staging::place_of(Instance& thing) const {
    const double x = thing.x, y = thing.y;
    const bool low = read(&thing, "FloorLevel", 1) < 0.5;
    double deep = 0;
    // In a way through a wall the floor goes on.
    const double height = rooms_.find_way(x, y, deep) ? (low ? kLowerFloor : 0) : rooms_.height_at(x, y, low);
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(std::min(height, 0.0))};
}

// --- From floor to floor ---------------------------------------------------------------------------------------------

// On the stairs between two floors. The light of the next one comes up to him while his own room goes dark, and in the new room it goes on
// from there: the game changes the floors from one picture to the next.
void Staging::go_down() {
    constexpr int kDescending = 24, kWalksByItself = 5;
    constexpr float kComesOut = 70;  // pictures from the change until the hero can be moved again, a little less
    Instance* const link = find(kLink);
    const int phase = state() == kDescending ? static_cast<int>(read(link, "DescendingPhase")) : 0;
    const SpriteFacts* const sprite = world_.sprites.find(link->sprite);
    const float last = sprite ? std::max(static_cast<float>(sprite->pictures) - 1, 1.0f) : 1.0f, done = std::min(link->image_index / last, 1.0f);
    if (phase == 1) arrives_.part = 1;
    else arrives_.go(false, 1, kComesOut);
    if (phase == 0 && state() != kWalksByItself) arrives_.part = 0;
    if (phase == 0 && arrives_.part <= 0) return;

    const bool leaves = phase == 1;
    const float dark = leaves ? softly(part_of(done, 0.10f, 0.86f)) : softly(part_of(arrives_.part, 0.05f, 0.90f));
    const bool camp = saves();
    const int here = floor();
    const Colour light = leaves ? light_of_floor(here + 1, !camp && has_camp(here + 1)) : light_of_floor(camp ? here : here - 1, !camp && has_camp(here));
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 6, hero_.z + 6};
    spot.reach = mix(330, 34, dark);
    spot.edge = 0.85f;
    spot.outside = Colour{1, 1, 1} * (1 - part_of(dark, 0, 0.8f));
    spot.blur = 0.8f * dark;
    spot.warm = 0.35f;
    stage_.show(spot);
    stage_.near = 1 + 0.20f * dark;
    stage_.step_back(0.7f * dark);
    const float strong = leaves ? softly(part_of(done, 0, 0.55f)) : softly(part_of(arrives_.part, 0, 0.7f));
    stage_.add(0, {hero_.x, hero_.y - 4, hero_.z}, 6, 74, light * (2.6f * strong), 0.5f);
}

// The circle that closes around the hero at the door of a house or in the castle's wall. Its size is the game's, and so is its pace.
void Staging::close_circle() {
    const bool black = global("RoomFadeBlackOut") > 0.5;
    if (!black && global("FadeIn") < 0.5 && global("FadeOut") < 0.5) return;
    const float radius = black ? 0 : static_cast<float>(global("FadeRadius"));
    Spotlight spot;
    // He is behind the castle's wall already when it closes there. The last to be seen is the light in the hole.
    spot.at = is_open_ && !black ? Place{hole_.x, hole_.y, 9} : Place{hero_.x, hero_.y, hero_.z + 8};
    spot.reach = std::max(radius, 0.0f) * 1.25f + 10;
    spot.edge = 0.80f;
    spot.outside = Colour{1, 1, 1} * (black ? 0 : 1 - part_of(-radius, -440, -260));
    spot.inside = part_of(radius, -4, 26);  // the last of it goes out with the hero
    spot.warm = 1;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + 0.10f * softly(1 - part_of(radius, 0, 300)));
}

}  // namespace beyond
