#include "view/staging.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/embers.h"
#include "view/read.h"
#include "view/stairwell.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr const char* kNames[] = {"oLink", "oLinkDeath", "oLinkRevive", "oIntro", "oFrog", "oDialogueBox", "oCastleWallDoor",
                                    "oItem_Treasure", "oTreasureLarge", "oItem", "oEnemyTrap", "oCrystalSwitch", "oWarp", "oCursed",
                                    "oFairy_Health", "oBoss_Armos_C", "oBoss_Armos", "oBoss_Armos_Explosion", "oBossHeartCrystal",
                                    "oItem_HeartPiece", "oItem_Crystal", "oSaveTent", "oSaveTentFire", "oSave", "oFairy_Queen", "oRender",
                                    "oBoss_Lanmola_C", "oBoss_Lanmola", "oBoss_Lanmola_Dirt1", "oBoss_Lanmola_Dirt2", "oBoss_Lanmola_DirtSplash",
                                    "oBoss_Moldorm", "oBoss_Aghanim", "oAghanim_End", "oCrystalEnd", "oFinalBossGate", "oGem", "oWaterSplash", "oZora",
                                    "oVillager_Zelda", "oVillager_King", "oNPC_OldLady", "oPrisoner", "oDeadGuy", "oHeartGuy", "oHungryGuy", "oNPC",
                                    "oArcade_Pitfall", "oArcade_Zerberk", "oArcade_ShredderTV", "oArcade_Poker", "oArcade_Mothula", "oCamera"};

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
    linger.stop();
    last_ = -1;
    arrives_ = hurt_ = lives_ = near_frog_ = talks_ = shines_ = storm_ = strikes_ = {};
    walked_ = 0;
    near_ = held_ = relief_ = {};
    ways_.clear();
    hidden_[0].clear();
    shown_ = {};
    landed_ = 1000;
    opens_.part = 1;
    dying_ = {};
    goes_dark_ = heals_ = warms_ = {};
    cursed_ = {};
    laughs_ = {};
    freed_ = kFreed;
    find_ = {};
    chest_ = {};
    boss_ = {};
    bursts_.clear();
    holes_.clear();
    gate_ = peace_ = {};
    gate_hits_ = 0;
    struck_ = 1000;
    dusk_ = night_ = camp_ = asleep_ = wishes_ = gives_ = {};
    under_sky_ = last_floor_ = -1;
    blinded_ = dims_ = greets_ = rises_ = listens_ = remembers_ = dreams_ = plays_ = {};
    star_ = {};
    gem_ = {};
    deep_ = {};
    sparks_.clear();
}

void Staging::update(bool jumped, const Lamps& lamps, const std::vector<Vector>& flames) {
    constexpr int64_t kMostSteps = 8;  // after a long wait nothing has to catch up
    const int64_t passed = last_ < 0 || jumped ? 1 : std::clamp<int64_t>(now() - last_, 0, kMostSteps);
    last_ = now();
    slams_.clear();
    for (int64_t i = 0; i < passed; i++) go_on(jumped);
    let_smoke(lamps, flames);
}

// A fire that has gone out in this moment (Stage::fires) still was among the lamps of the last picture. A lamp on a wall has two flames.
void Staging::let_smoke(const Lamps& lamps, const std::vector<Vector>& flames) {
    constexpr double kNear = 20;
    if (stage_.fires >= Stage::kEverywhere) return;
    for (const Lamps::Known& one : lamps.all()) {
        const Lamp& lamp = one.lamp;
        if (!lamp.smokes || stage_.fire_at(lamp.x, lamp.y) > 0) continue;
        bool is_on_wall = false;
        for (const Vector& flame : flames) {
            if (std::hypot(flame.x - lamp.x, flame.y - lamp.y) > kNear) continue;
            rise_smoke(flame, sparks_);
            is_on_wall = true;
        }
        if (!is_on_wall) rise_smoke({lamp.x, lamp.y, lamp.z}, sparks_);
    }
}

int64_t Staging::now() const { return world_.steps_taken + linger.passed(); }

void Staging::go_on(bool jumped) {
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
    watch_doors();
    watch_hidden();
    fight();
    open_gate();
    find_peace();
    find_something();
    heal();
    curse();
    rest();
    wish();
    play();
    bargain();
    go_down();
    step_out();
    greet();
    listen();
    haunt();
    mourn();
    close_circle();
    shine();
    fall();
    vanish();
    die();
    sparks_.step({&ground, this}, {});
    stage_.sparks = sparks_.all();
}

// --- What the game says ----------------------------------------------------------------------------------------------

Instance* Staging::find(Actor actor) const { return rooms_.level().first(objects_[actor]); }
double Staging::read(Instance* of, std::string_view name, double otherwise) { return read_number(of ? of->find(name) : nullptr, otherwise); }
double Staging::global(std::string_view name, double otherwise) const {
    return read_number(rooms_.level().global(world_.memory.names.number(name)), otherwise);
}

int Staging::state() const { return static_cast<int>(read(find(kLink), "State", -1)); }
bool Staging::saves() const { return global("SaveLevel") > 0.5; }
int Staging::floor() const {
    return read_whole(read_member(rooms_.level().global(world_.memory.names.number("Level")), world_.memory.names.number("Index")), 1);
}

void Staging::dissolve(float much, const Colour& shine, const Colour& light) {
    constexpr int kVillage = 6;
    if (much <= stage_.edges.much) return;
    const int here = std::clamp(floor(), 0, kFloors - 1);
    stage_.edges = {much, saves() ? kFloors : here == kVillage && under_sky_ == 0 ? kFloors + 1 : here, shine, light};
}

void Staging::shine_behind(const Instance* who, Glow glow) {
    glow.on = who ? who->id : 0;
    glow.behind = who != nullptr;
    stage_.glows.push_back(glow);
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

// On the stairs between two floors. The light of the next one comes up to him while his own room goes dark. Then one sees him on the way
// (stairwell.h), down into the dark, and the light of the next floor finds him in its door. The game changes the floors from one picture to the
// next, and both of these are black.
void Staging::go_down() {
    constexpr int kDescending = 24, kWalksByItself = 5, kLeaves = 1, kNorth = 1;
    constexpr float kComesOut = 70, kPace = 1.2f;  // steps from the change until the hero can be moved again, a little less, and how fast he walks
    Instance* const link = find(kLink);
    const int phase = state() == kDescending ? static_cast<int>(read(link, "DescendingPhase")) : 0;
    const bool leaves = phase == kLeaves;
    if (leaves) arrives_.part = 1;
    else arrives_.go(false, 1, kComesOut);
    if (phase == 0 && state() != kWalksByItself) arrives_.part = 0;
    if (!leaves && arrives_.part <= 0) return;

    const float picture = link->image_index;
    const bool on_stair = leaves && picture >= Stairwell::kBegins;
    if (on_stair && walked_ <= 0) linger.ask(Stairwell::kLingers);
    walked_ = on_stair ? walked_ + kPace : 0;
    const Stairwell::Passage way = leaves ? Stairwell::leaving(picture, walked_ / kPace) : Stairwell::arriving((1 - arrives_.part) * kComesOut);
    const bool camp = saves();
    const int here = floor();
    // The room between two floors in which the game saves is built like the one above it.
    const bool into_camp = leaves ? !camp && has_camp(here + 1) : camp;
    const Colour there = light_of_floor(leaves ? here + 1 : here, into_camp);  // of the floor that he comes to
    if (way.light > 0) {
        Stage::Stair& stair = stage_.stair;
        stair.light = way.light;
        stair.next = way.next;
        stair.walked = walked_;
        stair.side = static_cast<int>(read(link, "DescendingLocation")) == kNorth ? -1.0f : 1.0f;
        stair.from = here;
        stair.to = into_camp ? here : here + 1;
        stair.above = light_of_floor(here, camp);
        stair.below = there;
    }

    const float dark = way.dark;
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 6, hero_.z + 6};
    spot.reach = mix(330, 34, dark);
    spot.edge = 0.85f;
    spot.outside = Colour{1, 1, 1} * (1 - part_of(dark, 0, 0.8f));
    spot.inside = 1 - part_of(dark, 0.9f, 1);
    spot.blur = 0.8f * dark;
    spot.warm = 0.35f;
    stage_.show(spot);
    stage_.edges.much *= 1 - dark;
    stage_.near = 1 + 0.20f * dark;
    stage_.step_back(0.7f * dark);
    // With only half of its colour, or he would lose his in it.
    const float strong = leaves ? softly(part_of(link->image_index, 0, 11)) : softly(part_of(arrives_.part, 0, 0.7f));
    const float bright = std::max({there.red, there.green, there.blue});
    stage_.add(0, {hero_.x, hero_.y - 4, hero_.z}, 6, 74, mix(there, {bright, bright, bright}, 0.5f) * (2.4f * strong), 0.1f);
}

// The circle that closes around the hero at the door of a house or in the castle's wall. Its size is the game's, and so is its pace.
void Staging::close_circle() {
    constexpr float kFirst = 450;  // the game's, as large as it is when it begins
    const bool black = global("RoomFadeBlackOut") > 0.5, closes = black || global("FadeIn") > 0.5 || global("FadeOut") > 0.5;
    if (!closes && in_wall_ <= 0) return;
    const float radius = black ? 0 : closes ? static_cast<float>(global("FadeRadius")) : kFirst;
    Spotlight spot;
    // He is behind the castle's wall already when it closes there. For half of its time the game's is larger than the picture, and one would look into an
    // empty hole. So here it begins with his first step into that, as fast as the game's, which takes over from it.
    const float seen = radius * (1 - 0.47f * part_of(in_wall_, 0, 20));
    spot.at = is_open_ && !black ? Place{hole_.x, hole_.y, 9} : Place{hero_.x, hero_.y, hero_.z + 8};
    spot.reach = std::max(seen, 0.0f) * 1.25f + 10;
    spot.edge = 0.80f;
    spot.outside = Colour{1, 1, 1} * (black ? 0 : 1 - std::max(part_of(-seen, -440, -260), softly(part_of(in_wall_, 0, 8))));
    // The last of it goes out with the hero. That is six steps before the game makes another floor or takes him to another place: on a small
    // handheld the picture before that stands still for up to 0.7 s, and there it has to be black already (Stairwell::leaving).
    spot.inside = part_of(radius, 12, 42);
    spot.warm = 0.35f;  // the roof before him keeps its colour
    stage_.show(spot);
    stage_.edges.much *= part_of(radius, 12, 160);
    stage_.near = std::max(stage_.near, 1 + 0.10f * softly(1 - part_of(radius, 0, 300)));
}

}  // namespace beyond
