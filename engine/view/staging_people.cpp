// Those who talk to the hero, and two of them who are not of this world any longer.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "script/instance.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kTalkLight = 94, kKingLight = 96, kSoulLight, kBedLight };  // see Stage::add
constexpr Colour kWhite{1, 1, 1}, kGhost{0.72f, 0.88f, 1.00f}, kMemory{1.00f, 0.82f, 0.60f}, kMoon{0.72f, 0.79f, 0.96f};

// A small light that goes up slowly and swings.
Particle rising_light(Particles& sparks, const Place& at, const Colour& colour, float strong) {
    Particle light;
    light.shape = Particle::kSoftLight;
    light.light = Particle::kShines;
    light.seed = static_cast<uint8_t>(sparks.chance() * 63);
    light.x = at.x;
    light.y = at.y;
    light.z = at.z;
    light.up = sparks.between(0.14f, 0.42f);
    light.sways = 0.15f;
    light.life = static_cast<int>(sparks.between(70, 130));
    light.size = sparks.between(0.8f, 1.9f);
    light.opens = 16;
    light.fades = 0.6f;
    light.blinks = 0.3f;
    light.strength = strong;
    light.colour = mix(colour, kWhite, sparks.chance() * 0.5f);
    light.last = colour;
    return light;
}

}  // namespace

// Somebody talks to him: the two stand in the light, and everything around them steps back a little.
void Staging::listen() {
    struct Manner {
        Actor who;
        Colour outside, light;
        float blur, grey, near;
    };
    constexpr Manner kManners[] = {
        {kZelda, {0.68f, 0.66f, 0.72f}, {1.00f, 0.84f, 0.78f}, 0.45f, 0, 0.08f},
        {kKing, {0.64f, 0.66f, 0.74f}, {0.72f, 0.88f, 1.00f}, 0.45f, 0, 0.07f},
        {kOldLady, {0.64f, 0.62f, 0.68f}, {1.00f, 0.90f, 0.80f}, 0.50f, 0, 0.07f},
        {kPrisoner, {0.64f, 0.67f, 0.75f}, {0.84f, 0.91f, 1.00f}, 0.40f, 0, 0.06f},
        {kDeadMan, {0.52f, 0.56f, 0.64f}, {0.76f, 0.84f, 0.96f}, 0.55f, 0.35f, 0.09f},
        {kStranger, {0.68f, 0.68f, 0.80f}, {1.00f, 0.86f, 0.66f}, 0.40f, 0, 0.06f},
        {kHungryMan, {0.68f, 0.68f, 0.80f}, {1.00f, 0.86f, 0.66f}, 0.40f, 0, 0.06f},
        {kVillager, {0.74f, 0.72f, 0.82f}, {1.00f, 0.88f, 0.70f}, 0.35f, 0, 0.05f},
    };
    constexpr int kCount = static_cast<int>(std::size(kManners));
    constexpr double kFurthest = 80;
    int manner = kCount;
    if (find(kMessage)) {
        // Some belong to the last kind as well, so whoever is found first counts.
        for (int i = 0; i < kCount && manner == kCount; i++) {
            if (objects_[kManners[i].who] < 0) continue;
            world_.lists.each(objects_[kManners[i].who], [&](Instance& one) {
                const bool is_near = std::hypot(one.x - hero_.x, one.y - hero_.y) < kFurthest;
                if (manner < kCount || !is_near || read(&one, "DB_Started") < 0.5) return;
                manner = i;
                partner_ = {place_of(one), i};
            });
        }
    }
    listens_.go(manner < kCount, 36, 44);
    if (listens_.part <= 0) return;
    const Manner& now = kManners[partner_.manner];
    const float there = listens_.soft();
    const Place& at = partner_.at;
    Spotlight spot;
    spot.at = {(hero_.x + at.x) / 2, (hero_.y + at.y) / 2 - 4, (hero_.z + at.z) / 2 + 6};
    spot.reach = mix(440, 150, there);
    spot.edge = 0.8f;
    spot.outside = mix(kWhite, now.outside, there);
    spot.blur = now.blur * there;
    spot.grey = now.grey * there;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + now.near * there);
    stage_.add(kTalkLight, {at.x, at.y + 6, at.z}, 46, 78, now.light * (0.6f * there));
}

// The dead king comes up over his grave when the earth shakes beside it. The evening goes out of the sky for as long as he is there, and
// all light comes from him.
void Staging::haunt() {
    constexpr float kWhole = 0.55f;  // the game's: more of him is never to be seen
    Instance* const king = find(kKing);
    const float is_there = part_of(static_cast<float>(read(king, "Alpha")), 0, kWhole);
    if (is_there <= 0) return;
    // His picture hangs from its upper left corner.
    const Place corner = place_of(*king), at{corner.x + 16, corner.y + 30, corner.z};
    const float there = softly(is_there) * (1 - softly(part_of(std::hypot(at.x - hero_.x, at.y - hero_.y), 110, 210)));
    if (there <= 0) return;
    const float time = static_cast<float>(time_ % 100000), breath = 1 + 0.07f * std::sin(time * 0.05f);
    stage_.light = both(stage_.light, mix(kWhite, {0.72f, 0.75f, 0.81f}, there));
    stage_.lamps *= 1 - 0.35f * there;
    Spotlight spot;
    spot.at = {(hero_.x + at.x) / 2, (hero_.y + at.y) / 2 - 4, at.z + 8};
    spot.reach = mix(430, 164, there);
    spot.edge = 0.85f;
    spot.outside = mix(kWhite, {0.66f, 0.68f, 0.75f}, there);
    spot.blur = 0.5f * there;
    stage_.show(spot);
    // He hangs so high that a message above would hide him, and one below would hide the hero, if both did not rise a little.
    stage_.near = std::max(stage_.near, 1 + 0.09f * there);
    stage_.low = there;
    stage_.found = king->id;
    dissolve(0.8f * there, kGhost * 0.55f, {0.44f, 0.54f, 0.74f});
    stage_.add(kKingLight, at, 20, 124, mix(kGhost, kWhite, 0.4f) * (1.1f * there * breath), 0.07f, Stage::kShadesOfThings);
    stage_.glows.push_back({Glow::kPool, at, 46, 1, kGhost * (0.14f * there * breath)});
    shine_behind(king, {Glow::kRise, {at.x, at.y + 4, at.z}, 26, 78, kGhost * (0.20f * there)});
    if (time_ % 5 == 0) sparks_.add(rising_light(sparks_, {sparks_.around(at.x, 24), sparks_.around(at.y + 2, 9), at.z + 1}, kGhost, 0.8f * there));
}

// An old woman lets him read a letter to her, and then she goes. While he reads it is warm, and there are only the two of them. Then the
// light goes out of the room little by little, as the colour goes out of her, and a small one leaves her and rises.
void Staging::mourn() {
    constexpr int kHearsTheLetter = 3, kSaysFarewell = 5;
    Instance* const woman = find(kOldLady);
    const RoomModel* const room = rooms_.current();
    const bool is_here = woman && room && room == rooms_.room_at(woman->x, woman->y);
    const int does = is_here ? static_cast<int>(read(woman, "State")) : -1;
    const float gone = is_here ? static_cast<float>(read(woman, "TurningGreyAlpha")) : 0.0f;
    // It stays warm until the cold comes.
    remembers_.go(does == kHearsTheLetter || (does == kSaysFarewell && gone < 0.12f), 90, 200);
    dreams_.go(does == kHearsTheLetter, 90, 150);
    const float warm = remembers_.soft(), cold = softly(gone);
    if (!is_here || (warm <= 0 && gone <= 0)) return;

    const Place corner = place_of(*woman), at{corner.x + 8, corner.y + 16, corner.z};
    stage_.light = both(stage_.light, mix(mix(kWhite, {0.68f, 0.65f, 0.67f}, warm), {0.64f, 0.67f, 0.76f}, cold));
    stage_.lamps *= 1 - 0.55f * cold;
    Spotlight spot;
    spot.at = {mix((hero_.x + at.x) / 2, at.x, cold), mix((hero_.y + at.y) / 2, at.y, cold), at.z + 6};
    spot.reach = mix(430, 140 + 40 * cold, std::max(warm, cold));
    spot.edge = 0.85f;
    spot.outside = mix(mix(kWhite, {0.64f, 0.58f, 0.57f}, warm), {0.62f, 0.65f, 0.73f}, cold);
    spot.blur = std::max(0.6f * warm, 0.35f * cold);
    spot.grey = 0.45f * cold;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + 0.10f * warm);
    dissolve(0.80f * dreams_.soft(), {1.00f, 0.80f, 0.64f}, {1.03f, 0.96f, 0.94f});
    stage_.add(kBedLight, {at.x, at.y + 8, at.z}, 40, 92, mix(kMemory * (1.1f * warm), kMoon * 0.6f, cold), 0, Stage::kAllShades);
    if (warm > 0 && time_ % 9 == 0) sparks_.add(rising_light(sparks_, {sparks_.around(at.x, 40), sparks_.around(at.y + 10, 20), at.z + 2}, kMemory, 0.6f * warm));
    // Its way is told by the game's own number, so it waits when the game does, and is gone when he comes back.
    const float way = part_of(gone, 0.03f, 0.72f), high = 14 + 128 * way * way;
    if (gone <= 0 || way >= 1) return;
    const float strong = softly(part_of(way, 0, 0.16f)) * (1 - softly(part_of(way, 0.70f, 1)));
    const Place soul{at.x + 9 * std::sin(way * 11) * way, at.y, at.z};
    stage_.add(kSoulLight, soul, high, 74, Colour{1.00f, 0.90f, 0.70f} * (1.3f * strong), 0.30f);
    Glow light{Glow::kSpark, soul, 13, 1, Colour{1.00f, 0.92f, 0.76f} * (0.95f * strong)};
    light.over = high;
    stage_.glows.push_back(light);
    if (time_ % 7 != 0) return;
    Particle trace = rising_light(sparks_, {soul.x, soul.y, soul.z + high * 0.82f}, {1.00f, 0.84f, 0.60f}, 0.5f * strong);
    trace.up = 0.03f;
    trace.size = 0.8f;
    trace.life = 46;
    sparks_.add(trace);
}

}  // namespace beyond
