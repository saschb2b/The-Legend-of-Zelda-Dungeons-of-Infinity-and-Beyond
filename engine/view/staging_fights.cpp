// What each boss does before and in its fight, as far as the light of the room and the dust in it go along with it (staging_bosses.cpp).
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kHands = 80, kWellLight, kWormLight };                                            // see Stage::add
// What an enemy does, by the game's numbers. For the wizard, falling asleep is going away and waking is coming back.
enum { kIdle = 0, kWaking = 1, kCharging = 6, kShooting = 7, kAsleep = 8, kKilled = 19 };
constexpr float kRound = 6.2832f, kDegree = kRound / 360;
constexpr Colour kWhite{1, 1, 1}, kWell{0.52f, 0.62f, 1.00f};
constexpr Colour kHis{0.62f, 0.74f, 1.00f};  // the wizard's: that of the balls he throws

}  // namespace

// --- The six knights of stone ----------------------------------------------------------------------------------------

Staging::Phase Staging::look_at_knights(Instance& knights) {
    boss_.kind = kStoneKnights;
    const int does = static_cast<int>(read(&knights, "State"));
    Place sum;
    float count = 0;
    world_.lists.each(objects_[kKnight], [&](Instance& knight) {
        const Place at = place_of(knight);
        sum = {sum.x + at.x, sum.y + static_cast<float>(read(&knight, "y_base", knight.y)), at.z};
        count++;
    });
    if (count > 0) boss_.at = {sum.x / count, sum.y / count, sum.z};
    return does == kIdle ? kWaits : does == kWaking ? kWakes : does == kShooting ? kRages : does == kKilled ? kBreaks : kFights;
}

// Their eyes begin to glow one after the other while dust comes down on them, and they jump all at once.
void Staging::face_knights() {
    Instance* const knights = find(kKnights);
    if (!knights) return;
    const Tones& tones = kTones[kStoneKnights];
    const Phase now = boss_.phase;
    const float high = static_cast<float>(read(knights, "z")), rages = boss_.rages.soft(), time = static_cast<float>(time_ % 100000);
    const bool lands = now >= kFights && now <= kRages && boss_.high > 0 && high <= 0;
    boss_.high = high;
    int number = 0;
    world_.lists.each(objects_[kKnight], [&](Instance& knight) {
        const float age = now == kWaits ? 0 : now == kWakes ? static_cast<float>(boss_.age) : 1000, turn = 10.0f * static_cast<float>(number);
        const float glows = softly(part_of(age, turn, turn + 16)), opens = 1.1f * glows * (1 - part_of(age, turn + 16, turn + 50));
        const float flares = opens + mix(0.80f, 1.35f, rages) + 0.06f * std::sin(time * 0.07f + static_cast<float>(number));
        number++;
        if (glows > 0) {
            const Colour colour = mix(tones.eyes, tones.fury, rages) * (glows * flares);
            for (const float aside : {-3.5f, 2.5f}) add_eye(knight, static_cast<float>(knight.x) + aside, static_cast<float>(knight.y) - 16.5f, 9, colour);
        }
        if (lands) stomp({static_cast<float>(knight.x), static_cast<float>(read(&knight, "y_base", knight.y)), place_of(knight).z}, now == kRages ? 1.0f : 0.55f);
    });
    if (now == kWakes && time_ % 4 == 0) add_debris(boss_.at, 84, 50);
    if (lands && now == kRages) {
        for (int i = 0; i < 7; i++) add_debris(boss_.at, 90, 60);
    }
}

// Something of it glows at this place of the flat picture.
void Staging::add_eye(const Instance& of, float x, float y, float wide, const Colour& colour) {
    Glow eye{Glow::kSpark, {x, static_cast<float>(of.y), 0}, wide, 1, colour};
    eye.over = static_cast<float>(of.y) - y;
    eye.on = of.id;
    stage_.glows.push_back(eye);
}

// --- The three worms in the sand -------------------------------------------------------------------------------------

Staging::Phase Staging::look_at_worms(Instance& worms) {
    constexpr int kSoon = 64;  // pictures before the first one comes
    boss_.kind = kSandWorms;
    if (boss_.phase == kNoBoss) boss_.at = {static_cast<float>(read(&worms, "RoomX")) + 128, static_cast<float>(read(&worms, "RoomY")) + 118, 0};
    const int left = static_cast<int>(read(&worms, "BossCount", 3));
    Instance* const head = find(kWorm);
    if (head) boss_.at = {static_cast<float>(head->x), static_cast<float>(read(head, "y_base", head->y)), 0};
    if (left <= 0) return kBreaks;
    if (head || (boss_.phase >= kFights && boss_.phase <= kRages)) return left == 1 ? kRages : kFights;
    int next = 1000;
    for (int worm = 0; worm < 3; worm++) {
        if (worms.alarm[worm] >= 0) next = std::min(next, worms.alarm[worm]);
    }
    return next < kSoon || find(kHeap) || find(kHighHeap) ? kWakes : kWaits;
}

// Nothing is to be seen but a ray of the sun on empty sand. Then it begins to trickle from the vault, and where they come, the sand boils.
void Staging::face_worms() {
    if (!find(kWorms)) return;
    const Tones& tones = kTones[kSandWorms];
    if (boss_.phase == kWaits || boss_.phase == kWakes) {
        const int threads = boss_.phase == kWaits ? 1 : kThreads;
        for (int i = 0; i < threads; i++) {
            Place& thread = boss_.threads[i];
            if (boss_.age % 44 == 1 + i * 9) {
                // The first one comes over the edge of the hole through which the light falls.
                const float turn = sparks_.between(0, kRound);
                thread = i == 0 ? Place{boss_.first.x + std::cos(turn) * 50, boss_.first.y + std::sin(turn) * 50, 0}
                                : Place{sparks_.around(boss_.at.x, 92), sparks_.around(boss_.at.y, 62), 0};
            }
            if (thread.x > 0 && time_ % 2 == 0) pour_sand(thread);
        }
    }
    for (const Actor heap : {kHeap, kHighHeap}) {
        const bool soon = heap == kHighHeap;
        world_.lists.each(objects_[heap], [&](Instance& at) {
            throw_sand(place_of(at), soon ? 4 : 2, soon ? 9.0f : 6.0f, soon ? 1.25f : 0.8f);
            if (time_ % (soon ? 5 : 9) == 0) add_dust_of(place_of(at), 0.35f);
        });
    }
    // One breaks through the ground here, or goes back into it.
    world_.lists.each(objects_[kSplash], [&](Instance& hole) {
        if (std::find(holes_.begin(), holes_.end(), hole.id) != holes_.end()) {
            throw_sand(place_of(hole), 1, 9, 1.3f);
            return;
        }
        holes_.push_back(hole.id);
        throw_sand(place_of(hole), 60, 10, 2.6f);
        stomp(place_of(hole), 0.9f);
    });
    constexpr size_t kKnown = 12;
    if (holes_.size() > kKnown) holes_.erase(holes_.begin());
    const float rages = boss_.rages.soft();
    world_.lists.each(objects_[kWorm], [&](Instance& head) {
        const Colour colour = mix(tones.eyes * 0.42f, tones.fury * 0.95f, rages);
        add_eye(head, static_cast<float>(head.x), static_cast<float>(head.y), mix(12, 20, rages), colour);
    });
}

// A grain of the thread of sand that falls from the vault here.
void Staging::pour_sand(const Place& at) {
    const Colour& sand = kTones[kSandWorms].stone;
    constexpr float kFrom = 124, kWeight = 0.07f, kFast = 0.8f;
    Particle grain;
    grain.shape = Particle::kStreak;
    grain.x = sparks_.around(at.x, 0.7f);
    grain.y = sparks_.around(at.y, 0.4f);
    grain.z = at.z + kFrom;
    grain.up = -kFast;
    grain.weight = kWeight;
    grain.size = sparks_.between(0.25f, 0.55f);
    grain.life = static_cast<int>((std::sqrt(kFast * kFast + 2 * kWeight * kFrom) - kFast) / kWeight);  // to the floor
    grain.opens = 6;
    grain.fades = 0.05f;
    grain.strength = 0.8f;
    grain.colour = grain.last = sand * sparks_.between(0.95f, 1.35f);
    sparks_.add(grain, 0.5f);
    if (time_ % 4 == 0) throw_sand(at, 1, 2, 0.5f);
    if (time_ % 16 == 0) add_dust_of(at, 0.25f);
}

// Sand flies up from this place and falls back around it.
void Staging::throw_sand(const Place& at, int count, float wide, float high) {
    const Colour& sand = kTones[kSandWorms].stone;
    for (int i = 0; i < count; i++) {
        const float turn = sparks_.between(0, kRound), far = std::sqrt(sparks_.chance());
        Particle grain;
        grain.shape = i % 5 == 4 ? Particle::kStone : Particle::kGrain;
        grain.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        grain.x = at.x + std::cos(turn) * wide * far;
        grain.y = at.y + std::sin(turn) * wide * 0.5f * far;
        grain.z = at.z + 1;
        grain.across = std::cos(turn) * far * high * 0.5f;
        grain.down = std::sin(turn) * far * high * 0.32f;
        grain.up = high * sparks_.between(0.55f, 1.1f);
        grain.weight = 0.085f;
        grain.bounce = 0.16f;
        grain.size = grain.shape == Particle::kStone ? sparks_.between(0.6f, 1.2f) : sparks_.between(0.20f, 0.42f);
        grain.spin = sparks_.between(-0.2f, 0.2f);
        grain.life = static_cast<int>(sparks_.between(50, 96));
        grain.fades = 0.25f;
        grain.shades = 0.25f;
        grain.colour = grain.last = sand * sparks_.between(0.32f, 0.58f);  // as dark as the sand it falls on, or it looks like gold
        sparks_.add(grain, 0.5f);
    }
}

// Dust rises here, in the colour of this floor.
void Staging::add_dust_of(const Place& at, float much) {
    Particle puff;
    puff.shape = Particle::kPuff;
    puff.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    puff.x = sparks_.around(at.x, 7);
    puff.y = sparks_.around(at.y, 3);
    puff.z = at.z + 2;
    puff.across = sparks_.between(-0.25f, 0.25f);
    puff.up = sparks_.between(0.08f, 0.22f);
    puff.drag = 0.02f;
    puff.size = sparks_.between(1.6f, 2.8f);
    puff.grows = 0.04f;
    puff.life = static_cast<int>(sparks_.between(36, 64));
    puff.opens = 6;
    puff.fades = 0.8f;
    puff.strength = much;
    puff.colour = puff.last = kTones[boss_.kind].dust;
    sparks_.add(puff, 0.4f);
}

// --- The large worm --------------------------------------------------------------------------------------------------

Staging::Phase Staging::look_at_big_worm(Instance& worm) {
    constexpr int kSoon = 56;  // pictures before it wakes
    boss_.kind = kBigWormAlone;
    boss_.at = place_of(worm);
    const int does = static_cast<int>(read(&worm, "State"));
    if (does == kKilled) return kBreaks;
    if (does == kAsleep) return worm.alarm[0] > kSoon ? kWaits : kWakes;
    return read(&worm, "SpeedIndex") > 0.5 ? kRages : kFights;
}

// It sleeps in a pale light and breathes. Then its eyes begin to glow, and they are the only warm thing in the room.
void Staging::face_big_worm() {
    Instance* const worm = find(kBigWorm);
    if (!worm || boss_.phase == kBreaks) return;
    const Tones& tones = kTones[kBigWormAlone];
    const float rages = boss_.rages.soft(), time = static_cast<float>(time_ % 100000);
    const float opens = boss_.phase == kWaits ? 0 : boss_.phase == kWakes ? softly(part_of(static_cast<float>(boss_.age), 0, 30)) : 1;
    const float flares = 1 + 0.9f * (boss_.phase == kWakes ? 1 - part_of(static_cast<float>(boss_.age), 24, 56) : 0) + 0.07f * std::sin(time * 0.13f);
    const float looks = static_cast<float>(read(worm, "Dir", 270)), x = static_cast<float>(worm->x), y = static_cast<float>(worm->y);
    // Degrees to both sides, pixels from its middle, and so little light that one still sees how the eyes are drawn
    constexpr float kApart = 20, kFar = 16, kGlow = 0.42f;
    if (opens > 0) {
        for (const float side : {-kApart, kApart}) {
            const float turn = (looks + side) * kDegree;
            add_eye(*worm, x + std::cos(turn) * kFar, y - std::sin(turn) * kFar, 13, mix(tones.eyes, tones.fury, rages) * (kGlow * opens * flares));
        }
    }
    const Place at = place_of(*worm);
    // The light from above only draws its outline. A little of it comes back from the floor before it, and that stays with it in the fight, or
    // nobody would see it in the corners.
    // As long as it sleeps this light is pale yellow: in the cold light of the hole its shell would be grey, and in the game it is yellow in the dark.
    const float is_awake = boss_.awake.soft();
    const Colour before = mix(mix(Colour{1.00f, 0.94f, 0.62f}, tones.first, is_awake), tones.fury, 0.15f * rages);
    stage_.add(kWormLight, {at.x, at.y + 34, at.z}, 40, 118, before * mix(0.62f, 1.35f, is_awake));
    if (boss_.phase == kWaits) {
        constexpr int kBreath = 116;
        if (time_ % kBreath < 26 && time_ % 6 == 0) add_dust_of({at.x, at.y + 15, at.z}, 0.22f);
        return;
    }
    if (boss_.phase == kWakes) {
        if (time_ % 3 == 0) add_dust_of(at, 0.30f);
        if (time_ % 9 == 0) add_debris(at, 90, 60);
        return;
    }
    // It skitters over the stones, and where it hits a wall, they feel it.
    float bends = std::fabs(looks - boss_.high);
    if (bends > 180) bends = 360 - bends;
    boss_.high = looks;
    if (time_ % (rages > 0.5f ? 4 : 7) == 0) add_dust_of({at.x, at.y + 6, at.z}, 0.26f);
    constexpr float kBump = 24;
    if (bends > kBump && boss_.age > 2) {
        const float turn = looks * kDegree;
        stomp({at.x - std::cos(turn) * 12, at.y + std::sin(turn) * 9, at.z}, 0.5f);
        for (int i = 0; i < 2; i++) add_debris({at.x - std::cos(turn) * 16, at.y + std::sin(turn) * 12, at.z}, 14, 8);
    }
}

// --- The wizard ------------------------------------------------------------------------------------------------------

Staging::Phase Staging::look_at_wizard(Instance& wizard) {
    boss_.kind = kLastWizard;
    boss_.at = place_of(wizard);
    if (find(kEnd)) return kNoBoss;
    if (static_cast<int>(read(&wizard, "State")) == kKilled) return kBreaks;
    if (read(&wizard, "Intro") > 0.5) return read(&wizard, "TakeItems_ShowBag") > 0.5 ? kWakes : kWaits;
    return read(&wizard, "GravityBall") > 0.5 ? kRages : kFights;
}

// He waits in a light of his own. He takes everything from the hero, and all light goes to his hands. In the fight he comes and goes, and what he
// is about to do draws the light out of the room. The most of it takes the ball that wants to swallow the hero.
void Staging::face_wizard() {
    Instance* const wizard = find(kWizard);
    if (!wizard || boss_.phase == kNoBoss) return;
    const Phase now = boss_.phase;
    const int does = static_cast<int>(read(wizard, "State"));
    const Place at = place_of(*wizard);
    const float time = static_cast<float>(time_ % 100000), x = static_cast<float>(wizard->x), y = static_cast<float>(wizard->y);
    // He is gone, or back: rings run together or apart where he stands.
    const bool is_away = now >= kFights && (does == kAsleep || does == kIdle);
    if (now >= kFights && is_away != boss_.is_away) add_rings(at, is_away, kHis);
    boss_.is_away = is_away;
    boss_.gathers.go(now == kWakes || (now >= kFights && does == kCharging) || now == kRages, 26, 16);
    boss_.shows.go(!is_away && now != kBreaks, 20, 12);
    const float gathers = boss_.gathers.soft(), shows = boss_.shows.soft();
    stage_.light = both(stage_.light, mix(kWhite, {0.80f, 0.81f, 0.88f}, gathers));
    stage_.lamps *= 1 - 0.25f * gathers;
    // It comes from before him, or he would be the darkest in his own hall, and is pale enough to leave his cloak green.
    const Colour of_hands = mix(kWhite, kHis, 0.15f) * ((0.85f + 0.45f * gathers) * shows);
    if (shows > 0) stage_.add(kHands, {at.x, at.y + 24, at.z}, 44, 84, of_hands, 0.06f, Stage::kShadesOfThings);
    if (now == kWakes) {
        dissolve(0.8f * gathers, kHis);
        stage_.edges.whirls = 0.5f * gathers;
        if (time_ % 2 == 0) draw_in({x, at.y, at.z}, 20, 120);
        for (const float aside : {-12.0f, 12.0f}) add_eye(*wizard, x + aside, y - 24, 15, kHis * (gathers * (0.8f + 0.2f * std::sin(time * 0.5f + aside))));
    }
    if (now == kRages) {
        // The ball hangs over the hall behind him, and everything that lies loose flies to it.
        const Place well{x, at.y - 46, at.z};
        dissolve(0.85f * gathers, kWell);
        stage_.edges.whirls = 0.9f * gathers;
        draw_in(well, 14, 170);
        stage_.add(kWellLight, {well.x, well.y + 10, well.z}, 20, 110, kWell * (1.1f * gathers), 0.16f, Stage::kShadesOfThings);
    }
    if (now == kBreaks && time_ % 5 == 0) add_mote(sparks_.around(at.x, 20), sparks_.around(at.y, 12), at.z + sparks_.between(4, 40), kHis);
}

// Light that is drawn to a place from all around it.
void Staging::draw_in(const Place& to, float over, float far) {
    constexpr float kTakes = 40;  // steps until it is there
    const float turn = sparks_.between(0, kRound), away = far * sparks_.between(0.45f, 1);
    Particle mote;
    mote.shape = Particle::kStreak;
    mote.light = Particle::kShines;
    mote.depth.level = kLevelHighest;
    mote.x = to.x + std::cos(turn) * away;
    mote.y = to.y + std::sin(turn) * away * 0.7f;
    mote.z = to.z + sparks_.between(1, 10);
    // It begins slowly and falls in at the end.
    mote.across = (to.x - mote.x) / kTakes * 0.45f;
    mote.down = (to.y - mote.y) / kTakes * 0.45f;
    mote.up = (to.z + over - mote.z) / kTakes * 0.45f;
    mote.drag = -0.036f;
    mote.life = static_cast<int>(kTakes);
    mote.size = sparks_.between(0.4f, 0.9f);
    mote.opens = 10;
    mote.fades = 0.15f;
    mote.strength = 0.8f;
    mote.colour = mix(kHis, kWhite, 0.3f);
    mote.last = kWhite;
    sparks_.add(mote, 0.6f);
}

void Staging::add_rings(const Place& at, bool runs_in, const Colour& colour) {
    for (int i = 0; i < 2; i++) {
        Particle ring;
        ring.shape = Particle::kRing;
        ring.light = Particle::kShines;
        ring.x = at.x;
        ring.y = at.y - 2;
        ring.z = at.z + 0.5f;
        ring.size = runs_in ? 34.0f - 8 * static_cast<float>(i) : 6;
        ring.grows = runs_in ? -1.05f : 1.4f - 0.4f * static_cast<float>(i);
        ring.life = 26;
        ring.opens = 4;
        ring.fades = 0.7f;
        ring.strength = 0.6f;
        ring.colour = ring.last = colour;
        sparks_.add(ring);
    }
    for (int i = 0; i < 12; i++) {
        const float turn = kRound * (static_cast<float>(i) + sparks_.chance()) / 12;
        Particle mote;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.x = at.x + std::cos(turn) * (runs_in ? 20.0f : 6.0f);
        mote.y = at.y + std::sin(turn) * (runs_in ? 12.0f : 4.0f);
        mote.z = at.z + sparks_.between(2, 26);
        const float goes = runs_in ? -0.7f : 0.9f;
        mote.across = std::cos(turn) * goes;
        mote.down = std::sin(turn) * goes * 0.6f;
        mote.up = sparks_.between(0.1f, 0.5f);
        mote.drag = runs_in ? 0 : 0.05f;
        mote.size = sparks_.between(0.9f, 1.8f);
        mote.life = static_cast<int>(sparks_.between(20, 34));
        mote.opens = 3;
        mote.colour = mix(colour, kWhite, 0.4f);
        mote.last = colour;
        sparks_.add(mote, 0.6f);
    }
}

}  // namespace beyond
