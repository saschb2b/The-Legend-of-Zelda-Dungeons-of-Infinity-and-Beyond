#include "view/tossing.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/pots.h"
#include "view/solid_things.h"

namespace beyond {

namespace {

constexpr double kNear = 40;    // from him: nothing further away is lifted, and what goes further at once was put somewhere else
constexpr double kInAir = 2;    // what is higher over the floor flies

// How he lifts something, step by step.
struct Key {
    double near = 0;            // from where it stood to him,
    double raised = 0;          // then as high as his hands can be while he bends down,
    double up = 0;              // and from there to over his head
    double high = 0;            // above that, in pixels of the game's picture: what it weighs, and how hard he heaves it
    double tips = 0;            // towards him, in degrees
};
constexpr Key kKeys[] = {
    {0, 0, 0, 0, 3},            // His hands are at it.
    {0, 0, 0, 0, 6},
    {0, 0, 0, 0, 8.5},
    {0, 0, 0, 0, 9.5},
    {0.32, 0, 0, 0, 9},         // It comes off the floor,
    {0.80, 0, 0, 0, 8},
    {1, 0, 0, 0, 7},            // and he has it against him.
    {1, 0, 0, -0.6, 6.5},
    {1, 0, 0, -1, 6},
    {1, 0, 0, -1, 6},
    {1, 0, 0, -0.85, 5.5},
    {1, 0, 0, -0.7, 5},
    {1, 0.20, 0, -0.3, 3},      // He begins to heave it up.
    {1, 0.55, 0, 0, 0},
    {1, 1, 0, 0, -3},
    {1, 1, 0.80, 0, -4},        // His arms go up, and it goes with them.
    {1, 1, 1, 1.5, 1},
    {1, 1, 1, 1, 5},
    {1, 1, 1, 0.3, 6},
    {1, 1, 1, -0.3, 4},
    {1, 1, 1, -0.35, 1},
    {1, 1, 1, -0.1, -1},
    {1, 1, 1, 0, -1},
    {1, 1, 1, 0, 0},
};
constexpr double kSteps = static_cast<double>(std::size(kKeys)), kArmsUp = 16;
// His drawing runs backwards when he puts it down. That is where it is then, in the same steps.
constexpr double kBack[] = {23, 23, 22, 20, 16.5, 16.1, 15, 14, 13, 11, 9, 7, 6.2, 5.3, 4, 4};

Key key_at(double step) {
    const double at = std::clamp(step - 1, 0.0, kSteps - 1), part = at - std::floor(at);
    const auto i = static_cast<size_t>(at);
    const Key &a = kKeys[i], &b = kKeys[std::min(i + 1, std::size(kKeys) - 1)];
    const auto mix = [part](double from, double to) { return from + (to - from) * part; };
    return {mix(a.near, b.near), mix(a.raised, b.raised), mix(a.up, b.up), mix(a.high, b.high), mix(a.tips, b.tips)};
}

double step_of(const Stand::Lifting& lifting) {
    constexpr double kLifts = 60.0 / 16, kPutsDown = 60.0 / 20, kLast = 5.99;  // steps for each of his pictures, and with which one he begins to put it down
    if (!lifting.puts_down) return 1 + static_cast<double>(lifting.picture) * kLifts;
    const double at = std::clamp((kLast - static_cast<double>(lifting.picture)) * kPutsDown, 0.0, static_cast<double>(std::size(kBack) - 1));
    const auto i = static_cast<size_t>(at);
    return kBack[i] + (kBack[std::min(i + 1, std::size(kBack) - 1)] - kBack[i]) * (at - static_cast<double>(i));
}

Vector middle_of(const Stand& stand) { return {stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z}; }
double across_floor(const Vector& way) { return std::hypot(way.x, way.y); }

double lowest_of(const Stand& stand) { return stand.form ? stand.top + stand.form->rows() : stand.touch.y - stand.touch.air; }

// Seen from the place where the game has him: to the east, to the south, and so far above the floor as in its picture.
Vector place_from(const Stand& hero, const Stand& stand) {
    return {stand.middle - hero.middle, stand.spot.foot - hero.y, stand.spot.foot - lowest_of(stand)};
}

// Where he has it against him while he bends down. He is a drawing, so that is a place in his drawing: how far to the right and how far before that it is
// over the floor, its lowest row when he takes it, and that row when his hands are as high as they can be then.
struct Hold {
    double aside, down, row, raised;
};
Hold hold_of(const Stand::Lifting& lifting, const Stand& stand) {
    constexpr double kBeside = 4.5;  // his knee and his elbow
    if (lifting.x) return {lifting.x * (kBeside + stand.touch.half), 1, -1, -2};
    return lifting.y > 0 ? Hold{0, 7, 3, -4.5} : Hold{0, -4, -5.5, -8};
}
Vector held_at(const Hold& hold, double raised, const Stand& hero, const TiltedCamera& camera) {
    const double feet = hero.spot.foot - hero.y, row = hold.row + (hold.raised - hold.row) * raised;
    const double rows = (hold.down - feet) * camera.cosine() / camera.upright() + feet - row;
    // An eye that goes around him sees it from its own side.
    const double east = static_cast<double>(camera.ahead().x), south = static_cast<double>(camera.ahead().y);
    return {-south * hold.aside - east * hold.down, east * hold.aside - south * hold.down, rows};
}

double weight_of(const Stand& stand) {
    constexpr double kHollow = 0.6;
    return static_cast<double>(stand.type->weighs) * (stand.form && stand.form->shape == ThingShape::kSkull ? kHollow : 1);
}

// The last picture tells where the hollow is, relative to the feet of this step. Centre the foot of the body there,
// allowing for how far its axis lies behind the front of it. Keep the shadow on the floor under it.
void seat_on(Stand& stand, const Stand& hero, const TiltedCamera& camera, const Tossing::Crown& crown, double up, double extra) {
    Breaks what{};
    int which = 0;
    const double deep = stand.breaks(what, which) ? turning_point(what, which).y : stand.form ? kPotY : 0;
    const auto ahead = camera.ahead();
    const Vector right{-ahead.y, ahead.x, 0};
    const Vector place = middle_of(hero) + right * crown.across + Vector{ahead.x, ahead.y, 0} * deep;
    // Clear the brim before coming across it.
    const Vector change = (place - middle_of(stand)) * (up * up);
    const double rows = (crown.up + extra - (stand.spot.foot - lowest_of(stand))) * up;
    stand.spot.aside += change.x;
    stand.spot.y += change.y;
    stand.spot.z += change.z;
    stand.spot.foot += rows;
    stand.touch.y += rows;
    stand.touch.air += rows;
    stand.on_hat = up == 1 && extra == 0;
}

}  // namespace

Vector Tossing::seen_at(const Stand& stand, const TiltedCamera& camera) {
    return middle_of(stand) + SolidThings::leaning(camera) * std::max(stand.spot.foot - lowest_of(stand), 0.0);
}

void Tossing::move(std::vector<Stand>& stands, const TiltedCamera& camera, int passed, const Crowns& crowns) {
    if (!find_hero(stands)) {
        bodies_.clear();
        return remember(stands, camera);
    }
    for (Body& body : bodies_) body.seen = false;
    for (Stand& stand : stands) {
        if (stand.type->weighs <= 0) continue;
        const Stand* const hero = find_hero_of(stands, stand);
        if (!hero) continue;
        const Vector him = middle_of(*hero);
        const bool flies = !stand.borne && !stand.raised && stand.spot.foot - lowest_of(stand) > kInAir;
        const bool is_near = stand.borne || across_floor(middle_of(stand) - him) < kNear;
        const Vector at = seen_at(stand, camera);
        auto known = std::find_if(bodies_.begin(), bodies_.end(), [&](const Body& body) { return body.instance == stand.instance; });
        if (known == bodies_.end()) {
            if (!is_near) continue;
            Body& body = bodies_.emplace_back();
            body.instance = stand.instance;
            body.whole = stand.form && SolidThings::is_whole(*stand.form);
            body.at = at;
            body.him = him;
            known = bodies_.end() - 1;
            body.is_new = true;
        }
        Body& body = *known;
        // The way from one hero to the other is none that he went.
        if (std::exchange(body.hero, hero->hero) != hero->hero) body.him = him;
        body.x = middle_of(stand).x;
        body.y = stand.spot.y;
        if (lift(body, stand, *hero, camera, passed)) {
            body.left = seen_at(stand, camera) - at;
            body.speed = {};
            hold(body, him, passed);
        } else {
            body.hidden = body.hidden && stand.borne && across_floor(body.left) > 0;
            follow(body, at, him, stand, flies, passed);
            stand.spot.aside += body.left.x;
            stand.spot.y += body.left.y;
            stand.spot.z += body.left.z;
        }
        const Crown& crown = crowns[static_cast<size_t>(std::clamp<int>(hero->hero, 0, Heroes::kMost - 1))];
        Key key{};
        if (stand.borne && crown.up > 0) {
            if (!body.borne) body.took = crown.heading;
            body.spun = std::remainder(crown.heading - body.took, 360.0);
            key = body.step > 0 ? key_at(body.step) : Key{1, 1, 1};
            if (body.step > 0 && !hero->lifting.puts_down) {
                key.up = std::clamp((body.step - 11.5) / 5.5, 0.0, 1.0);
                key.high = std::max(key.high, 3 * std::sin(3.14159265358979 * key.up));
            }
        }
        stand.spun = static_cast<float>(body.spun / 45);
        if (key.up > 0) {
            seat_on(stand, *hero, camera, crown, key.up, std::max(key.high, 0.0));
            body.left = seen_at(stand, camera) - at;
            body.speed = {};
            if (key.up == 1) body.turn = {};
        }
        body.at = at;
        body.him = him;
        body.borne = stand.borne;
        body.flies = flies;
        body.is_new = false;
        body.on = middle_of(stand);
        body.above = std::max(stand.spot.foot - lowest_of(stand), 0.0);
        body.seen = is_near || flies || !body.turn.is_none() || length(body.left) > 0;
        stand.turn = body.turn;
        stand.in_hands = body.in_hands;
        stand.behind_him = body.hidden;
        if (body.in_hands > 0 && key.up < 1) {
            // His drawing stands a little south of his place. Whatever is in it is as far from there for an eye that goes around him.
            const double feet = (hero->spot.foot - hero->y) * body.in_hands * (1 - key.up);
            stand.spot.aside += static_cast<double>(camera.ahead().x) * feet;
            stand.spot.y += (1 + static_cast<double>(camera.ahead().y)) * feet;
        }
        // The game draws it over him from the first moment on. What is before him while one sees his back stays behind his head until it is over that.
        if (!body.hidden) continue;
        stand.level = hero->level;
        stand.spot.order = std::min(stand.spot.order, hero->spot.order - 0.5);
    }
    bodies_.erase(std::remove_if(bodies_.begin(), bodies_.end(), [](const Body& body) { return !body.seen; }), bodies_.end());
    remember(stands, camera);
}

// While he lifts something or puts it down, and until it lies still over his head: puts it into his hands. False if he does not.
bool Tossing::lift(Body& body, Stand& stand, const Stand& hero, const TiltedCamera& camera, int passed) {
    const Stand::Lifting& lifting = hero.lifting;
    const bool does = lifting.picture >= 0, goes_on = !does && body.step >= kArmsUp && body.step + passed < kSteps;
    if (!stand.borne || (!does && !goes_on)) {
        body.step = 0;
        return false;
    }
    const Vector game = place_from(hero, stand);
    if (does && (body.step == 0 || lifting.puts_down)) {
        body.looks_x = stand.lifting.x, body.looks_y = stand.lifting.y;
        constexpr double kReach = 16;  // so far before him the game lays it down
        body.from = {kReach * body.looks_x + stand.middle - stand.x, kReach * body.looks_y + lowest_of(stand) - stand.y, 0};
        body.lower = 0;
        // What lay there was something else until now, and the game has made it where that lay.
        if (!lifting.puts_down && body.is_new) {
            body.from = {stand.start.x + stand.middle - stand.x - hero.middle, stand.start.y + lowest_of(stand) - stand.y - hero.y, 0};
        } else if (!lifting.puts_down) {
            const Vector was = body.on - middle_of(stand);
            body.from = {game.x + was.x, game.y + was.y, body.above};
            body.lower = was.z;
        }
    }
    body.step = does ? step_of(lifting) : body.step + passed;
    body.hidden = lifting.y < 0 && body.step < kArmsUp;
    Key key = key_at(body.step);
    const double weighs = weight_of(stand);
    key.near = std::min(key.near * (1.5 - 0.5 * weighs), 1.0);  // What is light is there sooner.
    body.in_hands = key.near;
    constexpr double kCarried = 18;  // the game's place of it over his head
    const double top = kCarried - (lowest_of(stand) - stand.y), high = key.high * (key.high < 0 ? weighs : 1);
    const Vector held = held_at(hold_of(lifting, stand), key.raised, hero, camera);
    const Vector near = body.from + (held - body.from) * key.near, over{0, 0, top};
    Vector at = near + (over - near) * key.up + Vector{0, 0, high};
    // On the floor it tips over the edge that is next to him.
    constexpr double kDegree = 3.14159265358979323846 / 180;
    const double tips = lifting.puts_down ? 0 : key.tips * kDegree, edge = stand.touch.half * 0.6, middle = stand.touch.half * 0.9, stands = 1 - key.near;
    const double back = (middle * std::sin(tips) - edge * (1 - std::cos(tips))) * stands;
    at = at + Vector{-body.looks_x * back, -body.looks_y * back, (edge * std::sin(tips) + middle * (1 - std::cos(tips))) * stands * camera.sine()};
    body.tips = {-body.looks_x * tips, -body.looks_y * tips, 0};
    const Vector way = at - game;
    stand.spot.aside += way.x;
    stand.spot.y += way.y;
    stand.spot.z += body.lower * (1 - key.near);
    stand.spot.foot += way.z;
    stand.touch.y += way.z;
    stand.touch.air = std::max(stand.touch.air + way.z, 0.0);
    return true;
}

// He has it, so it goes with him. When he walks off with it its top is late.
void Tossing::hold(Body& body, const Vector& him, int passed) {
    body.whirls = 0;
    if (passed <= 0) return;
    const Vector before = std::exchange(body.went, (him - body.him) * (1.0 / passed));
    lean(body, body.went - before, {}, passed);
}

// Whatever else the game does to it at once is a way that it still has to go. With the player it goes at once, and where it flies as well.
void Tossing::follow(Body& body, const Vector& at, const Vector& him, const Stand& stand, bool flies, int passed) {
    const bool borne = stand.borne;
    Vector jumped = at - body.at;
    if (borne && body.borne) jumped = stand.form ? jumped - (him - body.him) : Vector{};  // A drawing goes up and down with his.
    else if (borne == body.borne) jumped = {};
    if (length(jumped) > kNear) jumped = body.left = body.speed = {};
    const Vector was = body.at + body.left;
    body.left = body.left - jumped;
    if (borne) body.in_hands = 1;
    // It gets there without going beyond, and most of the way is behind it after nine steps.
    constexpr double kPull = 0.42;
    const double kept = std::exp(-kPull);
    for (int i = 0; i < passed; i++) {
        const Vector rush = body.speed + body.left * kPull;
        body.speed = (body.speed - rush * kPull) * kept;
        body.left = (body.left + rush) * kept;
        if (!borne) body.in_hands *= kept;
    }
    constexpr double kThere = 0.05;  // pixels
    if (length(body.left) < kThere && length(body.speed) < kThere) body.left = body.speed = {};
    if (body.in_hands < 0.01) body.in_hands = 0;
    if (passed <= 0) return;
    body.tips = {};
    const Vector before = std::exchange(body.went, (at + body.left - was) * (1.0 / passed));
    if (!flies || !body.flies) body.whirls = 0;
    if (flies && body.whole) return tumble(body, passed);
    constexpr double kAgainst = 0.016, kMost = 0.26;
    const double far = across_floor(body.left), much = far > 0 ? std::min(far * kAgainst, kMost) / far : 0;
    lean(body, borne || body.borne ? body.went - before : Vector{}, body.left * -much, passed);
}

// Its top is late when it is moved, and swings a little too far before it leans like that.
void Tossing::lean(Body& body, const Vector& changed, const Vector& to, int passed) {
    constexpr double kLate = 0.027, kPull = 0.0625, kRub = 0.22, kStill = 0.002;
    body.swing_x -= changed.x * kLate;
    body.swing_y -= changed.y * kLate;
    for (int i = 0; i < passed; i++) {
        body.swing_x += (to.x - body.lean_x) * kPull - body.swing_x * kRub;
        body.swing_y += (to.y - body.lean_y) * kPull - body.swing_y * kRub;
        body.lean_x += body.swing_x;
        body.lean_y += body.swing_y;
    }
    if (std::hypot(body.lean_x, body.lean_y) < kStill && std::hypot(body.swing_x, body.swing_y) < kStill && across_floor(to) == 0) body.lean_x = body.lean_y = body.swing_x = body.swing_y = 0;
    const double x = body.lean_x + body.tips.x, y = body.lean_y + body.tips.y, angle = std::hypot(x, y);
    body.turn = angle > 0 ? turn_around({-y / angle, x / angle, 0}, angle) : Turn{};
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

void Tossing::remember(const std::vector<Stand>& stands, const TiltedCamera& camera) {
    last_.clear();
    for (const Stand& stand : stands) {
        if (stand.type->weighs <= 0 || !stand.form) continue;
        Last& one = last_.emplace_back();
        one.instance = stand.instance;
        one.x = stand.x, one.y = stand.y;
        one.corner = SolidThings::seen_at(stand, camera);
        one.nearer = SolidThings::in_hands(stand, -1, camera);
        one.on = middle_of(stand);
        one.above = std::max(stand.spot.foot - lowest_of(stand), 0.0);
        one.turn = stand.turn;
        one.borne = stand.borne;
        one.breaks = stand.breaks(one.what, one.which);
        if (stand.pot) {
            one.pot = *stand.pot;
            one.pot.turned = (one.pot.turned + static_cast<int>(std::lround(stand.spun * PotForm::kSides / 8)) + PotForm::kSides) % PotForm::kSides;
        }
        one.order = stand.spot.order;
        one.low = stand.low;
        const auto body = std::find_if(bodies_.begin(), bodies_.end(), [&](const Body& known) { return known.instance == stand.instance; });
        if (body == bodies_.end()) continue;
        one.went = body->went;
        one.flies = body->flies;
        if (body->whirls > 0) one.axis = body->axis, one.whirls = body->whirls;
    }
}

const Tossing::Last* Tossing::last_at(double x, double y, const std::function<bool(int)>& is_gone) const {
    constexpr double kHere = 14;  // The fastest go five pixels in a step.
    const Last* found = nullptr;
    double nearest = kHere;
    for (const Last& one : last_) {
        const double far = std::hypot(one.x - x, one.y - y);
        if (far >= nearest || !is_gone(one.instance)) continue;
        nearest = far;
        found = &one;
    }
    return found;
}

}  // namespace beyond
