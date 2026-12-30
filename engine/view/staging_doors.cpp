// The ways out of a room, and what a switch does there. A door falls shut behind the hero, and the room holds its breath until he has done
// what it asks of him. Then light falls in through every door that opens, and through a wall that was none. What was hidden stands there in a
// light of its own.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/hour_rooms.h"
#include "view/lighting.h"
#include "view/staging.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kAppears = 40, kDoorLight = 1000 };  // see Stage::add. The last one has so many names more
constexpr Colour kFire{1.00f, 0.66f, 0.34f}, kGrey{0.44f, 0.50f, 0.62f}, kDay{1.00f, 0.80f, 0.48f}, kPale{1.00f, 0.95f, 0.85f};
constexpr Colour kDust{0.74f, 0.70f, 0.66f}, kGold{1.00f, 0.80f, 0.42f}, kBrass{0.92f, 0.68f, 0.24f}, kIron{0.36f, 0.35f, 0.42f};  // the last two of a lock
constexpr float kFirst = 5.5f, kLast = 26.5f, kFoot = Door::kDeep, kLintel = 6;  // of its drawing: the opening

bool is_shut(Door::Status status) { return status == Door::kClosed || status == Door::kLocked || status == Door::kSecret; }

}  // namespace

void Staging::watch_doors() {
    constexpr int kLongAgo = 100000, kMost = 3;  // pictures, and lights at a time
    for (Way& way : ways_) way.seen = false;
    const int comes_through = static_cast<int>(read(find(kLink), "GoingThruClosedDoorID", kNoone));
    const bool in_house = read(find(kLink), "House_Inside") > 0.5;
    landed_++;
    int lights = 0;
    for (const Door& door : rooms_.doors()) {
        auto found = std::find_if(ways_.begin(), ways_.end(), [&](const Way& way) { return way.door == door.id; });
        const bool is_new = found == ways_.end();
        if (is_new) found = ways_.insert(ways_.end(), Way{door.id, door.status, DoorMotion(door.status), Way::kRests, kLongAgo});
        Way& way = *found;
        way.seen = true;
        way.age++;
        way.motion.go(door.status, 1);
        if (way.status != door.status) turn(way, door);
        // He comes in with the light behind him, which the door then takes away.
        const bool lets_in = door.id == comes_through && door.status == Door::kOpen, is_found = way.goes == Way::kIsFound;
        const bool is_day = leads_out(door), opens = way.goes == Way::kOpens && way.age < 95, shines = !door.secret && (is_day || lets_in || opens || (is_found && way.age >= 40 && way.age < 330));
        way.shines.go(shines, is_found ? 70 : 20, way.goes == Way::kFalls ? 8 : 130);
        const bool lands = way.motion.has_landed() && door.status == Door::kClosed, drops = way.motion.has_dropped();
        // Where nothing special happens it tells what is behind it, from the first picture on. As long as the workshop has not made that room nobody knows, and then the light comes slowly.
        const bool tells = (door.status == Door::kOpen || door.status == Door::kFound) && !door.secret && way.shines.part <= 0;
        const BehindDoors::Light* const behind = tells || way.tells.part > 0 ? &behind_.light(door) : nullptr;
        way.tells.go(tells && behind->is_known, is_new ? 1 : 45, 8);
        WallFrame frame;
        if ((!lands && !drops && way.shines.part <= 0 && way.tells.part <= 0) || !rooms_.find_frame(door, frame)) continue;
        if (lands) {
            landed_ = 0;
            const WallFrame::Place foot = frame.at((kFirst + kLast) / 2, kFoot, 0);
            slams_.push_back({Happening::kSlam, door.lower, 0, static_cast<float>(foot.x), static_cast<float>(foot.y), static_cast<float>(foot.z), 16, 1, -static_cast<float>(door.across), -static_cast<float>(door.down), {}, {}});
            add_dust(frame, 16, 1);
            add_crumbs(frame, 7);
        }
        if (drops) break_lock(frame);
        if (behind && way.tells.part > 0) tell_of_next(door, frame, *behind, way.tells.soft());
        if (way.shines.part <= 0 || lights++ >= kMost) continue;
        const float time = static_cast<float>(time_ % 100000), flicker = door.lit && !lighting_.burning().steady() ? 1 + 0.04f * std::sin(time * 0.11f) + 0.03f * std::sin(time * 0.23f + 2) : 1;
        // The day comes in further than a fire. On the rock of a cave it is pale and no brighter than the hero's own lamp, or it would glow like one. At night there is
        // little of it.
        if (is_day) shine_through(door, frame, both((in_house ? kDay * 0.70f : kPale * 0.20f) * way.shines.soft(), daylight_at(hour())), 104);
        else shine_through(door, frame, (door.lit ? kFire * 0.70f : is_found ? kGrey : kGrey * 0.35f) * (flicker * way.shines.soft()), 72, door.lit || is_found);
    }
    ways_.erase(std::remove_if(ways_.begin(), ways_.end(), [](const Way& way) { return !way.seen; }), ways_.end());
    hold_breath();
}

// What happens to a door when the game gives it another status: from open to shut and back it goes over a half one.
void Staging::turn(Way& way, const Door& door) {
    const Door::Status was = way.status;
    way.status = door.status;
    if (is_shut(was) == is_shut(door.status) && door.status != Door::kHalfClosed) return;
    way.age = 0;
    if (!is_shut(was)) {
        way.goes = Way::kFalls;
        return;
    }
    way.goes = was == Door::kSecret ? Way::kIsFound : Way::kOpens;
    WallFrame frame;
    if (way.goes == Way::kIsFound || !rooms_.find_frame(door, frame)) return;
    add_dust(frame, 5, 0.6f);
    add_crumbs(frame, 6);
    if (was == Door::kLocked) unlock(frame);
}

// As long as enemies keep him in a room, its lamps burn lower. They duck when a door hits the floor, and burn up when he has won.
void Staging::hold_breath() {
    bool is_held = false;
    if (objects_[kTrap] >= 0) {
        world_.lists.each(objects_[kTrap], [&](Instance& trap) {
            const double right = read(&trap, "X2", trap.x), bottom = read(&trap, "Y2", trap.y);
            is_held = is_held || (hero_.x >= trap.x && hero_.x <= right && hero_.y >= trap.y && hero_.y <= bottom);
        });
    }
    if (!is_held && held_.part > 0.9f) relief_.part = 1;
    held_.go(is_held, 40, 70);
    relief_.go(false, 1, 130);
    const float held = held_.soft(), relief = relief_.soft() * (1 - held), since = static_cast<float>(landed_);
    const float duck = softly(part_of(since, 0, 6)) * (1 - softly(part_of(since, 6, 54)));
    stage_.lamps *= 1 - 0.13f * held - 0.20f * duck + 0.14f * relief;
    stage_.light = both(stage_.light, mix(Colour{1, 1, 1}, {0.80f, 0.83f, 0.94f}, held));
    stage_.corners += 0.16f * held;
}

// Light of the next room. Where that is dark nothing burns, and only the floor before the door gets a little paler: a lamp behind it would make the air there
// shine and throw shadows of its posts, as if somebody stood in the dark with a light.
void Staging::shine_through(const Door& door, const WallFrame& frame, const Colour& light, float far, bool burns) {
    const WallFrame::Place foot = frame.at((kFirst + kLast) / 2, kFoot, 0);
    const Place at{static_cast<float>(foot.x), static_cast<float>(foot.y), static_cast<float>(foot.z)};
    const float across = static_cast<float>(door.across), down = static_cast<float>(door.down);
    const int name = kDoorLight + door.id % 1000;
    if (burns) {
        stage_.ways.push_back({door.id, light * 1.7f});
        stage_.add(name, {at.x + across * 17, at.y + down * 17, at.z}, 20, far + 32, light * 1.7f, 0.14f, Stage::kThroughWalls);
    }
    Glow carpet{Glow::kCarpet, at, 27, -far * (door.across ? across : down), light * 1.05f};
    carpet.aside = door.across != 0;
    if (burns) carpet.light = name;
    stage_.glows.push_back(carpet);
}

// A little of the light behind it lies in the way and on the floor before it. There it begins as wide as the opening, and gets a little wider and softer. In a dark room the game has
// lamps of its own at such a door. They and the way behind it only take its colour, or that would be the brightest spot of the room.
void Staging::tell_of_next(const Door& door, const WallFrame& frame, const BehindDoors::Light& behind, float part) {
    constexpr float kMuch = 1.5f, kSoft = 0.09f;  // the last one as at the beginning of a carpet (kGlowFragment)
    const Colour light = behind.colour * (part * kMuch);
    const float most = std::max({light.red, light.green, light.blue});
    if (behind.into_dark) {
        if (most < 0.03f) return;
        const double across = (door.across ? Door::kDeep : Door::kWide) / 2.0, down = (door.across ? Door::kWide : Door::kDeep) / 2.0;
        stage_.tints.push_back({static_cast<float>(door.x + across), static_cast<float>(door.y + down), tint_of(light)});
        return;
    }
    const bool threshold = global("NovaDoorLight", 1) > 0.5 && behind_.shows_threshold(door, behind);
    const Colour floor = threshold ? behind.threshold * (part * kMuch) : light;
    const float peak = std::max({floor.red, floor.green, floor.blue});
    if (std::max(most, peak) < 0.03f) return;
    const float burns = behind_.breath(behind);
    if (most >= 0.03f) stage_.ways.push_back({door.id, light * burns});
    if (peak < 0.03f) return;
    const WallFrame::Place foot = frame.at((kFirst + kLast) / 2, kFoot, 0);
    const float strength = std::min(burns / std::max(peak, 1.0f), 1 / peak);  // Above 1 it would be drawn twice (Glows::draw).
    // Reach over the dark trim to the first stones. The mouth stays as wide as the opening.
    const float wide = threshold ? 32.0f : 26.0f, far = threshold ? 56.0f : 44.0f;
    Glow stripe{Glow::kCarpet, {static_cast<float>(foot.x), static_cast<float>(foot.y), static_cast<float>(foot.z)}, wide, -far * static_cast<float>(door.across ? door.across : door.down), floor * strength};
    stripe.begins = (kLast - kFirst) / (2 * wide) - kSoft;
    stripe.aside = door.across != 0;
    stripe.spared = !threshold;
    if (threshold) stripe.soft = 0.19f;  // the part still visible over black stone (Glows::draw)
    stage_.glows.push_back(stripe);
}

// Light through whatever is open in the walls of the room around a place.
void Staging::let_in(const Place& room, const Colour& light, float far) {
    const RoomModel* const here = rooms_.room_at(room.x, room.y);
    for (const Door& door : rooms_.doors()) {
        WallFrame frame;
        if (is_shut(door.status) || door.secret || rooms_.room_at(door.x + 16 - door.across * 24, door.y + 12 - door.down * 24) != here) continue;
        if (rooms_.find_frame(door, frame)) shine_through(door, frame, light, far);
    }
}

// Dust that a door presses out below it, or that comes down with it, over such a part of its width.
void Staging::add_dust(const WallFrame& frame, int count, float much, float wide) {
    const WallFrame::Place out = frame.way(0, 0, 1), along = frame.way(1, 0, 0);
    for (int i = 0; i < count; i++) {
        const float aside = ((static_cast<float>(i) + sparks_.chance()) / static_cast<float>(count) * 2 - 1) * wide, place = (aside + 1) / 2;
        const WallFrame::Place at = frame.at(kFirst + (kLast - kFirst) * place, kFoot, sparks_.between(0.5f, 3));
        const float fast = sparks_.between(0.4f, 1.3f) * much, beside = aside * 0.6f * much;
        Particle puff;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        puff.x = static_cast<float>(at.x);
        puff.y = static_cast<float>(at.y);
        puff.z = static_cast<float>(at.z) + sparks_.between(1, 2.5f);
        puff.across = static_cast<float>(out.x) * fast + static_cast<float>(along.x) * beside;
        puff.down = static_cast<float>(out.y) * fast + static_cast<float>(along.y) * beside;
        puff.up = sparks_.between(0.03f, 0.14f);
        puff.drag = 0.07f;
        puff.depth.low = puff.z < -10;
        puff.size = sparks_.between(2.2f, 4.4f) * mix(0.7f, 1, much);
        puff.grows = 0.030f;
        puff.life = static_cast<int>(sparks_.between(34, 72));
        puff.opens = 3;
        puff.fades = 0.85f;
        puff.strength = 0.42f * much;
        puff.colour = puff.last = kDust;
        sparks_.add(puff, 0.9f);
    }
}

// And a few crumbs of the wall that come down from over the door.
void Staging::add_crumbs(const WallFrame& frame, int count) {
    for (int i = 0; i < count; i++) {
        const WallFrame::Place at = frame.at(sparks_.between(kFirst, kLast), kLintel, sparks_.between(1.5f, 4));
        Particle crumb;
        crumb.shape = Particle::kStone;
        crumb.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        crumb.x = static_cast<float>(at.x);
        crumb.y = static_cast<float>(at.y);
        crumb.z = static_cast<float>(at.z);
        crumb.depth.low = frame.at(0, kFoot, 0).z < -10;
        crumb.across = sparks_.between(-0.12f, 0.12f);
        crumb.down = sparks_.between(0, 0.15f);
        crumb.weight = 0.13f;
        crumb.bounce = 0.32f;
        crumb.size = sparks_.between(0.35f, 0.95f);
        crumb.turn = sparks_.between(0, 6);
        crumb.spin = sparks_.between(-0.2f, 0.2f);
        crumb.age = -static_cast<int>(sparks_.between(0, 14));
        crumb.life = static_cast<int>(sparks_.between(80, 170));
        crumb.fades = 0.25f;
        crumb.shades = 0.3f;
        crumb.colour = crumb.last = kDust * sparks_.between(0.6f, 0.95f);
        sparks_.add(crumb, 0.6f);
    }
}

// The lock hits the floor, and what is left of it lies in its dust for a moment.
void Staging::break_lock(const WallFrame& frame) {
    constexpr int kChips = 8;
    const WallFrame::Place out = frame.way(0, 0, 1), along = frame.way(1, 0, 0);
    add_dust(frame, 9, 0.8f, 0.6f);
    for (int i = 0; i < kChips; i++) {
        const bool gold = i % 2 == 0;
        const float aside = sparks_.between(-1, 1), beside = aside * 0.55f, away = sparks_.between(0.15f, 0.6f);
        const WallFrame::Place at = frame.at((kFirst + kLast) / 2 + aside * 4, kFoot - 2, sparks_.between(2, 4));
        Particle chip;
        chip.shape = Particle::kStone;
        chip.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        chip.x = static_cast<float>(at.x);
        chip.y = static_cast<float>(at.y);
        chip.z = static_cast<float>(at.z);
        chip.depth.low = frame.at(0, kFoot, 0).z < -10;
        chip.across = static_cast<float>(out.x) * away + static_cast<float>(along.x) * beside;
        chip.down = static_cast<float>(out.y) * away + static_cast<float>(along.y) * beside;
        chip.up = sparks_.between(0.4f, 1.1f);
        chip.weight = 0.13f;
        chip.bounce = 0.35f;
        chip.size = sparks_.between(0.7f, gold ? 1.3f : 1.7f);
        chip.turn = sparks_.between(0, 6);
        chip.spin = sparks_.between(-0.3f, 0.3f);
        chip.life = static_cast<int>(sparks_.between(40, 80));
        chip.fades = 0.3f;
        chip.shades = 0.3f;
        chip.colour = chip.last = (gold ? kBrass : kIron) * sparks_.between(0.75f, 1.05f);
        sparks_.add(chip, 0.8f);
    }
}

// The key turns.
void Staging::unlock(const WallFrame& frame) {
    const WallFrame::Place lock = frame.at((kFirst + kLast) / 2, 15, 3), out = frame.way(0, 0, 1);
    Particle glint;
    glint.shape = Particle::kGlint;
    glint.light = Particle::kShines;
    glint.x = static_cast<float>(lock.x);
    glint.y = static_cast<float>(lock.y);
    glint.z = static_cast<float>(lock.z);
    glint.depth.row = 8;
    glint.depth.low = glint.z < -10;
    glint.size = 7;
    glint.life = 24;
    glint.opens = 5;
    glint.fades = 0.6f;
    glint.spin = 0.015f;
    glint.colour = glint.last = {1.0f, 0.90f, 0.62f};
    sparks_.add(glint);
    for (int i = 0; i < 10; i++) {
        Particle spark = glint;
        spark.shape = Particle::kStreak;
        const float turn = sparks_.between(0, 6.2832f), fast = sparks_.between(0.3f, 1.0f);
        spark.across = std::cos(turn) * fast + static_cast<float>(out.x) * 0.4f;
        spark.down = static_cast<float>(out.y) * 0.5f;
        spark.up = std::sin(turn) * fast + 0.5f;
        spark.weight = 0.09f;
        spark.drag = 0.02f;
        spark.bounce = 0.35f;
        spark.spin = 0;
        spark.size = sparks_.between(0.35f, 0.6f);
        spark.life = static_cast<int>(sparks_.between(20, 40));
        spark.opens = 0;
        spark.colour = {1.0f, 0.82f, 0.36f};
        spark.last = {1.0f, 0.45f, 0.12f};
        sparks_.add(spark);
    }
}

// --- What a switch shows ---------------------------------------------------------------------------------------------

// The game has hidden things in its rooms from the beginning. One that can be seen from one picture to the next has just been found.
void Staging::watch_hidden() {
    struct Hides {
        Actor actor;
        float across, down, wide;  // the middle of its foot from its place, and half its width
    };
    constexpr Hides kHides[] = {{kChest, 0, -1, 9}, {kLargeChest, 16, 23, 17}, {kCrystal, 0, -1, 8}, {kWarp, 8, 9, 10}};
    std::vector<int>& before = hidden_[0];
    std::vector<int>& now = hidden_[1];
    now.clear();
    for (const Hides& one : kHides) {
        if (objects_[one.actor] < 0) continue;
        world_.lists.each(objects_[one.actor], [&](Instance& thing) {
            if (!thing.visible) now.push_back(thing.id);
            else if (std::find(before.begin(), before.end(), thing.id) != before.end()) {
                shown_ = {thing.id, 0, one.wide, {static_cast<float>(thing.x) + one.across, static_cast<float>(thing.y) + one.down, place_of(thing).z}};
            }
        });
    }
    before.swap(now);
    show_hidden();
}

// The light it came out of is on the floor now, and presses the dust there out to all sides.
void Staging::settle() {
    constexpr int kPuffs = 18;
    const Place& at = shown_.at;
    for (int i = 0; i < kPuffs; i++) {
        const float turn = 6.2832f * (static_cast<float>(i) + sparks_.chance()) / kPuffs, fast = sparks_.between(0.45f, 1.15f);
        Particle puff;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        puff.depth.low = at.z < -10;
        puff.x = at.x + std::cos(turn) * shown_.wide;
        puff.y = at.y - 5 + std::sin(turn) * 6;
        puff.z = at.z + sparks_.between(1, 2.5f);
        puff.across = std::cos(turn) * fast;
        puff.down = std::sin(turn) * fast * 0.8f;
        puff.up = sparks_.between(0.03f, 0.12f);
        puff.drag = 0.07f;
        puff.size = sparks_.between(2.2f, 4);
        puff.grows = 0.03f;
        puff.life = static_cast<int>(sparks_.between(32, 66));
        puff.opens = 3;
        puff.fades = 0.85f;
        puff.strength = 0.42f;
        puff.colour = puff.last = kDust;
        sparks_.add(puff, 0.9f);
    }
}

// It stands there in its full size at once, but it is all light. That sinks to its foot and leaves wood and iron. Light goes up from it, and in that what it
// has whirled up.
void Staging::show_hidden() {
    constexpr float kLasts = 130;
    constexpr int kSinks = 20;
    if (!shown_.instance) return;
    const float age = static_cast<float>(++shown_.age), strong = softly(part_of(age, 0, 9)) * (1 - softly(part_of(age, 24, kLasts)));
    if (shown_.age <= kSinks) stage_.comes = {shown_.instance, softly(part_of(age, 1, static_cast<float>(kSinks + 1)))};
    if (shown_.age == kSinks) settle();
    if (age >= kLasts) {
        shown_ = {};
        return;
    }
    const Place& at = shown_.at;
    stage_.add(kAppears, {at.x, at.y + 5, at.z}, 22, 88, kGold * (1.2f * strong), 0.16f, Stage::kShadesOfThings);
    shine_behind(world_.find(shown_.instance), {Glow::kRise, {at.x, at.y - 5, at.z}, shown_.wide * 2.2f, 74, kGold * (0.45f * strong)});
    stage_.glows.push_back({Glow::kPool, {at.x, at.y - 5, at.z}, shown_.wide * 2.6f, 1, kGold * (0.25f * strong)});
    if (age > 56) return;
    Particle mote;
    mote.shape = shown_.age % 9 == 0 ? Particle::kGlint : Particle::kSoftLight;
    mote.light = Particle::kShines;
    mote.depth.low = at.z < -10;
    mote.depth.row = 6;
    mote.x = sparks_.around(at.x, shown_.wide * 1.2f);
    mote.y = sparks_.around(at.y - 4, 5);
    mote.z = at.z + sparks_.between(0, 9);
    mote.up = sparks_.between(0.25f, 0.75f);
    mote.drag = 0.01f;
    mote.sways = 0.10f;
    mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    mote.size = mote.shape == Particle::kGlint ? sparks_.between(2.2f, 4) : sparks_.between(0.7f, 1.6f);
    mote.life = static_cast<int>(sparks_.between(30, 66));
    mote.opens = 6;
    mote.fades = 0.6f;
    mote.blinks = 0.4f;
    mote.colour = mote.last = {1.0f, 0.90f, 0.62f};
    sparks_.add(mote);
}

// The floor for what falls: over a hole there is none.
float Staging::ground(const void* self, float x, float y, bool& low) {
    constexpr float kNothing = -200;
    const RoomModels& rooms = static_cast<const Staging*>(self)->rooms_;
    low = low || rooms.is_low(x, y);
    const float high = static_cast<float>(rooms.height_at(x, y, low)), floor = low ? kLowerFloor : 0;
    return high <= floor + 0.5f && !rooms.has_floor(x, y) ? kNothing : high;
}

}  // namespace beyond
