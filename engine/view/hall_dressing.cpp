#include "view/hall_dressing.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kPi = 3.14159265358979;

Paint cloth_of(PaintBox::Colour colour, double light = 1) {
    Paint paint = painted(colour, Matter::kCloth, light);
    paint.foot = 1;
    return paint;
}
Paint stone_of(int kind, int tone, double light) {
    Paint paint = tone > 1 ? own_paint(kind, light) : wall_paint(kind, tone, light);  // as in the storey over it (StoreyMason::stone)
    paint.foot = 1;
    return paint;
}

// The front half of what goes into a wall, from its left side to its right one: round, or with hollows between sharp edges
Outline half_round(int pieces) {
    Outline plan;
    for (int i = 0; i <= pieces; i++) plan.push_back({-std::cos(kPi * i / pieces), std::sin(kPi * i / pieces)});
    return plan;
}
Outline half_fluted(int flutes, int pieces, double deep) {
    Outline plan;
    for (int i = 0; i <= flutes * pieces; i++) {
        const double angle = kPi * i / (flutes * pieces), out = 1 - deep * std::sin(kPi * (i % pieces) / pieces);
        plan.push_back({-std::cos(angle) * out, std::sin(angle) * out});
    }
    return plan;
}
// The same, with its front turned that way
Outline turned_to(const Outline& plan, const Dot& way) {
    Outline turned;
    for (const Dot& dot : plan) turned.push_back({way.y * dot.x + way.x * dot.y, way.y * dot.y - way.x * dot.x});
    return turned;
}

// Calls `build` with a model for the pier at either side. Its middle is 0, 0 on the floor, and only that half of it is seen which looks into the room.
template <typename Build>
void each_pier(const std::vector<UpperStorey::Run>& runs, double front, double floor, bool fine, std::vector<Corner>& to, Build&& build) {
    constexpr double kAside = 4, kBehind = 12;
    for (const WallFrame::Side side : {WallFrame::kWest, WallFrame::kEast}) {
        // That piece of the wall which stands furthest in the south
        const auto last = std::find_if(runs.rbegin(), runs.rend(), [side](const UpperStorey::Run& run) { return run.side == side; });
        if (last == runs.rend()) continue;
        ModelSpace space{};
        space.corner = {last->at + (side == WallFrame::kWest ? kAside : -kAside), front + kBehind, floor};
        space.right = {1, 0, 0};
        space.down = {0, 1, 0};
        space.out = {0, 0, 1};
        space.light = 0.40;
        space.light_down = -0.036;  // It comes from the windows in the north, so only one edge of it is light.
        space.light_out = -0.002;
        space.least = 0.02;
        Modeller model(space, fine, to);
        build(model, side == WallFrame::kWest);
    }
}

// What is sewn onto a cloth. Seen from above it is drawn after that and lies on it by that alone, however few faces it has. An eye that stands before it has
// depths (AllAround), and there every fold would come through those. So for that one it goes the way of the cloth: it has an edge wherever that has one, and is
// as flat in between, and the rows of both are close together.
int rows_of(double tall, int rows) { return AllAround::is_on() ? std::max(static_cast<int>(std::ceil(tall / 8)), 1) : rows; }

template <typename Place>
class Sewing {
public:
    // `place` says where something is on the cloth: how far to the right, how high and how far before it. At `lines`, from the left to the right, columns of its
    // faces meet.
    Sewing(Modeller& to, const Place& place, std::vector<double> lines) : to_(to), place_(place), lines_(std::move(lines)) {
        lines_.erase(std::unique(lines_.begin(), lines_.end(), [](double one, double next) { return next - one < kSame; }), lines_.end());
    }

    Vector at(double x, double z, double before) const {
        if (!AllAround::is_on()) return place_(x, z, before);
        const auto next = std::clamp(std::upper_bound(lines_.begin(), lines_.end(), x), lines_.begin() + 1, lines_.end() - 1);
        const double part = (x - next[-1]) / (*next - next[-1]);
        return place_(next[-1], z, before) * (1 - part) + place_(*next, z, before) * part;
    }

    // A stone set on its point, around that place
    void diamond(double x, double z, double wide, double tall, double before, const Paint& paint) const {
        if (!AllAround::is_on()) {
            to_.surface(2, 2, paint, [&](double across, double below) {
                const double a = across * 2 - 1, b = below * 2 - 1;
                return at(x + wide * (a - b) / 4, z - tall * (a + b) / 4, before);
            });
            return;
        }
        constexpr double kPoint = 0.002;  // of its height is left at both sides, or nothing says which way it faces there
        between({x - wide / 2, x, x + wide / 2}, tall, before, paint, [&](double there, double below) {
            return z + tall * std::max(1 - std::fabs(there - x) / (wide / 2), kPoint) * (0.5 - below);
        });
    }

    // A stripe down the cloth. `high` says how high it is there: so far to the right, and so much of its way down
    template <typename High>
    void stripe(double x, double wide, double tall, int rows, double before, const Paint& paint, const High& high) const {
        if (AllAround::is_on()) return between({x - wide / 2, x + wide / 2}, tall, before, paint, high);
        to_.surface(1, rows, paint, [&](double across, double below) {
            const double there = x + (across - 0.5) * wide;
            return at(there, high(there, below), before);
        });
    }

    // A tassel that hangs down from there, a little wider at its lower end
    void tassel(double x, double high, double wide, double tall, double before, const Paint& paint) const {
        constexpr double kWide = 0.62, kMore = 0.2;
        const auto high_at = [&](double, double below) { return high - tall * below; };
        if (AllAround::is_on()) return between({x - wide * kWide / 2, x + wide * kWide / 2}, tall, before, paint, high_at, wide * kMore / 2);
        to_.surface(1, 1, paint, [&](double across, double below) { return at(x + (across - 0.5) * wide * (kWide + kMore * below), high_at(x, below), before); });
    }

private:
    static constexpr double kSame = 0.02;  // nearer to each other two edges are one

    // With so much `more` at both sides of its lower end, but not over the next line there
    template <typename High>
    void between(std::vector<double> edges, double tall, double before, const Paint& paint, const High& high, double more = 0) const {
        const size_t own = edges.size();
        for (const double line : lines_) {
            bool is_new = line > edges[0] && line < edges[own - 1];
            for (size_t i = 0; i < own; i++) is_new = is_new && std::fabs(line - edges[i]) > kSame;
            if (is_new) edges.push_back(line);
        }
        std::sort(edges.begin(), edges.end());
        const int columns = static_cast<int>(edges.size()) - 1;
        const auto left = std::lower_bound(lines_.begin(), lines_.end(), edges.front()), right = std::upper_bound(lines_.begin(), lines_.end(), edges.back());
        const double more_left = left == lines_.begin() ? 0 : std::min(more, edges.front() - left[-1]), more_right = right == lines_.end() ? 0 : std::min(more, *right - edges.back());
        to_.surface(columns, rows_of(tall, 1), paint, [&](double across, double below) {
            const int line = static_cast<int>(std::lround(across * columns));
            const double there = edges[static_cast<size_t>(line)] + (line == 0 ? -more_left : line == columns ? more_right : 0) * below;
            return at(there, high(there, below), before);
        });
    }

    Modeller& to_;
    const Place& place_;
    std::vector<double> lines_;
};

// Where so many columns begin and end that reach from there to there
std::vector<double> lines_of(double from, double till, int columns) {
    std::vector<double> lines;
    for (int i = 0; i <= columns; i++) lines.push_back(from + (till - from) * i / columns);
    return lines;
}

}  // namespace

void add_hall_column(Modeller& to, const HallColumn& column, int kind, bool fine) {
    const Outline slab{{-1, 0}, {-1, 0.72}, {-0.68, 1}, {0.68, 1}, {1, 0.72}, {1, 0}}, round = half_round(fine ? 8 : 4), fluted = half_fluted(7, fine ? 3 : 1, 0.15);
    const Paint stone = stone_of(kind, 2, 0.95), dark = stone_of(kind, 0, 0.8);
    Paint pale = open_paint(kind);
    pale.foot = 1;
    const double foot = column.foot, neck = column.beam - 14;
    const auto at = [&](double high, double more) { return Modeller::Slice{high, column.wide + more, column.out + more}; };
    const auto body = [&](const Outline& plan, const std::vector<Modeller::Slice>& slices, const Paint& paint) { to.pillar(column.middle, 0, plan, slices, paint); };
    body(slab, {at(foot, 1.7), at(foot + 2.2, 1.7), at(foot + 2.8, 1.1), at(foot + 2.8, 0.1)}, pale);
    if (fine) body(round, {at(foot + 2.7, 0.7), at(foot + 3.4, 1.0), at(foot + 4.5, 1.0), at(foot + 5.1, -0.7)}, stone);  // up to the hollows of the shaft
    else body(round, {at(foot + 2.7, 0.9), at(foot + 5.1, 0.5)}, stone);
    body(fluted, {at(foot + 5, 0), at(neck, -0.2)}, stone);
    if (fine) body(round, {at(neck - 0.3, 0), at(neck + 0.3, 0.8), at(neck + 1.7, 0.8), at(neck + 2.2, -0.6)}, stone);
    else body(round, {at(neck, 0.6), at(neck + 2, 0.6)}, stone);
    body(round, {at(neck + 2, -0.4), at(neck + 7, 0.2)}, dark);
    // Its notches stand between dark hollows.
    for (int i = 0; fine && i < 5; i++) {
        const double angle = kPi * (i + 0.5) / 5, across = 0.13;
        const auto rib = [&](double turn, double high, double more) { return Vector{column.middle - std::cos(turn) * (column.wide + more), std::sin(turn) * (column.out + more), high}; };
        to.surface(1, 1, stone, [&](double a, double b) { return rib(angle + (a * 2 - 1) * across, neck + 7 - 5 * b, 0.45 - 0.5 * b); });
    }
    body(slab, {at(neck + 6.8, 0.4), at(neck + 7.8, 1.7), at(column.beam - 1.1, 1.9), at(column.beam, 0.8)}, pale);
    // Its top, of which one sees what the beam leaves free
    to.surface(3, 1, pale, [&](double across, double below) {
        const Dot& dot = slab[static_cast<size_t>(std::lround(across * 3)) + 1];
        return Vector{column.middle + dot.x * (column.wide + 0.8), dot.y * (column.out + 0.8) * below, column.beam};
    });
}

void hang_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine) {
    const double point = half;  // so much higher are its sides than its middle
    const auto place = [&](double x, double z, double before) {
        const double part = std::clamp((top - z) / (top - low), 0.0, 1.0);
        return Vector{middle + x, out + before + (0.25 + 0.65 * part) * std::sin(x * 1.05 + 0.6 + 0.02 * z), z};
    };
    const auto low_at = [&](double x) { return low + point * std::fabs(x) / half; };
    const Paint wine = cloth_of(PaintBox::kWine), gold = cloth_of(PaintBox::kDullGold, 0.95);
    const int columns = fine ? 12 : 4;
    const Sewing sewn(to, place, lines_of(-half, half, columns));
    const int rows = rows_of(top - low, fine ? 3 : 1);
    to.surface(columns, rows, wine, [&](double across, double below) {
        const double x = (across * 2 - 1) * half;
        return place(x, top + (low_at(x) - top) * below, 0);
    });
    // Its border
    constexpr double kWide = 0.9, kIn = 0.7;
    for (const int side : {-1, 1}) {
        sewn.stripe(side * (half - kIn), kWide, top - low, rows, 0.12, gold, [&](double x, double below) { return top + (low_at(x) + kIn * 1.4 - top) * below; });
    }
    to.surface(columns, 1, gold, [&](double across, double below) {
        const double x = (across * 2 - 1) * (half - kIn * 0.4);
        return sewn.at(x, low_at(x) + kIn + 1.1 * (1 - below), 0.14);
    });
    // A plain sign: one stone set on its point in a ring
    const double sign = low + 18;
    sewn.diamond(0, sign, 6.8, 10.4, 0.16, gold);
    sewn.diamond(0, sign, 4.6, 7.4, 0.22, wine);
    sewn.diamond(0, sign, 2.4, 4, 0.28, gold);
    const Paint rod = painted(PaintBox::kDullGold, Matter::kGold, 0.9);
    to.rod({{{middle - half - 1.4, out + 0.4, top + 0.3}, 0.7}, {{middle + half + 1.4, out + 0.4, top + 0.3}, 0.7}}, rod);
}

void hang_great_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine) {
    // It falls in folds, which are deeper the further down they are.
    const auto place = [&](double x, double z, double before) {
        const double part = std::clamp((top - z) / (top - low), 0.0, 1.0);
        return Vector{middle + x, out + before + (0.2 + 0.8 * part) * (0.8 * std::sin(x * 0.92 + 0.4) + 0.25 * std::sin(x * 2.1 + 1.7 + part)), z};
    };
    const auto low_at = [&](double x) { return low + 0.35 * std::sin(x * 0.92 + 1.2); };
    const int columns = std::max(static_cast<int>(std::lround(half * (fine ? 2 : 0.7))), 2);
    const Sewing sewn(to, place, lines_of(-half, half, columns));
    // From one height over its lower edge to another one, all across
    const auto band = [&](double from, double till, int rows, double before, const Paint& paint) {
        to.surface(columns, rows, paint, [&](double across, double below) {
            const double x = (across * 2 - 1) * half, foot = low_at(x);
            return sewn.at(x, foot + till + (from - till) * below, before);
        });
    };
    const Paint wine = cloth_of(PaintBox::kWine), dark = cloth_of(PaintBox::kWine, 0.62), gold = cloth_of(PaintBox::kDullGold), shade = cloth_of(PaintBox::kDarkGold, 0.7);
    band(0, top - low, rows_of(top - low, fine ? 4 : 2), 0, wine);

    // Along its sides a line of gold, and above its lower edge a dark border between two of them with a chain of knots, as the carpets of this castle have it
    constexpr double kLine = 0.8, kIn = 1.6, kBorder = 2.4, kTall = 5.6;
    const double under = AllAround::is_on() ? 0.06 : 0.1;  // than the border, which is drawn after it
    for (const int side : {-1, 1}) {
        sewn.stripe(side * (half - kIn), kLine, top - low, fine ? 4 : 2, under, gold, [&](double, double below) { return top + (low + kBorder - top) * below; });
    }
    band(kBorder, kBorder + kTall, 1, 0.1, dark);
    band(kBorder - kLine, kBorder, 1, 0.14, gold);
    band(kBorder + kTall, kBorder + kTall + kLine, 1, 0.14, gold);
    const int knots = std::max(static_cast<int>(half * 2 / 6.2), 1);
    const double way = half * 2 / knots, line = low + kBorder + kTall / 2;
    for (int i = 0; i < knots; i++) {
        const double x = -half + way * (i + 0.5);
        sewn.diamond(x, line, 5.2, 4.6, 0.18, gold);
        sewn.diamond(x, line, 3.4, 3.0, 0.22, dark);
        sewn.diamond(x, line, 1.5, 1.4, 0.26, gold);
        if (i) sewn.diamond(x - way / 2, line, 1.1, 1.6, 0.18, gold);
    }

    // Its sign, which only a tall window of the program shows: four stones around one
    const double sign = low + (top - low) * 0.62, size = std::min(half * 0.8, (top - low) * 0.3);
    sewn.diamond(0, sign, size * 1.5, size * 1.7, 0.18, gold);
    sewn.diamond(0, sign, size * 1.3, size * 1.48, 0.22, wine);
    for (const int side : {-1, 1}) {
        sewn.diamond(side * size * 0.32, sign, size * 0.44, size * 0.5, 0.26, gold);
        sewn.diamond(0, sign + side * size * 0.36, size * 0.44, size * 0.5, 0.26, gold);
    }
    sewn.diamond(0, sign, size * 0.26, size * 0.3, 0.28, gold);

    // Tassels
    constexpr double kLong = 2.3;
    band(-kLong * 0.8, 0.2, 1, -0.05, shade);
    const int tassels = std::max(static_cast<int>(std::lround(half * (fine ? 1.7 : 0.8))), 2);
    for (int i = 0; i < tassels; i++) {
        const double wide = half * 2 / tassels, x = -half + wide * (i + 0.5);
        sewn.tassel(x, low_at(x) + 0.5, wide, kLong + 0.5, 0.16, gold);
    }
    const Paint rod = painted(PaintBox::kDullGold, Matter::kGold, 0.9);
    to.rod({{{middle - half - 2.4, out + 0.3, top + 0.2}, 0.9}, {{middle + half + 2.4, out + 0.3, top + 0.2}, 0.9}}, rod);
    for (const int side : {-1, 1}) to.ball({middle + side * (half + 2.9), out + 0.3, top + 0.2}, {1.5, 1.5, 1.5}, rod);
}

void hang_torn_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine) {
    const auto chance = [](int strip, int which) {
        const double number = std::sin(strip * 12.9898 + which * 78.233 + 4.1) * 43758.5453;
        return number - std::floor(number);
    };
    const Paint wine = cloth_of(PaintBox::kWine, 0.86), dark = cloth_of(PaintBox::kWine, 0.5), gold = cloth_of(PaintBox::kDarkGold, 0.8);
    // Where one strip ends and the next one begins, how far each hangs down, and up to where they are still one
    struct Strip {
        double from, to, foot, split;
    };
    std::vector<Strip> strips;
    for (double at = -half; at < half - 0.01;) {
        const int number = static_cast<int>(strips.size());
        double next = at + 4.2 + 4.6 * chance(number, 0);
        if (half - next < 3.5) next = half;
        const double part = (at + next) / 2 / half * 0.5 + 0.5;  // from the corner that is torn away
        const double gone = 30 * std::pow(std::max(1 - part / 0.55, 0.0), 1.2);
        strips.push_back({at, next, low + gone + 9 * chance(number, 1) * (number % 2 ? 1.0 : 0.35), low + gone + 15 + 16 * chance(number, 2)});
        at = next;
    }
    const auto place = [&](double x, double z, double before) {
        const double part = std::clamp((top - z) / (top - low), 0.0, 1.0);
        return Vector{middle + x, out + before + (0.2 + 1.1 * part) * (0.8 * std::sin(x * 0.80 + 0.4) + 0.3 * std::sin(x * 1.9 + 1.7 + part)), z};
    };
    const auto columns_of = [fine](const Strip& strip) { return fine ? std::max(static_cast<int>(std::lround((strip.to - strip.from) / 1.1)), 3) : 2; };
    std::vector<double> lines;
    for (const Strip& strip : strips) {
        const std::vector<double> own = lines_of(strip.from, strip.to, columns_of(strip));
        lines.insert(lines.end(), own.begin(), own.end());
    }
    const Sewing sewn(to, place, std::move(lines));
    const int rows = rows_of(top - low, fine ? 6 : 3);
    for (const Strip& strip : strips) {
        const int columns = columns_of(strip), number = static_cast<int>(&strip - strips.data());
        // Its end is cut slantwise, and threads hang from it.
        const double slant = (chance(number, 3) - 0.5) * 7;
        const auto foot_at = [&](double across) { return strip.foot + slant * (across - 0.5) + 2.6 * std::fabs(across - 0.35 - 0.3 * chance(number, 4)) + (fine ? 0.8 * std::sin(across * 17 + number) : 0); };
        const auto x_at = [&](double across, double z) {
            const double open = std::clamp((strip.split - z) / std::max(strip.split - strip.foot, 1.0), 0.0, 1.0), lost = 0.9 * open;
            const double left = strip.from + (strip.from > -half ? lost : 0), right = strip.to - (strip.to < half ? lost : 0);
            return left + (right - left) * across;
        };
        to.surface(columns, rows, wine, [&](double across, double below) {
            const double z = top + (foot_at(across) - top) * below;
            return place(x_at(across, z), z, 0);
        });
        // What is left of its border
        const auto band = [&](double from, double till, double before, const Paint& paint) {
            if (strip.foot + 4 > low + from) return;
            to.surface(columns, 1, paint, [&](double across, double below) {
                const double z = low + till + (from - till) * below;
                return place(x_at(across, z), z, before);
            });
        };
        band(9, 14.6, 0.1, dark);
        band(8.2, 9, 0.14, gold);
        band(14.6, 15.4, 0.14, gold);
        for (const bool right : {false, true}) {
            if (right ? strip.to < half : strip.from > -half) continue;
            const double x = right ? half - 1.6 : -half + 1.6, end = strip.foot + 5;
            sewn.stripe(x, 0.8, top - end, rows, AllAround::is_on() ? 0.16 : 0.12, gold, [&](double, double below) { return top + (end - top) * below; });
        }
    }
    // The castle's sign, still to be known
    const double sign = low + (top - low) * 0.66, size = std::min(half * 0.8, (top - low) * 0.3);
    sewn.diamond(0, sign, size * 1.5, size * 1.7, 0.18, gold);
    sewn.diamond(0, sign, size * 1.3, size * 1.48, 0.22, wine);
    for (const int side : {-1, 1}) {
        sewn.diamond(side * size * 0.32, sign, size * 0.44, size * 0.5, 0.26, gold);
        sewn.diamond(0, sign + side * size * 0.36, size * 0.44, size * 0.5, 0.26, gold);
    }
    const Paint rod = painted(PaintBox::kDarkIron, Matter::kIron, 0.9);
    to.rod({{{middle - half - 2.4, out + 0.3, top + 0.2}, 0.9}, {{middle + half + 2.4, out + 0.3, top - 0.8}, 0.9}}, rod);
}

void add_piers(const std::vector<UpperStorey::Run>& runs, double front, double floor, int kind, bool fine, std::vector<Corner>& to) {
    constexpr double kRound = 8.5, kFoot = 11;
    each_pier(runs, front, floor, fine, to, [&](Modeller& model, bool in_west) {
        const Paint pale = stone_of(kind, 4, 0.8), stone = stone_of(kind, 2, 1);
        model.block({-kFoot, -kFoot, 0}, {kFoot, kFoot, 5}, 0.8, pale);
        const Dot way{in_west ? 0.54 : -0.54, 0.84};
        const Outline round = turned_to(half_round(fine ? 12 : 6), way), fluted = turned_to(half_fluted(9, fine ? 3 : 1, 0.09), way);
        const auto at = [&](double high, double more) { return Modeller::Slice{high, kRound + more, kRound + more}; };
        model.pillar(0, 0, round, {at(5, 2), at(6.2, 2.3), at(7.4, 2), at(8.2, 0.9)}, stone);
        model.pillar(0, 0, round, {at(8.2, 0.9), at(9.4, 0.9), at(10.6, -1)}, stone);  // up to the hollows of the shaft
        model.pillar(0, 0, fluted, {at(10.4, 0), at(UpperStorey::kHigh, 0)}, stone);
    });
}

void add_sharp_piers(const std::vector<UpperStorey::Run>& runs, double front, double floor, int kind, bool fine, std::vector<Corner>& to) {
    constexpr double kWide = 7.6, kFoot = 10.8, kHead = 7;
    each_pier(runs, front, floor, fine, to, [&](Modeller& model, bool in_west) {
        const Paint pale = stone_of(kind, 4, 1.3), stone = stone_of(kind, 2, 2.2), light = stone_of(kind, 4, 3.6);
        Outline eight{{-1, 0.42}, {-0.42, 1}, {0.42, 1}, {1, 0.42}};
        eight.insert(in_west ? eight.end() : eight.begin(), {in_west ? 1.0 : -1.0, -0.42});
        const auto at = [](double high, double wide) { return Modeller::Slice{high, wide, wide}; };
        model.pillar(0, 0, eight, {at(0, kFoot), at(4.6, kFoot), at(kHead, kWide + 0.6), at(kHead, kWide)}, pale);
        model.pillar(0, 0, eight, {at(kHead - 0.2, kWide), at(UpperStorey::kHigh, kWide)}, stone);
        model.surface(1, 1, light, [&](double across, double below) { return Vector{(across - 0.5) * 1.7, kWide + 0.3, UpperStorey::kHigh + (kHead - UpperStorey::kHigh) * below}; });
    });
}

}  // namespace beyond
