#include "view/pot_shards.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/chance.h"
#include "view/matter.h"
#include "view/pot_paint.h"
#include "view/props.h"

namespace beyond {

namespace {

constexpr int kWaysOut = 8;
constexpr double kEighth = 3.14159265358979 / 4;

int number_of_way(const Vector& way) { return (static_cast<int>(std::lround(std::atan2(way.y, way.x) / kEighth)) + kWaysOut) % kWaysOut; }

}  // namespace

Vector BrokenPot::way_out(int number) { return {std::cos(number * kEighth), std::sin(number * kEighth), 0}; }

Breakage break_pot(const BrokenPot& pot, std::vector<Shard> pieces) {
    const PotForm& form = pot.form;
    const PotBlow& blow = pot.blow;
    const Vector& foot = pot.foot;
    const Turn& turn = pot.turn;
    constexpr double kRound = 5.9, kReach = 3.8;  // from the middle of a pot to its wall, and how far around its place the blow is felt most
    const Vector around{0, 0, pot.middle}, way = unit(Vector{blow.way.x, blow.way.y, 0}), aside{-way.y, way.x, 0}, up{0, 0, 1};
    const Turn undone{-turn.x, -turn.y, -turn.z, turn.w};
    // What it flew against lies before it, and what hits it comes from behind.
    const Vector to_hit = blow.kind == PotBlow::kDropped ? unit(Vector{way.x * 0.5, way.y * 0.5, -1}) : blow.kind == PotBlow::kThrown ? way : way * -1;
    const Vector hit = around + turned(to_hit, undone) * kRound, there = foot + around + to_hit * kRound;
    Breakage broken;
    broken.slants = pot.slants;
    broken.back = pot.back;
    broken.order = pot.order;
    broken.maker = pot.maker;
    broken.from = foot;
    const bool is_clay = pot.what == Breaks::kClayPot, is_skull = pot.what == Breaks::kSkull, is_glass = pot.what == Breaks::kGlobe;
    int number = 0;
    const auto roll = [&](int which) { return chance(form.name + 31 * number, form.floor, 4100 + which); };
    // Golden skulls and pumpkins stand in rows beside a wall. What flies against that, or onto the next plate, would stay there, so most of it bounces off to where the floor is free.
    const auto bounce_off = [&](FlyingShard& piece, const Vector& level, const Vector& whirled) {
        constexpr double kStays = 0.08, kSpreads = 0.4;
        if (!(pot.blocked >> number_of_way(piece.goes) & 1) || !pot.free || roll(7) < kStays) return;
        double most = -1e9;
        Vector course;
        for (int i = 0; i < kWaysOut; i++) {
            const Vector out = BrokenPot::way_out(i);
            const double good = dot(out, level) + roll(8 + i);
            if ((pot.free >> i & 1) && good > most) most = good, course = out;
        }
        course = unit(course + Vector{-course.y, course.x, 0} * (kSpreads * (2 * roll(16) - 1)));
        piece.goes = course * (0.80 + 0.80 * std::pow(roll(17), 1.5)) + up * std::max(piece.goes.z, 0.55 + 0.35 * roll(18));
        piece.whirls = cross(up, course) * (0.03 + 0.03 * roll(6)) + whirled * 0.06;
    };
    broken.pieces.reserve(pieces.size());
    for (Shard& body : pieces) {
        FlyingShard piece;
        body.break_edges(hit - body.middle);
        piece.at = foot + around + turned(body.middle - around, turn);
        piece.turn = turn;
        piece.was = {piece.at, turn};
        piece.matter = is_clay ? Matter::kClay : Matter::kBone;
        piece.shows = is_clay ? FlyingShard::kClay : is_skull ? FlyingShard::kBone : FlyingShard::kPaints;
        piece.picture = is_clay ? form.number : 0;
        if (is_glass) piece.rings = 1.55;
        if (pot.what == Breaks::kPumpkin || body.is_soft) piece.springs = 0.10, piece.rings = 0;
        piece.floor = pot.floor;
        piece.is_low = pot.is_low;
        piece.leans = pot.leans;
        piece.low = std::max(piece.at.z - body.far - pot.floor, 0.0);
        piece.body = std::move(body);
        const Vector from = piece.at - (foot + around), out = unit(from), level{out.x, out.y, 0};
        const double far = length(piece.at - there), near = std::exp(-far * far / (2 * kReach * kReach)), light = piece.body.is_chip ? 1.35 : piece.body.glass == Shard::kWholly ? 1.15 : 1;
        const double heavy = !is_clay && !piece.body.is_chip ? 0.4 : 1;  // What is thick turns slower, so more of it falls as it lay.
        const Vector whirled = Vector{2 * roll(0) - 1, 2 * roll(1) - 1, 2 * roll(2) - 1} * heavy;
        const bool is_foot = number == 0 && !pot.on_button;  // or the face of a skull
        switch (blow.kind) {
            case PotBlow::kStruck:
                piece.waits = static_cast<int>(far / 6);
                piece.goes = (way * (0.34 + 0.90 * near + 0.24 * roll(3)) + level * (0.46 + 0.40 * roll(4)) + up * (0.34 + 0.55 * roll(5) + 0.45 * std::max(out.z, 0.0))) * (blow.strong * light);
                piece.whirls = cross(up, way) * ((0.05 + 0.06 * roll(6)) * heavy) + whirled * 0.085;
                if (is_foot) piece.goes = (way * 0.26 + up * 0.20) * blow.strong, piece.whirls = cross(up, way) * (is_clay ? 0.05 : 0.012) + whirled * 0.02;
                break;
            case PotBlow::kDropped:
                piece.goes = Vector{blow.went.x, blow.went.y, 0} * (0.40 + 0.22 * roll(3)) + level * ((0.30 + 0.36 * roll(4)) * light) + up * ((0.30 + 0.55 * roll(5)) * (0.65 + 0.35 * out.z) * light);
                piece.whirls = blow.axis * (0.6 * blow.whirls) + whirled * 0.08;
                break;
            case PotBlow::kThrown: {
                const double side = dot(level, aside);
                piece.goes = way * (-(0.16 + 0.34 * roll(3)) * light) + aside * ((0.62 * side + 0.40 * (roll(4) - 0.5)) * light) + up * (0.30 * out.z + 0.12 + 0.30 * roll(5));
                piece.whirls = cross(up, way) * (-0.05 * roll(6)) + whirled * 0.085;
                break;
            }
            case PotBlow::kBlown:
                piece.goes = (way * (0.75 + 0.75 * roll(3)) + level * 0.55 + up * (0.70 + 0.70 * roll(5))) * (blow.strong * light);
                piece.whirls = whirled * 0.17;
                piece.soot = 0.45 + 0.55 * roll(6);
                if (is_foot) piece.goes = piece.goes * 0.7;
                break;
        }
        if (!is_clay && !is_foot) bounce_off(piece, level, whirled);
        broken.pieces.push_back(std::move(piece));
        number++;
    }
    return broken;
}

ShardLook look_of(const FlyingShard& piece) {
    constexpr double kOpens = 7, kFirst = 0.08, kClean = 6, kDusty = 30, kDust = 0.18, kSoot = 0.72;  // steps, and how much of the light dust and soot take
    const double part = std::clamp(piece.old / kOpens, 0.0, 1.0);
    ShardLook look;
    look.matter = piece.matter;
    look.u = piece.shows == FlyingShard::kPaints ? 0 : Props::kOnCanvas;  // Those say where they lie.
    look.opened = piece.shows == FlyingShard::kClay ? static_cast<float>(PotPaint::kOpened) : 0;  // The inner side of all others has the same colour in its light.
    look.open = piece.old > 0 ? kFirst + (1 - kFirst) * part * part * (3 - 2 * part) : 0;
    look.light = (1 - kDust * std::clamp((piece.old - kClean) / (kDusty - kClean), 0.0, 1.0)) * (1 - kSoot * piece.soot * part);
    return look;
}

}  // namespace beyond
