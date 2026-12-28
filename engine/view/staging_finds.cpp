// What the hero finds. A chest opens, and light comes out of it. What was in it rises in that light, or he holds it up himself, and the room
// steps back until he knows what it is. The more it matters, the more of all this there is.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "script/instance.h"
#include "view/all_around.h"
#include "view/chest_cold.h"
#include "view/chest_motion.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kFindLight = 30, kChestLight };  // see Stage::add
constexpr Colour kGold{1.00f, 0.74f, 0.34f};
constexpr float kRound = 6.2832f;

// How much each kind of thing matters, from 0 to 1, and the colours that one remembers its pictures by. The place in the list is the game's
// number of the kind (ItemClass), and that of the colour its number among those of its kind.
struct Rank {
    float much;
    uint32_t colours[9];
};
constexpr Rank kRanks[] = {
    {0.8f, {0xbf7c2a}},                                                    // a quiver
    {0.3f, {0xb46a3f}},                                                    // arrows
    {0.8f, {0xae713d}},                                                    // a larger bag
    {0.6f, {0xc08a60}},                                                    // a book
    {0.8f, {0x2b6aba}},                                                    // a bag for bombs
    {0.3f, {0x647cbb}},                                                    // bombs
    {1.0f, {0xbc3b3b}},                                                    // the boomerang
    {1.0f, {0xdba42f}},                                                    // the bow
    {1.0f, {0x67a648, 0x677fbe, 0xbd3d3d}},                                // canes
    {1.0f, {0x5b72a8}},                                                    // the cape
    {0.6f, {0xdba16f}},                                                    // a compass
    {1.0f, {0x6c77d1}},                                                    // a crystal
    {0.7f, {0xe08a9a}},                                                    // a fairy
    {0.3f, {0xd8a050}},                                                    // something to eat
    {0.8f, {0xcc559b, 0x783d97, 0xecc503, 0x00e0e0, 0x77b354, 0xffffff, 0xbe3f3f, 0x738bca, 0x8a8aa0}},  // gems
    {0.8f, {0xb03b1f}},                                                    // a bag for them
    {1.0f, {0xa64535, 0xbf5a37, 0xd7992b}},                                // gloves
    {0.3f, {0xbc3a3a}},                                                    // a heart
    {1.0f, {0xc14252}},                                                    // room for one more
    {1.0f, {0xb83d3e}},                                                    // the hookshot
    {0.5f, {0xeac409}},                                                    // keys
    {1.0f, {0xeac304}},
    {1.0f, {0xd7ac2d}},
    {0.7f, {0x75b354, 0x738bca, 0xc54a4a, 0xe4be33}},                      // kinstones
    {1.0f, {0xe0a040}},                                                    // a lamp
    {0.5f, {0xe0b090}},                                                    // a letter
    {0.3f, {0x9aac3c}},                                                    // magic
    {0.5f, {0x75a03c}},
    {0.6f, {0xeac033}},                                                    // a map
    {1.0f, {0xe3bc32}},                                                    // a medallion
    {1.0f, {0x90b8e0}},                                                    // the mirror
    {1.0f, {0xc85a70}},                                                    // the moon pearl
    {0.5f, {0xc6561c}},                                                    // a mushroom
    {0.8f, {0xf27d39, 0x04d9f6, 0xc76d63}},                                // orbs
    {1.0f, {0xcf4f33, 0x5fae3d, 0x4f7fe0, 0xffffff, 0x4466d8, 0xe0a832, 0xf0e090, 0xa05cd0}},  // pendants
    {0.3f, {0xb070c0}},                                                    // something to drink
    {0.6f, {0xcd2e3f, 0x79a541, 0x5060c0, 0xc05a7f, 0xc08655}},            // potions
    {0.5f, {0xd47f43}},                                                    // powder
    {0.8f, {0x914b6e, 0xad8e40, 0x10a7d1, 0xc58e30}},                      // rings
    {1.0f, {0xe0e0ff, 0x769fe7, 0xe99b11, 0x7086c0, 0xdd8e20, 0x6ca74c}},  // rods
    {0.3f, {0x62a344, 0x5b7fd0, 0xc84a4a, 0x9a50c8, 0xc8ccd8, 0xe0b030}},  // rupees
    {1.0f, {0xcb4b1f, 0x75a279, 0x9b9ba9, 0xb3a404}},                      // shields
    {1.0f, {0xf6e30b}},                                                    // the star
    {0.7f, {0x03b3dd}},                                                    // the stopwatch
    {1.0f, {0x6f8cea, 0x9f4141, 0x7a93e0, 0x49c2ab, 0xd67033, 0xe0b413}},  // swords
    {0.6f, {0xd3a32d}},                                                    // a whole chest
    {1.0f, {0x7ba43e, 0x7c8dcd, 0xba3939, 0xd3ab2f}},                      // tunics
    {1.0f, {0xcbc810}},                                                    // the wishing stone
    {0.3f, {0xc8c8c8}},                                                    // a coupon
    {0.8f, {0xaf6c39}},                                                    // bags for food and for pendants
    {0.8f, {0xbe823c}},
};
enum { kHeartContainer = 18, kPendant = 34, kCrystal = 11, kRupees = 40, kSword = 44 };

// As light: as bright as can be, and with a little of the gold in it that all treasure shares.
Colour light_from(uint32_t paint) {
    constexpr float kShared = 0.22f;
    const Colour colour{static_cast<float>(paint >> 16 & 0xff), static_cast<float>(paint >> 8 & 0xff), static_cast<float>(paint & 0xff)};
    const float most = std::max({colour.red, colour.green, colour.blue, 1.0f});
    return mix(colour * (1 / most), kGold, kShared);
}

}  // namespace

Colour Staging::light_of_find(int kind, int number) {
    const Rank& rank = kRanks[kind >= 0 && kind < static_cast<int>(std::size(kRanks)) ? kind : kRupees];
    const uint32_t own = rank.colours[std::clamp(number, 0, static_cast<int>(std::size(rank.colours)) - 1)];
    return light_from(own ? own : rank.colours[0]);
}

// Which of the things he has found: what comes out of a chest, or what he holds over his head.
Instance* Staging::look_for_find(bool opens, bool holds) const {
    constexpr int kFloats = 9;  // the game's number for what comes out of a chest
    if (holds) return world_.find(static_cast<int>(read(this->find(kLink), "ItemHolding", kNoone)));
    if (!opens || objects_[kItem] < 0) return nullptr;
    Instance* found = nullptr;
    world_.lists.each(objects_[kItem], [&](Instance& item) {
        if (static_cast<int>(read(&item, "SpawnType")) == kFloats) found = &item;
    });
    return found;
}

// The chest that he stands before.
void Staging::look_for_chest() {
    constexpr float kReach = 40, kOpening[2] = {6.2f, 9.5f};
    chest_ = {};
    float nearest = kReach;
    for (const Actor kind : {kChest, kLargeChest}) {
        if (objects_[kind] < 0) continue;
        world_.lists.each(objects_[kind], [&](Instance& one) {
            // The small one stands on its place, the large one hangs from its upper left corner.
            const bool is_large = kind == kLargeChest;
            const float x = one.x + (is_large ? 16.0f : 0.0f), y = one.y + (is_large ? 24.0f : 0.0f), far = std::hypot(x - hero_.x, y - hero_.y);
            if (one.image_index < 1 || far >= nearest) return;
            nearest = far;
            chest_.instance = one.id;
            chest_.kind = static_cast<int>(std::find(chests_, chests_ + kChestKinds - 1, one.sprite) - chests_);
            chest_.wide = is_large ? 15.0f : 7.0f;
            const Place floor = place_of(one);
            chest_.at = {x, y - (is_large ? 7.0f : 5.0f), floor.z + kOpening[is_large]};
            chest_.front = y;
            chest_.low = floor.z < kLowerFloor / 2;
            chest_.stands = true;
            // One that he has bought opens in his hands.
            if (y < hero_.y - 17 && static_cast<int>(read(find(kLink), "ItemHolding", kNoone)) == one.id) {
                chest_.at = {x, hero_.y, hero_.z + 26};
                chest_.stands = false;
            }
        });
    }
}

void Staging::find_something() {
    constexpr int kOpensChest = 8, kHoldsUp = 9;
    const int does = state();
    const bool opens = does == kOpensChest, holds = does == kHoldsUp;
    if (opens && !opens_chest_) look_for_chest();
    opens_chest_ = opens;

    Instance* const item = look_for_find(opens, holds);
    if (item) {
        if (find_.instance != item->id) take_up(*item);
        // Its place in the flat picture, and that of the floor below it. What he holds up is over him, though the game keeps the place where it lay: an eye that goes
        // around him sees the difference.
        const float foot = holds && AllAround::is_on() ? hero_.y : static_cast<float>(read(item, "y_base", item->y));
        find_.at = {static_cast<float>(item->x), foot, hero_.z};
        find_.over = foot - static_cast<float>(item->y) + 8;
        find_.age++;
    } else if (find_.instance) {
        find_.instance = 0;
        give();
    }
    const bool is_told = find_.there.part > 0 && find(kMessage);
    find_.there.go(item != nullptr, 22, is_told ? 300 : 46);
    if (is_told) find_.there.part = std::max(find_.there.part, 0.62f);
    show_chest(item != nullptr);
    if (find_.there.part > 0) show_find(item != nullptr, opens || is_told);
}

// What it is, and how much it matters.
void Staging::take_up(Instance& item) {
    const int kind = static_cast<int>(read(&item, "Class", -1)), number = static_cast<int>(read(&item, "Index"));
    find_.instance = item.id;
    find_.kind = kind;
    find_.chest = opens_chest_ ? chest_.instance : 0;
    find_.age = 0;
    find_.much = kRanks[kind >= 0 && kind < static_cast<int>(std::size(kRanks)) ? kind : kRupees].much;
    if (kind == kRupees) find_.much += 0.13f * static_cast<float>(std::clamp(number, 0, 5));
    find_.colour = light_of_find(kind, number);
}

// Light comes out of the chest as long as there is something in it, and falls on who stands before it.
void Staging::show_chest(bool is_full) {
    Ease& shines = chest_.shines;
    const double lid = pose_of(kChestTable[chest_.kind], ++chest_.opened).lid / open_of(kChestTable[chest_.kind]);
    if (is_full && opens_chest_) shines.part = std::max(shines.part, static_cast<float>(lid));  // as wide as the lid is open
    else shines.go(false, 1, 50);
    if (!chest_.instance || shines.part <= 0) return;
    const float time = static_cast<float>(time_ % 100000), breath = 1 + 0.05f * std::sin(time * 0.083f) + 0.03f * std::sin(time * 0.137f + 1);
    const float strong = shines.soft() * breath * mix(0.62f, 1, find_.much);
    const Colour light = mix(kGold, find_.colour, 0.45f);
    stage_.add(kChestLight, chest_.at, 7, mix(46, 70, find_.much), light * (1.5f * strong), 0, Stage::kShadesOfThings);
    Glow rise{Glow::kRise, chest_.at, chest_.wide * 2.1f, mix(26, 48, find_.much), light * (0.50f * strong)};
    rise.on = chest_.instance;
    rise.soft = 0.06f;
    stage_.glows.push_back(rise);
    // Dust of gold goes up in it.
    if (!is_full || time_ % (find_.much > 0.5f ? 4 : 8) != 0) return;
    Particle mote;
    mote.shape = Particle::kSoftLight;
    mote.light = Particle::kShines;
    mote.x = sparks_.around(chest_.at.x, chest_.wide * 0.8f);
    mote.y = sparks_.around(chest_.at.y, 2.5f);
    mote.z = chest_.at.z;
    mote.up = sparks_.between(0.22f, 0.52f);
    mote.across = (mote.x - chest_.at.x) * 0.012f;
    mote.sways = 0.10f;
    mote.seed = static_cast<uint8_t>(sparks_.chance() * 64);
    mote.life = static_cast<int>(sparks_.between(46, 90));
    mote.size = sparks_.between(0.9f, 1.8f);
    mote.opens = 10;
    mote.blinks = 0.5f;
    mote.colour = mote.last = mix(light, {1, 1, 1}, 0.35f);
    mote.strength = 0.9f;
    sparks_.add(mote);
}

// Nobody calls it yet (find_something, after show_chest): the flow gets it, but none of it is to be seen in the picture.
// Whoever wants a calm picture (Options > Display > Smooth motion: Off) has none of it.
void Staging::let_cold_out() {
    if (!chest_.instance || !chest_.stands || chest_.opened > kColdEnds || !moves_smoothly()) return;
    Pour cold = cold_from(kChestTable[chest_.kind], chest_.opened, chest_.at.x, chest_.front);
    cold.low = chest_.low;
    if (cold.much > 0) stage_.pours.push_back(cold);
}

// The light on him, the rays behind what he has, and the room, which steps back. While enemies go on it does that only a little, and the
// camera keeps its place.
void Staging::show_find(bool is_there, bool waits) {
    const float there = find_.there.soft(), much = find_.much, time = static_cast<float>(time_ % 100000);
    // A new heart beats: twice, and then it rests.
    float beat = 1;
    if (find_.kind == kHeartContainer) {
        const float at = std::fmod(static_cast<float>(find_.age), 64.0f);
        beat = 0.86f + 0.26f * (std::exp(-0.020f * at * at) + 0.7f * std::exp(-0.020f * (at - 17) * (at - 17)));
    }
    const Colour light = mix(kGold, find_.colour, 0.55f);
    stage_.step_back(there * mix(0.30f, 0.65f, much) * (waits ? 1 : 0.7f));
    stage_.add(kFindLight, {hero_.x, hero_.y - 6, hero_.z}, 58, 96, mix(Colour{1.0f, 0.90f, 0.72f}, light, 0.4f) * (1.25f * there * mix(0.6f, 1, much)));

    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 6, hero_.z + 8};
    spot.reach = mix(430, mix(230, 158, much), there);
    spot.edge = 0.85f;
    spot.outside = mix(Colour{1, 1, 1}, waits ? mix(Colour{0.80f, 0.81f, 0.86f}, {0.58f, 0.59f, 0.65f}, much) : Colour{0.80f, 0.82f, 0.88f}, there);
    spot.blur = there * (waits ? mix(0.35f, 0.8f, much) : 0.2f);
    spot.warm = 0.25f * there;
    stage_.show(spot);
    if (waits) dissolve(0.9f * there * softly(part_of(much, 0.65f, 1)), light);
    near_.go(is_there && waits, 44, 60);
    stage_.near = std::max(stage_.near, 1 + mix(0.05f, 0.13f, much) * near_.soft());

    // The rays go with the find.
    find_.shines.go(is_there, 26, 24);
    const float rays = find_.shines.soft() * beat;
    if (rays <= 0) return;
    // In a shop others stand behind him, and what else there is to buy.
    const float strong = mix(0.30f, 0.50f, much) * (waits ? 1 : 0.65f);  // more of it, and its glow would lie over what he has
    Glow behind{Glow::kRays, find_.at, mix(46, 86, much) * (0.7f + 0.3f * rays), 1, light * (strong * rays)};
    behind.over = find_.over;
    behind.on = find_.instance;
    behind.behind = true;
    behind.chest = find_.chest;
    stage_.glows.push_back(behind);
    if (!is_there) return;
    stage_.found = find_.instance;
    constexpr int kArrives = 32;  // where it is as high as it goes
    if (find_.age == (waits ? kArrives : 10)) add_glint(3.2f, mix(4.0f, 8.0f, much));
    if (find_.kind == kSword && find_.age == kArrives + 16) add_glint(-3.0f, 5);
    // A few lights go up around him.
    if (much < 0.5f || time_ % 5 != 0) return;
    const float turn = sparks_.between(0, kRound), far = sparks_.between(9, 24);
    Particle mote;
    mote.shape = Particle::kSoftLight;
    mote.light = Particle::kShines;
    mote.x = hero_.x + std::cos(turn) * far;
    mote.y = hero_.y + std::sin(turn) * far * 0.55f;
    mote.z = hero_.z + 1;
    mote.up = sparks_.between(0.25f, 0.6f);
    mote.sways = 0.12f;
    mote.seed = static_cast<uint8_t>(static_cast<int>(time) % 64);
    mote.life = static_cast<int>(sparks_.between(40, 84));
    mote.size = sparks_.between(0.7f, 1.6f);
    mote.opens = 8;
    mote.blinks = 0.6f;
    mote.colour = mote.last = mix(light, {1, 1, 1}, 0.4f);
    sparks_.add(mote);
}

// A star of light on the find, so far beside its middle.
void Staging::add_glint(float aside, float size) {
    Particle glint;
    glint.shape = Particle::kGlint;
    glint.light = Particle::kShines;
    glint.depth.level = kLevelHighest;
    glint.x = find_.at.x + aside + static_cast<float>(lean.x) * (find_.over + aside);
    glint.y = find_.at.y + static_cast<float>(lean.y) * (find_.over + aside);
    glint.z = find_.at.z + static_cast<float>(lean.z) * (find_.over + aside);
    glint.size = size;
    glint.life = 26;
    glint.opens = 6;
    glint.fades = 0.6f;
    glint.spin = 0.012f;
    glint.colour = glint.last = {1.0f, 0.97f, 0.88f};
    sparks_.add(glint);
}

// It is his now: what is left of its light goes into him.
void Staging::give() {
    const int count = static_cast<int>(mix(5, 14, find_.much));
    for (int i = 0; i < count; i++) {
        const float turn = kRound * (static_cast<float>(i) + sparks_.chance() * 0.6f) / static_cast<float>(count), far = sparks_.between(9, 17);
        Particle mote;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.depth.level = kLevelHighest;
        const float over = find_.over + std::sin(turn) * far, life = sparks_.between(18, 30);
        mote.x = find_.at.x + std::cos(turn) * far + static_cast<float>(lean.x) * over;
        mote.y = find_.at.y + static_cast<float>(lean.y) * over;
        mote.z = find_.at.z + static_cast<float>(lean.z) * over;
        mote.across = (hero_.x - mote.x) / life;
        mote.down = (hero_.y - 6 - mote.y) / life;
        mote.up = (hero_.z + 6 - mote.z) / life;
        mote.life = static_cast<int>(life);
        mote.size = sparks_.between(1.0f, 2.1f);
        mote.opens = 4;
        mote.fades = 0.3f;
        mote.colour = mote.last = mix(find_.colour, {1, 1, 1}, 0.35f);
        sparks_.add(mote);
    }
}

}  // namespace beyond
