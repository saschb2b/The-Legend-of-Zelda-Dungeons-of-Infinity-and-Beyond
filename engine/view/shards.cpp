#include "view/shards.h"

#include <algorithm>
#include <array>

namespace beyond {

namespace {

// The three ways of a body, as they lie now
struct Ways {
    explicit Ways(const Turn& turn) : across(turned(Vector{1, 0, 0}, turn)), down(turned(Vector{0, 1, 0}, turn)), up(turned(Vector{0, 0, 1}, turn)) {}
    Vector there(const Vector& own) const { return across * own.x + down * own.y + up * own.z; }
    Vector across, down, up;
};

// How easily a body turns as it lies now (Shard::eases)
struct Eases {
    Eases(const double (&own)[6], const Ways& ways) {
        const Vector a = ways.across * own[0] + ways.down * own[3] + ways.up * own[4], b = ways.across * own[3] + ways.down * own[1] + ways.up * own[5], c = ways.across * own[4] + ways.down * own[5] + ways.up * own[2];
        x = a * ways.across.x + b * ways.down.x + c * ways.up.x;
        y = a * ways.across.y + b * ways.down.y + c * ways.up.y;
        z = a * ways.across.z + b * ways.down.z + c * ways.up.z;
    }
    Vector turned_by(const Vector& way) const { return {dot(x, way), dot(y, way), dot(z, way)}; }
    Vector x, y, z;
};

// The two ends of a piece from its middle, the one that is furthest away that way and the one on the other side, as it lies now
struct Ends {
    Ends(const FlyingShard& piece, const Vector& way) {
        const Ways ways(piece.turn);
        const Vector own{dot(ways.across, way), dot(ways.down, way), dot(ways.up, way)};
        double far = 0, near = 0;
        for (const Vector& point : piece.body.points) {
            const double at = dot(point, own);
            if (at > far) far = at, ahead = point;
            if (at < near) near = at, back = point;
        }
        ahead = ways.there(ahead), back = ways.there(back);
    }
    Vector ahead, back;
};

// Whether a wall is on one of its four sides, as far as it reaches
bool touches_wall(const FlyingShard& piece, const Breakage::Ground& ground) {
    for (const Vector& way : {Vector{1, 0, 0}, Vector{0, 1, 0}}) {
        const Ends ends(piece, way);
        for (const Vector& end : {ends.ahead, ends.back}) {
            if (ground(piece, piece.at.x + end.x, piece.at.y + end.y).kind == Breakage::Spot::kWall) return true;
        }
    }
    return false;
}

// The last row of all that it lies on or reaches over with one of its corners (FlyingShard::order)
double row_below(const FlyingShard& piece, const Breakage::Ground& ground) {
    const Ways ways(piece.turn);
    double row = ground(piece, piece.at.x, piece.at.y).order;
    for (const Vector& point : piece.body.points) {
        const Vector there = piece.at + ways.there(point);
        row = std::max(row, ground(piece, there.x, there.y).order);
    }
    return row;
}

// What of a push does not go into a wall beside it
Vector past_walls(const FlyingShard& piece, Vector push) {
    if (piece.at_wall[0] & (push.x < 0 ? FlyingShard::kBefore : FlyingShard::kBehind)) push.x = 0;
    if (piece.at_wall[1] & (push.y < 0 ? FlyingShard::kBefore : FlyingShard::kBehind)) push.y = 0;
    return push;
}

// So far it is inside of a circle around something, the way out of that, and the same without what goes into a wall beside it: along that wall if nothing else
// is left, and nothing in a corner
struct Aside {
    Aside(const FlyingShard& piece, double x, double y, double wide) : away{piece.at.x - x, piece.at.y - y, 0}, inside(wide - length(away)) {
        const Vector straight = unit(length(away) > 0.1 ? away : Vector{piece.goes.x + 0.01, piece.goes.y + 0.02, 0});
        way = past_walls(piece, straight);
        if (length(way) < 0.5) way = past_walls(piece, way.x == 0 ? Vector{0, straight.y < 0 ? -1.0 : 1.0, 0} : Vector{straight.x < 0 ? -1.0 : 1.0, 0, 0}), is_along = true;
    }
    Vector away, way;
    double inside;
    bool is_along = false;
};
constexpr double kAside = 0.32, kInside = 0.001;  // So far it goes in a step, and less than that is nothing.

// Out of a wall by the shortest way, and over its corner where no straight one leads out. A pot in front of one reaches into it as the room has it, so some of its
// pieces begin there. False if there is none
bool leave_wall(FlyingShard& piece, const Breakage::Ground& ground) {
    constexpr int kFar = 12;
    constexpr double kEach = 0.8, kOver = 0.7;
    constexpr double kWays[2][4][2] = {{{0, 1}, {1, 0}, {-1, 0}, {0, -1}}, {{-kOver, kOver}, {kOver, kOver}, {-kOver, -kOver}, {kOver, -kOver}}};
    for (const auto& ways : kWays) {
        for (int far = 1; far <= kFar; far++) {
            for (const auto& one : ways) {
                const Vector way{one[0], one[1], 0};
                if (ground(piece, piece.at.x + way.x * far, piece.at.y + way.y * far).kind == Breakage::Spot::kWall) continue;
                piece.at = piece.at + way * std::min(kEach, static_cast<double>(far));
                piece.goes = piece.goes + way * std::max(-dot(piece.goes, way), 0.0);
                return true;
            }
        }
    }
    return false;
}

}  // namespace

// Everything about a body follows from its faces: with its middle each of them is a small pyramid.
void Shard::weigh() {
    double all = 0;
    Vector sum;
    double along[6] = {};  // xx, yy, zz, xy, xz, yz
    const auto each = [&](auto act) {
        for (const Face& face : faces) {
            const auto point = [&](size_t k) { return points[face.points[k]]; };
            act(point(0), point(1), point(2));
            act(point(0), point(2), point(3));
        }
    };
    each([&](const Vector& a, const Vector& b, const Vector& c) {
        const double part = dot(a, cross(b, c)) / 6;
        all += part;
        sum = sum + (a + b + c) * (part / 4);
    });
    weight = all;
    middle = sum * (1 / std::max(all, 1e-6));
    far = 0;
    for (Vector& point : points) {
        point = point - middle;
        far = std::max(far, length(point));
    }
    for (Face& face : faces) {
        const auto point = [&](size_t k) { return points[face.points[k]]; };
        face.out = cross(point(2) - point(0), point(3) - point(1));
        face.middle = (point(0) + point(1) + point(2) + point(3)) * 0.25;
    }
    each([&](const Vector& a, const Vector& b, const Vector& c) {
        const double part = dot(a, cross(b, c)) / 120;
        const Vector d = a + b + c;
        const auto add = [&](int number, double Vector::*one, double Vector::*other) { along[number] += part * (d.*one * (d.*other) + a.*one * (a.*other) + b.*one * (b.*other) + c.*one * (c.*other)); };
        add(0, &Vector::x, &Vector::x), add(1, &Vector::y, &Vector::y), add(2, &Vector::z, &Vector::z);
        add(3, &Vector::x, &Vector::y), add(4, &Vector::x, &Vector::z), add(5, &Vector::y, &Vector::z);
    });
    const double each_of = 1 / std::max(all, 1e-6), xx = (along[1] + along[2]) * each_of, yy = (along[0] + along[2]) * each_of, zz = (along[0] + along[1]) * each_of;
    const double xy = -along[3] * each_of, xz = -along[4] * each_of, yz = -along[5] * each_of;
    const double whole = std::max(xx * (yy * zz - yz * yz) - xy * (xy * zz - yz * xz) + xz * (xy * yz - yy * xz), 1e-9);
    eases[0] = (yy * zz - yz * yz) / whole, eases[1] = (xx * zz - xz * xz) / whole, eases[2] = (xx * yy - xy * xy) / whole;
    eases[3] = (xz * yz - xy * zz) / whole, eases[4] = (xy * yz - xz * yy) / whole, eases[5] = (xy * xz - xx * yz) / whole;
}

void Shard::break_edges(const Vector& hit) {
    constexpr double kReach = 9, kWhole = 1.2;
    for (size_t i = 0; i < breaks.size(); i++) points[i] = points[i] + breaks[i] * std::clamp(kWhole - length(points[i] - hit) / kReach, 0.0, 1.0);
}

bool Breakage::rests() const {
    return std::all_of(pieces.begin(), pieces.end(), [](const FlyingShard& piece) { return piece.rests || piece.is_gone; });
}

void Breakage::fly(FlyingShard& piece, double part) const {
    piece.goes.z -= kFalls * part;
    const double before = piece.at.z;
    piece.at = piece.at + piece.goes * part;
    const double falls = before - piece.at.z;
    if (falls > 0 && piece.leans > 0) {
        const double comes = std::min(piece.leans, falls * slants);
        piece.at = piece.at + back * comes;
        piece.leans -= comes;
    }
    const Vector half = piece.whirls * (part / 2);  // as good as its sine
    if (dot(half, half) > 1e-11) piece.turn = turned(piece.turn, even({half.x, half.y, half.z, 1}));
}

// Whatever of it is below the floor pushes it up: the one that comes down fastest first. It bounces, and it drags.
void Breakage::meet_floor(FlyingShard& piece, bool is_last) {
    constexpr double kHard = 0.45, kDrags = 0.55, kDeep = 0.02, kNear = 0.05;
    constexpr int kMost = 64, kRounds = 5;
    const double high = piece.at.z - piece.floor;
    if (!is_last && high > piece.body.far) return;
    std::array<Vector, kMost> touches;
    size_t count = 0;
    double lowest = 1e9;
    // Only their heights are asked of all of them.
    const Ways ways(piece.turn);
    const Vector up{ways.across.z, ways.down.z, ways.up.z};
    for (const Vector& point : piece.body.points) {
        const double own = high + dot(point, up);
        lowest = std::min(lowest, own);
        if (own < kNear && count < touches.size()) touches[count++] = ways.there(point);
    }
    piece.low = lowest;
    if (lowest > 0 || piece.falls) return;
    const Eases eases(piece.body.eases, ways);
    bool has_hit = false;
    for (int round = 0; round < kRounds; round++) {
        double fastest = -1e-4;
        const Vector* first = nullptr;
        for (size_t i = 0; i < count; i++) {
            const double comes = piece.goes.z + piece.whirls.x * touches[i].y - piece.whirls.y * touches[i].x;
            if (comes < fastest) fastest = comes, first = &touches[i];
        }
        if (!first) break;
        const Vector at = *first, up_there{0, 0, 1};
        // A push of 1 there makes it whirl so, and moves that place so much that way.
        const auto whirls_by = [&](const Vector& way) { return eases.turned_by(cross(at, way)); };
        const auto moves_by = [&](const Vector& way, const Vector& whirls) { return 1 + dot(cross(whirls, at), way); };
        const Vector lifts = whirls_by(up_there);
        const double push = -fastest * (1 + (fastest < -kHard ? piece.springs : 0)) / moves_by(up_there, lifts);
        piece.goes.z += push;
        piece.whirls = piece.whirls + lifts * push;
        has_hit = has_hit || fastest < -kHard;
        piece.meets = std::max(piece.meets, -fastest);
        const Vector slides{piece.goes.x + piece.whirls.y * at.z - piece.whirls.z * at.y, piece.goes.y + piece.whirls.z * at.x - piece.whirls.x * at.z, 0};
        const double fast = length(slides);
        if (fast < 1e-5) continue;
        const Vector way = slides * (-1 / fast), drags = whirls_by(way);
        const double held = std::min(kDrags * push, fast / moves_by(way, drags));
        piece.goes = piece.goes + way * held;
        piece.whirls = piece.whirls + drags * held;
    }
    if (has_hit) piece.bounces++;
    if (lowest < -kDeep) piece.at.z -= lowest + kDeep, piece.low = -kDeep;
    // What rocks and turns on the floor rubs on it.
    constexpr double kRubs = 0.97, kTwists = 0.93;
    piece.whirls = {piece.whirls.x * kRubs, piece.whirls.y * kRubs, piece.whirls.z * kTwists};
}

// A wall stops it, and most of its speed stays there. Where the floor is deeper it falls on.
bool Breakage::meet_ground(FlyingShard& piece, const Ground& ground) {
    constexpr double kComesBack = 0.28, kOut = 0.5, kUp = 0.4, kThrough = 0.3, kSinks = 6, kQuick = 0.2;
    if (piece.is_known()) return true;
    piece.known = 0;
    piece.is_in_wall = false;
    Spot here = ground(piece, piece.at.x, piece.at.y);
    if (piece.falls && piece.low < -kThrough && here.kind != Spot::kGone) {
        // It is below the edge already, and does not come up again.
        piece.at.x = piece.was.at.x, piece.at.y = piece.was.at.y;
        piece.goes.x = piece.goes.y = 0;
        here = ground(piece, piece.at.x, piece.at.y);
    }
    if (here.kind == Spot::kWall) {
        // It was too fast, and starts anew from where it was.
        const Vector& was = piece.was.at;
        const bool is_across = ground(piece, piece.at.x, was.y).kind == Spot::kWall, is_down = !is_across || ground(piece, was.x, piece.at.y).kind == Spot::kWall;
        if (is_across) piece.at.x = was.x, piece.goes.x *= -kComesBack;
        if (is_down) piece.at.y = was.y, piece.goes.y *= -kComesBack;
        here = ground(piece, piece.at.x, piece.at.y);
        if (here.kind == Spot::kWall) {
            piece.is_in_wall = leave_wall(piece, ground);
            return !piece.is_in_wall;  // Where a pot stands with walls all around, its pieces lie there as well.
        }
    }
    piece.falls = here.kind == Spot::kGone;
    piece.under = piece.falls && here.is_wet && piece.low < -kThrough ? piece.under + 1 : 0;
    if (piece.falls) {
        piece.is_gone = piece.low < -kSinks;
        return false;
    }
    piece.floor = piece.age > kLongest ? here.floor : std::min(here.floor, piece.floor + kUp);
    piece.is_low = here.is_low;
    if (here.pushes() && piece.low < kUp) {
        const Vector push{here.push_x, here.push_y, 0};
        const double fast = length(push), lacks = fast - dot(piece.goes, push) / fast;
        piece.goes = piece.goes + push * (std::clamp(lacks, 0.0, kQuick) / fast);
    }
    if (here.around > piece.body.far && piece.floor == here.floor) {
        piece.known_x = piece.at.x, piece.known_y = piece.at.y, piece.known = here.around - piece.body.far;
        piece.order = piece.beside[0] = piece.beside[1] = here.order;
        piece.at_wall[0] = piece.at_wall[1] = 0;
        return true;
    }
    // One way after the other: nothing goes far in two steps.
    const bool is_down = piece.age % 2 != 0;
    double Vector::*const way = is_down ? &Vector::y : &Vector::x;
    piece.beside[is_down] = FlyingShard::kAnywhere;
    const Ends ends(piece, is_down ? Vector{0, 1, 0} : Vector{1, 0, 0});
    piece.at_wall[is_down] = 0;
    for (const double side : {-1.0, 1.0}) {
        const Vector& end = side > 0 ? ends.ahead : ends.back;
        const Spot found = ground(piece, piece.at.x + end.x, piece.at.y + end.y);
        piece.beside[is_down] = std::max(piece.beside[is_down], found.order);
        // One that is there may also be on another side of it.
        if (found.kind != Spot::kWall || ground(piece, piece.at.x + (is_down ? 0 : end.x), piece.at.y + (is_down ? end.y : 0)).kind != Spot::kWall) continue;
        if (piece.goes.*way * side > 0) piece.goes.*way *= -kComesBack;
        piece.at.*way -= side * kOut;  // out of it, a little each time
        piece.at_wall[is_down] |= side < 0 ? FlyingShard::kBefore : FlyingShard::kBehind;
    }
    bool is_in_wall = piece.at_wall[is_down] != 0;
    if (piece.at_wall[is_down] == (FlyingShard::kBefore | FlyingShard::kBehind)) {
        // Between two of them it lies in the middle.
        constexpr double kMuch = 1;
        const auto reaches_in = [&](double end) {
            const double there = end < 0 ? std::min(end + kMuch, 0.0) : std::max(end - kMuch, 0.0);
            return ground(piece, piece.at.x + (is_down ? 0 : there), piece.at.y + (is_down ? there : 0)).kind == Spot::kWall;
        };
        const bool is_before = reaches_in(ends.back.*way), is_behind = reaches_in(ends.ahead.*way);
        is_in_wall = is_before != is_behind;
        if (is_in_wall) piece.at.*way += is_before ? kOut : -kOut;
    }
    piece.order = std::max({here.order, piece.beside[0], piece.beside[1]});
    if ((here.pushes() && !(here.gives_in && piece.age > kLongest)) || piece.floor != here.floor) return false;
    return !is_in_wall || piece.age > kLongest + kPatient;  // Then it lies there if others do not let it out.
}

bool Breakage::give_way(FlyingShard& piece, double x, double y, double wide) {
    const Aside aside(piece, x, y, wide);
    if (aside.inside < kInside) return false;
    if (length(aside.way) > 0) piece.at = piece.at + unit(aside.way) * std::min(aside.inside, kAside);
    return true;
}

// Between a wall and that there is no place, so it goes along the wall until it is past it. If it chose anew in every step it would turn back in a corner,
// and between two of them.
bool Breakage::leave_free(FlyingShard& piece, const Vector& treasure) {
    const Aside aside(piece, treasure.x, treasure.y, reach_of(piece));
    if (aside.inside < kInside) return false;
    Vector way = past_walls(piece, piece.passes);
    if (length(way) == 0) {
        way = aside.way;
        if (length(way) == 0) {
            // Out of the corner where that is the shorter way
            const auto out = [&](int side) { return piece.at_wall[side] == FlyingShard::kBefore ? 1.0 : piece.at_wall[side] == FlyingShard::kBehind ? -1.0 : 0.0; };
            way = std::fabs(aside.away.x) < std::fabs(aside.away.y) ? Vector{out(0), 0, 0} : Vector{0, out(1), 0};
        }
        if (aside.is_along) piece.passes = way;
    }
    if (length(way) > 0) piece.at = piece.at + unit(way) * std::min(aside.inside, kAside);
    return true;
}

// Between two that lie side by side each of them would send it back to the other. So it goes out across the line between them, at its own side, or at the other one if there is
// a wall, and keeps to that.
void Breakage::leave_both(FlyingShard& piece, const Vector& one, const Vector& other) {
    const Vector along = unit({other.x - one.x, other.y - one.y, 0}), across{-along.y, along.x, 0};
    if (std::fabs(dot(piece.passes, across)) < 0.5) piece.passes = across * (dot(piece.at - one, across) < 0 ? -1.0 : 1.0);
    if (length(past_walls(piece, piece.passes)) < 0.5) piece.passes = piece.passes * -1.0;
    piece.at = piece.at + past_walls(piece, piece.passes) * kAside;
}

void Breakage::part() {
    constexpr double kLow = 1.6, kEach = 0.16, kWakes = 0.4;
    constexpr int kWakesUntil = 55;  // Later what lies still only slides.
    // The first of them that a piece is too near to, or the first after that one and beside it
    const auto next_to = [&](const FlyingShard& piece, const Vector* last) -> const Vector* {
        constexpr double kBeside = 4;
        for (const Vector* one = last ? last + 1 : treasures.data(); one != treasures.data() + treasures.size(); one++) {
            const bool is_near = reach_of(piece) - std::hypot(piece.at.x - one->x, piece.at.y - one->y) >= kInside;
            if (is_near && (!last || std::hypot(one->x - last->x, one->y - last->y) > kBeside)) return one;
        }
        return nullptr;
    };
    const auto is_down = [](const FlyingShard& piece) { return !piece.is_gone && !piece.falls && piece.waits <= 0 && piece.low <= kLow; };
    for (FlyingShard& piece : pieces) {
        piece.is_leaving = piece.is_in_wall;
        if (!is_down(piece)) continue;
        const Vector* const first = next_to(piece, nullptr), * const second = first ? next_to(piece, first) : nullptr;
        if (second) leave_both(piece, *first, *second), piece.is_leaving = true;
        else if (first) piece.is_leaving = leave_free(piece, *first) || piece.is_leaving;
        if (!piece.is_leaving) piece.passes = {};
        else if (piece.age < kLongest) piece.rests = false, piece.calm = 0;
    }
    for (size_t i = 0; i < pieces.size(); i++) {
        FlyingShard& one = pieces[i];
        if (!is_down(one)) continue;
        for (size_t k = i + 1; k < pieces.size(); k++) {
            FlyingShard& other = pieces[k];
            if (!is_down(other) || (one.rests && other.rests) || std::fabs(one.floor - other.floor) > kLow) continue;
            const Vector away{one.at.x - other.at.x, one.at.y - other.at.y, 0};
            const double wide = (one.body.far + other.body.far) * kHalf;
            if (dot(away, away) >= wide * wide) continue;
            const double inside = wide - length(away);
            const Vector way = length(away) > 0.05 ? unit(away) : unit(Vector{std::cos(static_cast<double>(i + 3 * k)), std::sin(static_cast<double>(i + 3 * k)), 0});
            const auto stays = [](const FlyingShard& piece) { return piece.is_leaving || piece.at_wall[0] || piece.at_wall[1]; };
            const bool is_held = stays(one), is_other = stays(other);
            const double much = std::min(inside, 2 * kEach), share = is_held != is_other ? (is_held ? 0 : 1) : other.body.weight / std::max(one.body.weight + other.body.weight, 1e-6);
            one.at = one.at + past_walls(one, way * (much * share));
            other.at = other.at + past_walls(other, way * (much * (share - 1)));
            if (inside > kWakes && age_ < kWakesUntil) one.rests = other.rests = false;
        }
    }
}

void Breakage::stay_out(const Ground& ground) {
    constexpr double kEdge = 0.3;
    for (FlyingShard& piece : pieces) {
        const Vector& was = piece.was.at;
        if (!piece.rests || piece.is_gone || (piece.at.x == was.x && piece.at.y == was.y) || piece.is_known()) continue;
        const Spot here = ground(piece, piece.at.x, piece.at.y);
        const bool is_free = here.kind != Spot::kWall && !here.pushes(), is_edge = here.kind == Spot::kGone || std::fabs(here.floor - piece.floor) > kEdge;
        if (is_free && is_edge && piece.age < kLongest) {
            piece.rests = false;  // It goes over that.
            continue;
        }
        if (is_free && !is_edge && !touches_wall(piece, ground)) piece.order = row_below(piece, ground);
        else piece.at.x = was.x, piece.at.y = was.y;
    }
}

// It lies still when it has hardly moved for a while.
void Breakage::calm_down(FlyingShard& piece, bool may_rest, int longest) {
    constexpr double kStill = 0.05, kTurns = 0.5, kTall = 4.4, kTips = 0.05;
    constexpr int kSteps = 5, kTires = 45, kTipsUntil = 75;
    if (piece.low > 0.06) {
        piece.calm = 0;
        return;
    }
    if (piece.age > kTires && may_rest) {
        const double less = 1 - 0.10 * std::min(piece.age - kTires, kLongest - kTires) / (kLongest - kTires);
        piece.goes = piece.goes * less;
        piece.whirls = piece.whirls * less;
    }
    piece.calm = length(piece.goes) + kTurns * piece.body.far * length(piece.whirls) < kStill ? piece.calm + 1 : 0;
    if (!may_rest) {
        piece.calm = 0;
        piece.is_gone = piece.age > 2 * kLongest;  // It does not get out of there.
        return;
    }
    if (piece.calm < kSteps && piece.age < longest) return;
    if (piece.age < kTipsUntil && piece.at.z - piece.floor > kTall / 2) {
        // It stands on its edge. There it does not stay for long.
        const Vector over = turned(Vector{0, 0, 1}, piece.turn);
        piece.whirls = piece.whirls + unit(std::hypot(over.x, over.y) > 0.05 ? Vector{-over.y, over.x, 0} : Vector{1, 0, 0}) * kTips;
        piece.calm = 0;
        return;
    }
    piece.rests = true;
    piece.goes = piece.whirls = {};
    piece.at.z -= piece.low;  // It touches the floor.
    piece.low = 0;
}

void Breakage::step(const Ground& ground) {
    constexpr int kParts = 2, kApart = 6;
    age_++;
    for (FlyingShard& piece : pieces) {
        piece.was = {piece.at, piece.turn};
        piece.meets = 0;
        piece.old++, piece.age++;
        if (piece.rests || piece.is_gone) continue;
        if (piece.waits > 0) {
            piece.waits--;
            continue;
        }
        for (int i = 1; i <= kParts; i++) {
            fly(piece, 1.0 / kParts);
            meet_floor(piece, i == kParts);
        }
        const bool may_rest = meet_ground(piece, ground);
        // It takes a while to find out where one lies, so those that still move at the end do not all stop in the same step.
        const int longest = kLongest - static_cast<int>(&piece - pieces.data()) % kApart;
        if (!piece.is_gone) calm_down(piece, may_rest, longest);
        if (!piece.rests || piece.is_known()) continue;
        // Others may have pushed it into a wall since it has met one.
        if (piece.age < kLongest && touches_wall(piece, ground)) piece.rests = false, piece.calm = 0;
        else piece.order = row_below(piece, ground);
    }
    part();
    stay_out(ground);
}

}  // namespace beyond
