#include "view/tossing.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/solid_things.h"

namespace beyond {

namespace {

constexpr double kNear = 40;    // from him: nothing further away is lifted, and what goes further at once was put somewhere else
constexpr double kInAir = 2;    // what is higher over the floor flies

Vector middle_of(const Stand& stand) { return {stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z}; }
double across_floor(const Vector& way) { return std::hypot(way.x, way.y); }

}  // namespace

void Tossing::move(std::vector<Stand>& stands, const TiltedCamera& camera, int passed) {
    const auto hero = std::find_if(stands.begin(), stands.end(), [](const Stand& stand) { return stand.type->hero; });
    if (hero == stands.end()) return clear();
    const Vector him = middle_of(*hero);
    for (Body& body : bodies_) body.seen = false;
    for (Stand& stand : stands) {
        if (!stand.type->lifted || !stand.form) continue;
        const Vector at = SolidThings::seen_at(stand, camera);
        const bool flies = !stand.borne && !stand.raised && stand.spot.foot - stand.top - stand.form->rows() > kInAir;
        const auto known = std::find_if(bodies_.begin(), bodies_.end(), [&](const Body& body) { return body.instance == stand.instance; });
        const bool is_near = stand.borne || across_floor(middle_of(stand) - him) < kNear;
        if (known == bodies_.end()) {
            if (!is_near) continue;
            Body& body = bodies_.emplace_back();
            body.instance = stand.instance;
            body.borne = stand.borne;
            body.flies = flies;
            body.seen = true;
            body.whole = SolidThings::is_whole(*stand.form);
            body.at = at;
            body.him = him;
            body.x = middle_of(stand).x;
            body.y = stand.spot.y;
            continue;
        }
        Body& body = *known;
        constexpr double kBehind = 5;
        if (stand.borne != body.borne) body.hidden = stand.borne && body.y < him.y - kBehind && std::fabs(body.x - him.x) < kBehind;
        follow(body, at, him, stand.borne, flies, passed);
        body.seen = is_near || flies || !body.turn.is_none() || length(body.left) > 0;
        body.x = middle_of(stand).x;
        body.y = stand.spot.y;
        stand.turn = body.turn;
        stand.spot.aside += body.left.x;
        stand.spot.y += body.left.y;
        stand.spot.z += body.left.z;
        // The game draws it over him from the first moment on. What was behind him stays there until one sees it over his head.
        constexpr double kHead = 13;
        const Vector over = at + body.left - him;
        body.hidden = body.hidden && over.z * camera.cosine() - over.y * camera.sine() < kHead;
        if (!body.hidden) continue;
        stand.level = hero->level;
        stand.spot.order = std::min(stand.spot.order, hero->spot.order - 0.5);
    }
    bodies_.erase(std::remove_if(bodies_.begin(), bodies_.end(), [](const Body& body) { return !body.seen; }), bodies_.end());
}

// Whatever the game does to it at once is a way that it still has to go. With the player it goes at once, and where it flies as well.
void Tossing::follow(Body& body, const Vector& at, const Vector& him, bool borne, bool flies, int passed) {
    Vector jumped = at - body.at;
    if (borne && body.borne) jumped = jumped - (him - body.him);
    else if (borne == body.borne) jumped = {};
    if (length(jumped) > kNear) jumped = body.left = body.speed = {};
    const Vector was = body.at + body.left;
    body.left = body.left - jumped;
    // It gets there without going beyond, and most of the way is behind it after nine steps.
    constexpr double kPull = 0.42;
    const double kept = std::exp(-kPull);
    for (int i = 0; i < passed; i++) {
        const Vector rush = body.speed + body.left * kPull;
        body.speed = (body.speed - rush * kPull) * kept;
        body.left = (body.left + rush) * kept;
    }
    constexpr double kThere = 0.05;  // pixels
    if (length(body.left) < kThere && length(body.speed) < kThere) body.left = body.speed = {};
    if (passed > 0) {
        const Vector before = std::exchange(body.went, (at + body.left - was) * (1.0 / passed));
        if (!flies || !body.flies) body.whirls = 0;
        if (flies && body.whole) tumble(body, passed);
        else lean(body, borne || body.borne ? body.went - before : Vector{}, passed);
    }
    body.at = at;
    body.him = him;
    body.borne = borne;
    body.flies = flies;
}

// Its top is late when it is moved, and swings a little too far. On its way up it leans against him.
void Tossing::lean(Body& body, const Vector& changed, int passed) {
    constexpr double kLate = 0.027, kPull = 0.0625, kRub = 0.22, kAgainst = 0.016, kMost = 0.26, kStill = 0.002;
    body.swing_x -= changed.x * kLate;
    body.swing_y -= changed.y * kLate;
    const double far = across_floor(body.left), much = far > 0 ? std::min(far * kAgainst, kMost) / far : 0;
    for (int i = 0; i < passed; i++) {
        body.swing_x += (-body.left.x * much - body.lean_x) * kPull - body.swing_x * kRub;
        body.swing_y += (-body.left.y * much - body.lean_y) * kPull - body.swing_y * kRub;
        body.lean_x += body.swing_x;
        body.lean_y += body.swing_y;
    }
    const double angle = std::hypot(body.lean_x, body.lean_y);
    if (angle < kStill && std::hypot(body.swing_x, body.swing_y) < kStill && far == 0) {
        body.lean_x = body.lean_y = body.swing_x = body.swing_y = 0;
        body.turn = {};
        return;
    }
    body.turn = angle > 0 ? turn_around({-body.lean_y / angle, body.lean_x / angle, 0}, angle) : Turn{};
}

// The way it flies, after a moment as fast as it will
void Tossing::tumble(Body& body, int passed) {
    constexpr double kFast = 0.13, kSooner = 0.04, kMoves = 0.3;
    const Vector way{body.went.x, body.went.y, 0};
    if (length(way) > kMoves) body.axis = unit({-way.y, way.x, 0});
    else if (body.whirls == 0) return;
    for (int i = 0; i < passed; i++) {
        body.whirls = std::min(body.whirls + kSooner, kFast);
        body.turn = turned(body.turn, turn_around(body.axis, body.whirls));
    }
}

Vector Tossing::flight_at(double x, double y) const {
    constexpr double kHere = 20;
    for (const Body& body : bodies_) {
        if (body.flies && std::hypot(body.x - x, body.y - y) < kHere) return body.went;
    }
    return {};
}

}  // namespace beyond
