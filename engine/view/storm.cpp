#include "view/storm.h"

#include <algorithm>
#include <cmath>

#include "view/passed.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr float kRate[kQualities] = {18, 32, 96, 104};        // drops in a step where it pours
constexpr float kAnswers[kQualities] = {0.6f, 0.8f, 1, 1};
constexpr float kWind = 1.7f;                                // where the mood has none, because nothing else moves in the smallest quality
constexpr float kRound = 8;                                  // so far beside the picture it rains, too
constexpr float kAbove = 14;                                 // rows of the flat picture that are seen above the camera's
constexpr float kFalls = 14;                                 // steps for which most drops are on their way
}  // namespace

void Storm::open(Quality quality, const Pixels& noise) {
    rings_.read(&noise);
    draws_rings_ = quality != Quality::kSmallest;
    quality_ = quality;
}

void Storm::clear() {
    rain_.clear();
    falls_ = false;
}

bool Storm::rains_at(double x, double y) const {
    const RoomModel* const room = rooms_.room_at(x, y);
    return room && lighting_->room(room->index).rain;
}

Cover Storm::find_cover(const void* self, float x, float y) {
    const Storm& storm = *static_cast<const Storm*>(self);
    if (!storm.rains_at(x, y)) return {};
    Cover cover = cover_at(storm.rooms_, x, y, storm.eye_);
    if (cover.on != Cover::kEarth) return cover;
    // Grass reaches over the edge of a path.
    constexpr float kOver = 4;
    for (const float way : {-kOver, kOver}) {
        if (storm.rooms_.matter_at(x + way, y, false) == Matter::kGrass || storm.rooms_.matter_at(x, y + way, false) == Matter::kGrass) cover.on = Cover::kGrass;
    }
    if (cover.on == Cover::kEarth && storm.rings_.is_puddle(x, y)) {
        cover.on = Cover::kPuddle;
        cover.space = storm.rings_.space_at(x, y);
        cover.sky = storm.rings_.sky_at(x, y, storm.time_);
    }
    return cover;
}

void Storm::step(const Now& now) {
    if (!now.lighting.rain()) {
        if (falls_) clear();
        return;
    }
    lighting_ = &now.lighting;
    const int steps = std::clamp(now.steps, 1, 4);
    if (falls_) {
        const float part = eased(0.2f, steps), each = static_cast<float>(steps);
        ahead_x_ += (static_cast<float>(now.camera.x - x_) / each - ahead_x_) * part;
        ahead_y_ += (static_cast<float>(now.camera.y - y_) / each - ahead_y_) * part;
    } else {
        ahead_x_ = ahead_y_ = 0;
    }
    x_ = now.camera.x;
    y_ = now.camera.y;
    eye_ = now.camera.eye();
    time_ = now.time;
    Rain::Sky sky;
    sky.left = static_cast<float>(x_) + ahead_x_ * kFalls - kRound;
    sky.top = static_cast<float>(y_) + ahead_y_ * kFalls - kAbove;
    sky.wide = static_cast<float>(now.camera.width()) + 2 * kRound;
    sky.high = static_cast<float>(now.camera.height()) + kAbove + kRound;
    sky.time = now.time;
    wind_ = now.lighting.mood().wind;
    if (wind_ <= 0) wind_ = kWind;
    sky.wind = wind_;
    sky.cover = &find_cover;
    sky.self = this;
    find_bodies(now);
    sky.bodies = &bodies_;
    sky.draws_rings = draws_rings_;
    // A wide picture needs more of it.
    rain_.allow(kRate[static_cast<int>(quality_)] * static_cast<float>(now.camera.times()), kAnswers[static_cast<int>(quality_)]);
    if (!falls_) rain_.fill(sky);
    falls_ = true;
    // In a flash of lightning the drops seem to stand still.
    stands_still_ = now.lighting.flash();
    if (!now.lighting.flash()) {
        // Slow computers need not show slow rain. A ring opens in one certain step, so the drops for it have to know which one this is.
        for (int left = steps - 1; left >= 0; left--) {
            sky.time = now.time - static_cast<float>(left);
            rain_.step(sky);
            drip_from_crowns(sky);
            wet_bodies(now);
            if (draws_rings_) send_to_rings(sky);
        }
    }
    lighting_ = nullptr;
}

// --- What stands in the rain -----------------------------------------------------------------------------------------

void Storm::find_bodies(const Now& now) {
    constexpr double kHigh = 60;  // what flies higher is not hit where it is seen
    bodies_.assign(1, {});
    for (const Stand& stand : now.stands) {
        if (stand.type->kind != ThingType::kStanding || stand.type->falls || stand.type->shines() || stand.spot.z > kHigh || !rains_at(stand.middle, stand.spot.y)) continue;
        Rain::Body body;
        body.x = static_cast<float>(stand.middle);
        body.foot = static_cast<float>(stand.spot.foot);
        body.y = static_cast<float>(stand.spot.y);
        body.z = static_cast<float>(stand.spot.z);
        const bool is_link = now.link && stand.object == now.link->object;
        body.half = is_link ? 6.5f : static_cast<float>(std::clamp(stand.touch.half, 3.0, 12.0));
        body.tall = is_link ? 21 : static_cast<float>(std::clamp(stand.spot.foot - stand.top - 1, 6.0, 26.0));
        const TiltedCamera::Above top = now.camera.above(stand.middle, stand.spot.y, stand.spot.z, static_cast<double>(body.tall));
        body.leans = static_cast<float>(top.x - stand.middle) / body.tall;
        body.rises = static_cast<float>(top.z - stand.spot.z) / body.tall;
        if (is_link) bodies_[0] = body;
        else bodies_.push_back(body);
    }
}

// More of it than chance would send there, all along their upper edge: that is what makes them a part of the storm. And water that has run
// down drips from the tip of the player's hat and from his elbows.
void Storm::wet_bodies(const Now& now) {
    if (bodies_[0].x == 0) return;
    const Rain::Body& link = bodies_[0];
    const float much = Wind::downpour(link.x, link.foot, now.time);
    if (dice_.roll() < 0.42f * much) {
        const float part = dice_.around(0, 1);
        rain_.spray(link, part * link.half, link.tall - 1 - 7 * part * part);
    }
    if (dice_.roll() > 0.055f) return;
    const float which = dice_.roll();
    const Tip tip = find_tip(now.facing, which, dice_.roll());
    const Cover ground = find_cover(this, link.x + tip.aside, link.y + 1);
    if (ground.on != Cover::kNothing) rain_.drip(link.x + tip.aside + tip.up * link.leans, link.y + 1, link.z + tip.up * link.rises, ground.z, ground.on, 0.4f);
}

Storm::Tip Storm::find_tip(int facing, float chance, float side) {
    constexpr Tip kHat[5] = {{0, 9}, {0, 9}, {5, 12}, {5, 13}, {-5, 13}};  // facing nowhere, up, down, left and right
    constexpr float kElbow = 6.5f;
    if (chance < 0.6f) return kHat[std::clamp(facing, 0, 4)];
    return {side < 0.5f ? -kElbow : kElbow, 7};
}

void Storm::send_to_rings(const Rain::Sky& sky) {
    rings_.each_due({sky.left, sky.top, sky.left + sky.wide, sky.top + sky.high}, sky.time, [&](float x, float y, float left, float part) {
        const Cover cover = find_cover(this, x, y);
        if (cover.on == Cover::kPuddle || cover.on == Cover::kWater) rain_.aim(sky, cover, left, part);
    });
}

// Water gathers at the lower rim of a crown. When a gust has passed, the tree shakes it off.
void Storm::drip_from_crowns(const Rain::Sky& sky) {
    constexpr int kTries = 6, kFurthest = 12, kRow = 4;
    constexpr float kLate = 26, kLeast = 14, kBefore = 4;
    for (int i = 0; i < kTries; i++) {
        const float x = sky.left + sky.wide * dice_.roll(), y = sky.top + sky.high * dice_.roll();
        const float shaken = std::max(Wind::gust(x, y, sky.time - kLate) - Wind::gust(x, y, sky.time), 0.0f);
        if (dice_.roll() > 0.10f + 3 * shaken) continue;
        Cover rim = find_cover(this, x, y);
        if (rim.on != Cover::kLeaves) continue;
        for (int row = 1; row <= kFurthest; row++) {
            const Cover next = find_cover(this, x, y + static_cast<float>(row * kRow));
            if (next.on != Cover::kLeaves || next.y != rim.y) break;
            rim = next;
        }
        const Cover ground = find_cover(this, rim.x, rim.y + kBefore);
        if (rim.z - ground.z < kLeast || ground.on == Cover::kNothing) continue;
        rain_.drip(rim.x, rim.y + kBefore, rim.z, ground.z, ground.on, dice_.between(0.4f, 0.75f));
    }
}

}  // namespace beyond
