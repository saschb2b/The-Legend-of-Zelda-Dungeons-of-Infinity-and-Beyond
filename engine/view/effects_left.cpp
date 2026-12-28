// What stays when an effect is over: soot, rime, and the smallest pieces of what broke. The effects only tell of it (happenings.h). remembered.h lays it on the
// floors.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2831853f;

Happening happening_at(Happening::Kind kind, const Particle& place, float size, float much) {
    Happening one;
    one.kind = kind;
    one.low = place.depth.low;
    one.x = place.x;
    one.y = place.y;
    one.z = place.z;
    one.size = size;
    one.much = much;
    return one;
}

}  // namespace

Happening& Effects::tell(Happening::Kind kind, const Particle& place, float size, float much) {
    happened_.push_back(happening_at(kind, place, size, much));
    return happened_.back();
}

// Whatever burns on its place, on the floor, blackens that. Who runs about in flames leaves nothing, and neither does one that flies. The shot of the fire rod
// where it has hit a wall and a column of fire burn for only half a second, but they are hot.
void Effects::blacken_floor() {
    constexpr float kLarge = 10, kSmall = 8, kLargest = 11, kNear = 16, kOil = 0.8f, kHot = 5;
    constexpr double kFoot = 3;
    if (passed_ == 0) return;
    for (const Trace& sight : sights_) {
        const Watch watch = kKinds[kinds_[static_cast<size_t>(sight.object)]].watch;
        const bool is_lamp = watch == &Effects::watch_lamp_flame;
        const bool is_hot = watch == &Effects::watch_fire_tower || (watch == &Effects::watch_rod_fire && static_cast<int>(sight.held[0]) == kFireRod);
        if ((!is_lamp && !is_hot && watch != &Effects::watch_fire) || sight.x != sight.last_x || sight.y != sight.last_y) continue;
        const bool is_high = std::any_of(sights_.begin(), sights_.end(), [&](const Trace& other) {
            return other.flies && static_cast<int>(other.held[0]) == kIsOnFire && std::hypot(other.x - sight.x, other.y - sight.y) < kNear;
        });
        Particle foot;
        foot.depth = sight.depth;
        foot.x = static_cast<float>(sight.x);
        foot.y = static_cast<float>(sight.y + kFoot);
        foot.z = static_cast<float>(sight.z);
        if (!is_high && !is_water(foot.x, foot.y)) tell(Happening::kFire, foot, is_lamp ? kSmall : is_hot ? kLargest : kLarge, (is_lamp ? kOil : is_hot ? kHot : 1.0f) * static_cast<float>(passed_));
    }
}

void Effects::let_stay(size_t first, int count, GroundMark::What what) { particles_.let_stay(first, many(static_cast<float>(count)), static_cast<uint8_t>(what + 1)); }

// The crumbs fly to the very places at which they lie afterwards in the picture of the floor. The mark says where these are, and once it is there they are gone.
void Effects::leave_crumbs(const Particle& foot, float across, float down, const Colour& raw, const Colour& glazed) {
    constexpr float kReach = 12, kBlown = 4.5f, kLeast = 3, kHigh = 6, kPull = 0.13f;
    constexpr int kFirst = 11, kLast = 25, kStill = 10, kGoes = 9;  // steps: the shortest and the longest flight, and until the picture has them and these are gone
    constexpr Colour kDust{0.74f, 0.59f, 0.47f};
    const int puffs = many(4);
    for (int i = 0; i < puffs; i++) {
        const float way = kRound * (static_cast<float>(i) + between(0, 0.6f)) / static_cast<float>(puffs);
        Particle puff = foot;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.x += std::cos(way) * 2.2f;
        puff.y += std::sin(way) * 1.3f;
        puff.z += 2.0f;
        puff.across = std::cos(way) * 0.20f + across * 0.35f;
        puff.down = std::sin(way) * 0.14f + down * 0.35f;
        puff.up = between(0.03f, 0.09f);
        puff.drag = 0.07f;
        puff.wind = 0.4f;
        puff.size = between(2.4f, 3.4f);
        puff.grows = 0.075f;
        puff.life = static_cast<int>(between(32, 40));
        puff.opens = 2;
        puff.fades = 0.85f;
        puff.strength = between(0.34f, 0.42f);
        puff.colour = cloud_there(foot, kDust, Matter::kClay);
        puff.last = puff.colour * 0.92f;
        add(puff, 0.8f);
    }
    // Where a wall is beside it all of them go to the other side.
    Particle middle = foot;
    constexpr float kWays[4][2] = {{0, 1}, {1, 0}, {-1, 0}, {0, -1}};
    for (float far = 1; far <= kReach && rooms_.is_wall(middle.x, middle.y); far++) {
        for (const auto& way : kWays) {
            if (rooms_.is_wall(foot.x + way[0] * far, foot.y + way[1] * far)) continue;
            middle.x = foot.x + way[0] * far;
            middle.y = foot.y + way[1] * far;
            break;
        }
    }
    float free[4];
    for (int i = 0; i < 4; i++) {
        for (free[i] = 0; free[i] < kReach && !rooms_.is_wall(middle.x + kWays[i][0] * (free[i] + 1), middle.y + kWays[i][1] * (free[i] + 1));) free[i]++;
    }
    const float size = (free[0] + free[1] + free[2] + free[3]) / 4;
    if (size < kLeast) return;
    middle.x += std::clamp((free[1] - free[2]) / 2 + kBlown * across, -free[2], free[1]);
    middle.y += std::clamp((free[0] - free[3]) / 2 + kBlown * down, -free[3], free[0]);
    const auto seed = static_cast<uint8_t>(between(0, 255));
    const int count = quality_ == Quality::kSmallest ? many(static_cast<float>(Crumb::count(seed))) : Crumb::count(seed);  // none stays there
    for (int i = 0; i < count; i++) {
        const Crumb crumb = Crumb::of(seed, i);
        Particle bit = foot;
        bit.shape = Particle::kStone;
        bit.seed = static_cast<uint8_t>(Particle::kBlock + i % 16);
        bit.z += kHigh * between(0.2f, 1);
        bit.size = crumb.size;
        bit.turn = between(0, kRound);
        bit.spin = around(0, 0.3f);
        bit.life = kLast + kStill + kGoes;
        bit.fades = static_cast<float>(kGoes) / static_cast<float>(bit.life);
        bit.colour = bit.last = (crumb.is_other ? glazed : raw) * crumb.bright;
        bit.land_at(middle.x + crumb.x * size, middle.y + crumb.y * size, foot.z, static_cast<int>(between(kFirst, kLast)), kPull);
        add(bit, 0.8f);
    }
    Later& later = later_.emplace_back();
    later.one = happening_at(Happening::kCrumbs, middle, size, 1);
    later.one.what = seed;
    later.one.colour = raw;
    later.one.other = glazed;
    later.left = kLast;
}

// They lie where they came to rest, and what they are made of has another colour inside.
void Effects::pick_up() {
    for (Later& later : later_) {
        if ((later.left -= flown_) <= 0) happened_.push_back(later.one);
    }
    later_.erase(std::remove_if(later_.begin(), later_.end(), [](const Later& later) { return later.left <= 0; }), later_.end());
    constexpr Colour kGlaze{0.80f, 0.54f, 0.20f}, kIron{0.86f, 0.87f, 0.90f};
    constexpr float kSmallest = 1.3f, kLargest = 2.6f;
    for (const Particle& piece : particles_.take_landed()) {
        const auto what = static_cast<GroundMark::What>(piece.stays - 1);
        const bool is_arrow = what == GroundMark::kPoint || what == GroundMark::kFeathers;
        Happening& one = tell(Happening::kPiece, piece, is_arrow ? piece.size : std::clamp(piece.size, kSmallest, kLargest));
        one.what = static_cast<uint8_t>(what);
        one.across = std::cos(piece.turn);
        one.down = std::sin(piece.turn);
        one.colour = piece.colour;
        one.other = is_arrow ? kIron * (what == GroundMark::kPoint ? 1.0f : 0.8f) : piece.colour * 0.4f + kGlaze * 0.6f;
    }
}

}  // namespace beyond
