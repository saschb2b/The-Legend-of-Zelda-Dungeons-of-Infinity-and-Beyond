#include "view/between.h"

#include <algorithm>
#include <cmath>

#include "view/shown_part.h"

namespace beyond {

namespace {

// What a moment shows is a list that is made anew for every picture. It is the same light as long as it is at the same place of that.
bool is_same(const Glow& a, const Glow& b) { return a.shape == b.shape && a.on == b.on && a.light == b.light; }
bool is_same(const Particle& a, const Particle& b) { return a.shape == b.shape && a.seed == b.seed; }

template <class Point>
bool is_near(const Point& a, const Point& b, double far) {
    return std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y), static_cast<double>(a.z - b.z)) <= far;
}

Place mix(const Place& from, const Place& to, float part) { return {beyond::mix(from.x, to.x, part), beyond::mix(from.y, to.y, part), beyond::mix(from.z, to.z, part)}; }

}  // namespace

void Between::clear() {
    last_.clear();
    known_.clear();
    ways_.clear();
    turns_.clear();
    hands_.clear();
    opened_.clear();
    kept_.clear();
    has_last_ = is_back_ = false;
    left_ = {};
}

void Between::number(std::vector<Stand>& stands) {
    for (size_t i = 0; i < stands.size(); i++) {
        stands[i].piece = 0;
        for (size_t before = i; before-- > 0;) {
            if (stands[before].instance != stands[i].instance) continue;
            stands[i].piece = stands[before].piece + 1;
            break;
        }
    }
}

Between::Known Between::describe(const Stand& stand) const {
    Known known;
    known.instance = stand.instance;
    known.piece = stand.piece;
    known.level = stand.level;
    known.type = stand.type;
    known.hero = stand.type->hero ? std::max<int>(stand.hero, 0) : -1;  // in a test nobody says whose moment it is
    known.x = stand.x;
    known.y = stand.y;
    known.middle = stand.middle;
    known.foot = stand.spot.foot;
    known.aside = stand.spot.aside;
    known.row = stand.spot.y;
    known.z = stand.spot.z;
    known.air = stand.touch.air;
    known.parted = stand.touch.parted;
    known.turn = stand.turn;
    known.in_hands = stand.in_hands;
    known.opened = stand.opened;
    if (stand.drawing.count == 0 || stand.type->held) return known;
    const Graphics::Extent extent = graphics_.extent_of(stand.drawing);
    known.left = static_cast<double>(extent.part.left);
    known.top = static_cast<double>(extent.part.top);
    if (extent.whole) known.picture = graphics_.mark_of(stand.drawing, known.left, known.top).sum;
    return known;
}

// The same picture is taken where it is seen, so that it glides as well if the game lets it bob up and down. Another one is somewhere else in its
// frame, and there only the game knows the place. A thing moves over the floor, and its picture up and down before that.
Between::Way Between::way_between(const Known& last, const Known& now, int steps, double furthest) {
    const bool is_link = now.type->strung || now.type->hovers;
    double across = now.x - last.x, up = last.y - now.y;
    if (is_link) across = now.middle - last.middle, up = last.foot - now.foot;
    if (now.picture != 0 && now.picture == last.picture) across = now.left - last.left, up = last.top - now.top;
    Way way{(across + now.aside - last.aside) / steps, (now.row - last.row) / steps, (up + now.z + now.foot - last.z - last.foot) / steps};
    if (std::hypot(way.across, way.down, way.up) > furthest) return {};
    way.parts = (now.parted - last.parted) / steps;
    // Its shadow stays on the floor below it (tossing.h).
    if (now.type->weighs > 0) way.lifted = std::exchange(way.up, (now.z - last.z) / steps) - way.up;
    else way.rises = (now.air - last.air) / steps;
    return way;
}

template <class Point>
bool Between::is_step(const Point& last, const Point& now) const {
    return std::hypot(now.x - last.x, now.y - last.y) <= static_cast<double>(kFurthestStep) * passed_;
}

bool Between::learn(const std::vector<Stand>& stands, const TiltedCamera& camera, const Stage& stage, int passed) {
    passed_ = std::max(passed, 1);
    std::swap(known_, last_);
    known_.clear();
    ways_.assign(stands.size(), {});
    turns_.clear();
    hands_.clear();
    opened_.clear();
    left_ = {};
    for (size_t i = 0; i < stands.size(); i++) {
        const Known& now = known_.emplace_back(describe(stands[i]));
        turns_.push_back(now.turn);
        hands_.push_back(now.in_hands);
        opened_.push_back(now.opened);
        // Most are at nearly the same place in the order as before.
        // Of what the player has on him some is drawn before him and some after him, and that changes as he turns.
        const auto is_it = [&](const Known& one) { return one.instance == now.instance && one.type == now.type && (one.piece == now.piece || now.type->hero); };
        auto last = i < last_.size() && is_it(last_[i]) ? last_.begin() + static_cast<ptrdiff_t>(i) : std::find_if(last_.begin(), last_.end(), is_it);
        const bool is_lifted = now.type->weighs > 0 && stands[i].borne;  // He heaves it up fast, and from behind him to over his head.
        if (last == last_.end() || (last->level != now.level && !is_lifted) || stands[i].is_painted()) continue;
        ways_[i] = way_between(*last, now, passed_, static_cast<double>(is_lifted ? 2 * kFurthestStep : kFurthestStep));
        turns_[i] = last->turn;
        hands_[i] = last->in_hands;
        opened_[i] = last->opened;
    }
    // What a player has on him goes his way. Where it hangs on him changes with his drawing, at once.
    for (size_t i = 0; i < stands.size(); i++) {
        const Stand* const player = stands[i].type->held ? find_hero(stands, stands[i].hero) : nullptr;
        if (player) ways_[i] = ways_[static_cast<size_t>(player - stands.data())];
    }
    const bool travels = has_last_ && is_step(camera_, camera) && goes_with_players();
    last_camera_ = travels ? camera_ : camera;
    camera_ = camera;
    std::swap(last_stage_, newest_);
    newest_ = stage;
    if (!has_last_) last_stage_ = stage;
    has_last_ = true;
    return travels;
}

// Where a hero is put somewhere else, the camera is as well. In a room that is hardly larger than the picture that is close.
bool Between::goes_with_players() const {
    for (int hero = 0; hero < Heroes::kMost; hero++) {
        const auto find = [&](const std::vector<Known>& all) { return std::find_if(all.begin(), all.end(), [&](const Known& one) { return one.hero == hero; }); };
        const auto last = find(last_), now = find(known_);
        const bool was_there = last != last_.end(), is_there = now != known_.end();
        if (was_there && is_there ? !is_step(*last, *now) : was_there != is_there) return false;
    }
    return true;
}

void Between::look_back(float early, std::vector<Stand>& stands, TiltedCamera& camera) {
    if (is_back_) {
        for (size_t i = 0; i < kept_.size(); i++) {
            const Kept& kept = kept_[i];
            stands[i].spot = kept.spot;
            stands[i].turn = kept.turn;
            stands[i].in_hands = kept.in_hands;
            stands[i].opened = kept.opened;
            stands[i].touch.y = kept.y;
            stands[i].touch.air = kept.air;
            stands[i].touch.parted = kept.parted;
            stands[i].touch.to_come = 0;
        }
        camera = camera_;
        left_ = {};
    }
    is_back_ = early > 0 && has_last_ && ways_.size() == stands.size();
    if (!is_back_) return;
    kept_.clear();
    const double steps = static_cast<double>(early);
    for (size_t i = 0; i < stands.size(); i++) {
        Spot& spot = stands[i].spot;
        Stand::Touch& touch = stands[i].touch;
        kept_.push_back({spot, stands[i].turn, stands[i].in_hands, stands[i].opened, touch.y, touch.air, touch.parted});
        const Way& way = ways_[i];
        spot.aside -= way.across * steps;
        spot.y -= way.down * steps;
        spot.z -= way.up * steps;
        touch.to_come = way.rises * steps;
        touch.parted -= way.parts * steps;
        if (way.lifted != 0) {
            spot.foot -= way.lifted * steps;
            touch.y -= way.lifted * steps;
            touch.air = std::max(touch.air - way.lifted * steps, 0.0);
        }
        if (!stands[i].turn.is_none() || !turns_[i].is_none()) stands[i].turn = beyond::mix(stands[i].turn, turns_[i], steps / passed_);
        stands[i].in_hands += (hands_[i] - stands[i].in_hands) * steps / passed_;
        stands[i].opened += (opened_[i] - stands[i].opened) * steps / passed_;
        if (known_[i].hero >= 0) left_[static_cast<size_t>(known_[i].hero)] = {way.across * steps, way.down * steps, way.up * steps};
    }
    const float part = 1 - early / static_cast<float>(passed_);
    camera = TiltedCamera::on_the_way(last_camera_, camera_, static_cast<double>(part));
    // A light that has gone further was put somewhere else.
    constexpr double kFar = 24;
    stage_ = newest_;
    if (is_near(last_stage_.spot.at, newest_.spot.at, kFar)) {
        stage_.spot = beyond::mix(last_stage_.spot, newest_.spot, part);
        stage_.spot.at = mix(last_stage_.spot.at, newest_.spot.at, part);
    }
    for (size_t i = 0; i < stage_.glows.size() && last_stage_.glows.size() == stage_.glows.size(); i++) {
        const Glow &last = last_stage_.glows[i], &now = newest_.glows[i];
        if (is_same(last, now) && is_near(last.at, now.at, kFar)) stage_.glows[i].at = mix(last.at, now.at, part);
    }
    for (size_t i = 0; i < stage_.sparks.size() && last_stage_.sparks.size() == stage_.sparks.size(); i++) {
        const Particle &last = last_stage_.sparks[i], &now = newest_.sparks[i];
        if (!is_same(last, now) || !is_near(last, now, kFar)) continue;
        const Place at = mix(Place{last.x, last.y, last.z}, Place{now.x, now.y, now.z}, part);
        stage_.sparks[i].x = at.x;
        stage_.sparks[i].y = at.y;
        stage_.sparks[i].z = at.z;
    }
}

size_t Between::memory() const {
    const auto of_stage = [](const Stage& stage) {
        return sizeof stage + stage.lights.size() * sizeof(Stage::Light) + stage.glows.size() * sizeof(Glow) + stage.sparks.size() * sizeof(Particle);
    };
    return (known_.size() + last_.size()) * sizeof(Known) + ways_.size() * sizeof(Way) + turns_.size() * sizeof(Turn) + (hands_.size() + opened_.size()) * sizeof(double) + kept_.size() * sizeof(Kept) + 2 * sizeof camera_ +
        of_stage(newest_) + of_stage(last_stage_) + of_stage(stage_);
}

}  // namespace beyond
