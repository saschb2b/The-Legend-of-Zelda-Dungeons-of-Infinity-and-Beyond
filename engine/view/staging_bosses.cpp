// The fights with the bosses. He comes into the dark, and the only light falls through a hole in the vault on what waits there. Its eyes begin to
// glow, and from then on the room belongs to it. When it gets furious, everything has the colour of those eyes. Then it breaks, the light
// comes back, and what it has guarded shines in it.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "script/instance.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kFirstLook = 60, kFury, kReward, kBursts };  // see Stage::add. The last one has so many names more
constexpr float kRound = 6.2832f;
constexpr Colour kWhite{1, 1, 1}, kPale{0.62f, 0.76f, 1.00f}, kDust{0.74f, 0.70f, 0.66f};
// What the knights are made of, and the last one in his fury.
constexpr Colour kArmour[] = {{0.27f, 0.29f, 0.45f}, {0.18f, 0.19f, 0.31f}, {0.36f, 0.25f, 0.19f}, {0.50f, 0.50f, 0.56f}};
constexpr Colour kHotArmour[] = {{0.46f, 0.18f, 0.18f}, {0.27f, 0.12f, 0.15f}, {0.44f, 0.27f, 0.16f}, {0.58f, 0.46f, 0.42f}};

}  // namespace

// Each of them has the light of the floor on which it lives.
const Staging::Tones Staging::kTones[] = {
    // The knights of stone in the prison: cold light from a shaft, and afterwards that of straw
    {{0.30f, 0.35f, 0.50f}, {0.62f, 0.76f, 1.00f}, {0.74f, 0.78f, 0.94f}, {1.00f, 0.46f, 0.12f}, {1.00f, 0.52f, 0.48f}, {1.00f, 0.24f, 0.10f}, {1.84f, 1.24f, 0.82f},
     {0.50f, 0.54f, 0.66f}, {0.74f, 0.70f, 0.66f}},
    // The worms under the desert: a late sun on the sand
    {{0.46f, 0.34f, 0.36f}, {1.00f, 0.76f, 0.44f}, {0.95f, 0.84f, 0.76f}, {1.00f, 0.76f, 0.22f}, {1.04f, 0.72f, 0.56f}, {1.00f, 0.42f, 0.14f}, {1.26f, 1.12f, 0.88f},
     {0.80f, 0.61f, 0.34f}, {0.86f, 0.70f, 0.48f}},
    // The large worm in its hole: grey as steel, and only its eyes are red
    {{0.28f, 0.32f, 0.46f}, {0.70f, 0.80f, 1.00f}, {0.76f, 0.79f, 0.92f}, {1.00f, 0.42f, 0.16f}, {1.00f, 0.54f, 0.52f}, {1.00f, 0.24f, 0.12f}, {1.50f, 1.34f, 1.10f},
     {0.46f, 0.46f, 0.52f}, {0.66f, 0.66f, 0.70f}},
    // The wizard: violet
    {{0.36f, 0.30f, 0.54f}, {0.60f, 0.44f, 0.82f}, {0.84f, 0.74f, 0.98f}, {0.80f, 0.50f, 1.00f}, {0.74f, 0.50f, 0.84f}, {0.80f, 0.34f, 1.00f}, {1.40f, 1.24f, 1.04f},
     {0.42f, 0.36f, 0.56f}, {0.62f, 0.56f, 0.72f}},
};

// Which of them there is, where, and what it is about to do.
Staging::Phase Staging::look_at_boss() {
    static_assert(std::size(kTones) == kBossKinds);
    if (Instance* const knights = find(kKnights)) return look_at_knights(*knights);
    if (Instance* const worms = find(kWorms)) return look_at_worms(*worms);
    if (Instance* const worm = find(kBigWorm)) return look_at_big_worm(*worm);
    if (Instance* const wizard = find(kWizard)) return look_at_wizard(*wizard);
    const bool was_there = boss_.phase == kBreaks || boss_.phase == kIsOver, is_left = find(kHeartPiece) || find(kBlueCrystal);
    constexpr int kLasts = 240;  // pictures, when nothing is left of it
    if (find(kRemains) || (was_there && (is_left || boss_.age < kLasts))) return kIsOver;
    return kNoBoss;
}

void Staging::fight() {
    const Phase now = look_at_boss();
    if (now != boss_.phase || (now == kIsOver && (find(kRemains) || find(kHeartPiece) || find(kBlueCrystal)))) boss_.age = 0;
    boss_.phase = now;
    boss_.age++;
    if (now == kWaits) boss_.first = boss_.at;
    boss_.waits.go(now == kWaits, 24, 100);
    boss_.awake.go(now >= kWakes && now <= kBreaks, 90, 40);
    boss_.rages.go(now == kRages, 46, 26);
    boss_.over.go(now == kIsOver, 110, 240);
    shine_down();
    show_bursts();
    const float waits = boss_.waits.soft(), awake = boss_.awake.soft(), rages = boss_.rages.soft(), over = boss_.over.soft();
    if (waits + awake + rages + over <= 0) return;

    const Tones& tones = kTones[boss_.kind];
    const auto tint = [&](const Colour& colour, float much) { stage_.light = both(stage_.light, mix(kWhite, colour, much)); };
    tint(tones.waits, waits);
    tint(tones.fights, awake);
    tint(tones.rages, rages);
    tint(tones.over, over);
    stage_.lamps *= (1 - 0.55f * waits) * (1 - 0.18f * awake) * (1 + 0.16f * over);
    stage_.corners += 0.30f * waits + 0.18f * awake;
    if (waits > 0) {
        const Place& at = boss_.first;
        stage_.add(kFirstLook, {at.x, at.y + 12, at.z}, 126, 220, tones.first * (1.9f * waits), 0, Stage::kAllShades);
        if (boss_.kind == kLastWizard) {
            // Nothing is above him, and the light comes from himself.
            stage_.glows.push_back({Glow::kRise, {at.x, at.y + 6, at.z}, 34, 120, tones.first * (0.40f * waits)});
            stage_.glows.push_back({Glow::kPool, {at.x, at.y + 4, at.z}, 84, 1, tones.first * (0.22f * waits)});
        }
    }
    if (rages > 0) stage_.add(kFury, {boss_.at.x, boss_.at.y + 8, boss_.at.z}, 22, 128, tones.fury * (1.9f * rages), 0.12f, Stage::kAllShades);
    face_knights();
    face_worms();
    face_big_worm();
    face_wizard();
    show_reward();
}

// Over each of the knights there is a round grate, and over the worms stones have fallen out of the vault. The light falls straight down, so what
// lies on the floor has the shape of the hole. In the fight there is less of it. When that is over it is back, and shows where they stood.
void Staging::shine_down() {
    const bool are_knights = boss_.kind == kStoneKnights;
    if (boss_.phase == kWaits && boss_.kind != kLastWizard) {
        boss_.lit.clear();
        boss_.floor = floor();
        if (are_knights) {
            world_.lists.each(objects_[kKnight], [&](Instance& knight) {
                boss_.lit.push_back({static_cast<float>(knight.x), static_cast<float>(read(&knight, "y_base", knight.y)), place_of(knight).z});
            });
        } else {
            boss_.lit.push_back(boss_.at);
        }
    }
    if (boss_.lit.empty()) return;
    if (boss_.floor != floor()) {
        boss_.lit.clear();
        boss_.falls = 0;
        return;
    }
    const float wanted = boss_.phase == kWaits ? 1 : boss_.phase == kIsOver || boss_.phase == kNoBoss ? 0.6f : 0.32f;
    boss_.falls += (wanted - boss_.falls) * (wanted > boss_.falls ? 0.05f : 0.025f);
    const float wide = are_knights ? 22.0f : 62.0f;
    constexpr float kOnFloor[] = {1.6f, 0.58f, 1.8f, 0};  // sand is bright by itself, and the floor of the large worm is black
    const Colour& colour = kTones[boss_.kind].first;
    for (const Place& at : boss_.lit) {
        stage_.glows.push_back({Glow::kHole, at, wide, are_knights ? 1.0f : 0.0f, colour * (kOnFloor[boss_.kind] * boss_.falls)});
        stage_.glows.push_back({Glow::kShaft, {at.x, at.y + 0.42f * wide, at.z}, wide, 168, colour * ((are_knights ? 0.26f : 0.32f) * boss_.falls)});
    }
    const Place& one = boss_.lit[static_cast<size_t>(sparks_.chance() * static_cast<float>(boss_.lit.size())) % boss_.lit.size()];
    if (time_ % 9 == 0) add_mote(sparks_.around(one.x, wide * 0.8f), sparks_.around(one.y, wide * 0.5f), one.z + sparks_.between(8, 80), colour * boss_.falls);
}

// Dust that hangs in a light.
void Staging::add_mote(float x, float y, float z, const Colour& colour) {
    Particle mote;
    mote.shape = Particle::kSoftLight;
    mote.light = Particle::kShines;
    mote.depth.level = kLevelHighest;
    mote.x = x;
    mote.y = y;
    mote.z = z;
    mote.up = sparks_.between(-0.10f, 0.04f);
    mote.across = sparks_.between(-0.06f, 0.06f);
    mote.sways = 0.06f;
    mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    mote.life = static_cast<int>(sparks_.between(90, 170));
    mote.size = sparks_.between(0.5f, 1.0f);
    mote.opens = 30;
    mote.blinks = 0.5f;
    mote.strength = 0.55f;
    mote.colour = mote.last = mix(colour, kWhite, 0.4f);
    sparks_.add(mote, 0.4f);
}

// Something falls from the ceiling, somewhere around this place, and some dust with it.
void Staging::add_debris(const Place& around, float wide, float deep) {
    const float x = sparks_.around(around.x, wide), y = sparks_.around(around.y, deep), size = sparks_.between(0.4f, 1.2f);
    Particle crumb;
    crumb.shape = Particle::kStone;
    crumb.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    crumb.x = x;
    crumb.y = y;
    crumb.z = around.z + sparks_.between(84, 120);
    crumb.weight = 0.13f;
    crumb.bounce = 0.32f;
    crumb.size = size;
    crumb.spin = sparks_.between(-0.2f, 0.2f);
    crumb.life = static_cast<int>(sparks_.between(90, 160));
    crumb.fades = 0.25f;
    crumb.shades = 0.35f;
    crumb.age = -static_cast<int>(sparks_.between(0, 12));
    crumb.colour = crumb.last = kTones[boss_.kind].stone * sparks_.between(0.75f, 1.1f);
    sparks_.add(crumb, 0.7f);
    Particle puff;
    puff.shape = Particle::kPuff;
    puff.seed = crumb.seed;
    puff.x = x;
    puff.y = y;
    puff.z = crumb.z - 6;
    puff.up = -0.55f;
    puff.drag = 0.012f;
    puff.size = sparks_.between(1.0f, 2.0f);
    puff.grows = 0.03f;
    puff.life = static_cast<int>(sparks_.between(50, 84));
    puff.opens = 8;
    puff.fades = 0.8f;
    puff.strength = 0.22f;
    puff.colour = puff.last = kTones[boss_.kind].dust;
    sparks_.add(puff, 0.3f);
}

// Something heavy comes down.
void Staging::stomp(const Place& at, float much) {
    const int count = static_cast<int>(5 + 9 * much);
    for (int i = 0; i < count; i++) {
        const float turn = kRound * (static_cast<float>(i) + sparks_.chance()) / static_cast<float>(count);
        Particle puff;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        puff.x = at.x + std::cos(turn) * 13;
        puff.y = at.y - 3 + std::sin(turn) * 7;
        puff.z = at.z + 1.5f;
        puff.across = std::cos(turn) * sparks_.between(0.5f, 1.1f) * (0.6f + 0.6f * much);
        puff.down = std::sin(turn) * sparks_.between(0.4f, 0.8f) * (0.6f + 0.6f * much);
        puff.up = sparks_.between(0.03f, 0.14f);
        puff.drag = 0.08f;
        puff.size = sparks_.between(1.6f, 3.0f) * (0.7f + 0.5f * much);
        puff.grows = 0.03f;
        puff.life = static_cast<int>(sparks_.between(26, 48));
        puff.opens = 2;
        puff.fades = 0.85f;
        puff.strength = 0.24f + 0.18f * much;
        puff.colour = puff.last = kTones[boss_.kind].dust;
        sparks_.add(puff, 0.5f);
    }
    if (much < 1) return;
    landed_ = 0;
    Particle ring;
    ring.shape = Particle::kRing;
    ring.light = Particle::kShines;
    ring.x = at.x;
    ring.y = at.y - 3;
    ring.z = at.z + 0.5f;
    ring.size = 12;
    ring.grows = 1.5f;
    ring.life = 26;
    ring.fades = 0.9f;
    ring.strength = 0.45f;
    ring.colour = ring.last = kTones[boss_.kind].eyes;
    sparks_.add(ring);
}

// It breaks along its joints. The first light is cold and thin, and the pieces stay for a while.
void Staging::burst(int instance, const Place& at, float much) {
    bursts_.push_back({instance, at, 0, much});
    const int stones = static_cast<int>(17 * much), sparks = static_cast<int>(9 * much), puffs = static_cast<int>(6 * much);
    const auto& armour = much > 1 ? kHotArmour : kArmour;
    for (int i = 0; i < stones; i++) {
        const float turn = sparks_.between(0, kRound), fast = sparks_.between(0.5f, 1.7f);
        Particle stone;
        stone.shape = Particle::kStone;
        stone.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        stone.x = at.x + std::cos(turn) * 7;
        stone.y = at.y + std::sin(turn) * 4;
        stone.z = at.z + sparks_.between(4, 22);
        // A few large ones that fall down where it stood, and many small ones that fly.
        const float size = i % 4 == 0 ? sparks_.between(3.2f, 4.8f) : sparks_.between(1.0f, 2.8f), light = i % 4 == 0 ? 0.5f : 1.0f;
        stone.across = std::cos(turn) * fast * light;
        stone.down = std::sin(turn) * fast * light * 0.7f;
        stone.up = sparks_.between(0.8f, 2.6f) * (0.6f + 0.4f * light);
        stone.weight = 0.13f;
        stone.bounce = 0.34f;
        stone.drag = 0.004f;
        stone.size = size;
        stone.turn = sparks_.between(0, 6);
        stone.spin = sparks_.between(-0.22f, 0.22f);
        stone.life = static_cast<int>(sparks_.between(110, 210));
        stone.fades = 0.22f;
        stone.shades = 0.5f;
        stone.colour = stone.last = armour[i % 7 == 6 ? 3 : i % 3 == 2 ? 2 : i % 2] * sparks_.between(0.8f, 1.2f);
        sparks_.add(stone);
    }
    for (int i = 0; i < sparks; i++) {
        const float turn = sparks_.between(0, kRound), fast = sparks_.between(1.4f, 3.4f);
        Particle spark;
        spark.shape = Particle::kStreak;
        spark.light = Particle::kShines;
        spark.depth.level = kLevelHighest;
        spark.x = at.x;
        spark.y = at.y;
        spark.z = at.z + 14;
        spark.across = std::cos(turn) * fast;
        spark.down = std::sin(turn) * fast * 0.45f;
        spark.up = std::sin(turn) * fast * 0.8f + 0.6f;
        spark.drag = 0.05f;
        spark.weight = 0.05f;
        spark.size = sparks_.between(0.35f, 0.7f);
        spark.life = static_cast<int>(sparks_.between(18, 36));
        spark.fades = 0.7f;
        spark.colour = {0.86f, 0.94f, 1.0f};
        spark.last = kPale;
        sparks_.add(spark, 0.8f);
    }
    for (int i = 0; i < puffs; i++) {
        const float turn = sparks_.between(0, kRound), fast = sparks_.between(0.2f, 0.8f);
        Particle puff;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        puff.x = at.x + std::cos(turn) * 6;
        puff.y = at.y + std::sin(turn) * 4;
        puff.z = at.z + sparks_.between(4, 20);
        puff.across = std::cos(turn) * fast;
        puff.down = std::sin(turn) * fast * 0.6f;
        puff.up = sparks_.between(0.05f, 0.25f);
        puff.drag = 0.04f;
        puff.size = sparks_.between(2.6f, 5.0f);
        puff.grows = 0.045f;
        puff.life = static_cast<int>(sparks_.between(40, 78));
        puff.opens = 3;
        puff.fades = 0.85f;
        puff.strength = 0.46f;
        puff.colour = puff.last = kDust;
        sparks_.add(puff);
    }
}

void Staging::show_bursts() {
    if (objects_[kBreaking] >= 0) {
        world_.lists.each(objects_[kBreaking], [&](Instance& one) {
            const auto is_known = [&](const Burst& burst) { return burst.instance == one.id; };
            if (std::any_of(bursts_.begin(), bursts_.end(), is_known)) return;
            const Place at = place_of(one);
            const bool is_last = !find(kKnight);
            burst(one.id, {at.x, at.y + 12, at.z}, is_last ? 2.0f : 1.0f);
        });
    }
    constexpr int kMost = 6, kKnown = 90;  // lights, and pictures until its number is forgotten
    for (size_t i = 0; i < bursts_.size(); i++) {
        Burst& one = bursts_[i];
        const float age = static_cast<float>(one.age++), strong = part_of(age, -1, 2) * (1 - softly(part_of(age, 2, 16 + 14 * one.much)));
        if (strong <= 0) continue;
        stage_.add(kBursts + static_cast<int>(i % kMost), one.at, 16, 84 + 44 * one.much, mix(kPale, kWhite, 0.4f) * (2.2f * strong), 0.16f, Stage::kShadesOfThings);
        Glow flash{Glow::kSpark, one.at, 34 + 24 * one.much, 1, mix(kPale, kWhite, 0.5f) * (0.8f * strong)};
        flash.over = 12;
        stage_.glows.push_back(flash);
    }
    bursts_.erase(std::remove_if(bursts_.begin(), bursts_.end(), [](const Burst& burst) { return burst.age > kKnown; }), bursts_.end());
}

// A new heart, and then a crystal that comes down from the sky. Each is a light of its own. As soon as he has it, find_something shows it.
void Staging::show_reward() {
    if (boss_.over.part <= 0) return;
    const float there = boss_.over.soft();
    for (const Actor kind : {kHeartPiece, kBlueCrystal}) {
        Instance* const item = find(kind);
        if (!item || item->id == find_.instance) continue;
        const float foot = static_cast<float>(read(item, "y_base", item->y)), high = foot - static_cast<float>(item->y) + 7;
        const Place at{static_cast<float>(item->x), foot, place_of(*item).z};
        const Colour light = kind == kHeartPiece ? Colour{1.00f, 0.72f, 0.58f} : Colour{0.56f, 0.72f, 1.00f};
        stage_.add(kReward, {at.x, at.y + 5, at.z}, high + 12, 112, light * (1.1f * there), 0.08f, Stage::kAllShades);
        stage_.glows.push_back({Glow::kRise, {at.x, at.y + 4, at.z}, 26, 78, light * (0.24f * there)});
        stage_.glows.push_back({Glow::kPool, {at.x, at.y + 2, at.z}, 34, 1, light * (0.30f * there)});
        Glow rays{Glow::kRays, at, 50, 2, light * (0.42f * there)};
        rays.over = high;
        stage_.glows.push_back(rays);
        if (time_ % 7 == 0) add_mote(sparks_.around(at.x, 18), sparks_.around(at.y, 9), at.z + sparks_.between(2, 60), light);
    }
}

}  // namespace beyond
