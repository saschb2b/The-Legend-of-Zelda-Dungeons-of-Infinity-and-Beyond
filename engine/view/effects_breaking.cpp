// Bombs, and everything that bursts, breaks or falls apart.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/flora.h"
#include "view/pots.h"
#include "view/read.h"
#include "view/season_leaves.h"
#include "view/skull_shards.h"
#include "view/stage.h"
#include "view/tossing.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr Colour kFireColour{1.25f, 0.56f, 0.13f}, kSpark{1.25f, 0.95f, 0.42f}, kFlash{1.25f, 1.12f, 0.80f};
constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr double kAboveIt = 8;  // So many rows above a pot the game shows how it breaks.
constexpr Colour kSmoke{0.58f, 0.55f, 0.58f}, kLitSmoke{0.86f, 0.50f, 0.30f}, kStoneDust{0.72f, 0.66f, 0.60f}, kStone{0.50f, 0.47f, 0.44f};

// One of the four colours of such a plant as it grows in an area.
enum { kShady, kSunny, kTip, kHeart };
Colour colour_of(const Flora& flora, PlantColours plant, int which) {
    const float* colour = kPlantPalette[plant * kColoursOfPlant + which];
    for (const Flora::Tint& tint : flora.tints) {
        if (tint.width > 0 && tint.colours == plant) colour = tint.shades[which];
    }
    return {colour[0], colour[1], colour[2]};
}
float half_width_of(const Flora& flora, PlantColours plant) {
    for (const Flora::Tint& tint : flora.tints) {
        if (tint.width > 0 && tint.colours == plant) return tint.width;
    }
    return kPlantWidths[plant];
}
}  // namespace

// The fuse spits sparks as soon as it burns.
bool Effects::watch_bomb(Sight& sight) {
    const bool burns = sight.instance->image_speed > 0;
    if (!burns) return true;
    light_around(sight, on(sight, sight.instance->x + 4, sight.instance->y - 13), 36, kSpark * 0.20f);
    for (int i = 0; i < passed_; i++) {
        Particle spark = on(sight, sight.instance->x + 4, sight.instance->y - 13);
        spark.depth.row = 2;
        add_sparks(spark, 1, 0.75f, kSpark);
        if (chance() < 0.18f) {
            Particle puff = spark;
            puff.shape = Particle::kPuff;
            puff.seed = static_cast<uint8_t>(between(0, 63));
            puff.up = 0.30f;
            puff.across = around(0, 0.08f);
            puff.size = 1.4f;
            puff.grows = 0.05f;
            puff.wind = 0.4f;
            puff.life = 26;
            puff.fades = 0.8f;
            puff.strength = 0.42f;
            puff.colour = puff.last = cloud_there(puff, kSmoke, Matter::kStone);
            add(puff);
        }
    }
    if (now(sight, 3)) add_glint(on(sight, sight.instance->x + 4, sight.instance->y - 13), between(2.5f, 4), 4, kSpark);
    return true;
}

// The fire, as the game draws it: one round puff, then others around it, and at last many small ones.
void Effects::burst_open(const Particle& middle) {
    constexpr int kAround = 5, kFirst = 9, kNext = 12, kLast = 20;  // steps
    constexpr float kFar = 13, kDrag = 0.16f;
    Particle fire = middle;
    fire.depth.row += 6;  // in front of its smoke
    fire.up = 0.12f;
    add_puff(fire, 8.5f, 18, kFireColour, kFirst);
    const float begin = between(0, kRound);
    const auto fly = [&](float way, float from, float far) {
        Particle one = fire;
        one.x += std::cos(way) * from;
        one.y += std::sin(way) * from * 0.85f;
        one.across = std::cos(way) * (far - from) * kDrag;
        one.down = std::sin(way) * (far - from) * kDrag * 0.85f;
        one.drag = kDrag;
        return one;
    };
    for (int i = 0; i < kAround; i++) {
        const float way = begin + kRound * (static_cast<float>(i) + around(0, 0.12f)) / kAround;
        add_puff(fly(way, 6, kFar), between(7.6f, 9.0f), static_cast<int>(between(15, 19)), kFireColour, kNext + i % 3 * 2);
    }
    for (int i = many(16); i > 0; i--) {
        const float far = between(5, 17);
        add_puff(fly(between(0, kRound), far, far + 5), between(1.8f, 3.6f), static_cast<int>(between(9, 15)), kFireColour, kLast + static_cast<int>(between(0, 5)));
    }
}

// Its smoke is lit by the fire, then it rises alone, with the dust of the floor in it.
void Effects::smoke_over(const Particle& middle, float size) {
    constexpr float kInFront = 4;  // of what stands beside the bomb, or it would vanish behind that and come out again
    constexpr float kBegins = 14;  // steps
    const Colour smoke = mix(cloud_there(middle, kSmoke, Matter::kStone), dust_of(middle), 0.45f);
    const int count = many(10);
    for (int i = 0; i < count; i++) {
        const bool is_soot = i % 3 == 0;
        const float way = kRound * (static_cast<float>(i) + chance()) / static_cast<float>(count), far = between(4, 15) * size;
        Particle puff = middle;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.x += std::cos(way) * far;
        puff.y += std::sin(way) * far * 0.7f;
        puff.depth.row += middle.y - puff.y + kInFront;
        puff.across = std::cos(way) * 0.16f;
        puff.down = std::sin(way) * 0.08f;
        puff.up = is_soot ? between(0.28f, 0.55f) : between(0.42f, 0.85f);
        puff.drag = 0.012f;
        puff.wind = 0.9f;
        puff.age = -static_cast<int>(kBegins + between(0, 10));
        puff.size = between(5, 8) * size;
        puff.grows = 0.055f;
        puff.life = static_cast<int>(between(50, 90));
        puff.opens = 8;
        puff.fades = 0.72f;
        puff.strength = 0.52f;
        puff.colour = kLitSmoke;
        puff.last = smoke * (is_soot ? 0.60f : 1.10f);
        puff.cools = 0.30f;
        add(puff);
    }
}

// Dust runs out of the joints of the walls that are near.
void Effects::trickle_from_walls(const Particle& floor) {
    constexpr double kNear = 90;
    for (int i = many(16); i > 0; i--) {
        const double x = floor.x + around(0, 52), behind = wall_behind(x, floor.y, floor.depth.low, kNear);
        if (behind >= kNear) continue;
        Particle grain = floor;
        grain.x = static_cast<float>(x);
        grain.y -= static_cast<float>(behind - 4);
        grain.z += between(16, 30);
        grain.up = -0.1f;
        grain.weight = 0.035f;
        grain.drag = 0.03f;
        grain.across = around(0, 0.05f);
        grain.bounce = 0;
        grain.size = between(0.3f, 0.6f);
        grain.age = -static_cast<int>(6 + behind * 0.12 + between(0, 46));
        grain.life = static_cast<int>(between(46, 70));
        grain.colour = grain.last = crumbs_of(grain) * between(0.7f, 1.0f);
        add(grain, 0.7f);
    }
}

// `size` is 1 for a bomb, whose ring on the floor ends where it hurts the player. First a ball, then it bursts with four long flares, the ring
// runs over the floor, and out of its middle comes the fire.
void Effects::explode(const Sight& sight, double y) {
    constexpr float kHurts = 24;
    const Particle middle = at(sight, sight.instance->x, y, 6);
    blast_ = steps_;
    blast_depth_ = middle.depth;
    blast_at_ = {static_cast<double>(middle.x), static_cast<double>(middle.y), 0};
    Particle floor = middle;
    floor.z -= 6;
    const bool on_water = is_water(floor.x, floor.y);  // which already throws all of its light back
    Particle light = middle;
    light.depth.row += 8;
    Particle ball = sign_of(Particle::kOrb, light, 6.0f, 5, kFireColour);
    ball.grows = 0.3f;
    ball.fades = 0;
    add(ball, kTells);
    add_burst(light, 18, 6, kFireColour, 1, 3);
    // Where it was a thin ring opens, and breaks into four.
    for (const int parts : {0, 4}) {
        constexpr int kOpens = 5;  // steps
        Particle hoop = sign_of(Particle::kHoop, light, (parts > 0 ? 17.0f : 12.5f), kOpens, kFireColour, parts > 0 ? 8 + kOpens : 8);
        hoop.seed = static_cast<uint8_t>(parts);
        hoop.torn = 1;
        hoop.grows = 0.9f;
        add(hoop, kTells);
    }
    add_bolts(light, 8, 15, 3.8f, 11, {1.25f, 0.46f, 0.08f}, 7);  // four small flames fly out with it
    add_flash(middle, 25, 8, kFlash, on_water ? 0.30f : 0.6f);
    add_flash(middle, 50, 26, {1.0f, 0.45f, 0.14f}, on_water ? 0.12f : 0.32f);
    floor.age = -5;
    add_ring(floor, kHurts, 12, {1.25f, 0.62f, 0.24f}, 0.7f);
    floor.age = 0;
    burst_open(middle);
    smoke_over(middle, 1);
    add_sparks(middle, 12, 2.9f, kSpark);
    add_cold_sparks(middle, 8, 5.4f);
    if (on_water) {
        splash(floor, 17);
    } else {
        stir_up(floor, 14, 27, 3.2f, 0.50f);
        Particle under_it = middle;
        under_it.depth.row -= 16;
        const size_t first = next_number();
        add_chips(under_it, 10, 1.7f, 3.6f, 1.9f, colour_of_walls(middle));
        let_stay(first, 4, GroundMark::kChip);
    }
    tell(Happening::kBlast, floor, 19);
    trickle_from_walls(floor);
    Stir blast;
    blast.kind = Stir::kBlows;
    blast.x = floor.x;
    blast.y = floor.y;
    blast.far = 50;
    blast.strength = 1.8f;
    blast.lasts = 6;
    stirs_.push_back(blast);
}

bool Effects::watch_explosion(Sight& sight) {
    if (sight.age == 0) explode(sight, sight.instance->y + 4);
    return false;
}

// The great one, in which the great enemies end, is another: a white ball opens into a ring, and stars fly out of that.
bool Effects::watch_large_explosion(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kPicture = 4, kStars = 16;  // steps
    constexpr float kBegins = 9, kBall = 12.5f, kRing = 17, kFast = 0.24f;
    constexpr Colour kHot{1.25f, 0.76f, 0.12f}, kPale{1.25f, 0.96f, 0.30f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 10;
    add(sign_of(Particle::kOrb, middle, 7, kPicture + 1, kFireColour), kTells);
    Particle ball = sign_of(Particle::kOrb, middle, kBegins, kPicture + 1, kHot, kPicture);
    ball.grows = (kBall - kBegins) / kPicture;
    ball.fades = 0;
    add(ball, kTells);
    Particle ring = sign_of(Particle::kHoop, middle, kRing - 1.5f, kPicture + 1, kHot, 2 * kPicture);
    ring.torn = -1;  // it stays as wide as it is
    ring.grows = 0.3f;
    ring.fades = 0;
    add(ring, kTells);
    Particle last = sign_of(Particle::kHoop, middle, kRing - 1.5f, kPicture + 4, kHot, 3 * kPicture - 1);
    last.torn = 0.8f;
    last.grows = 0.1f;
    last.fades = 1;
    add(last, kTells);
    add_flash(middle, 34, 22, {1.0f, 0.45f, 0.14f}, 0.34f);
    add_sparks(middle, 9, 2.6f, kSpark);
    for (int i = 0; i < kStars; i++) {
        const bool is_outside = i % 2 != 0;
        const float way = kRound * (static_cast<float>(i) + around(0, 0.25f)) / kStars, far = is_outside ? 14.0f : 8.0f;
        Particle star = middle;
        star.x += std::cos(way) * far;
        star.z += std::sin(way) * far * kUpright;
        star.across = std::cos(way) * kFast;
        star.up = std::sin(way) * kFast * kUpright;
        add_star(star, is_outside ? 3.8f : 3.0f, static_cast<int>(between(15, 23)), kPale, 0.15f, 3 * kPicture + i % 3);
    }
    return false;
}

// This one goes on hurting for half a second, and so long it burns: a white star becomes one ball, that three, and they fall apart.
bool Effects::watch_small_explosion(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kPicture = 6;  // steps
    constexpr float kBall = 8.5f, kThree[][2] = {{-9.5f, 0}, {1, -9}, {8.5f, 6}};
    constexpr Colour kWhite{1.25f, 1.14f, 0.86f};
    const Particle floor = at(sight, sight.instance->x, sight.instance->y + 4);
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 8;
    add_burst(middle, 8.5f, kPicture + 1, kWhite, 0.5f);
    add_orb(middle, 2.8f, kPicture + 1, kFireColour);
    add_puff(middle, kBall * 1.2f, kPicture + 3, kFireColour, kPicture, 0.3f);
    for (const auto& [across, down] : kThree) {
        Particle ball = middle;
        ball.x += across;
        ball.z -= down * kUpright;
        ball.across = across * 0.02f;
        ball.up = 0.06f - down * 0.02f;
        add_puff(ball, kBall, 3 * kPicture + 2, kFireColour, 2 * kPicture + 1);
    }
    add_flash(middle, 11, 8, kFlash, 0.45f);
    add_flash(middle, 24, 30, {1.0f, 0.45f, 0.14f}, 0.24f);
    add_sparks(middle, 6, 1.5f, kSpark);
    smoke_over(middle, 0.45f);
    if (is_water(floor.x, floor.y)) {
        splash(floor, 8);
    } else {
        stir_up(floor, 7, 13, 1.6f, 0.40f);
    }
    tell(Happening::kBlast, floor, 10, 0.75f);
    return false;
}

// --- Hidden doors ----------------------------------------------------------------------------------------------------

void Effects::open_walls() {
    constexpr int64_t kSoon = 60;
    for (const Door& door : rooms_.doors()) {
        const auto found = std::find(hidden_.begin(), hidden_.end(), door.id);
        if (door.secret == (found != hidden_.end())) continue;
        if (door.secret) {
            hidden_.push_back(door.id);
        } else {
            hidden_.erase(found);
            if (blast_ > 0 && steps_ - blast_ < kSoon) crumble(door);
        }
    }
}

// The stones that closed it tumble into the room, and dust rolls after them.
void Effects::crumble(const Door& door) {
    constexpr double kLeft = 8, kWide = 16, kTop = 8, kDeep = 14;  // of the opening in its frame
    constexpr int kBlocks = 5;
    WallFrame frame;
    if (!rooms_.find_frame(door, frame)) return;
    const WallFrame::Place out = frame.way(0, 0, 1), along = frame.way(1, 0, 0);
    // One that comes out of the opening with such a speed.
    const auto from_there = [&](float speed) {
        const WallFrame::Place place = frame.at(kLeft + kWide * static_cast<double>(chance()), kTop + kDeep * static_cast<double>(chance()), 2);
        const float forward = speed * between(0.15f, 1), aside = around(0, 0.45f) * speed;
        Particle one;
        one.depth = blast_depth_;
        one.x = static_cast<float>(place.x);
        one.y = static_cast<float>(place.y);
        one.z = static_cast<float>(place.z);
        one.across = static_cast<float>(out.x) * forward + static_cast<float>(along.x) * aside;
        one.down = static_cast<float>(out.y) * forward + static_cast<float>(along.y) * aside;
        one.age = -static_cast<int>(between(0, 7));
        return one;
    };
    const Particle there = from_there(0);
    const Colour wall = colour_of_walls(there), dust = wall * 0.4f + cloud_there(there, kStoneDust, Matter::kStone) * 0.65f;
    const size_t first = next_number();
    for (int i = many(44); i > 0; i--) {
        Particle stone = from_there(1.7f);
        const bool is_block = i <= kBlocks;  // it breaks along its joints
        stone.size = is_block ? between(4.4f, 5.6f) : i % 4 == 0 ? between(2.4f, 4.2f) : between(0.5f, 2.2f);
        stone.shape = stone.size > 0.6f ? Particle::kStone : Particle::kGrain;
        stone.seed = static_cast<uint8_t>(is_block ? between(Particle::kBlock, 63) : between(0, Particle::kBlock));
        stone.up = between(-0.2f, 1.9f);
        stone.weight = 0.19f;
        stone.bounce = 0.36f;
        stone.turn = between(0, kRound);
        stone.spin = around(0, is_block ? 0.09f : 0.25f);
        stone.life = static_cast<int>(is_block ? between(120, 210) : between(180, 420));
        stone.fades = 0.15f;
        stone.shades = 0.45f;
        stone.colour = stone.last = wall * between(0.7f, 1.2f);
        add(stone);
    }
    let_stay(first, 12, GroundMark::kChip);
    for (int i = 0; i < 3; i++) add_cold_sparks(from_there(0.5f), 7, 4.4f);
    for (int i = many(16); i > 0; i--) {
        Particle puff = from_there(1.6f);
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.up = between(0, 0.35f);
        puff.drag = 0.055f;
        puff.wind = 0.5f;
        puff.size = between(3.5f, 6.0f);
        puff.grows = 0.05f;
        puff.life = static_cast<int>(between(45, 90));
        puff.opens = 4;
        puff.fades = 0.85f;
        puff.strength = 0.55f;
        puff.colour = puff.last = dust;
        add(puff);
    }
}

// --- What breaks -----------------------------------------------------------------------------------------------------

// What a snow globe leaves apart from its glass: a small white cloud, and flakes that whirl about in it and take their time.
void Effects::let_snow(const Particle& middle, const Particle& foot) {
    constexpr Colour kSnow{0.88f, 0.94f, 1.05f};
    add_dust(foot, 5, 8, 2.0f, kSnow, 0.36f);
    for (int i = many(24); i > 0; i--) {
        Particle flake = middle;
        const float way = between(0, kRound), fast = between(0.15f, 0.70f);
        flake.shape = Particle::kGrain;
        flake.z += between(-2, 4);
        flake.across = std::cos(way) * fast;
        flake.down = std::sin(way) * fast * 0.7f;
        flake.up = between(0.5f, 1.5f);
        flake.weight = 0.035f;
        flake.drag = 0.05f;
        flake.sways = 0.12f;
        flake.size = between(0.26f, 0.60f);
        flake.life = static_cast<int>(between(60, 120));
        flake.fades = 0.4f;
        flake.colour = flake.last = kSnow * between(0.85f, 1.1f);
        add(flake, 0.8f);
    }
}

// What was in a pumpkin (pumpkins.h) apart from its flesh: its seeds, and a candle that goes out.
void Effects::spill_seeds(const Particle& middle) {
    constexpr Colour kSeed{0.90f, 0.82f, 0.60f}, kEmber{1.0f, 0.55f, 0.16f}, kCold{0.34f, 0.10f, 0.05f}, kOfCandle{0.46f, 0.44f, 0.44f};
    const Colour seeds = as_there(middle, kSeed, Matter::kClay);
    for (int i = many(16); i > 0; i--) {
        Particle seed = piece_of(middle, between(0, kRound), 5);
        const bool glows = i % 6 == 0;
        seed.shape = Particle::kGrain;
        seed.size = glows ? 0.42f : between(0.46f, 0.66f);
        seed.colour = glows ? kEmber : seeds * between(0.85f, 1.1f);
        seed.last = glows ? kCold : seed.colour;
        if (glows) seed.light = Particle::kBurns, seed.life = static_cast<int>(between(22, 36)), seed.weight = 0.09f;
        add(seed, 0.8f);
    }
    Particle smoke = middle;
    smoke.shape = Particle::kPuff;
    smoke.size = 1.6f;
    smoke.grows = 0.05f;
    smoke.up = 0.32f;
    smoke.drag = 0.02f;
    smoke.life = 46;
    smoke.fades = 0.75f;
    smoke.strength = 0.26f;
    smoke.colour = smoke.last = as_there(middle, kOfCandle, Matter::kStone);
    add(smoke, 0.5f);
}

// How the pieces go on of what breaks there: the way in which it flew, or away from the player if he stands beside it.
void Effects::push(Particle& middle, double x, double y) const {
    constexpr double kKept = 0.3, kStruck = 0.4, kReach = 34;
    Vector way = tossing_ ? tossing_->flight_at(x, y) * kKept : Vector{};
    const Instance* const link = world_.first(link_);
    if (way.x == 0 && way.y == 0 && link) {
        const Vector from{x - link->x, y - link->y, 0};
        if (length(from) < kReach) way = unit(from) * kStruck;
    }
    middle.across = static_cast<float>(way.x);
    middle.down = static_cast<float>(way.y);
}

// What the floor, a wall, a bomb or a blade does to a pot. `slants` is how much nearer to the eye it comes for each pixel that it falls (Tossing::Last).
PotBlow Effects::blow_on(const Vector& at, const Tossing::Last* last, const Vector& slants) const {
    constexpr int64_t kSoon = 14;  // steps after a blast
    constexpr double kBlast = 46, kMoves = 0.4, kBefore = 8, kLands = 3;
    PotBlow blow;
    const Instance* const link = world_.first(link_);
    const auto away_from = [&](const Vector& from) {
        const Vector way{at.x - from.x, at.y - from.y, 0};
        return length(way) > kMoves ? unit(way) : Vector{0, 1, 0};
    };
    if (link) blow.way = away_from({link->x, link->y, 0});
    if (last && (last->flies || last->borne)) {
        const double falls = std::max(-last->went.z, 0.0);
        blow.went = last->went - slants * (last->above > 0 ? falls : 0);
        blow.axis = last->axis;
        blow.whirls = last->whirls;
        const Vector level{blow.went.x, blow.went.y, 0};
        if (length(level) > kMoves) blow.way = unit(level);
        // Something stands before it, or it was still high over the floor when it met somebody.
        const Vector before = at + blow.way * kBefore;
        const bool meets = rooms_.is_wall(at.x, at.y) || rooms_.is_wall(before.x, before.y) || last->above - falls * 2 > kLands;
        blow.kind = last->flies && meets ? PotBlow::kThrown : PotBlow::kDropped;
    } else if (blast_ > 0 && steps_ - blast_ <= kSoon && std::hypot(at.x - blast_at_.x, at.y - blast_at_.y) < kBlast) {
        blow.kind = PotBlow::kBlown;
        blow.way = away_from(blast_at_);
    }
    return blow;
}

// The blade takes it along. It may be seen after the pot in the same step.
void Effects::turn_blows() {
    constexpr double kNear = 26, kAlong = 0.55;
    for (BrokenPot& pot : broken_) {
        if (pot.blow.kind != PotBlow::kStruck) continue;
        for (const Happening& one : happened_) {
            const Vector way{static_cast<double>(one.across), static_cast<double>(one.down), 0}, from{pot.foot.x - static_cast<double>(one.x), pot.foot.y - static_cast<double>(one.y), 0};
            if (one.kind == Happening::kStroke && length(way) > 0.1 && length(from) < kNear) pot.blow.way = unit(pot.blow.way + unit(way) * kAlong);
        }
    }
}

// This thing as somebody saw it last, or nothing if it was none of these
const Tossing::Last* Effects::seen_before(const Sight& sight, Breaks what) const {
    const Instance& self = *sight.instance;
    const Tossing::Last* const last = tossing_ ? tossing_->last_at(self.x, self.y + kAboveIt, [&](int instance) { return !world_.find(instance); }) : nullptr;
    return last && last->breaks && last->what == what ? last : nullptr;
}

// It goes on from where one saw it last (broken_things.h).
void Effects::break_up(const Sight& sight, const Particle& foot, Breaks what) {
    const Instance& self = *sight.instance;
    const Tossing::Last* const last = seen_before(sight, what);
    const bool is_known = last != nullptr;
    BrokenPot& pot = broken_.emplace_back();
    pot.maker = self.id;
    pot.what = what;
    pot.which = is_known ? last->which : self.id;
    const Vector middle = turning_point(what, pot.which);
    pot.middle = middle.z;
    pot.slants = camera_.cosine() / camera_.sine();
    pot.back = Vector{static_cast<double>(camera_.ahead().x), static_cast<double>(camera_.ahead().y), 0} * -1;
    pot.form = is_known && what == Breaks::kClayPot ? last->pot : PotForm::of(rooms_.floor(), self.x, self.y + kAboveIt);
    if (is_known) {
        pot.foot = last->corner + last->nearer * -middle.y + Vector{middle.x, middle.y, 0};
        pot.turn = last->turn;
        pot.floor = last->on.z;
        pot.is_low = last->low;
        pot.leans = last->above * camera_.upright() * camera_.cosine();
        pot.order = last->order;
    } else {
        // Nobody has seen it before.
        pot.foot = Vector{static_cast<double>(foot.x), static_cast<double>(foot.y), static_cast<double>(foot.z)} + Vector{0, middle.y, 0};
        pot.floor = static_cast<double>(foot.z);
        pot.is_low = foot.depth.low;
        pot.order = static_cast<double>(foot.y);
    }
    pot.blow = blow_on(pot.foot, is_known ? last : nullptr, pot.back * pot.slants);
}

bool Effects::watch_pot(Sight& sight) {
    // Of sPotExplosion: what a bone leaves that hits something, and the pendant that brings the player back, the clay pot, and the golden skull.
    // On the 25th of December snow globes stand in place of the last two, and the first is theirs as well. In the last week of October these are pumpkins.
    constexpr Colour kWhite[] = {{0.80f, 0.80f, 0.82f}, {0.56f, 0.56f, 0.59f}, {0.68f, 0.67f, 0.66f}};
    constexpr Colour kGlass[] = {{0.90f, 0.96f, 1.02f}, {0.60f, 0.72f, 0.80f}, {0.76f, 0.88f, 0.96f}};
    constexpr Colour kLip{0.56f, 0.42f, 0.19f}, kRaw{0.60f, 0.42f, 0.32f};       // of a clay pot, and where that is broken
    constexpr Colour kGold{0.66f, 0.50f, 0.19f}, kBone{0.72f, 0.62f, 0.44f};  // and the same of the skull
    constexpr Colour kFlesh{0.88f, 0.64f, 0.31f}, kSkin{0.80f, 0.42f, 0.12f};  // and of a pumpkin
    if (sight.age > 0) return false;
    const double index = read(sight, known_.palette, 1);
    const bool is_white = index < 1, is_globe = is_white && is_christmas(), is_pumpkin = !is_white && rooms_.level().has_pumpkins();
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = std::max(static_cast<float>(sight.order - sight.row), 0.0f);
    const Particle foot = at(sight, sight.instance->x, sight.instance->y + 6);
    if (is_globe) {
        let_snow(middle, foot);
        middle.strength = 0.82f;  // one sees through its glass
    }
    push(middle, sight.x, sight.row);
    // A bone and the pendant show the same as a globe. Whether there was one is what somebody has seen before.
    if (is_globe && seen_before(sight, Breaks::kGlobe)) {
        break_up(sight, foot, Breaks::kGlobe);
        add_splinters(middle, 3, 8, as_there(middle, kGlass[0], Matter::kClay));
        return false;
    }
    if (!is_white) {
        const Breaks what = is_pumpkin ? Breaks::kPumpkin : index >= 2 ? Breaks::kSkull : Breaks::kClayPot;
        const Colour &raw = is_pumpkin ? kFlesh : index >= 2 ? kBone : kRaw, &skin = is_pumpkin ? kSkin : index >= 2 ? kGold : kLip;
        break_up(sight, foot, what);
        leave_crumbs(foot, std::clamp(middle.across * 2, -1.0f, 1.0f), std::clamp(middle.down * 2, -1.0f, 1.0f), as_there(middle, raw, Matter::kClay), as_there(middle, skin, Matter::kClay));
        if (is_pumpkin) spill_seeds(middle);
        return false;
    }
    const Colour(&drawn)[3] = is_globe ? kGlass : kWhite;
    const Colour colours[3] = {as_there(middle, drawn[0], Matter::kClay), as_there(middle, drawn[1], Matter::kClay), as_there(middle, drawn[2], Matter::kClay)};
    // The four large pieces that one knows from the game fly to the corners.
    constexpr int kLarge = 4;
    constexpr uint8_t kOneTone[kLarge] = {24, 27, 22, 30};
    for (int i = 0; i < kLarge; i++) {
        Particle piece = piece_of(middle, kRound * (static_cast<float>(i) + 0.5f) / kLarge, 8);
        piece.seed = kOneTone[i];
        piece.size = between(3.4f, 4.0f);
        piece.flips = around(0, 0.06f);
        piece.across = middle.across + (piece.across - middle.across) * 0.75f;
        piece.down = middle.down + (piece.down - middle.down) * 0.9f;
        piece.up = between(1.1f, 1.7f);
        piece.weight = 0.13f;
        piece.colour = piece.last = colours[i % 2];
        add(piece, kTells);
    }
    const size_t first = next_number();
    add_shards(middle, 5, 7, colours);
    let_stay(first, 3, GroundMark::kPlate);
    if (is_globe) add_splinters(middle, 3, 8, colours[0]);
    return false;  // The others were in the air, or snow is their dust.
}

// It falls apart into the leaves that it is made of, which are others in every area (flora.h).
bool Effects::watch_bush(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr double kFoot = 14, kMiddle = 5;   // so far below this effect the bush stood, and its middle from there
    constexpr float kWide = 7, kLeaf = 2.6f, kUsual = 2.0f;  // half the width of a leaf of the forest
    constexpr float kToned = 0.65f;             // so much of the area's tone all plants take on (plant_shaders.h)
    const Flora& flora = flora_of(rooms_.floor());
    const bool blooms = sight.instance->sprite == flowers_sprite_;
    const Tree& plant = blooms ? flora.flowers : flora.bush;
    constexpr int kTwigs = 11;  // every so many is one
    // In spring and in autumn it has other leaves. Nobody knows any more which bush this was, so there are some of all.
    const Season season = rooms_.level().season();
    const bool has_season = !blooms && (season.is(Season::kSpring) || season.is(Season::kAutumn));
    struct Bit {
        Colour colour;
        bool is_petal;
    };
    const auto in_season = [&](const Colour& usual, bool is_petal) {
        if (!has_season) return Bit{usual, is_petal};
        Tree there = plant;
        there.season = season;
        const SeasonCrown crown(there, static_cast<int>(between(0, kTreeVariants - 0.01f)));
        const SeasonLeaf leaf = crown.leaf(1, static_cast<double>(chance()));
        return Bit{fallen_tone(leaf.what == SeasonLeaf::kGone ? crown.most() : leaf.colours, season, static_cast<double>(chance()), true), leaf.what == SeasonLeaf::kBlossom};
    };
    // What is one leaf on the plant is a whole twig of small ones there.
    const bool is_fine = !blooms && plant.form == LeafForm::kSprig;
    Particle middle = at(sight, sight.instance->x, sight.instance->y + kFoot - kMiddle, kMiddle);
    middle.depth.level = middle.depth.low ? kLevelLower : kLevelUpper;
    push(middle, sight.x, sight.row);
    // The four large ones that one knows from the game drift apart and turn. The small ones are what else it is made of. A petal is never as large as a leaf.
    constexpr int kLarge = 4;
    constexpr float kLong = 4.6f, kPetalLong = 2.5f, kPetalUsual = 1.75f;
    constexpr Colour kGreen{0.045f, 0.25f, 0.11f}, kPetal{0.50f, 0.47f, 0.84f};
    for (int i = 0; i < kLarge; i++) {
        const float way = kRound * (static_cast<float>(i) + around(0, 0.5f)) / kLarge;
        Particle leaf = middle;
        leaf.depth.row += 4;
        leaf.x += std::cos(way) * kWide * 0.7f;
        leaf.y += std::sin(way) * kWide * 0.4f;
        leaf.z += between(3, 9);
        leaf.across = middle.across + std::cos(way) * between(0.35f, 0.7f);
        leaf.down = middle.down + std::sin(way) * between(0.2f, 0.45f);
        leaf.up = between(0.9f, 1.7f);
        const Colour own = colour_of(flora, blooms ? kVioletColours : plant.colours, kSunny);
        const Bit bit = in_season(mix(blooms ? kPetal : kGreen, own, 0.2f), blooms);
        add_leaf(leaf, (bit.is_petal ? kPetalLong : kLong) * between(0.9f, 1.1f), bit.colour, bit.is_petal ? Leaf::kPetal : Leaf::kWhole, kTells);
    }
    Happening& stubble = tell(Happening::kStubble, at(sight, sight.instance->x, sight.instance->y + kFoot - 3), 5.5f);
    stubble.colour = colour_of(flora, plant.colours, kShady);
    stubble.other = mix(colour_of(flora, plant.colours, kSunny), {0.62f, 0.58f, 0.36f}, 0.45f);
    const size_t first = next_number();
    for (int i = many(is_fine ? 34 : 22); i > 0; i--) {
        const bool is_petal = blooms && i % 4 != 0;
        const PlantColours colours = is_petal ? kVioletColours : plant.colours;
        const Colour sunny = colour_of(flora, colours, kSunny), lit = mix(colour_of(flora, colours, kShady), sunny, between(0.3f, 1.2f));
        const bool is_light = i % (is_petal ? 3 : 8) == 0;
        const Bit bit = in_season(is_petal && i % 9 == 0 ? colour_of(flora, colours, kHeart) : is_light ? mix(sunny, colour_of(flora, colours, kTip), 0.45f) : lit, is_petal);
        const float way = between(0, kRound), far = std::sqrt(chance()), fast = between(0.2f, 1.2f);
        Particle leaf = middle;
        leaf.x += std::cos(way) * far * kWide;
        leaf.y += std::sin(way) * far * kWide * 0.6f;
        leaf.z += around(1, 5);
        leaf.across = middle.across + std::cos(way) * fast + around(0, 0.2f);
        leaf.down = middle.down + std::sin(way) * fast * 0.7f;
        leaf.up = between(0.3f, 1.6f);
        const float wide = is_fine ? 0.62f : std::clamp(half_width_of(flora, colours) / kUsual, 0.75f, 1.3f);
        const float size = (bit.is_petal ? kPetalUsual : kLeaf * wide) * (i % 3 ? between(0.85f, 1.15f) : between(0.35f, 0.6f));
        add_leaf(leaf, size, mix(bit.colour, as_there(leaf, bit.colour, Matter::kLeaves), kToned), i % kTwigs == 0 ? Leaf::kTwig : bit.is_petal ? Leaf::kPetal : Leaf::kWhole);
    }
    let_stay(first, 4, GroundMark::kLeaf);
    return false;
}

bool Effects::watch_broken_rock(Sight& sight) {
    if (sight.age > 0) return false;
    const Particle middle = at(sight, sight.instance->x, sight.instance->y, 5);
    const Colour stone = as_there(middle, kStone, Matter::kStone);
    add_chips(middle, 4, 0.8f, 1.7f, 4.0f, stone, kTells);
    const size_t first = next_number();
    add_chips(middle, 9, 1.3f, 2.2f, 2.0f, stone);
    let_stay(first, 7, GroundMark::kChip);
    add_cold_sparks(middle, 9, 3.6f);
    add_dust(middle, 5, 8, 2, cloud_there(middle, kStoneDust, Matter::kStone), 0.45f);
    return false;
}

}  // namespace beyond
