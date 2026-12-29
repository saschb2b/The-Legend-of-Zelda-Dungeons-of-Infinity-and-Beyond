#include "view/crags.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "view/chance.h"

namespace beyond {

namespace {

using Point = Crag::Point;
using Wall = Crag::Wall;

constexpr double kDeep = 1.5, kFold = 0.9;       // so far their joints lie behind the wall, and a corner that stands out before it
constexpr double kAtFoot = 0.25, kOnTop = 0.1;   // so far the ends of joints reach over the floor, and over the top of the wall
constexpr double kBroken = 1.3;                  // of the edge along that top
constexpr double kTiny = 1e-6;
constexpr double kUp = 1.5707963267948966;        // the angle of what looks up

double mix(double a, double b, double part) { return a + (b - a) * part; }
int whole(double at) { return static_cast<int>(std::floor(at)); }

// --- The outline of a lump -------------------------------------------------------------------------------------------

struct Spot { double along, up; };
Spot operator+(const Spot& a, const Spot& b) { return {a.along + b.along, a.up + b.up}; }
Spot operator-(const Spot& a, const Spot& b) { return {a.along - b.along, a.up - b.up}; }
Spot operator*(const Spot& a, double by) { return {a.along * by, a.up * by}; }
double dot(const Spot& a, const Spot& b) { return a.along * b.along + a.up * b.up; }

// A line, and what counts of the wall: where way * spot is less than `far`.
struct Line {
    Spot way{0, 0};
    double far = 0;
    double left(const Spot& spot) const { return far - dot(way, spot); }
    Line other_side() const { return {way * -1.0, -far}; }
};

// Its corners, against the clock. An edge goes from its own corner to the next one, and has a mark.
class Outline {
public:
    struct Edge { Spot from; int mark; };

    Outline() {}  // what is not used of it has no value
    Outline(const Outline& other) { *this = other; }
    Outline& operator=(const Outline& other) {
        count_ = other.count_;
        std::copy_n(other.edges_, count_, edges_);
        return *this;
    }

    void add(const Edge& edge) {
        if (count_ < kMost) edges_[count_++] = edge;
    }
    static constexpr int kMost = 24;
    int count() const { return count_; }
    const Edge& at(int i) const { return edges_[i < 0 ? i + count_ : i < count_ ? i : i % count_]; }
    void set_mark(int i, int mark) { edges_[i].mark = mark; }

    // Keeps what lies on one side of a line, along which there is a new edge.
    void cut(const Line& line, int mark) { go_through(line, mark, true); }
    // Has a corner wherever that line crosses it.
    void add_crossings(const Line& line) { go_through(line, 0, false); }

    double reach(const Spot& from) const {
        double most = 0;
        for (int i = 0; i < count_; i++) most = std::max(most, dot(edges_[i].from - from, edges_[i].from - from));
        return std::sqrt(most);
    }
    double size(Spot& middle) const {
        double area = 0;
        Spot sum{0, 0};
        for (int i = 0; i < count_; i++) {
            const Spot &a = at(i).from, &b = at(i + 1).from;
            const double turns = a.along * b.up - b.along * a.up;
            area += turns / 2;
            sum = sum + (a + b) * (turns / 6);
        }
        if (area > kTiny) middle = sum * (1 / area);
        return area;
    }

private:
    void go_through(const Line& line, int mark, bool cuts) {
        bool whole_side = true;
        for (int i = 0; i < count_ && whole_side; i++) whole_side = line.left(edges_[i].from) >= 0;
        if (whole_side) return;
        Outline changed;
        for (int i = 0; i < count_; i++) {
            const Edge &here = at(i), &next = at(i + 1);
            const double own = line.left(here.from), other = line.left(next.from);
            if (own >= 0 || !cuts) changed.add(here);
            if ((own > 0 && other < 0) || (own < 0 && other > 0)) changed.add({here.from + (next.from - here.from) * (own / (own - other)), cuts && own > 0 ? mark : here.mark});
            else if (cuts && own == 0 && other < 0) changed.edges_[changed.count_ - 1].mark = mark;
        }
        *this = changed;
    }

    Edge edges_[kMost];
    int count_ = 0;
};

// What is beyond an edge
enum Beyond : int { kOther, kFoot, kTop, kAtFirst, kAtLast };

// --- Where they lie --------------------------------------------------------------------------------------------------

class Net {
public:
    // Of the lumps between two places along the wall
    Net(const Wall& wall, double from, double to) : wall_(wall), from_(from - Crag::kReach), to_(to + Crag::kReach) {
        const Crag::Pattern& pattern = *wall.pattern;
        double sum = 0;
        int count = 0;
        while (count < pattern.count && (count == 0 || sum + pattern.rows[count].high * 0.5 < wall.all)) sum += pattern.rows[count++].high;
        double top = wall.all - wall.begins;
        for (int i = 0; i < count; i++) {
            const Crag::Row& row = pattern.rows[i];
            const double high = row.high * wall.all / sum;
            lines_.push_back({&row, top - high / 2, high, whole((from_ - 2 * Crag::kReach) / row.wide), {}});
            Line& line = lines_.back();
            for (int column = line.first; column * row.wide < to_ + 2 * Crag::kReach; column++) line.knots.push_back(tie(line, column, i));
            top -= high;
        }
    }

    // The knot of a lump, and how much it takes from the others
    struct Knot { Spot at; double large; bool missing; };
    struct Line {
        const Crag::Row* row;
        double up, high;             // its middle, and how high it is
        int first;                   // column
        std::vector<Knot> knots;
        const Knot& at(int column) const { return knots[static_cast<size_t>(column - first)]; }
        int count() const { return static_cast<int>(knots.size()); }
    };
    const std::vector<Line>& lines() const { return lines_; }
    static int number(int column, int row) { return column * 8 + row; }
    bool has(const Knot& knot) const { return !knot.missing && knot.at.along > from_ && knot.at.along < to_ && knot.at.up > -kBeyond && knot.at.up < wall_.tall + kBeyond; }

    Outline outline(int column, int row) const {
        constexpr double kFar = 34;
        const Knot& own = lines_[static_cast<size_t>(row)].at(column);
        Outline outline;
        for (const Spot& corner : {Spot{-kFar, -kFar}, {kFar, -kFar}, {kFar, kFar}, {-kFar, kFar}}) outline.add({own.at + corner, kOther});
        // Those next to it first. After them most of the others are too far away.
        for (const int beside : {0, -1, 1, -2, 2}) {
            if (row + beside < 0 || row + beside >= static_cast<int>(lines_.size())) continue;
            const Line& line = lines_[static_cast<size_t>(row + beside)];
            const double reach = outline.reach(own.at);
            const int middle = whole((own.at.along) / line.row->wide - (line.row->shifted ? 0.5 : 0)), around = static_cast<int>(Crag::kReach / line.row->wide) + 1;
            for (int k = 0; k <= 2 * around; k++) {
                const int other_column = middle + (k & 1 ? (k + 1) / 2 : -k / 2);
                if (other_column < line.first || other_column >= line.first + line.count() || (beside == 0 && other_column == column)) continue;
                const Knot& other = line.at(other_column);
                if (other.missing) continue;
                const Spot way = other.at - own.at;
                const double apart = dot(way, way), half = (apart + own.large - other.large) / 2;
                if (half * half < reach * reach * apart || half < 0) outline.cut({way, half + dot(way, own.at)}, kOther);
            }
        }
        if (wall_.lies) round_off(outline, own.at, number(column, row), *lines_[static_cast<size_t>(row)].row);
        outline.cut({{-1, wall_.first.moves}, -wall_.first.at}, kAtFirst);
        outline.cut({{1, -wall_.last.moves}, wall_.last.at}, kAtLast);
        outline.cut({{0, -1}, wall_.lies ? kOver : 0}, kFoot);
        // What ends below an upper floor goes on a little behind its edge.
        outline.cut({{0, 1}, wall_.tall + (wall_.top > 0 ? 0 : 3)}, wall_.lies ? kFoot : kTop);
        return outline;
    }

private:
    static constexpr double kBeyond = 12;  // so far may the middle of one lie beside its part of the wall
    static constexpr double kOver = 1.2;   // and one that lies on the level over the edge of that
    // What lies on the ground fills no gaps, so there is something to see between them.
    void round_off(Outline& outline, const Spot& middle, int which, const Crag::Row& row) const {
        constexpr int kSides = 7;
        constexpr double kTurn = 4 * kUp / kSides;
        for (int side = 0; side < kSides; side++) {
            const double angle = (side + chance(which, wall_.seed, 95)) * kTurn, far = mix(0.84, 1.10, chance(which * 16 + side, wall_.seed, 96));
            const Spot way{std::cos(angle), std::sin(angle)};
            outline.cut({way, dot(way, middle) + far * std::hypot(way.along * row.wide * 0.54, way.up * row.high * 0.56)}, kOther);
        }
    }
    Knot tie(const Line& line, int column, int row) const {
        const auto any = [&](int which) { return chance(number(column, row), wall_.seed, which); };
        // In a wall there are never two beside each other, and none in its first row.
        const bool missing = any(92) < line.row->gaps && (wall_.lies || (row > 0 && chance(number(column - 1, row), wall_.seed, 92) >= line.row->gaps));
        const double wide = line.row->wide, much = line.row->uneven, large = line.high / 2 * (1 + (any(93) - 0.5) * 0.24 * much);
        return {{(column + 0.5 + (line.row->shifted ? 0.5 : 0) + (any(90) - 0.5) * 0.36 * much) * wide, line.up + (any(91) - 0.5) * 0.30 * much * line.high}, large * large, missing};
    }

    const Wall& wall_;
    double from_, to_;
    std::vector<Line> lines_;
};

// --- Its form --------------------------------------------------------------------------------------------------------

// It has a peak from which three flat sides fall back: one that looks up, and one to the left and one to the right.
struct Front {
    static constexpr int kSides = 3;
    Spot peak{0, 0}, falls[kSides] = {{0, 0}, {0, 0}, {0, 0}};
    double out = 0;
    double at(const Spot& spot) const {
        double most = 0;
        for (const Spot& side : falls) most = std::max(most, dot(side, spot - peak));
        return out - most;
    }
    // Where one of its sides falls back further than another one
    Line border(int side, int other) const {
        const Spot way = falls[other] - falls[side];
        return {way, dot(way, peak)};
    }
};

class Builder {
public:
    Builder(const Wall& wall, const Crag::Row& row, const Outline& outline, int number) : wall_(wall), row_(row), outline_(outline), number_(number) {
        size_ = std::sqrt(outline.size(middle_));
        find_joints();
        break_front();
        find_inner();
        if (!is_slope()) reach_borders();
    }

    Crag::Lump build() const {
        Crag::Lump lump;
        lump.number = number_;
        lump.row = &row_;
        lump.along = middle_.along;
        lump.up = middle_.up;
        lump.points.reserve(64);
        lump.faces.reserve(16);
        for (int i = 0; i < outline_.count(); i++) {
            const Chain chain = chain_along(i);
            if (chain.count == 0) continue;
            const Point first = rim(i), last = rim(i + 1);
            // The front reaches down to the floor and up to the top, unless it is too small for that.
            const bool reaches = !is_inset(outline_.at(i).mark) && chain.count > 1;
            if (outline_.at(i).mark == kTop && wall_.top > 0) reaches ? add_edge(lump, first, last, chain) : add_behind(lump, first, last);
            if (reaches) continue;
            // From the joint up to the front
            Point before = last;
            for (int k = chain.count - 1; k >= 0; k -= 2) {
                const Point here = on_front(chain.at[k]);
                if (k == 0) {
                    add(lump, {first, before, here});
                } else {
                    const Point next = on_front(chain.at[k - 1]);
                    add(lump, {first, before, here, next});
                    before = next;
                }
            }
        }
        for (int i = 0; i < Front::kSides && inner_.count() > 2; i++) {
            Outline piece = inner_;
            for (const int other : {(i + 1) % Front::kSides, (i + 2) % Front::kSides}) piece.cut(front_.border(i, other), kOther);
            if (piece.count() < 3) continue;
            lump.faces.push_back({static_cast<int>(lump.points.size()), piece.count()});
            for (int k = 0; k < piece.count(); k++) lump.points.push_back(on_front(piece.at(k).from));
        }
        lump.least = lump.most = middle_.along;
        if (wall_.lies && wall_.closed) {
            // The very same rim, in reverse order. The belly of the stone sinks into the cliff.
            const Point bottom{middle_.along, middle_.up, 0, -std::min(size_ * 0.45, 4.0), 0.62, size_ * 0.45};
            for (int i = 0; i < outline_.count(); i += 2) {
                if (i + 1 == outline_.count()) add(lump, {bottom, rim(i + 1), rim(i)});
                else add(lump, {bottom, rim(i + 2), rim(i + 1), rim(i)});
            }
        }
        for (const Point& point : lump.points) lump.least = std::min(lump.least, point.along), lump.most = std::max(lump.most, point.along);
        return lump;
    }

private:
    // Some corners of the front, in a row
    struct Chain {
        Spot at[Outline::kMost];
        int count = 0;
        void add(const Spot& spot) {
            if (count < Outline::kMost) at[count++] = spot;
        }
    };

    static void add(Crag::Lump& lump, std::initializer_list<Point> points, bool is_edge = false, bool is_top = false) {
        lump.faces.push_back({static_cast<int>(lump.points.size()), static_cast<int>(points.size()), is_edge, is_top});
        lump.points.insert(lump.points.end(), points);
    }
    double any(int which) const { return chance(number_, wall_.seed, which); }
    bool is_slope() const { return wall_.sideways < 1; }
    // What stands upright goes down to the floor, and all of it up to the top.
    bool is_inset(int beyond) const { return beyond != kTop && (beyond != kFoot || is_slope()); }

    void break_front() {
        const double wide = std::min(size_, row_.wide), turn = (any(82) - 0.5) * 0.8;
        front_.out = row_.stands * mix(0.65, 1.15, any(81)) * std::clamp(size_ / row_.wide, 0.5, 1.0);
        front_.peak = middle_ + Spot{(any(83) - 0.5) * 0.30 * wide, mix(-0.10, 0.14, any(84)) * wide};
        const double most = (front_.out + (wall_.lies ? 0 : kDeep)) * 0.9 / (wide / 2);
        const auto side = [&](double angle, double falls) { return Spot{std::cos(angle), std::sin(angle)} * std::min(falls, most); };
        front_.falls[0] = side(kUp + turn * 0.6, row_.leans * mix(0.8, 1.2, any(85)));
        front_.falls[1] = side(2 * kUp + mix(-0.05, 0.45, any(86)) + turn, mix(0.26, 0.50, any(87)));
        front_.falls[2] = side(mix(-0.40, 0.10, any(88)) + turn, mix(0.34, 0.60, any(89)));
    }

    // The front is smaller than the outline. Its edges have the numbers of those of the outline.
    void find_inner() {
        inner_ = outline_;
        for (int i = 0; i < inner_.count(); i++) inner_.set_mark(i, i);
        for (int i = 0; i < outline_.count(); i++) {
            const int beyond = outline_.at(i).mark;
            const Spot side = outline_.at(i + 1).from - outline_.at(i).from;
            const double wide = std::hypot(side.along, side.up);
            if (!is_inset(beyond) || wide < kTiny) continue;
            const bool folds = (beyond == kAtFirst && wall_.first.side == Crag::kOuter) || (beyond == kAtLast && wall_.last.side == Crag::kOuter);
            const double inset = folds ? 2.4 : mix(0.8, 2.3, chance(number_ * 16 + i, wall_.seed, 93));
            const Spot way{side.up / wide, -side.along / wide};
            inner_.cut({way, dot(way, outline_.at(i).from) - inset}, i);
        }
        if (inner_.count() < 3) inner_ = {};
        for (int i = 0; i < Front::kSides; i++) inner_.add_crossings(front_.border(i, (i + 1) % Front::kSides));
    }

    // What stands on the floor leaves no gap there, and does not reach far over it either. Nor is there one before the top of the wall.
    void reach_borders() {
        constexpr double kReach = 3.2;
        double least = 0, most = 0;
        bool does = false;
        for (int i = 0; i < inner_.count(); i++) {
            const Spot& spot = inner_.at(i).from;
            const double falls = front_.at(spot) - front_.out;
            most = std::max(most, falls);
            if (spot.up > kTiny && (wall_.top == 0 || spot.up < wall_.tall - kTiny)) continue;
            least = std::min(least, falls);
            does = true;
        }
        if (!does) return;
        const double flatter = std::min(0.999 * (kReach - kAtFoot) / std::max(most - least, kTiny), 1.0);
        for (Spot& side : front_.falls) side = side * flatter;
        front_.out = std::clamp(front_.out, kAtFoot - least * flatter, kReach - most * flatter);
    }

    // The corners of the front along an edge of the outline, or the one that is next to it if there is no edge left
    Chain chain_along(int edge) const {
        Chain chain;
        if (inner_.count() < 3) {
            chain.add(middle_);
            return chain;
        }
        for (int back = 0; back < outline_.count(); back++) {
            const int own = (edge - back + outline_.count()) % outline_.count();
            for (int i = 0; i < inner_.count(); i++) {
                if (inner_.at(i).mark != own || inner_.at(i - 1).mark == own) continue;
                int last = i;
                while (inner_.at(last).mark == own && last < i + inner_.count()) last++;
                for (int k = back ? last : i; k <= last; k++) chain.add(inner_.at(k).from);
                return chain;
            }
        }
        return chain;
    }

    // A corner of the outline lies deep in the joints. Where it meets something else that has it, too.
    Point rim(int i) const {
        const int before = outline_.at(i - 1).mark, after = outline_.at(i).mark;
        const auto is = [&](int which) { return before == which || after == which; };
        const Crag::End* const end = is(kAtFirst) ? &wall_.first : is(kAtLast) ? &wall_.last : nullptr;
        Point point{outline_.at(i).from.along, outline_.at(i).from.up, wall_.lies ? 0 : -kDeep, is(kTop) ? kOnTop : 0, 0.6, 0};
        if (is(kFoot)) point.out = is_slope() ? 0 : kAtFoot, point.open = 0.8;
        if (end) point.out = end->side == Crag::kOuter ? kFold : 0;
        if (end && end->side == Crag::kOuter) {
            point.open = 0.9;
            point.joint = 3;
            point.along += (end == &wall_.first ? -kFold : kFold) * wall_.sideways;
        }
        return point;
    }

    double raised() const { return mix(0.7, 0.6 + 1.2 * any(94), wall_.ragged); }
    Point on_front(const Spot& spot) const {
        const bool is_top = wall_.top > 0 && spot.up > wall_.tall - kTiny;
        return {spot.along, spot.up, front_.at(spot), is_top ? raised() - kBroken : 0, 1, to_joint(spot)};
    }
    double to_joint(const Spot& spot) const {
        double least = row_.wide;
        for (int i = 0; i < joint_count_; i++) least = std::min(least, std::fabs(joints_[i].left(spot)));
        return least;
    }
    void find_joints() {
        for (int i = 0; i < outline_.count(); i++) {
            const int beyond = outline_.at(i).mark;
            const Spot from = outline_.at(i).from, way = outline_.at(i + 1).from - from;
            const bool is_joint = beyond == kOther || (beyond == kAtFirst && wall_.first.side == Crag::kInner) || (beyond == kAtLast && wall_.last.side == Crag::kInner);
            const double wide = std::hypot(way.along, way.up);
            if (!is_joint || wide <= kTiny) continue;
            const Spot out{way.up / wide, -way.along / wide};
            joints_[joint_count_++] = {out, dot(out, from)};
        }
    }

    // Along the top of the wall its edge has broken off, and behind that it goes down into the top.
    void add_edge(Crag::Lump& lump, const Point& first, const Point& last, const Chain& chain) const {
        Point lower[Outline::kMost + 2], upper[Outline::kMost + 2];
        int count = 0;
        const auto keep = [&](const Point& low, const Point& high) { lower[count] = low, upper[count++] = high; };
        keep(first, first);
        for (int k = 0; k < chain.count; k++) {
            const Point here = on_front(chain.at[k]);
            keep(here, {here.along, here.up, here.out - kBroken, raised(), 1, here.joint});
        }
        keep(last, last);
        for (int k = 0; k + 1 < count; k++) add(lump, {lower[k + 1], lower[k], upper[k], upper[k + 1]}, true);
        const Point back[] = {behind(first, last, mix(0.1, 0.35, any(75)), 76), behind(first, last, mix(0.65, 0.9, any(77)), 78)};
        const int middle = count / 2;
        for (int k = 0; k + 1 < count; k++) add(lump, {upper[k + 1], upper[k], back[k >= middle]}, true, true);
        add(lump, {upper[middle], back[0], back[1]}, true, true);
    }
    // One that is too small for an edge
    void add_behind(Crag::Lump& lump, const Point& first, const Point& last) const {
        add(lump, {last, first, behind(first, last, 0.1, 76), behind(first, last, 0.9, 78)}, true, true);
    }
    // A place on the top of the wall
    Point behind(const Point& first, const Point& last, double part, int which) const {
        return {mix(first.along, last.along, part), wall_.tall, -std::min(kBroken + mix(2.0, 8.0, any(which)), wall_.top - 0.5), -0.4, 1, 4};
    }

    const Wall& wall_;
    const Crag::Row& row_;
    const Outline& outline_;
    const int number_;
    Spot middle_{0, 0};
    double size_ = 0;
    Line joints_[Outline::kMost];
    int joint_count_ = 0;
    Front front_;
    Outline inner_;
};

}  // namespace

std::vector<Crag::Lump> Crag::build(const Wall& wall, double from, double to) {
    const double first = std::max(from, wall.first.at - std::fabs(wall.first.moves) * wall.tall), last = std::min(to, wall.last.at + std::fabs(wall.last.moves) * wall.tall);
    if (last <= first) return {};
    const Net net(wall, first, last);
    struct Place { double up; int column, row; };
    std::vector<Place> places;
    for (int row = 0; row < static_cast<int>(net.lines().size()); row++) {
        const Net::Line& line = net.lines()[static_cast<size_t>(row)];
        for (int column = line.first; column < line.first + line.count(); column++) {
            if (net.has(line.at(column))) places.push_back({line.at(column).at.up, column, row});
        }
    }
    std::sort(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.up != b.up ? a.up < b.up : a.column < b.column; });
    std::vector<Lump> lumps;
    for (const Place& place : places) {
        const Outline outline = net.outline(place.column, place.row);
        Spot middle{0, 0};
        const double size = outline.count() < 3 ? 0 : outline.size(middle);
        // Where two bands of boulders meet, no splinter of one stays.
        if (size < (wall.lies ? 1.4 * outline.reach(middle) * outline.reach(middle) : 1e-3)) continue;
        double least = 1e9, most = -1e9;
        for (int i = 0; i < outline.count(); i++) {
            least = std::min(least, outline.at(i).from.along);
            most = std::max(most, outline.at(i).from.along);
        }
        if (most < from - 2 || least > to + 2) continue;
        lumps.push_back(Builder(wall, *net.lines()[static_cast<size_t>(place.row)].row, outline, Net::number(place.column, place.row)).build());
    }
    return lumps;
}

}  // namespace beyond
