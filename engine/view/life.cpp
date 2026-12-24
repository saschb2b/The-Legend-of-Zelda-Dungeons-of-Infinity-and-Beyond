#include "view/life.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/cover.h"
#include "view/embers.h"
#include "view/figure_light.h"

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
    int leaks = 0;                   // in a room
    int trickles = 0;                // steps between two
    Colour grains;                   // what they are made of
    int steam = 0, bubbles = 0, leaves = 0, petals = 0;  // the same for others
    bool glimmers = false;           // in a dark room
    bool village = false;            // smoke, sparrows and fish
    Wings::Kinds wings;
};

namespace {

constexpr float kMuch[kQualities] = {0.35f, 0.6f, 1, 1};
constexpr float kRound = 6.2832f;
constexpr int kAfterRoom = 14;
constexpr float kRing = 11;  // on water, from a drop

constexpr Colour kGreyDust{0.52f, 0.48f, 0.44f}, kSand{1.10f, 0.92f, 0.60f}, kWater{0.62f, 0.82f, 1.0f};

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
    // Dust that nobody has stirred up for a long time
    floors[4] = habits(0.6f, {1.0f, 0.86f, 0.66f}, kAsh);
    floors[4].trickles = 620;
    floors[4].grains = kGreyDust;
    // The sewers
    floors[5].leaks = 5;
    floors[5].bubbles = 90;
    // The village, late in the afternoon, after the rain
    floors[6] = habits(0.4f, {1.0f, 0.84f, 0.52f}, kPollen);
    floors[6].leaves = 210;
    floors[6].petals = 120;
    floors[6].wings = {4, false, 900};
    floors[6].village = true;
    // Sand that runs through every crack
    floors[7] = habits(0.8f, {1.05f, 0.84f, 0.54f});
    floors[7].trickles = 230;
    floors[7].grains = kSand;
    // The ruins, whose roof is broken
    floors[8] = habits(0.8f, {1.0f, 0.90f, 0.58f}, kSpores);
    floors[8].leaves = 260;
    // The Water Temple
    floors[9] = habits(0.2f, {0.70f, 0.90f, 1.0f});
    floors[9].leaks = 4;
    floors[9].bubbles = 80;
    // Fire in the rock
    floors[10] = habits(0.6f, {1.0f, 0.62f, 0.36f}, kEmbers);
    floors[10].steam = 330;
    floors[10].glimmers = true;
    // High and cold
    floors[11] = habits(0, {}, kFrost);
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

void Life::open(Quality quality) { much_ = kMuch[static_cast<int>(quality)]; }

void Life::clear() {
    place_ = -1;
    leaks_.clear();
    streams_.clear();
    glimmers_.clear();
    particles_.clear();
    shown_.clear();
    pieces_.clear();
    wings_.clear();
    village_.clear();
}

const Habits& Life::habits_of(const RoomModel& room, const Lighting& lighting) const {
    static const std::vector<Habits> kFloors = all_floors();
    static const Habits kHouse = habits(0.5f, {1.0f, 0.86f, 0.60f}), kCamp = habits(0.25f, {1.0f, 0.86f, 0.60f});
    const Lighting::Room& lit = lighting.room(room.index);
    if (lit.rain) return kNothing;
    if (room.is_house) return kHouse;
    if (lit.mood.haze_strength <= 0) return kCamp;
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
        if (now_and_then(static_cast<float>(habits.leaves))) lose_leaf(now);
        if (now_and_then(static_cast<float>(habits.petals))) carry_petal(now);
        if (habits.glimmers && now_and_then(80)) spit_ember(now);
        if (habits.village) village_.step(in_the_village(now), particles_);
        particles_.step(now.ground, {now.lighting.mood().wind, now.time});
    }
    if (habits.dust > 0) show_dust(habits, now);
    glimmers_.show(in_the_dark(now), shown_, pieces_);
    const Wings::Now sky{now.camera, now.lighting, now.steps, now.has_link, now.link_x, now.link_y};
    wings_.step(habits.wings, sky);
    wings_.draw(sky, shown_, pieces_);
    if (habits.village) village_.draw(in_the_village(now), shown_, pieces_);
}

VillageLife::Now Life::in_the_village(const Now& now) const { return {now.camera, now.lighting, now.has_link, now.link_x, now.link_y, much_}; }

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
    constexpr int kTries = 90;
    if (place_ >= 0) particles_.fade(kAfterRoom);
    place_ = rooms_.place();
    leaks_.clear();
    streams_.clear();
    glimmers_.clear();
    wings_.clear();
    const auto own = [&](int number, int which) { return static_cast<float>(chance(place_, number, which)); };
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    for (int i = 0; i < kTries && static_cast<int>(leaks_.size()) < habits.leaks; i++) {
        Leak leak;
        leak.below.x = static_cast<float>(room.left) + wide * own(i, 301);
        leak.below.y = static_cast<float>(room.top) + high * own(i, 302);
        if (!stand_on(rooms_, leak.below) || rooms_.is_covered(leak.below.x, leak.below.y, leak.below.depth.low)) continue;
        leak.on_water = rooms_.has_liquid(leak.below.x, leak.below.y);
        if (!is_even_around(leak)) continue;
        leak.every = 130 + static_cast<int>(230 * own(i, 303));
        leak.from = static_cast<int>(400 * own(i, 304));
        leaks_.push_back(leak);
    }
    if (habits.glimmers) glimmers_.grow(room, place_);
    if (habits.village) village_.enter(room, in_the_village(now));
    else village_.clear();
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
    particles_.add(one);
}

// It falls, and as soon as it lands a ring opens there.
void Life::drip(const Now& now) {
    constexpr float kHigh = 74, kWeight = 0.11f;
    const int falls = static_cast<int>(std::sqrt(2 * kHigh / kWeight));
    for (const Leak& leak : leaks_) {
        if ((clock_ + leak.from) % leak.every != 0) continue;
        const Particle& below = leak.below;
        if (below.x < now.camera.x || below.x > now.camera.x + now.camera.width() || below.y < now.camera.north() || below.y > now.camera.south()) continue;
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

// Sand or dust runs off a wall for a while, or steam hisses out of a crack at its foot.
void Life::run(const Habits& habits, const Now& now) {
    for (const bool is_steam : {false, true}) {
        if (!now_and_then(static_cast<float>(is_steam ? habits.steam : habits.trickles))) continue;
        Particle from;
        Stream stream;
        if (!find_free(now, from) || !WallFace::find(rooms_, from, 0, -1, stream.wall)) continue;
        stream.is_steam = is_steam;
        stream.left = static_cast<int>(is_steam ? dice_.between(40, 80) : dice_.between(110, 260));
        streams_.push_back(stream);
    }
    for (Stream& stream : streams_) {
        stream.left--;
        const WallFace& wall = stream.wall;
        Particle one = wall.foot;
        one.y += 0.8f;
        one.seed = static_cast<uint8_t>(dice_.between(0, 63));
        one.x += dice_.around(0, 1.1f);
        if (stream.is_steam) {
            if (stream.left % 4) continue;
            one.shape = Particle::kPuff;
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
            continue;
        }
        const float ends = std::min(static_cast<float>(stream.left) / 50, 1.0f);
        for (int i = 0; i < 2; i++) {
            if (dice_.roll() >= 0.85f * ends) continue;
            // It slides down the face, always equally fast. Most of it is so fine that one only sees a thread.
            const bool is_grain = i > 0;
            if (is_grain && stream.left % 2) continue;
            Particle grain = one;
            const float steps = wall.high / dice_.between(0.9f, 1.5f);
            grain.shape = is_grain ? Particle::kGrain : Particle::kStreak;
            grain.x = wall.foot.x + dice_.around(0, is_grain ? 1.0f : 0.35f);
            grain.y -= wall.deep;
            grain.z += wall.high;
            grain.down = wall.deep / steps;
            grain.across = dice_.around(0, is_grain ? 0.03f : 0.008f);
            grain.up = -wall.high / steps;
            grain.size = is_grain ? dice_.between(0.18f, 0.36f) : dice_.between(0.08f, 0.18f);
            grain.strength = is_grain ? 1 : 0.65f;
            grain.life = static_cast<int>(steps + dice_.between(0, 4));
            grain.opens = 4;
            grain.fades = 0.12f;
            grain.colour = grain.last = habits.grains * dice_.between(0.8f, 1.15f);
            particles_.add(grain);
        }
        if (stream.left % 17 == 0) {
            one.shape = Particle::kPuff;
            one.z += 1.5f;
            one.across = dice_.around(0, 0.12f);
            one.down = dice_.between(0.02f, 0.10f);
            one.up = 0.05f;
            one.size = dice_.between(1.6f, 2.8f);
            one.grows = 0.03f;
            one.life = static_cast<int>(dice_.between(36, 60));
            one.opens = 8;
            one.fades = 0.8f;
            one.strength = 0.24f * ends;
            one.colour = one.last = habits.grains;
            particles_.add(one);
        }
    }
    streams_.erase(std::remove_if(streams_.begin(), streams_.end(), [](const Stream& stream) { return stream.left <= 0; }), streams_.end());
}

// A few of them come up at one place, and each opens a ring when it bursts.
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
    return {now.camera, now.lighting, 1 - now.lighting.room(rooms_.current()->index).open, static_cast<float>(clock_ % 100000), now.has_link, now.link_x, now.link_y};
}

// Out of a crack behind which it burns.
void Life::spit_ember(const Now& now) {
    Particle ember;
    if (!glimmers_.find_fire(in_the_dark(now), dice_, ember)) return;
    ember.light = Particle::kShines;
    ember.seed = static_cast<uint8_t>(dice_.between(0, 63));
    ember.across = dice_.around(0, 0.08f);
    ember.down = dice_.between(0.02f, 0.10f);
    ember.up = dice_.between(0.18f, 0.40f);
    ember.sways = 0.10f;
    ember.size = dice_.between(0.24f, 0.40f);
    ember.life = static_cast<int>(dice_.between(70, 150));
    ember.opens = 8;
    ember.fades = 0.6f;
    ember.blinks = 0.4f;
    ember.strength = 0.8f;
    ember.colour = {1.20f, 0.62f, 0.22f};
    ember.last = {0.60f, 0.12f, 0.04f};
    particles_.add(ember);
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
    particles_.add(leaf);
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

// Dust is only seen where light falls: under the lamps, and in the shafts of light from windows and holes. Half of it hangs in these.
void Life::show_dust(const Habits& habits, const Now& now) {
    constexpr int kMost = 72, kEvery = 1009;
    constexpr double kWide = 320, kHigh = 300;
    const auto within = [](double at, double length) { return at - std::floor(at / length) * length; };
    const double time = static_cast<double>(clock_), left = now.camera.x, top = now.camera.y;
    const RoomModel* const here = rooms_.current();
    const Sunlight& sunlight = now.lighting.room(here->index).sunlight;
    for (int i = 0; i < static_cast<int>(static_cast<float>(kMost) * much_); i++) {
        const auto own = [&](int which) { return chance(i, kEvery, which); };
        const double pace = static_cast<double>(habits.drift) * (0.6 + own(320));
        Particle mote;
        float seen = 1;
        if (i % 2 && sunlight.has_sun()) {
            // From the glass of a window down its light, and slowly through that
            const RoomWindow& window = sunlight.panes[i / 2 % sunlight.count].window;
            const RoomWindow::Shape& shape = shape_of(window.style);
            const double along = within(own(322) + time * pace * 0.006, 1), fallen = along * window.fallen;
            const RoomWindow::Way from = window.at((within(own(321) + time * pace * 0.011, 1) * 2 - 1) * shape.half, (own(323) * 2 - 1) * shape.tall, 0);
            mote.x = static_cast<float>(from.x) + sunlight.across * static_cast<float>(fallen);
            mote.y = static_cast<float>(from.y) + sunlight.down * static_cast<float>(fallen);
            mote.z = static_cast<float>(from.z - fallen);
            seen = static_cast<float>(std::min(6 * along * (1 - along), 1.0));
        } else {
            mote.x = static_cast<float>(within(own(321) * kWide + time * pace - left, kWide) + left - 32);
            mote.y = static_cast<float>(within(own(322) * kHigh - time * pace * 0.4 - top, kHigh) + top - 40);
            mote.z = static_cast<float>(8 + own(323) * 40 + std::sin(time * 0.02 + i) * 4);
        }
        const Lighting::Room& room = now.lighting.room_at(static_cast<double>(mote.x), static_cast<double>(mote.y));
        const float falls = room.sunlight.through(mote.x, mote.y, mote.z) * seen;
        float light = room.walls ? 3.0f * falls * falls * room.mood.beam_strength : 0.05f + 1.5f * room.mood.beam_strength;
        light *= room.open;
        for (int k = 0; k < Lamps::kMost; k++) {
            const Lamp& lamp = now.lighting.lamps().at(k);
            if (lamp.sum() > 0) light += lamp.arrive(mote.x, mote.y, mote.z).part * (room.walls ? 0.25f : 0.5f) * std::max(lamp.colour.red, lamp.colour.blue);
        }
        mote.strength = std::clamp(light * habits.dust * static_cast<float>(0.6 + 0.4 * std::sin(time * 0.03 + i * 2.4)), 0.0f, 0.6f);
        if (mote.strength < 0.02f) continue;
        mote.light = Particle::kShines;
        mote.depth.row = 6;
        mote.size = 0.20f + 0.24f * static_cast<float>(own(324));
        mote.colour = mote.last = habits.dust_colour;
        mote.age = 1;
        mote.life = 1000;
        shown_.push_back(mote);
    }
}

}  // namespace beyond
