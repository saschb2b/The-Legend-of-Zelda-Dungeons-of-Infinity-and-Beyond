#include "view/life.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/cover.h"
#include "view/embers.h"
#include "view/figure_light.h"
#include "view/flora.h"
#include "view/leaf_shade.h"
#include "view/openings.h"

namespace beyond {

// Something that hangs in the air everywhere, one at a time.
struct Floating {
    float every = 0;                 // steps between two of them. 0: there are none
    bool shines = true;              // or takes the light of the room
    Colour colour, last;
    float size = 0.4f, strength = 0.5f;
    float up = 0, across = 0;        // so far it goes in a step
    float sways = 0.1f, blinks = 0;
    float life = 260;                // steps
    float from = 4, to = 50;         // the heights in which it begins
};

struct Habits {
    float dust = 0;                  // how much of it hangs in the light,
    Colour dust_colour{1.0f, 0.90f, 0.70f};
    float drift = 0.05f;             // and how fast the air carries it
    Floating floating;
    int leaks = 0;                   // in a room,
    int over_water = 0;              // and so many of them over water at least, where some lies
    RoomThreads::Habit threads;      // of sand, dust or leaves
    int steam = 0, bubbles = 0, leaves = 0, petals = 0;  // steps between two
    bool glimmers = false;           // in a dark room
    bool village = false;            // smoke, sparrows and fish
    Wings::Kinds wings;
};

namespace {

constexpr float kMuch[kQualities] = {0.35f, 0.6f, 1, 1};
constexpr float kRound = 6.2832f;
constexpr int kAfterRoom = 14, kSecond = 60;
constexpr float kRing = 11;  // on water, from a drop

constexpr float kFlakesShine = 1.6f;  // that come in with light
constexpr Colour kFlake{0.88f, 0.96f, 1.06f}, kWater{0.62f, 0.82f, 1.0f};

constexpr Floating kPollen{26, true, {1.0f, 0.94f, 0.60f}, {0.8f, 0.8f, 0.45f}, 0.34f, 0.38f, 0.010f, -0.10f, 0.16f, 0.25f, 420, 6, 44};
constexpr Floating kAsh{17, false, {0.80f, 0.76f, 0.74f}, {0.60f, 0.56f, 0.56f}, 0.38f, 0.75f, -0.10f, 0.03f, 0.14f, 0, 380, 24, 62};
constexpr Floating kSpores{20, true, {0.80f, 1.0f, 0.52f}, {0.5f, 0.8f, 0.45f}, 0.52f, 0.34f, 0.040f, 0.02f, 0.18f, 0.35f, 460, 2, 40};
constexpr Floating kEmbers{30, true, {1.25f, 0.66f, 0.22f}, {0.75f, 0.16f, 0.05f}, 0.36f, 0.80f, 0.24f, 0.03f, 0.14f, 0.45f, 170, 1, 12};
constexpr Floating kFrost{5, true, {0.84f, 0.92f, 1.10f}, {0.70f, 0.80f, 1.0f}, 0.30f, 0.42f, -0.10f, -0.95f, 0.10f, 0.40f, 190, 10, 70};
constexpr Floating kHostile{20, true, {1.10f, 0.26f, 0.26f}, {0.45f, 0.08f, 0.22f}, 0.36f, 0.62f, 0.13f, 0.02f, 0.16f, 0.35f, 280, 1, 30};
constexpr Floating kVoid{16, true, {0.90f, 0.34f, 0.60f}, {0.35f, 0.14f, 0.55f}, 0.40f, 0.60f, 0.16f, 0.01f, 0.12f, 0.30f, 320, -20, 40};

Habits habits(float dust, const Colour& colour, const Floating& floating = {}) {
    Habits made;
    made.dust = dust;
    made.dust_colour = colour;
    made.floating = floating;
    return made;
}

std::vector<Habits> all_floors() {
    std::vector<Habits> floors(14);
    // The forest by day
    floors[0] = habits(0.5f, {1.0f, 0.92f, 0.62f}, kPollen);
    floors[0].leaves = 170;
    floors[0].wings = {3, false, 0};
    // The castle, its basement and its prison, which is damp
    floors[1] = habits(1, {1.0f, 0.90f, 0.70f});
    floors[1].wings = {0, true, 0};
    floors[2] = habits(0.7f, {0.95f, 0.86f, 0.74f});
    floors[2].leaks = 2;
    floors[2].wings = {0, true, 0};
    floors[3] = habits(0.7f, {0.86f, 0.90f, 0.92f});
    floors[3].leaks = 3;
    floors[3].over_water = 1;
    // Dust that nobody has stirred up for a long time
    floors[4] = habits(0.6f, {1.0f, 0.86f, 0.66f}, kAsh);
    floors[4].threads = {9, Thread::kDust, ThreadPlace::kRarely, RoomThreads::Habit::kOnWalls, 60 * kSecond, 30 * kSecond};
    // The sewers
    floors[5].leaks = 5;
    floors[5].over_water = 2;
    floors[5].bubbles = 320;
    // The village, late in the afternoon, after the rain
    floors[6] = habits(0.4f, {1.0f, 0.84f, 0.52f}, kPollen);
    floors[6].leaves = 210;
    floors[6].petals = 120;
    floors[6].wings = {4, false, 900};
    floors[6].village = true;
    // Sand that runs through every crack
    floors[7] = habits(0.8f, {1.05f, 0.84f, 0.54f});
    floors[7].drift = 0.26f;
    floors[7].threads = {3, Thread::kSand, ThreadPlace::kAlways, RoomThreads::Habit::kOverWalls, 60 * kSecond, 20 * kSecond};
    // The ruins, whose roof is broken
    floors[8] = habits(0.8f, {1.0f, 0.90f, 0.58f}, kSpores);
    floors[8].leaves = 260;
    floors[8].threads = {4, Thread::kLeaves, ThreadPlace::kRarely, RoomThreads::Habit::kInLight, 40 * kSecond, 20 * kSecond};
    // The Water Temple
    floors[9] = habits(0.2f, {0.70f, 0.90f, 1.0f});
    floors[9].leaks = 4;
    floors[9].over_water = 2;
    floors[9].bubbles = 300;
    // Fire in the rock
    floors[10] = habits(0.6f, {1.0f, 0.62f, 0.36f}, kEmbers);
    floors[10].steam = 330;
    floors[10].glimmers = true;
    // High and cold
    floors[11] = habits(0, {}, kFrost);
    floors[11].over_water = 2;
    // The fortress, and the last fight
    floors[12] = habits(0.3f, {0.80f, 0.70f, 1.0f}, kHostile);
    floors[13] = habits(0, {}, kVoid);
    return floors;
}

const Habits kNothing;

// How dark it is there, from 0 to 1.
float darkness(const Life::Now& now, const Particle& place) {
    constexpr float kShade = 0.3f, kBright = 1.1f;
    const Colour light = light_on(now.lighting, now.camera, place.x, place.y, place.z, kShade).on_all_sides();
    return std::clamp(1 - (light.red * 0.30f + light.green * 0.59f + light.blue * 0.11f) / kBright, 0.0f, 1.0f);
}

}  // namespace

void Life::open(Quality quality) {
    quality_ = quality;
    much_ = kMuch[static_cast<int>(quality)];
}

void Life::clear() {
    place_ = -1;
    leaks_.clear();
    streams_.clear();
    threads_.clear();
    glimmers_.clear();
    glowworms_.clear();
    particles_.clear();
    shown_.clear();
    pieces_.clear();
    wings_.clear();
    village_.clear();
    season_.clear();
    guests_.clear();
}

const Habits& Life::habits_of(const RoomModel& room, const Lighting& lighting) const {
    static const std::vector<Habits> kFloors = all_floors();
    static const Habits kHouse = habits(0.5f, {1.0f, 0.86f, 0.60f}), kCamp = habits(0.25f, {1.0f, 0.86f, 0.60f}), kWinter = [] {
        Habits quiet;
        quiet.village = true;
        return quiet;
    }();
    static const Habits kAtNight = [] {
        Habits quiet = kWinter;
        quiet.wings.moths = true;
        return quiet;
    }();
    // No butterflies any more, and more birds on their way
    static const Habits kAutumn = [] {
        Habits late = kFloors[6];
        late.wings = {0, false, 560};
        return late;
    }();
    const Lighting::Room& lit = lighting.room(room.index);
    if (lit.rain) return kNothing;
    if (room.is_house) return kHouse;
    if (room.snows) return kWinter;
    if (lighting.is_camp()) return kCamp;
    if (const Hour& hour = lighting.hour(); hour.dark > 0.5f || hour.rain > 0) return kAtNight;  // or in a shower
    if (room.season.is(Season::kAutumn)) return kAutumn;
    const int floor = rooms_.floor();
    return floor >= 0 && floor < static_cast<int>(kFloors.size()) ? kFloors[static_cast<size_t>(floor)] : kNothing;
}

bool Life::now_and_then(float every) { return every > 0 && dice_.roll() * every < much_; }

void Life::step(const Now& now) {
    shown_.clear();
    pieces_.clear();
    const RoomModel* const room = rooms_.current();
    if (!room) return clear();
    const Habits& habits = habits_of(*room, now.lighting);
    if (rooms_.place() != place_) enter(*room, habits, now);
    for (int i = 0; i < now.steps; i++) {
        clock_++;
        rise_embers(now.lighting.lamps(), much_, dice_, particles_);
        float_through(habits, now);
        drip(now);
        run(habits, now);
        if (now_and_then(static_cast<float>(habits.bubbles))) bubble(now);
        if (SeasonAir::is_there(*room)) season_.step(in_the_season(now), particles_);
        else {
            if (now_and_then(static_cast<float>(habits.leaves))) lose_leaf(now);
            if (now_and_then(static_cast<float>(habits.petals))) carry_petal(now);
        }
        if (habits.village) village_.step(in_the_village(now), particles_);
        guests_.step(for_a_while(now));
        if (habits.village && room->snows) village_.breathe(now.stands, particles_);
        particles_.step(now.ground, {now.lighting.mood().wind, now.time});
    }
    if (now.steps == 0) particles_.stand_still();
    threads_.show(*room, habits.threads, {now.camera, now.lighting, now.stands, static_cast<double>(clock_), now.steps, now.heroes, now.is_quiet, quality_}, shown_, pieces_);
    show_dust(habits, now);
    const auto& here = now.heroes.first();
    steam_.show(*room, {now.camera, now.lighting, clock_, now.steps, !now.heroes.empty(), static_cast<float>(here.x), static_cast<float>(here.y), much_, now.kettle}, pieces_);
    glimmers_.show(in_the_dark(now), shown_);
    glowworms_.step(now.camera, now.stands, now.steps, shown_);
    const Wings::Now sky{now.camera, now.lighting, now.steps, now.heroes};
    wings_.step(air_.wings(habits.wings), sky);
    wings_.draw(sky, shown_, pieces_);
    if (habits.village) village_.draw(in_the_village(now), shown_, pieces_);
    season_.draw(in_the_season(now), shown_, pieces_);
    guests_.draw(for_a_while(now), shown_, pieces_);
}

VillageLife::Now Life::in_the_village(const Now& now) const { return {now.camera, now.lighting, now.heroes, much_}; }
SeasonAir::Now Life::in_the_season(const Now& now) const { return {now.camera, now.lighting, now.heroes, much_}; }
SeasonLife::Now Life::for_a_while(const Now& now) const { return {now.camera, now.lighting, now.stands, much_}; }

// --- Places ----------------------------------------------------------------------------------------------------------

// A place in the picture that is not close to anybody or anything.
bool Life::find_free(const Now& now, Particle& place) {
    constexpr double kNear = 20;
    place.x = static_cast<float>(now.camera.x + now.camera.width() * static_cast<double>(dice_.roll()));
    place.y = static_cast<float>(now.camera.north() + (now.camera.south() - now.camera.north()) * static_cast<double>(dice_.roll()));
    if (!stand_on(rooms_, place)) return false;
    return std::none_of(now.stands.begin(), now.stands.end(), [&](const Stand& stand) {
        return stand.type->kind == ThingType::kStanding && !stand.type->falls && std::hypot(stand.middle - static_cast<double>(place.x), stand.spot.y - static_cast<double>(place.y)) < kNear;
    });
}

// Whether its ring neither runs onto the shore nor from there into the water.
bool Life::is_even_around(const Leak& leak) const {
    constexpr int kWays = 8;
    for (int i = 0; i < kWays; i++) {
        const float way = kRound * static_cast<float>(i) / kWays;
        if (rooms_.has_liquid(leak.below.x + std::cos(way) * kRing, leak.below.y + std::sin(way) * kRing) != leak.on_water) return false;
    }
    return true;
}

// What always is at the same places of a room.
void Life::enter(const RoomModel& room, const Habits& habits, const Now& now) {
    constexpr int kTries = 90, kMore = 120;
    if (place_ >= 0) particles_.fade(kAfterRoom);
    place_ = rooms_.place();
    air_ = Air::of(room);
    leaks_.clear();
    streams_.clear();
    glimmers_.clear();
    wings_.clear();
    const auto own = [&](int number, int which) { return static_cast<float>(chance(place_, number, which)); };
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    int over_water = 0;
    const auto find_leaks = [&](int first, int last, bool is_for_water) {
        for (int i = first; i < last && (is_for_water ? over_water < habits.over_water : static_cast<int>(leaks_.size()) < habits.leaks); i++) {
            Leak leak;
            leak.below.x = static_cast<float>(room.left) + wide * own(i, 301);
            leak.below.y = static_cast<float>(room.top) + high * own(i, 302);
            if (!stand_on(rooms_, leak.below) || rooms_.is_covered(leak.below.x, leak.below.y, leak.below.depth.low)) continue;
            leak.on_water = rooms_.has_liquid(leak.below.x, leak.below.y);
            if (is_for_water && !leak.on_water) continue;
            if (!is_even_around(leak)) continue;
            leak.every = 130 + static_cast<int>(230 * own(i, 303));
            leak.from = static_cast<int>(400 * own(i, 304));
            leaks_.push_back(leak);
            over_water += leak.on_water;
        }
    };
    find_leaks(0, kTries, false);
    find_leaks(kTries, kTries + kMore, true);
    threads_.enter(room, habits.threads, now.lighting.is_lair(room.index));
    if (habits.glimmers) glimmers_.grow(room, place_);
    if (now.lighting.room(room.index).rain && flora_of(room.floor).is_wild) glowworms_.settle(rooms_, room, place_, now.stands);
    else glowworms_.clear();
    if (habits.village) village_.enter(room, in_the_village(now));
    else village_.clear();
    season_.enter(room, in_the_season(now));
    guests_.enter(room, for_a_while(now));
}

// --- What there is ---------------------------------------------------------------------------------------------------

void Life::float_through(const Habits& habits, const Now& now) {
    const Floating& kind = habits.floating;
    Particle one;
    if (!now_and_then(kind.every) || !find_free(now, one)) return;
    one.light = kind.shines ? Particle::kShines : Particle::kLit;
    one.dims = true;
    // A point of light is only seen before the dark.
    const float dark = kind.shines ? darkness(now, one) : 1;
    if (dark < 0.15f) return;
    one.seed = static_cast<uint8_t>(dice_.between(0, 63));
    one.z += dice_.between(kind.from, kind.to);
    one.up = kind.up * dice_.between(0.6f, 1.4f);
    one.across = kind.across * dice_.between(0.6f, 1.4f) + dice_.around(0, 0.03f);
    one.down = -0.2f * one.across + dice_.around(0, 0.03f);
    one.sways = kind.sways;
    one.wind = 0.4f;
    one.size = kind.size * dice_.between(0.65f, 1.3f);
    one.life = static_cast<int>(kind.life * dice_.between(0.6f, 1.2f));
    one.opens = std::min(kind.life * 0.15f, 40.0f);
    one.fades = 0.45f;
    one.blinks = kind.blinks;
    one.strength = kind.strength * dark;
    one.colour = kind.colour;
    one.last = kind.last;
    air_.drift(particles_, one);
}

// It falls, and as soon as it lands a ring opens there.
void Life::drip(const Now& now) {
    constexpr float kHigh = 74, kWeight = 0.11f;
    const int falls = static_cast<int>(std::sqrt(2 * kHigh / kWeight));
    for (const Leak& leak : leaks_) {
        if ((clock_ + leak.from) % leak.every != 0) continue;
        const Particle& below = leak.below;
        if (below.x < now.camera.west() || below.x > now.camera.east() || below.y < now.camera.north() || below.y > now.camera.south()) continue;
        Particle drop = below;
        drop.shape = Particle::kStreak;
        drop.z += kHigh;
        drop.weight = kWeight;
        drop.size = 0.42f;
        drop.life = falls;
        drop.fades = 0;
        drop.opens = 8;
        drop.strength = 0.9f;
        drop.colour = drop.last = kWater * 1.35f;
        particles_.add(drop);
        for (int i = 0; i < 4; i++) {
            const float way = dice_.between(0, kRound), fast = dice_.between(0.14f, 0.42f);
            Particle bead = below;
            bead.shape = Particle::kStreak;
            bead.z += 0.5f;
            bead.across = std::cos(way) * fast;
            bead.down = std::sin(way) * fast * 0.7f;
            bead.up = dice_.between(0.45f, leak.on_water ? 1.5f : 0.95f);
            bead.weight = 0.09f;
            bead.age = -falls;
            bead.life = static_cast<int>(2 * bead.up / bead.weight);
            bead.size = 0.32f;
            bead.fades = 0.2f;
            bead.colour = bead.last = drop.colour;
            particles_.add(bead);
        }
        for (int i = 0; i < (leak.on_water ? 2 : 1); i++) {
            Particle ring = below;
            ring.shape = Particle::kRing;
            ring.seed = Particle::kWave;
            ring.light = Particle::kLit;
            ring.z += 0.4f;
            ring.age = -falls - i * 9;
            ring.size = leak.on_water ? kRing : 4.5f;
            ring.life = leak.on_water ? 62 : 26;
            ring.fades = 0.85f;
            ring.strength = leak.on_water ? 0.46f - 0.16f * static_cast<float>(i) : 0.42f;
            ring.colour = ring.last = kWater * 1.2f;
            particles_.add(ring);
        }
    }
}

// Steam hisses out of the ground before a wall for a while.
void Life::run(const Habits& habits, const Now& now) {
    if (now_and_then(static_cast<float>(habits.steam))) {
        Particle from;
        Stream stream;
        if (find_free(now, from) && WallFace::find(rooms_, from, 0, -1, stream.wall)) {
            stream.left = static_cast<int>(dice_.between(40, 80));
            streams_.push_back(stream);
        }
    }
    for (Stream& stream : streams_) {
        stream.left--;
        if (stream.left % 4) continue;
        Particle one = stream.wall.foot;
        one.shape = Particle::kPuff;
        one.seed = static_cast<uint8_t>(dice_.between(0, 63));
        one.x += dice_.around(0, 1.1f);
        one.y += 0.8f;
        one.z += 2;
        one.across = dice_.around(0, 0.10f);
        one.down = dice_.between(0.02f, 0.12f);
        one.up = dice_.between(0.40f, 0.75f);
        one.drag = 0.012f;
        one.size = dice_.between(1.8f, 2.8f);
        one.grows = 0.085f;
        one.life = static_cast<int>(dice_.between(50, 84));
        one.opens = 8;
        one.fades = 0.8f;
        one.strength = 0.20f;
        one.colour = one.last = {0.94f, 0.92f, 0.90f};
        particles_.add(one);
    }
    streams_.erase(std::remove_if(streams_.begin(), streams_.end(), [](const Stream& stream) { return stream.left <= 0; }), streams_.end());
}

void Life::bubble(const Now& now) {
    Particle place;
    if (!find_free(now, place) || !rooms_.has_liquid(place.x, place.y)) return;
    for (int i = static_cast<int>(dice_.between(2, 6)); i > 0; i--) {
        Particle one = place;
        one.x += dice_.around(0, 4);
        one.y += dice_.around(0, 2.5f);
        if (!rooms_.has_liquid(one.x, one.y)) continue;
        one.z += 0.5f;
        one.age = -static_cast<int>(dice_.between(0, 70));
        one.life = static_cast<int>(dice_.between(16, 34));
        one.size = dice_.between(0.45f, 0.95f);
        one.opens = 9;
        one.fades = 0.08f;
        one.strength = 0.6f;
        one.colour = one.last = kWater * 1.2f;
        particles_.add(one);
        Particle ring = one;
        ring.shape = Particle::kRing;
        ring.seed = Particle::kWave;
        ring.age = one.age - one.life;
        ring.life = 30;
        ring.size = 2.4f + 3 * one.size;
        ring.opens = 0;
        ring.fades = 0.85f;
        ring.strength = 0.42f;
        particles_.add(ring);
    }
}

Glimmers::Now Life::in_the_dark(const Now& now) const {
    return {now.camera, now.lighting, 1 - now.lighting.room(rooms_.current()->index).open, now.heroes};
}

// Without a storm they take their time.
void Life::flutter(Particle& leaf) {
    leaf.shape = Particle::kLeaf;
    leaf.up = 0.05f;
    leaf.drag = 0.040f;
    leaf.sways = dice_.between(0.25f, 0.5f);
    leaf.flips = dice_.between(0.05f, 0.12f);
    leaf.spin = dice_.around(0, 0.05f);
    leaf.turn = dice_.between(0, kRound);
    leaf.bounce = 0;
    leaf.life = static_cast<int>(dice_.between(380, 620));
    leaf.fades = 0.2f;
    leaf.shades = 0.3f;
    leaf.seed = static_cast<uint8_t>(dice_.between(6, 63));
    air_.drift(particles_, leaf);
}

// Out of a crown
void Life::lose_leaf(const Now& now) {
    const float x = static_cast<float>(now.camera.x + now.camera.width() * static_cast<double>(dice_.roll()));
    const float y = static_cast<float>(now.camera.north() + (now.camera.south() - now.camera.north()) * static_cast<double>(dice_.roll()));
    const Cover crown = cover_at(rooms_, x, y, now.camera.eye());
    if (crown.on != Cover::kLeaves) return;
    constexpr Colour kLeaves[] = {{0.34f, 0.56f, 0.24f}, {0.62f, 0.62f, 0.22f}, {0.78f, 0.52f, 0.20f}};
    Particle leaf;
    leaf.x = x;
    leaf.y = crown.y + 4;
    leaf.z = crown.z;
    leaf.size = dice_.between(1.5f, 2.3f);
    leaf.weight = 0.012f;
    leaf.wind = 0.8f;
    leaf.opens = 10;
    leaf.colour = leaf.last = kLeaves[static_cast<size_t>(dice_.roll() * 2.99f)];
    flutter(leaf);
}

// The air brings it from some garden.
void Life::carry_petal(const Now& now) {
    Particle petal;
    if (!find_free(now, petal)) return;
    constexpr Colour kPetals[] = {{0.98f, 0.66f, 0.70f}, {1.0f, 0.90f, 0.86f}, {0.98f, 0.80f, 0.42f}};
    petal.z += dice_.between(34, 62);
    petal.across = 0.10f;
    petal.size = dice_.between(1.0f, 1.45f);
    petal.weight = 0.007f;
    petal.wind = 1.1f;
    petal.opens = 40;
    petal.colour = petal.last = kPetals[static_cast<size_t>(dice_.roll() * 2.99f)] * 0.72f;  // or it shines like a small flame on dark soil
    flutter(petal);
}

// Dust is only seen where light falls: under the lamps, and in the shafts of light from windows and holes. Half of it hangs in these. Where it snows outside of an
// opening (openings.h) flakes come in with its light, and sink much faster than dust does.
void Life::show_dust(const Habits& habits, const Now& now) {
    constexpr int kMost = 72, kEvery = 1009;
    constexpr double kDustSinks = 0.006, kFlakesSink = 0.0030, kSways = 1.6;
    const double wide = now.camera.width() + 64, high = now.camera.height() + 76;
    const auto within = [](double at, double length) { return at - std::floor(at / length) * length; };
    const double time = static_cast<double>(clock_), left = now.camera.x, top = now.camera.y;
    const RoomModel* const here = rooms_.current();
    const Sunlight& sunlight = now.lighting.room(here->index).sunlight;
    const Opening* const opening = opening_of(sunlight.style);
    const bool snows = opening && opening->snows;
    const bool sand = habits.threads.where == RoomThreads::Habit::kOverWalls;
    if ((habits.dust <= 0 && !snows) || (sand && now.lighting.is_lair(here->index))) return;
    // A little sand blows over the sill. The grains fall faster than the dust in the shaft and leave its light.
    if (sand && sunlight.has_sun()) {
        for (int i = 0; i < sunlight.count * 24; i++) {
            const RoomWindow& gap = sunlight.panes[i % sunlight.count].window;
            const double age = within(chance(i, kEvery, 331) + time * (0.020 + 0.008 * chance(i, kEvery, 332)), 1.0);
            const double wind = (14 + 10 * chance(i, kEvery, 333)) * age;
            const auto from = gap.at(8 * (chance(i, kEvery, 334) - 0.5), 10, 0);
            Particle grain;
            grain.x = static_cast<float>(from.x - wind);
            grain.y = static_cast<float>(from.y + 0.38 * wind);
            grain.z = static_cast<float>(from.z - 29 * age * age);
            grain.light = Particle::kShines;
            grain.strength = static_cast<float>(2.2 * age * (1 - age));
            grain.size = static_cast<float>(0.22 + 0.26 * chance(i, kEvery, 335));
            grain.colour = grain.last = habits.dust_colour;
            grain.age = 1;
            grain.life = 1000;
            grain.depth.row = 6;
            shown_.push_back(grain);
        }
    }
    const bool wood = sunlight.style == RoomWindow::kBreach && sunlight.has_sun();
    const SunRays rays = wood ? sun_rays(here->index, sunlight.panes[0].window, now.time * SunRays::kSway) : SunRays{};
    for (int i = 0; i < static_cast<int>(static_cast<float>(kMost) * much_ * static_cast<float>(now.camera.times())); i++) {
        const auto own = [&](int which) { return chance(i, kEvery, which); };
        const double pace = static_cast<double>(habits.drift) * (0.6 + own(320));
        Particle mote;
        float seen = 1;
        const bool is_in_light = i % 2 && sunlight.has_sun(), is_flake = is_in_light && snows;
        if (is_in_light && wood) {
            // The room is open to the sky. Dust drifts through the last stretch of the light, just above the floor.
            const Sunlight::Pane& pane = sunlight.panes[0];
            const float across = static_cast<float>(within(own(321) * 52 + time * pace, 52) - 26);
            const float back = static_cast<float>(20 * (2 * own(323) - 1) + 2 * std::sin(i + time * 0.012));
            const float up = static_cast<float>(within(own(322) * 68 - time * pace * 0.6, 68));
            seen = rays.in_air(across, back) * std::clamp(std::min(up, 68 - up) / 12, 0.0f, 1.0f);
            if (seen <= 0) continue;
            mote.z = up + (pane.window.lower ? kLowerFloor : 0);
            const float east = sunlight.across + static_cast<float>(pane.window.down.x) / pane.rise;
            mote.x = pane.x + across - sunlight.across * mote.z - east * back / sunlight.down;
            mote.y = pane.y - back - sunlight.down * mote.z;
        } else if (is_in_light) {
            // From the glass of a window down its light, and slowly through that
            const RoomWindow& window = sunlight.panes[i / 2 % sunlight.count].window;
            const RoomWindow::Shape& shape = shape_of(window.style);
            const double along = within(own(322) + (is_flake ? time * kFlakesSink * (0.7 + 0.6 * own(320)) : time * pace * kDustSinks), 1), fallen = along * window.fallen, grown = 1 + static_cast<double>(sunlight.near) * fallen;
            const RoomWindow::Way from = window.at((within(own(321) + time * pace * 0.011, 1) * 2 - 1) * shape.half * grown, (own(323) * 2 - 1) * shape.tall * grown, 0);
            mote.x = static_cast<float>(from.x) + sunlight.across * static_cast<float>(fallen);
            mote.y = static_cast<float>(from.y) + sunlight.down * static_cast<float>(fallen);
            mote.z = static_cast<float>(from.z - fallen);
            if (is_flake) mote.x += static_cast<float>(kSways * std::sin(time * 0.05 + i));
            seen = static_cast<float>(std::min(6 * along * (1 - along), 1.0));
        } else {
            mote.x = static_cast<float>(within(own(321) * wide + time * pace - left, wide) + left - 32);
            mote.y = static_cast<float>(within(own(322) * high - time * pace * 0.4 - top, high) + top - 40);
            mote.z = static_cast<float>(8 + own(323) * 40 + std::sin(time * 0.02 + i) * 4);
        }
        const Lighting::Room& room = now.lighting.room_at(static_cast<double>(mote.x), static_cast<double>(mote.y));
        const float falls = room.sunlight.through(mote.x, mote.y, mote.z) * (wood && is_in_light ? 1 : seen);
        float light = room.walls ? 3.0f * falls * falls * room.mood.beam_strength : 0.05f + 1.5f * room.mood.beam_strength;
        light *= room.open;
        for (int k = 0; k < Lamps::kMost; k++) {
            const Lamp& lamp = now.lighting.lamps().at(k);
            if (lamp.sum() > 0) light += lamp.arrive(mote.x, mote.y, mote.z).part * (room.walls ? 0.25f : 0.5f) * std::max(lamp.colour.red, lamp.colour.blue);
        }
        if (wood && is_in_light) light *= seen;
        mote.strength = std::clamp(light * (is_flake ? kFlakesShine : habits.dust) * static_cast<float>(0.6 + 0.4 * std::sin(time * 0.03 + i * 2.4)), 0.0f, 0.6f);
        if (mote.strength < 0.02f) continue;
        mote.light = Particle::kShines;
        mote.depth.row = 6;
        mote.size = (0.20f + 0.24f * static_cast<float>(own(324))) * (is_flake ? 1.7f : (sand || wood) && is_in_light ? 1.5f : 1.0f);
        mote.colour = mote.last = is_flake ? kFlake : habits.dust_colour;
        mote.age = 1;
        mote.life = 1000;
        shown_.push_back(mote);
    }
}

}  // namespace beyond
