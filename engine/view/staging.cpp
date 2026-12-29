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
                                    "oArcade_Pitfall", "oArcade_Zerberk", "oArcade_ShredderTV", "oArcade_Poker", "oArcade_Mothula", "oCamera",
                                    "oNovaDraught", "oItem_Fairy", "oNovaPool", "oNovaIce", "oNovaDance"};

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

Staging::Staging(World& world, const RoomModels& rooms, const Lighting& lighting) : world_(world), rooms_(rooms), lighting_(lighting), behind_(rooms, lighting) {
    static_assert(std::size(kNames) == kActors);
    for (int actor = 0; actor < kActors; actor++) objects_[actor] = find_object(world.game, kNames[actor]);
    for (int kind = 0; kind < kChestKinds; kind++) chests_[kind] = find_sprite(world.game, kChestTable[kind].sprite);
}

void Staging::clear() {
    stage_.clear();
    linger.stop();
    last_ = -1;
    arrives_ = hurt_ = lives_ = near_frog_ = talks_ = shines_ = storm_ = strikes_ = {};
    walked_ = 0;
    last_stair_ = seen_roof_ = false;
    roof_ = -1;
    near_ = held_ = relief_ = {};
    ways_.clear();
    behind_.clear();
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
    burnt_.clear();
    goes_down_ = at_ice_ = cheers_ = dancing_ = {};
}

void Staging::update(bool jumped, const Lamps& lamps, const std::vector<Vector>& flames) {
    constexpr int64_t kMostSteps = 8;  // after a long wait nothing has to catch up
    const int64_t passed = last_ < 0 || jumped ? 1 : std::clamp<int64_t>(now() - last_, 0, kMostSteps);
    last_ = now();
    slams_.clear();
    for (int64_t i = 0; i < passed; i++) go_on(jumped);
    let_smoke(lamps, flames);
}

// What the fires of a room have stood on gets dark later than they do.
void Staging::let_glow() {
    if (stage_.fires >= Stage::kEverywhere && burnt_.empty()) return;
    burnt_.push_back(stage_.fires);
    if (burnt_.size() > static_cast<size_t>(Stage::kGlows)) burnt_.erase(burnt_.begin());
    if (std::all_of(burnt_.begin(), burnt_.end(), [](float one) { return one >= Stage::kEverywhere; })) burnt_.clear();
    stage_.burnt = burnt_;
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
    look_around();
    begin_adventure();
    show_castle();
    meet_frog();
    of_one([&] { talk(); });
    open_wall();
    arrive();
    watch_doors();
    watch_hidden();
    feel_draught();
    fight();
    open_gate();
    find_peace();
    of_one([&] { find_something(), heal(), curse(); });
    float_over_pool();
    rest();
    of_one([&] { wish(), play(), bargain(); });
    play_pool();
    play_ice();
    play_dance();
    let_haze_out();
    go_down();
    step_out();
    greet();
    of_one([&] { listen(), haunt(), mourn(); });
    close_circle();
    of_one([&] { shine(), fall(); });
    vanish();
    die();
    light_edges();
    add_shines();
    sparks_.step({&ground, this}, {});
    stage_.sparks = sparks_.all();
    let_glow();
}

// Of two heroes in one picture: who has something to show? He keeps that until the other one has.
void Staging::look_around() {
    constexpr int kOpensChest = 8, kHoldsUp = 9, kStar = 21, kFalls = 22, kOverTheEdge = 23;
    int all = 0, waiting = 0, most = 0, found = -1;
    Party& party = world_.party;
    party.each_shown([&](int hero) {
        const int does = state();
        const Instance* const curse = find(kCurse);
        const bool is_busy = does == kOpensChest || does == kHoldsUp || does == kFalls || does == kOverTheEdge || find(kMessage) || (curse && party.on() && party.drawn_for(*curse) == hero);
        const int much = is_busy ? 2 : does == kStar ? 1 : 0;
        if (much > most) most = much, found = hero;
        all++;
        if (global("Paused") > 0.5) waiting++;
    });
    shares_ = all > 1 && waiting < all;
    const int now = all < 2 ? party.now() : found >= 0 ? found : busy_;
    if (now == busy_) return;
    busy_ = now;
    const int before = party.now();
    party.turn_to(busy_);
    was_cursed_ = global("Cursed") > 0.5;
    falls_ = false;
    party.turn_to(before);
}

// It is shown around him. As long as the other one plays on he needs the room as it was: it only gets a little darker, and the camera keeps its place.
template <typename Moment>
void Staging::of_one(Moment&& moment) {
    constexpr float kKept = 0.35f;
    Party& party = world_.party;
    const int before = party.now();
    const Place here = hero_;
    const Stage::Rooms rooms = stage_.rooms();
    party.turn_to(busy_);
    if (Instance* const link = before == busy_ ? nullptr : find(kLink)) hero_ = place_of(*link);
    moment();
    party.turn_to(before);
    hero_ = here;
    if (shares_) stage_.give_back(rooms, kKept);
}

// --- What the game says ----------------------------------------------------------------------------------------------

Instance* Staging::find(Actor actor) const { return rooms_.level().first(objects_[actor]); }
double Staging::read(Instance* of, std::string_view name, double otherwise) { return read_number(of ? of->find(name) : nullptr, otherwise); }
double Staging::global(std::string_view name, double otherwise) const {
    return read_number(rooms_.level().global(world_.memory.names.number(name)), otherwise);
}

int Staging::state() const { return static_cast<int>(read(find(kLink), "State", -1)); }
bool Staging::saves() const { return global("SaveLevel") > 0.5; }
bool Staging::moves_smoothly() const {
    constexpr double kOff = 2;  // NovaSmooth.gml
    return read_number(read_member(rooms_.level().global(world_.memory.names.number("NovaSmooth")), world_.memory.names.number("wish")), 0) < kOff - 0.5;
}
int Staging::floor() const {
    return read_whole(read_member(rooms_.level().global(world_.memory.names.number("Level")), world_.memory.names.number("Index")), 1);
}

Hour Staging::hour() const {
    constexpr double kNoon = 12;
    return rooms_.level().is_last_evening() ? hour_at(kNoon) : rooms_.level().hour();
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
    Instance* link = find(kLink);
    int phase = 0, first = 0;
    bool walks = false;
    std::vector<std::pair<double, int>> row;  // of those who are on their way: the smaller the number the earlier he goes
    // Of several who go down together it is about the one who goes first.
    world_.party.each_shown([&](int hero) {
        Instance* const one = find(kLink);
        const int does = state(), his = does == kDescending ? static_cast<int>(read(one, "DescendingPhase")) : 0;
        const double waits = read(one, "NovaFollows") + read(one, "NovaLate");
        walks = walks || does == kWalksByItself;
        if (his != 0 || waits > 0) row.emplace_back(his != 0 ? -one->image_index : waits, hero);
        if (his == 0 || (phase != 0 && one->image_index <= link->image_index)) return;
        link = one, phase = his, first = hero;
    });
    const bool leaves = phase == kLeaves;
    // The last stair has the same length as the others. Only the view waits on the far side.
    constexpr int kFlight = 370;
    if (leaves && floor() == 12 && !seen_roof_) last_stair_ = true;
    if (last_stair_ && !leaves && floor() == 13 && arrives_.part < 0.98f) {
        last_stair_ = false;
        seen_roof_ = true;
        roof_start_ = linger.passed();
        roof_step_ = world_.steps_taken;
        linger.fly(kFlight);
        roof_ = 0;
        arrives_.part = 0;
    }
    if (roof_ >= 0) {
        // The arrival belongs between two game steps. A caller that goes straight to the
        // next step has skipped it, even if it never advanced the view's clock.
        if (world_.steps_taken != roof_step_) linger.stop();
        if (linger.goes_on()) {
            roof_ = static_cast<float>(linger.passed() - roof_start_) / kFlight;
            stage_.spot.inside = softly(part_of(roof_ * kFlight, 0, 18));
            stage_.spot.outside = Colour{1,1,1} * stage_.spot.inside;
        } else roof_ = -1;
        return;
    }
    if (leaves) arrives_.part = 1;
    else arrives_.go(false, 1, kComesOut);
    if (phase == 0 && !walks) arrives_.part = 0;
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
    const float night = rooms_.level().hour_outside().dark;
    const auto light_of = [&](int which, bool in_camp) {
        constexpr int kVillage = 6;
        constexpr Colour kMoonlight{0.28f, 0.38f, 0.62f};
        return mix(light_of_floor(which, in_camp), kMoonlight, which == kVillage && !in_camp ? night : 0);
    };
    const Colour there = light_of(leaves ? here + 1 : here, into_camp);  // of the floor that he comes to
    if (way.light > 0) {
        Stage::Stair& stair = stage_.stair;
        stair.light = way.light;
        if (here == 12 && !into_camp) {
            // Light the sky and the player together, over the same eighteen beats as the next view.
            stair.light = std::min(part_of(walked_/kPace, 0, 18), 1 - part_of(picture, Stairwell::kEnds - 3.6f, Stairwell::kEnds));
        }
        stair.next = way.next;
        stair.walked = walked_;
        // Two are a little further from each other than three or four, who still have to be on the same turn of the stair.
        constexpr float kTwo = 32, kMore = 18;
        std::sort(row.begin(), row.end());
        for (int hero = 0; hero < Party::kMost; hero++) stair.behind[static_cast<size_t>(hero)] = hero == first ? 0 : kTwo;
        for (size_t n = 1; row.size() > 2 && n < row.size(); n++) stair.behind[static_cast<size_t>(row[n].second)] = kMore * static_cast<float>(n);
        stair.side = static_cast<int>(read(link, "DescendingLocation")) == kNorth ? -1.0f : 1.0f;
        stair.from = here;
        stair.to = into_camp ? here : here + 1;
        stair.above = light_of(here, camp);
        stair.below = there;
    }

    const float dark = way.dark;
    const Place at = place_of(*link);
    Spotlight spot;
    spot.at = {at.x, at.y - 6, at.z + 6};
    spot.reach = mix(330, 34, dark);
    spot.edge = 0.85f;
    spot.outside = Colour{1, 1, 1} * (1 - part_of(dark, 0, 0.8f));
    spot.inside = 1 - part_of(dark, 0.9f, 1);
    spot.blur = 0.8f * dark;
    spot.warm = 0.35f;
    if (here == 12 && leaves) {
        spot.inside = 1 - softly(part_of(picture, Stairwell::kBegins - 3.6f, Stairwell::kBegins));
        spot.outside = Colour{1,1,1} * spot.inside;
    }
    stage_.show(spot);
    stage_.edges.much *= 1 - dark;
    stage_.near = 1 + 0.20f * dark;
    stage_.step_back(0.7f * dark);
    // With only half of its colour, or he would lose his in it.
    const float strong = leaves ? softly(part_of(link->image_index, 0, 11)) : softly(part_of(arrives_.part, 0, 0.7f));
    const float bright = std::max({there.red, there.green, there.blue});
    stage_.add(0, {at.x, at.y - 4, at.z}, 6, 74, mix(there, {bright, bright, bright}, 0.5f) * (2.4f * strong), 0.1f);
}

// What the scripts ask for. Its small light hangs in the air and is a little paler than what falls from it, and motes come off it.
void Staging::add_shines() {
    constexpr int kFirst = 400;  // no moment of its own has these
    constexpr float kRound = 8;  // a glow is so much wider than its bright middle
    for (const Shine& shine : asked_for) {
        const Place at{shine.x, shine.y, static_cast<float>(std::min(rooms_.height_at(shine.x, shine.y, shine.low), 0.0))};
        stage_.add(kFirst + shine.name, at, shine.over, shine.reach, shine.colour, 0.06f);
        if (shine.spark <= 0) continue;
        const float most = std::max({shine.colour.red, shine.colour.green, shine.colour.blue});
        Glow light{Glow::kSpark, at, shine.spark * kRound, 1, mix(shine.colour, {most, most, most}, 0.10f)};
        light.over = shine.over;
        stage_.glows.push_back(light);
        if (time_ % 7 != shine.name % 7) continue;
        Particle mote;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.x = sparks_.around(shine.x, 5), mote.y = sparks_.around(shine.y, 1), mote.z = at.z + shine.over + sparks_.between(-6, 2);
        mote.up = sparks_.between(0.08f, 0.30f);
        mote.sways = 0.14f;
        mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        mote.life = static_cast<int>(sparks_.between(30, 60));
        mote.size = sparks_.between(0.7f, 1.4f);
        mote.opens = 6;
        mote.blinks = 0.4f;
        mote.strength = std::min(most, 1.0f);
        mote.colour = mote.last = light.colour;
        sparks_.add(mote);
    }
}

// The circle that closes around the hero at the door of a house or in the castle's wall. Its size is the game's, and so is its pace.
void Staging::close_circle() {
    constexpr float kFirst = 450;  // the game's, as large as it is when it begins
    const bool black = global("RoomFadeBlackOut") > 0.5, closes = black || global("FadeIn") > 0.5 || global("FadeOut") > 0.5;
    if (!closes && in_wall_ <= 0) return;
    const float radius = black ? 0 : closes ? static_cast<float>(global("FadeRadius")) : kFirst;
    Spotlight spot;
    // He is behind the castle's wall already when it closes there. For half of its time the game's is larger than the picture, and one would look into an
    // empty hole. So here it begins with his first step into that, as fast as the game's, which takes over from it, and it is closed before that.
    const float deep = part_of(in_wall_, 0, 20), rest = radius - 70 * deep, seen = rest * (1 - 0.47f * deep);
    spot.at = is_open_ && !black ? Place{hole_.x, hole_.y, 9} : Place{hero_.x, hero_.y, hero_.z + 8};
    spot.reach = std::max(seen, 0.0f) * 1.25f + 10;
    spot.edge = 0.80f;
    spot.outside = Colour{1, 1, 1} * (black ? 0 : 1 - std::max(part_of(-seen, -440, -260), softly(part_of(in_wall_, 0, 8))));
    // The last of it goes out with the hero. That is six steps before the game makes another floor or takes him to another place: on a small
    // handheld the picture before that stands still for up to 0.7 s, and there it has to be black already (Stairwell::leaving).
    spot.inside = part_of(rest, 12, 42);
    spot.warm = 0.35f;  // the roof before him keeps its colour
    stage_.show(spot);
    stage_.edges.much *= part_of(radius, 12, 160);
    stage_.near = std::max(stage_.near, 1 + 0.10f * softly(1 - part_of(radius, 0, 300)));
}

}  // namespace beyond
