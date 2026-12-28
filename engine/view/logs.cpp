#include "view/logs.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/matter.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Skin = Modeller::Skin;
using Paint = Modeller::Paint;
constexpr double kPi = 3.14159265358979;
constexpr double kKnot = 9, kRope = 1.05;  // from the end of its place to the middle of a rope, and half as wide as that
constexpr double kGroove = 5.5;            // and to the groove that somebody has cut around it further out. No rope lies in there.

double mix(double one, double other, double part) { return one + part * (other - one); }
double softly(double part) { return part <= 0 ? 0 : part >= 1 ? 1 : part * part * (3 - 2 * part); }

// One log without its bark: round, a little bent, and between its ropes so many feet have gone over it that its back has sunk there, without any edge.
class Log {
public:
    Log(double length, bool across, int seed, bool is_fine) : length_(length), seed_(seed), across_(across), fine_(is_fine) {}
    double own(int which) const { return chance(seed_, which, 264); }
    double end(bool last) const { return last ? length_ - 2.7 - 0.6 * own(3) : 2.7 + 0.6 * own(2); }
    double from(bool last, double along) const { return last ? length_ - along : along; }  // that end

    // How much of its back is gone
    double worn(double along) const { return deep_ * softly((std::min(along, length_ - along) - kKnot - kRope) / 3.4); }
    // A place on it: how far along it, how far around from its back towards the south or the east, how thick it is there, and how far over its wood
    Vector at(double along, double angle, double thick, double over = 0) const {
        const double part = along / length_, far = radius_ * thick * uneven(along, angle) + over, up = std::cos(angle) * far;
        const double aside = middle_ + lean_ * (part - 0.5) + bent_ * std::sin(part * 3 + seed_) + std::sin(angle) * far, z = axis_ + up * (up > 0 ? 1 - worn(along) : 1);
        return across_ ? Vector{along, aside, z} : Vector{aside, along, z};
    }
    // Where its surface looks there. `along_it`: so much towards its other end
    Vector way(double along, double angle, double along_it = 0) const {
        const double up = std::cos(angle), sinks = up > 0 ? radius_ * up * (worn(along + 0.1) - worn(along - 0.1)) / 0.2 : 0, aside = std::sin(angle) * (up > 0 ? 1 - worn(along) : 1);
        return unit(across_ ? Vector{along_it + sinks, aside, up} : Vector{aside, along_it + sinks, up});
    }
    double radius() const { return radius_; }

private:
    // No log is quite round.
    double uneven(double along, double angle) const { return fine_ ? 1 + 0.025 * std::sin(along * 0.55 + seed_) + 0.02 * std::sin(angle * 3 + seed_) : 1; }

    double length_;
    int seed_;
    bool across_, fine_;
    // Of those that lie from west to east each hides most of the gap behind it. Between crooked ones it would be thinner than a pixel of a small screen here and
    // there, and crawl while he walks. So in the lighter qualities they are straight, and one sees a little of every gap.
    bool straight_ = across_ && !fine_;
    double radius_ = straight_ ? 2.5 : 2.4 + 0.2 * own(0), deep_ = 0.36 + 0.1 * own(14), middle_ = kTile / 2 + 0.4 * (own(1) - 0.5), axis_ = kLogHigh + 0.45 - radius_, lean_ = straight_ ? 0 : 0.9 * (own(4) - 0.5), bent_ = fine_ ? 0.5 * (own(5) - 0.5) : 0;
};

}  // namespace

// In the drawing each log is 26 pixels long, half as wide as the way from one to the next, and dark lies between them. The same wood goes from one of its round ends to
// the other. Near both of them a groove goes around it, and further in lies the rope that goes on to its neighbour. All of it is one skin: where the rope lies, that
// takes the place of the wood.
void add_bridge_log(Modeller& to, double length, bool across, int seed) {
    using Box = PaintBox;
    const bool fine = to.is_fine(), whole = AllAround::is_on();
    const Log log(length, across, seed, fine);
    // Whoever crosses it is dark at his feet there. It hangs, so light passes below it.
    const uint8_t grain = across ? kLies : kLies | kGrownUp;
    const double tone = 0.96 + 0.14 * log.own(6);

    // Lines run along it, at these angles from its back towards the south or the east. From above one sees it only from outline to outline.
    std::vector<double> lines;
    if (whole) {
        for (int i = 0, sides = fine ? 10 : 6; i <= sides; i++) lines.push_back(2 * kPi * i / sides - kPi);
    } else if (across) {
        lines = fine ? std::vector<double>{-1, -0.5, 0, 0.5, 1, 1.5, 2.05} : std::vector<double>{-1, 0, 0.98, 1.95};
    } else {
        lines = fine ? std::vector<double>{-1.5, -1, -0.5, 0, 0.5, 1, 1.5} : std::vector<double>{-1.45, -0.5, 0.5, 1.45};
    }
    // Between its neighbours little light gets down.
    const auto open = [](double at) { return mix(1, 0.35, at < 0 ? std::min(-at / 1.9, 1.0) : softly(at / 2.1)); };

    struct Ring {
        double along, thick, looks = 0, light = 1;  // `looks`: so much of its surface looks towards the other end
    };
    const auto place = [&](const Ring& ring, double around) {
        const double polished = 1 + 0.5 * log.worn(ring.along) * std::max(std::cos(around), 0.0);
        return Skin{log.at(ring.along, around, ring.thick), log.way(ring.along, around, ring.looks), ring.light * open(around) * polished, {ring.along + 24 * log.own(7), around * log.radius() + 8}};
    };
    // One face, whose corners go around as the hands of a clock on a log from the west to the east. One from the north to the south is its mirror image.
    const auto add = [&](const Skin& one, const Skin& two, const Skin& three, const Skin& four, const Paint& paint) {
        if (across) to.face({one, two, three, four}, paint);
        else to.face({one, four, three, two}, paint);
    };
    const Paint wood = painted(Box::kOlive, Matter::kWood, tone, 1, grain);
    // All faces between some rings, on the sides of it that lie at least so far around, or not as far
    const auto skin = [&](const std::vector<Ring>& rings, double least = 0, double most = 2 * kPi) {
        for (size_t line = 0; line + 1 < lines.size(); line++) {
            const double around = std::max(std::fabs(lines[line]), std::fabs(lines[line + 1]));
            if (around < least || around >= most) continue;
            for (size_t i = 0; i + 1 < rings.size(); i++) add(place(rings[i], lines[line]), place(rings[i + 1], lines[line]), place(rings[i + 1], lines[line + 1]), place(rings[i], lines[line + 1]), wood);
        }
    };

    constexpr double kBeside = 0.7;  // so much light is left beside a rope
    for (const bool last : {false, true}) {
        const double end = std::fabs(log.end(last) - log.from(last, 0)), rope = kKnot - kRope;
        std::vector<Ring> rings = fine ? std::vector<Ring>{{end, 0.8, -0.9}, {end + 0.55, 1, -0.2}, {kGroove - 0.5, 1}, {kGroove - 0.22, 0.86, 0, 0.35}, {kGroove + 0.22, 0.86, 0, 0.35}, {kGroove + 0.5, 1}, {rope, 1, 0, kBeside}}
                                       : std::vector<Ring>{{end, 0.8, -0.6}, {end + 0.9, 1}, {kGroove, 0.94, 0, 0.45}, {kGroove + 0.9, 1}, {rope, 1, 0, kBeside}};
        for (Ring& ring : rings) ring.along = log.from(last, ring.along), ring.looks *= last ? -1 : 1;
        const Ring first = rings.front();
        if (last) std::reverse(rings.begin(), rings.end());
        skin(rings);
        // The cut at its end. From above one sees only that in the south.
        if (!whole && (across || !last)) continue;
        std::vector<double> corners = lines;
        if (whole) corners.pop_back();
        else if (fine) for (const double below : {2.2, kPi, -2.2}) corners.push_back(below);
        else for (const double below : {2.5, -2.5}) corners.push_back(below);
        Paint cut = painted(Box::kTan, Matter::kWood, 0.9 * tone, 1, grain);
        cut.fibres = Modeller::kCutEnd;
        const Vector way = across ? Vector{last ? 1.0 : -1.0, 0, 0} : Vector{0, last ? 1.0 : -1.0, 0};
        const auto corner = [&](size_t which) {
            const double around = corners[which], far = log.radius() * first.thick;
            return Skin{log.at(first.along, around, first.thick), way, 0.9, {std::sin(around) * far, std::cos(around) * far}};
        };
        for (size_t low = 0, high = corners.size() - 1; low + 1 < high; low++, high--) {
            Skin around[] = {corner(high), corner(high - 1), corner(low + 1), corner(low)};
            if (dot(cross(around[2].at - around[0].at, around[3].at - around[1].at), way) < 0) std::swap(around[1], around[3]);
            to.face(around, cut);
        }
    }
    // Between its ropes
    const double starts = kKnot + kRope, stops = length - starts;
    if (fine) {
        constexpr double kBelow = 2.4;  // There nobody has trodden on it, and it is as straight as it has grown.
        if (whole) skin({{starts, 1, 0, kBeside}, {starts + 1, 1}, {stops - 1, 1}, {stops, 1, 0, kBeside}}, kBelow);
        skin({{starts, 1, 0, kBeside}, {starts + 1, 1}, {starts + 2.2, 1}, {starts + 3.4, 1}, {length / 2, 1}, {stops - 3.4, 1}, {stops - 2.2, 1}, {stops - 1, 1}, {stops, 1, 0, kBeside}}, 0, whole ? kBelow : 2 * kPi);
    } else {
        skin({{starts, 1, 0, kBeside}, {starts + 2.6, 1}, {stops - 2.6, 1}, {stops, 1, 0, kBeside}});
    }

    // Each rope comes from the last log, lies over this one and goes on to the next. It is twisted: of each turn one sees a slanted piece, as long as the drawing shows
    // it, light where it begins and dark where the next one lies over it.
    struct Line {
        double aside, over, looks, light;
    };
    const Paint rope = painted(Box::kTan, Matter::kCloth, 1.02, 1, kLies);
    const std::vector<Line> rope_lines = fine ? std::vector<Line>{{-kRope - 0.05, 0, -1.6, 0.5}, {-0.62, 0.52, -0.7, 0.95}, {0.05, 0.70, 0, 1.05}, {0.7, 0.46, 0.8, 0.9}, {kRope + 0.05, 0, 1.6, 0.5}} : std::vector<Line>{{-kRope, 0.55, 0, 1}, {kRope, 0.55, 0, 1}};
    constexpr int kTurns = 3;    // from one log to the next
    const int steps = fine ? 2 : 1;  // of each turn
    constexpr double kTurned = static_cast<double>(kTile) / kTurns, kSlanted = 1.7, kLeaves = 0.9;  // the log, on both sides, as an angle from its back
    constexpr double kBegins = (kTile - kSlanted) / 2 - kTurned;  // One turn begins right on the back of the log, or a rope of few faces would cut through that.
    for (const double knot : {kKnot, length - kKnot}) {
        // `side`: so far on its way from between two logs to the next such place. `part`: so much of a turn there is over
        const auto lies = [&](const Line& line, double side, double part, bool below = false) {
            const double along = knot + line.aside, far = log.radius() + line.over;
            const Vector axis = log.at(along, 0, 0);
            const double off = side - (across ? axis.y : axis.x), away = std::copysign(kLeaves, off), leans = 0.9 * (part - 0.4), light = line.light * mix(1.05, 0.4, part * part);
            if (std::fabs(off) < far * std::sin(kLeaves)) {
                const double turn = std::asin(off / far);
                return Skin{log.at(along, turn, 1, line.over), log.way(along, turn + leans, line.looks), open(0.7 * turn) * light, {}};
            }
            // Level half way to the next one
            Vector at = log.at(along, away, 1, line.over);
            const double from = across ? at.y : at.x, there = std::clamp((side - from) / ((off > 0 ? kTile : 0) - from), 0.0, 1.0);
            (across ? at.y : at.x) = side;
            at.z = mix(at.z, kLogHigh - 1.7 + line.over, there);
            return Skin{at, below ? Vector{0, 0, -1} : log.way(along, (away + leans) * (1 - there), line.looks), mix(open(0.7 * away), 0.6, there) * light, {}};
        };
        for (size_t i = 0; i + 1 < rope_lines.size(); i++) {
            for (int step = -steps; step < kTurns * steps; step++) {
                const int turn = (step + steps) / steps - 1;
                const auto along = [&](size_t line, int at) {
                    const double begins = kBegins + turn * kTurned + kSlanted * static_cast<double>(line) / static_cast<double>(rope_lines.size() - 1);
                    return std::pair{begins, std::clamp(begins + kTurned * (at - turn * steps) / steps, 0.0, static_cast<double>(kTile))};
                };
                if (along(i, step).second == along(i, step + 1).second && along(i + 1, step).second == along(i + 1, step + 1).second) continue;
                const auto corner = [&](size_t line, int at) {
                    const auto [begins, side] = along(line, at);
                    return lies(rope_lines[line], side, std::clamp((side - begins) / kTurned, 0.0, 1.0));
                };
                add(corner(i, step), corner(i + 1, step), corner(i + 1, step + 1), corner(i, step + 1), rope);
            }
        }
        if (!whole) continue;
        // The same from below, where it goes from one log to the next. Where it does not lie on the log, that has its own wood below it.
        const Line &left = rope_lines.front(), &right = rope_lines.back();
        for (const bool beyond : {false, true}) {
            const double touches = kTile / 2 + (beyond ? 1 : -1) * log.radius() * std::sin(kLeaves), from = beyond ? touches : 0, till = beyond ? kTile : touches;
            if (fine) add(lies(right, from, 0.5, true), lies(left, from, 0.5, true), lies(left, till, 0.5, true), lies(right, till, 0.5, true), rope);
        }
        skin({{knot - kRope, 1, 0, kBeside}, {knot + kRope, 1, 0, kBeside}}, kLeaves + 0.1);
    }
}

}  // namespace beyond
