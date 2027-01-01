#include "view/storm.h"

#include <algorithm>
#include <cmath>

#include "view/passed.h"
#include "view/solids.h"
#include "view/valley.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr float kRate[kQualities] = {18, 32, 96, 104};        // drops in a step where it pours
constexpr float kAnswers[kQualities] = {0.6f, 0.8f, 1, 1};
constexpr float kShed[kQualities] = {10, 18, 32, 32};        // places in a step where a crown that a gust has shaken may let go of a drop
constexpr float kGlints = 1;                                 // how much of the sky one sees in it
constexpr float kWind = 1.7f;                                // where the mood has none, because nothing else moves in the smallest quality
constexpr float kRound = 8;                                  // so far beside the picture it rains, too
constexpr float kAbove = 14;                                 // rows of the flat picture that are seen above the camera's
constexpr float kFalls = 14;                                 // steps for which most drops are on their way
constexpr float kShowerWind = 0.55f;
}  // namespace

void Storm::open(Quality quality, const Pixels& noise) {
    rings_.read(&noise);
    draws_rings_ = quality != Quality::kSmallest;
    quality_ = quality;
}

void Storm::clear() {
    rain_.clear();
    there_ = falls_ = false;
}

bool Storm::rains_at(double x, double y) const {
    const RoomModel* const room = rooms_.room_at(x, y);
    if (!room) return false;
    const Lighting::Room& light = lighting_->room(room->index);
    return light.rain || light.soaked > 0;
}

bool Storm::is_roof(float x, float y) const {
    const RoomModel* const room = rooms_.room_at(x, y);
    Spot spot;
    return room && room->props.find_roof(x, y, spot);
}

// A wide window shows more than the rooms: the forest beside the path, or the land around the village (uplands.h). Grass and leaves lie there.
Cover Storm::cover_beside(float x, float y) const {
    const double across = static_cast<double>(x), down = static_cast<double>(y);
    if (lighting_->rain()) return down > Valley::wall_line(across) ? Cover{Cover::kGrass, x, y, static_cast<float>(Valley::ground(across, down))} : Cover{};
    const RoomModel* const near = rooms_.current();
    const Walls* const walls = near && near->place.is_outdoors ? near->relief.walls.get() : nullptr;
    return walls ? Cover{Cover::kGrass, x, y, static_cast<float>(walls->base() + walls->high())} : Cover{};
}

Cover Storm::find_cover(const void* self, float x, float y) {
    const Storm& storm = *static_cast<const Storm*>(self);
    if (!storm.rooms_.room_at(x, y)) return storm.cover_beside(x, y);
    if (!storm.rains_at(x, y)) return {};
    Cover cover = cover_at(storm.rooms_, x, y, storm.eye_);
    if (storm.lighting_->is_wet()) {
        // On paving it lies wherever that is covered by it.
        const bool is_ground = cover.level && (cover.on == Cover::kEarth || cover.on == Cover::kStone) && !storm.is_roof(x, y);
        if (is_ground && storm.draws_rings_ && storm.rings_.pool_at(x, y) > puddles_from(storm.lighting_->hour())) cover.on = Cover::kPuddle;
        return cover;
    }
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
    const bool storms = now.lighting.rain();
    if (!storms && !now.lighting.is_wet()) {
        if (there_) clear();
        return;
    }
    lighting_ = &now.lighting;
    const int steps = std::clamp(now.steps, 1, 4);
    if (there_) {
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
    double much = now.camera.times();  // A wide picture needs more of it.
    if (now.camera.is_around()) {
        // Around the player, and further before him than behind him, as an eye there sees it
        constexpr double kFar = 200, kAhead = 110, kMore = 2.4;
        const TiltedCamera::Way ahead = now.camera.ahead();
        sky.left = static_cast<float>(x_ + now.camera.width() / 2 + static_cast<double>(ahead.x) * kAhead - kFar);
        sky.top = static_cast<float>(y_ + now.camera.height() / 2 + static_cast<double>(ahead.y) * kAhead - kFar);
        sky.wide = sky.high = static_cast<float>(2 * kFar);
        much = kMore;
    }
    sky.time = now.time;
    wind_ = storms ? now.lighting.mood().wind : kShowerWind;
    if (wind_ <= 0) wind_ = kWind;
    sky.wind = wind_;
    if (!storms) sky.much = now.lighting.shower();
    sky.cover = &find_cover;
    sky.self = this;
    find_bodies(now);
    sky.bodies = &bodies_;
    sky.draws_rings = draws_rings_;
    rain_.allow(kRate[static_cast<int>(quality_)] * static_cast<float>(much), kAnswers[static_cast<int>(quality_)]);
    if (!there_ && sky.much >= 1) rain_.fill(sky);
    there_ = true;
    falls_ = sky.much > 0;
    // In a flash of lightning the drops seem to stand still.
    stands_still_ = now.lighting.flash();
    if (!now.lighting.flash()) {
        // Slow computers need not show slow rain. A ring opens in one certain step, so the drops for it have to know which one this is.
        for (int left = steps - 1; left >= 0; left--) {
            sky.time = now.time - static_cast<float>(left);
            rain_.step(sky);
            if (storms) drip_from_crowns(sky, static_cast<float>(much), now.camera.is_around());
            else drip_from_eaves(sky, now.lighting.hour().wet);
            if (!falls_) continue;
            for (int hero = 0; hero < std::min(now.heroes, Heroes::kMost); hero++) wet(bodies_[static_cast<size_t>(hero)], now.facing[static_cast<size_t>(hero)]);
            if (draws_rings_) send_to_rings(sky);
        }
    }
    lighting_ = nullptr;
}

// --- What stands in the rain -----------------------------------------------------------------------------------------

void Storm::find_bodies(const Now& now) {
    constexpr double kHigh = 60;  // what flies higher is not hit where it is seen
    bodies_.assign(static_cast<size_t>(std::min(now.heroes, Heroes::kMost)), {});
    for (const Stand& stand : now.stands) {
        if (stand.type->kind != ThingType::kStanding || stand.type->falls || stand.type->shines() || stand.spot.z > kHigh || !rains_at(stand.middle, stand.spot.y)) continue;
        Rain::Body body;
        body.x = static_cast<float>(stand.middle);
        body.foot = static_cast<float>(stand.spot.foot);
        body.y = static_cast<float>(stand.spot.y);
        body.z = static_cast<float>(stand.spot.z);
        const bool is_link = stand.object == now.hero;
        body.half = is_link ? 6.5f : static_cast<float>(std::clamp(stand.touch.half, 3.0, 12.0));
        body.tall = is_link ? 21 : static_cast<float>(std::clamp(stand.spot.foot - stand.top - 1, 6.0, 26.0));
        const TiltedCamera::Above top = now.camera.above(stand.middle, stand.spot.y, stand.spot.z, static_cast<double>(body.tall));
        body.leans = static_cast<float>(top.x - stand.middle) / body.tall;
        body.rises = static_cast<float>(top.z - stand.spot.z) / body.tall;
        if (is_link) bodies_[static_cast<size_t>(std::clamp<int>(stand.hero, 0, static_cast<int>(bodies_.size()) - 1))] = body;
        else bodies_.push_back(body);
    }
}

// More of it than chance would send there, all along their upper edge: that is what makes them a part of the storm. And water that has run
// down drips from the tip of the player's hat and from his elbows.
void Storm::wet(const Rain::Body& hero, int facing) {
    if (hero.x == 0) return;
    const float much = Wind::downpour(hero.x, hero.foot, time_);
    if (dice_.roll() < 0.42f * much) {
        const float part = dice_.around(0, 1);
        rain_.spray(hero, part * hero.half, hero.tall - 1 - 7 * part * part);
    }
    if (dice_.roll() > 0.055f) return;
    const float which = dice_.roll();
    const Tip tip = find_tip(facing, which, dice_.roll());
    const Cover ground = find_cover(this, hero.x + tip.aside, hero.y + 1);
    if (ground.on != Cover::kNothing) rain_.drip(hero.x + tip.aside + tip.up * hero.leans, hero.y + 1, hero.z + tip.up * hero.rises, ground.z, ground.on, 0.4f);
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
        if (sky.much < 1 && dice_.roll() > sky.much) return;
        if (cover.on == Cover::kPuddle || cover.on == Cover::kWater) rain_.aim(sky, cover, left, part);
    });
}

// Listen to the same shower the player sees. Use the share of drops, since the quality of the view determines how many there are.
// A little of each sound carries from farther away. The rain beyond the trees never stops between nearby drops.
Storm::Sound Storm::listen(const Rain& rain, float x, float y, float time, bool storm) {
    constexpr float kReach = 72;  // pixels of the game
    float leaves = 1, grass = 1, ground = 1, total = 3;
    for (const Rain::Drop& drop : rain.drops()) {
        const float across = drop.place.x - x, down = drop.place.y - y;
        const float near = 1 - (across * across + down * down) / (kReach * kReach);
        if (near <= 0) continue;
        const float weight = near * near * drop.strength;
        total += weight;
        switch (drop.place.on) {
            case Cover::kLeaves: leaves += weight; break;
            case Cover::kGrass: grass += weight; break;
            case Cover::kEarth: case Cover::kPuddle: ground += weight; break;
            default: break;
        }
    }
    // Only the opening storm shakes water off the crowns. The village has a lighter wind.
    const float wind = Wind::gust(x, y, time);
    const float gust = storm ? wind : wind * (kShowerWind / kWind);
    const float pour = Wind::downpour(x, y, time), shaken = storm ? shaken_at(x, y, time) : 0;
    return {0.91f + 0.22f * gust,
            0.48f + 1.03f * leaves / total + 0.46f * gust + 0.30f * shaken,
            0.48f + 1.09f * grass / total + 0.32f * pour,
            0.52f + 1.12f * ground / total + 0.23f * pour};
}

// Water gathers on the leaves of a crown and runs to its lower rim. A gust shakes it off, and for as long as the wind rests after it the tree goes on dripping, first
// much and then less. By then hardly any rain falls, so one sees that.
float Storm::shaken_at(float x, float y, float time) {
    constexpr struct {
        float ago, left;
    } kAfter[] = {{26, 1}, {62, 0.95f}, {105, 0.72f}};
    float most = 0;
    for (const auto& after : kAfter) most = std::max(most, after.left * Wind::gust(x, y, time - after.ago));
    return std::max(most - Wind::gust(x, y, time), 0.0f);
}

void Storm::drip_from_crowns(const Rain::Sky& sky, float much, bool is_around) {
    constexpr float kBelow = 15, kTall = 26;  // rows of the flat picture between the foot of a tree and the rim of its crown, and more than any bush has
    constexpr float kFurthest = 16, kNext = 4, kAlways = 0.04f, kShaken = 1.8f, kUp = static_cast<float>(kSolidRise);
    constexpr float kHangs = 1.5f;            // so much higher for an eye among the trees (stature.h)
    // In most steps no gust has shaken anything, so it is not asked for every place.
    constexpr int kAsked = 4;
    float most = 0;
    for (int i = 0; i <= kAsked; i++) most = std::max(most, shaken_at(sky.left + sky.wide * static_cast<float>(i) / kAsked, sky.top + sky.high * 0.5f, sky.time));
    const float often = std::min(kAlways + 1.2f * kShaken * most, 1.0f);
    const int tries = static_cast<int>(kShed[static_cast<int>(quality_)] * much * often + dice_.roll());
    for (int i = 0; i < tries; i++) {
        const float x = sky.left + sky.wide * dice_.roll(), y = sky.top + sky.high * dice_.roll();
        const Cover leaf = find_cover(this, x, y);
        if (leaf.on != Cover::kLeaves || leaf.level) continue;
        // Its crown reaches out over what lies before its foot. Where another one stands there, nobody would see the drop.
        const float over = (leaf.z - leaf.foot) / kUp, before = dice_.between(3, 18);
        const Cover ground = find_cover(this, leaf.x, y + over + before);
        if (ground.on == Cover::kNothing || !ground.level || ground.on == Cover::kLeaves) continue;
        const float shaken = shaken_at(x, y, sky.time);
        if (dice_.roll() * often > kAlways + kShaken * shaken) continue;
        const auto has_leaves = [&](float row) {
            const Cover there = find_cover(this, x, y + over - row);
            return there.on == Cover::kLeaves && there.y == leaf.y;
        };
        if (over < kTall && !has_leaves(kTall)) continue;
        // Down to the rim. Many trees have leaves in the flat picture as far as their foot. There it hangs no lower than on the others.
        float rim = std::max(over, kBelow);
        for (float step = kFurthest; step >= kNext;) {
            if (rim - step >= kBelow && has_leaves(rim - step)) rim -= step;
            else step /= 2;
        }
        // It comes out of the leaves where one sees their rim. What a gust tears off are the large ones.
        const float high = (rim + before) * kUp * (is_around ? kHangs : 1.0f), wide = dice_.between(0.4f, 0.75f) + 0.35f * std::min(2 * shaken, 1.0f);
        rain_.drip(ground.x, ground.y, ground.z + high, ground.z, ground.on, wide, kGlints);
    }
}

// It runs down roofs and leaves, and falls from their lower rim, the less the longer ago the shower was.
void Storm::drip_from_eaves(const Rain::Sky& sky, float wet) {
    constexpr int kTries = 5, kFurthest = 24, kRow = 4;
    constexpr float kLeast = 14, kBefore = 3;
    for (int i = 0; i < kTries; i++) {
        const float x = sky.left + sky.wide * dice_.roll(), y = sky.top + sky.high * dice_.roll(), wide = dice_.between(0.35f, 0.65f);
        if (dice_.roll() > wet * wet) continue;
        const bool on_roof = is_roof(x, y);
        Cover rim = find_cover(this, x, y);
        if (!on_roof && rim.on != Cover::kLeaves) continue;
        for (int row = 1; row <= kFurthest; row++) {
            const float below = y + static_cast<float>(row * kRow);
            if (on_roof ? !is_roof(x, below) : find_cover(this, x, below).on != Cover::kLeaves) break;
            rim = find_cover(this, x, below);
        }
        const Cover ground = find_cover(this, rim.x, rim.y + kBefore);
        if (rim.z - ground.z < kLeast || ground.on == Cover::kNothing) continue;
        rain_.drip(rim.x, rim.y + kBefore, rim.z, ground.z, ground.on, wide);
    }
}

}  // namespace beyond
