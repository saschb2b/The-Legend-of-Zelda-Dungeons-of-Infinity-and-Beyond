#include "view/wall_mass.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/camera.h"
#include "view/cells.h"
#include "view/corner_light.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

using Run = UpperStorey::Run;

bool WallMass::is_built(const Walls& walls, int column, int row) {
    const Walls::Kind kind = walls.kind(column, row);
    return walls.has(column, row) && kind != Walls::kEmpty && kind != Walls::kBeyond;
}

bool WallMass::comes_last(const Walls& walls, int column, int row) {
    return is_built(walls, column, row - 1) && !is_built(walls, column, row) && !is_built(walls, column - 1, row) && !is_built(walls, column + 1, row);
}

namespace {

// Which tiles of a row are built: the last one up to each, and the first one from there on. A large room has thousands of them, and this is asked for every corner.
class BuiltRows {
public:
    explicit BuiltRows(const Walls& walls) : walls_(walls), wide_(walls.width()), rows_(static_cast<size_t>(wide_ * walls.height())) {
        for (int row = 0; row < walls.height(); row++) {
            Nearest* const all = &rows_[static_cast<size_t>(row * wide_)];
            for (int column = 0, last = -kNowhere; column < wide_; column++) all[column].before = last = WallMass::is_built(walls, column, row) ? column : last;
            for (int column = wide_ - 1, next = kNowhere; column >= 0; column--) all[column].after = next = all[column].before == column ? column : next;
        }
    }
    // To the nearest wall or floor, as far as it matters
    double way_to(double x, double y) const {
        constexpr int kFar = static_cast<int>(WallMass::kFades) / kTile + 1;
        const int column = std::clamp(static_cast<int>(std::floor((x - walls_.x()) / kTile)), 0, wide_ - 1), row = static_cast<int>(std::floor((y - walls_.y()) / kTile));
        double least = 1e6;  // squared
        for (int line = std::max(row - kFar, 0); line <= std::min(row + kFar, walls_.height() - 1); line++) {
            const Nearest& here = rows_[static_cast<size_t>(line * wide_ + column)];
            const double top = walls_.y() + line * kTile, below = std::max({top - y, y - top - kTile, 0.0});
            for (const int tile : {here.before, here.after}) {
                const double left = walls_.x() + tile * kTile, aside = std::max({left - x, x - left - kTile, 0.0});
                least = std::min(least, aside * aside + below * below);
            }
        }
        return std::sqrt(least);
    }

private:
    static constexpr int kNowhere = 10000;
    struct Nearest { int before = -kNowhere, after = kNowhere; };
    const Walls& walls_;
    const int wide_;
    std::vector<Nearest> rows_;
};

}  // namespace

std::pair<double, double> WallMass::between(const std::vector<Run>& runs, double y) {
    double west = -1e9, east = 1e9;
    for (const Run& run : runs) {
        if (run.side == WallFrame::kWest && (west < -1e8 || y > run.from)) west = run.at;
        if (run.side == WallFrame::kEast && (east > 1e8 || y > run.from)) east = run.at;
    }
    return {west + UpperStorey::kBehind, east - UpperStorey::kBehind};
}

std::pair<double, double> WallMass::seen_between(const std::vector<Run>& runs, double y, bool always) const {
    // The eye never comes nearer to the edge of the room than half of the game's picture.
    constexpr double kNearest = kRim * kTile + TiltedCamera::kWidth / 2;
    const double middle = x_of(0) + walls_.width() * kTile / 2.0, first = std::min(x_of(0) + kNearest, middle), last = std::max(x_of(walls_.width()) - kNearest, middle);
    auto [west, east] = between(runs, y);
    if (west - UpperStorey::kBehind > (always ? last : first)) west = -1e9;
    if (east + UpperStorey::kBehind < (always ? first : last)) east = 1e9;
    return {west, east};
}

bool WallMass::is_behind(const std::vector<Run>& runs, double x, double y) {
    return std::any_of(runs.begin(), runs.end(), [&](const Run& run) { return run.side == WallFrame::kNorth && x > run.from && x < run.to && y < run.at; });
}

std::vector<WallMass::Place> WallMass::places(const std::vector<Run>& runs, double beside) const {
    constexpr double kDark = 0.02, kUnder = 0.1;
    std::vector<Place> places;
    std::vector<std::pair<int, int>> kept;  // the row and the column of each
    const int most = edges_.last + static_cast<int>(kFades) / kTile + 2;
    const BuiltRows built(walls_);
    const auto light_at = [&](double x, double y) {
        // Only an eye that stands beyond the wall at a side sees where it ends there.
        const double past = std::max({y - south(), x_of(-kWide) - x + kFades, x - x_of(walls_.width() + kWide) + kFades});
        return std::max(1 - eased(built.way_to(x, y) / kFades), beside * (1 - eased(past / kFades)));
    };
    for (int row = 0; row <= most; row++) {
        const double middle = y_of(row) + kTile / 2.0;
        const auto [west, east] = seen_between(runs, middle, false);
        const auto is_built = [&](int column, int line) { return WallMass::is_built(walls_, column, line); };
        for (int column = -kWide; column < walls_.width() + kWide; column++) {
            if (is_built(column, row)) continue;
            const bool meets_left = is_built(column - 1, row), meets_right = is_built(column + 1, row), meets_top = is_built(column, row - 1), meets_bottom = is_built(column, row + 1);
            const double left = std::max(x_of(column) - (meets_left ? Walls::kCut : 0), west), right = std::min(x_of(column + 1) + (meets_right ? Walls::kCut : 0), east);
            const double top = y_of(row) - (meets_top ? Walls::kCut : 0), bottom = y_of(row + 1) + (meets_bottom ? Walls::kCut : 0), place = (left + right) / 2;
            if (left >= right || is_behind(runs, place, middle)) continue;
            Place here{left, top, right, bottom, {light_at(left, top), light_at(right, top), light_at(left, bottom), light_at(right, bottom)},
                       meets_left, meets_top, meets_right, meets_bottom};
            // Under what comes after it, never over what has its dark already: that would be a line of light.
            const auto under = [&](bool meets, int beside_it, int below_it) {
                const bool last = comes_last(walls_, column, row), other = comes_last(walls_, beside_it, below_it);
                return !meets && (last == other ? beside_it > column || below_it > row : other) ? kUnder : 0;
            };
            here.under_left = under(meets_left, column - 1, row), here.under_right = under(meets_right, column + 1, row);
            here.under_top = under(meets_top, column, row - 1), here.under_bottom = under(meets_bottom, column, row + 1);
            if (*std::max_element(std::begin(here.light), std::end(here.light)) <= kDark) continue;
            places.push_back(here);
            kept.push_back({row, column});
        }
    }
    // Where nothing comes beside it, the dark over it would end before that.
    for (size_t i = 0; i < places.size(); i++) {
        const auto [row, column] = kept[i];
        const auto unless = [&](double& under, int beside_it, int below_it) {
            if (!std::binary_search(kept.begin(), kept.end(), std::pair{below_it, beside_it})) under = 0;
        };
        unless(places[i].under_left, column - 1, row), unless(places[i].under_right, column + 1, row);
        unless(places[i].under_top, column, row - 1), unless(places[i].under_bottom, column, row + 1);
    }
    // Half of the picture may lie beyond a wall that is seen from behind. Where the light of a row is even there, it is one place.
    const auto goes_on = [&](const Place& one, const Place& next) {
        const std::pair<double, double> sides = between(runs, (one.top + one.bottom) / 2);
        const auto is_even = [&](const Place& place) {
            const bool meets = place.meets_left || place.meets_top || place.meets_right || place.meets_bottom;
            return !meets && (place.left >= sides.second || place.right <= sides.first) && place.light[0] == place.light[1] && place.light[2] == place.light[3];
        };
        return is_even(one) && is_even(next) && one.right == next.left && one.top == next.top && one.light[0] == next.light[0] && one.light[2] == next.light[2]
            && one.under_top == next.under_top && one.under_bottom == next.under_bottom;
    };
    size_t count = 0;
    for (const Place& place : places) {
        if (count && goes_on(places[count - 1], place)) places[count - 1].right = place.right, places[count - 1].under_right = place.under_right;
        else places[count++] = place;
    }
    places.resize(count);
    return places;
}

std::vector<WallMass::End> WallMass::ends() const {
    const auto is_end = [&](int column, int row) { return walls_.kind(column, row) == Walls::kHigh && walls_.has(column, row + 1) && walls_.kind(column, row + 1) == Walls::kEmpty; };
    std::vector<End> ends;
    for (int row = 0; row < walls_.height(); row++) {
        for (int first = 0, last = 0; first < walls_.width(); first = last + 1) {
            last = first;
            if (!is_end(first, row)) continue;
            while (is_end(last + 1, row)) last++;
            // Its outer edges are cut back like that in the south. Beside a wall that goes on it ends behind that.
            const auto more = [&](int beside) { return walls_.lies(beside, row) ? 0 : is_built(walls_, beside, row) ? Walls::kCut : -Walls::kCut; };
            ends.push_back({x_of(first) - more(first - 1), x_of(last + 1) + more(last + 1), y_of(row + 1) - Walls::kCut, walls_.lies(first - 1, row), walls_.lies(last + 1, row)});
        }
    }
    return ends;
}

std::vector<WallMass::Back> WallMass::backs(const std::vector<Run>& runs) const {
    std::vector<Back> backs;
    const auto is_high = [&](int column, int row) { return walls_.kind(column, row) == Walls::kHigh; };
    for (const int ahead : {-1, 1}) {
        for (int column = 0; column < walls_.width(); column++) {
            const int beside = column + ahead;
            const double at = ahead < 0 ? x_of(column) + Walls::kCut : x_of(column + 1) - Walls::kCut;
            const auto is_back = [&](int row) {
                if (!is_high(column, row) || walls_.tile(column, row).sunk || !walls_.has(beside, row) || walls_.kind(beside, row) != Walls::kEmpty) return false;
                const double middle = y_of(row) + kTile / 2.0;
                const auto [west, east] = seen_between(runs, middle, false);
                return at > west && at < east && !is_behind(runs, at + ahead * kTile / 2.0, middle);
            };
            // It is cut back at an outer corner. In an inner one it goes on to the wall there, which is cut back as well, and in the north that may be a low one.
            const auto more = [&](int row, bool in_north) {
                const Walls::Tile& next = walls_.tile(column, row);
                if (!walls_.has(column, row) || is_back(row)) return 0.0;
                if (next.kind == Walls::kEmpty || (next.kind == Walls::kLow && next.way)) return -Walls::kCut;
                const bool is_low = in_north && next.kind == Walls::kLow && walls_.kind(beside, row) == Walls::kLow;
                return is_low || (is_high(column, row) && is_high(beside, row)) ? Walls::kCut : 0.0;
            };
            for (int first = 0, last = 0; first < walls_.height(); first = last + 1) {
                last = first;
                if (!is_back(first)) continue;
                const uint8_t high = walls_.tile(column, first).height;
                while (is_back(last + 1) && walls_.tile(column, last + 1).height == high) last++;
                if (high > Walls::kLowRise) backs.push_back({column, first, last, at, y_of(first) - more(first - 1, true), y_of(last + 1) + more(last + 1, false), static_cast<double>(high), ahead > 0, walls_.lies(column, last + 1)});
            }
        }
    }
    return backs;
}

void WallMass::lose_in_the_dark(const std::vector<Place>& places, std::vector<Corner>& to) const {
    const float high = static_cast<float>(top());
    for (const Place& place : places) {
        if (*std::min_element(std::begin(place.light), std::end(place.light)) >= 1) continue;
        for (int i = 0; i < 4; i++) {
            to.push_back({static_cast<float>(i % 2 ? place.right : place.left), static_cast<float>(i / 2 ? place.bottom : place.top), high, body_colour(0, 0, 255 * (1 - place.light[i]), Matter::kShade), 0, 0});
        }
    }
}

namespace {

// What lies between two places of a row of slabs that begins at `start`. Where that meets something none of them ends as a splinter: the one before it goes on.
struct Row {
    static constexpr double kJoint = 1.4, kLeast = 5;
    struct Span {
        double from, to;
        bool meets_from, meets_to;
        double under_from = 0, under_to = 0;  // so far a slab that goes on there lies under the next place
    };
    Span span;
    double start, size;
    int first, last;

    Row(const Span& all, double starts, double tall)
        : span(all), start(starts), size(tall), first(static_cast<int>(std::floor((span.from - start) / size))), last(static_cast<int>(std::ceil((span.to - start) / size)) - 1) {
        if (span.meets_from && first < last && line(first + 1) - span.from < kLeast) first++;
        if (span.meets_to && first < last && span.to - line(last) < kLeast) last--;
    }
    double line(int number) const { return start + number * size; }
    double begin(int number) const {
        const double joint = line(number) + kJoint;
        return (number == first && line(number) > span.from) || joint <= span.from ? span.from - span.under_from : joint;
    }
    double end(int number) const { return number < last ? line(number + 1) : line(number + 1) > span.to ? span.to + span.under_to : span.to; }
};

}  // namespace

void lay_slabs(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kLightest = 0.26;          // Tops are as dark as that at their outer edge (wall_tops.cpp).
    constexpr double kDeep = 10.5, kLong = 24;  // of one slab
    const WallMass mass(site.walls);
    const std::vector<WallMass::Place> places = mass.places(site.runs);
    ModelSpace space{};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    Modeller model(space, false, to);
    const auto paint_of = [&](int tone, double light) {
        Modeller::Paint paint = wall_paint(site.kind, tone, light);
        paint.foot = 1;
        return paint;
    };
    const Modeller::Paint joint = paint_of(1, kLightest * 0.5);
    const double south = mass.south(), high = mass.top();
    const auto piece = [&](double left, double top, double right, double bottom, const Modeller::Paint& paint) {
        model.surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, top + (bottom - top) * below, high}; });
    };
    for (const WallMass::Place& place : places) piece(place.left - place.under_left, place.top - place.under_top, place.right + place.under_right, place.bottom + place.under_bottom, joint);
    for (const WallMass::Place& place : places) {
        // Its courses go along the wall in the south, and in every second one the joints are moved by half a slab.
        const Row courses({place.top, place.bottom, place.meets_top, place.meets_bottom, place.under_top, place.under_bottom}, south, kDeep);
        for (int course = courses.first; course <= courses.last; course++) {
            const Row slabs({place.left, place.right, place.meets_left, place.meets_right, place.under_left, place.under_right}, course % 2 ? kLong / 2 : 0, kLong);
            for (int slab = slabs.first; slab <= slabs.last; slab++) {
                const double left = slabs.begin(slab), top = courses.begin(course), right = slabs.end(slab), bottom = courses.end(course);
                // No two of them are quite alike.
                const double own = std::fabs(std::fmod(std::sin(slabs.line(slab) * 0.713 + course * 5.31) * 43.7585, 1));
                if (left < right && top < bottom) piece(left, top, right, bottom, paint_of(3, kLightest * (0.84 + 0.32 * own)));
            }
        }
    }
    mass.lose_in_the_dark(places, to);
}

namespace {

// The stones inside a wall, up to its broken edge: between two lines, which are `line_at(right, z)` so high over the floor, and never beyond `limits`. So much of the dark
// is seen on each side of a joint, and at their foot.
template <typename Line>
void lay_courses(const StoreySite& site, double high, double joint, double foot, const std::pair<double, double>& limits, const Line& line_at, Modeller& model) {
    constexpr double kLight = 0.62, kFoot = 0.8, kTall = 11.8, kLong = 25.5, kBroken = 1.5;  // the last: of the edge of its top (wall_tops.cpp)
    const double low = WallMass(site.walls).top() - site.walls.base();
    const int rows = std::max(static_cast<int>(std::lround((high - low) / kTall)), 1);
    const auto paint_of = [&](int tone, double light) {
        Modeller::Paint paint = wall_paint(site.kind, tone, light);
        paint.foot = kFoot;
        return paint;
    };
    const auto piece = [&](double upper, double lower, const auto& at, const Modeller::Paint& paint) {
        const auto place = [&](bool right, double z) { return std::clamp(at(right, z), limits.first, limits.second); };
        if (place(true, upper) - place(false, upper) + place(true, lower) - place(false, lower) < 0.1) return;
        model.surface(1, 1, paint, [&](double across, double below) {
            const double z = upper + (lower - upper) * below;
            return Vector{place(false, z) + (place(true, z) - place(false, z)) * across, -z, 0};
        });
    };
    piece(high - kBroken, low, line_at, paint_of(1, kLight * 0.7));
    for (int row = 0; row < rows; row++) {
        const double upper = high - (high - low) * row / rows, lower = high - (high - low) * (row + 1) / rows;
        const Row stones({line_at(false, upper), line_at(true, upper), true, true}, row % 2 ? kLong / 2 : 0, kLong);
        for (int stone = stones.first; stone <= stones.last; stone++) {
            const auto end_at = [&](bool right, double z) {
                return right ? stone == stones.last ? line_at(true, z) : stones.line(stone + 1) - joint : stone == stones.first ? line_at(false, z) : stones.line(stone) + joint;
            };
            piece(std::min(upper - joint, high - kBroken), lower + (row + 1 < rows ? joint : foot), end_at, paint_of(3, kLight));
        }
    }
}

}  // namespace

void close_walls(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kJoint = 0.26;
    const WallMass mass(site.walls);
    const double high = site.walls.high(), lean = kTile * site.walls.lean_aside() / high;
    for (const WallMass::End& end : mass.ends()) {
        ModelSpace space{};
        space.corner = {0, end.at, site.walls.base()};
        space.right = {1, 0, 0};
        space.down = {0, 0, -1};
        space.out = {0, 1, 0};
        Modeller model(space, false, to);
        const auto side_at = [&](bool right, double z) {
            const double back = (right ? end.leans_right : end.leans_left) ? lean * z : 0;  // to a line below its pale ledge (edge_walls), down to the foot of that
            return right ? end.right - back : end.left + back;
        };
        // What rises at the side stands on the crown of such a wall, and hides what of its end lies beyond that.
        lay_courses(site, high, kJoint, kJoint, mass.seen_between(site.runs, end.at + kTile / 2.0, true), side_at, model);
    }
}

void back_walls(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kAnywhere = 1e9, kJoint = 0.6;  // One looks along this side, and thinner ones would be dotted lines.
    for (const WallMass::Back& back : WallMass(site.walls).backs(site.runs)) {
        // To the right along it, as one looks at it
        const double way = back.east ? -1 : 1, lean = back.leans ? kTile * site.walls.lean() / back.high : 0;
        ModelSpace space{};
        space.corner = {back.at, 0, site.walls.base()};
        space.right = {0, way, 0};
        space.down = {0, 0, -1};
        space.out = {-way, 0, 0};
        Modeller model(space, false, to);
        lay_courses(site, back.high, kJoint, 0, {-kAnywhere, kAnywhere}, [&](bool right, double z) { return way * (right == back.east ? back.from : back.to - lean * z); }, model);
    }
}

void edge_walls(const StoreySite& site, std::vector<Corner>& to) {
    // As wide as the ledge of the low wall, whose top ends a little before it as well
    constexpr double kWide = 5.9, kThick = 2.1, kFalls = 1.7, kRound = 0.6, kIn = 2.2, kJoint = 0.22, kLight = 0.72, kFoot = 0.8;
    constexpr int kStones = 2;
    const WallMass mass(site.walls);
    const double high = site.walls.high(), lean = kTile * site.walls.lean_aside(), slope = std::hypot(lean, high), up = high / slope, back = lean / slope;
    const double tall = (high - (mass.top() - site.walls.base())) / up + 0.3;  // down to the ledge of the low wall, and a little into that
    const auto paint_of = [&](int tone, double light) {
        Modeller::Paint paint = wall_paint(site.kind, tone, light);
        paint.foot = kFoot;
        return paint;
    };
    for (const WallMass::End& end : mass.ends()) {
        for (const bool west : {true, false}) {  // of the floor that it stands beside
            if (!(west ? end.leans_right : end.leans_left)) continue;
            // As seen from there: to the right along the wall, down on it, and out of it
            const double way = west ? 1 : -1, foot = west ? end.right : end.left;
            ModelSpace space{};
            space.corner = {foot - way * lean, end.at, site.walls.base() + high};
            space.right = {0, -way, 0};
            space.down = {way * back, 0, -up};
            space.out = {way * up, 0, back};
            space.light = kLight;
            Modeller model(space, site.fine, to);
            // From the end of the wall inwards
            struct Edge {
                double in, out;
            };
            constexpr Edge kEdges[] = {{0, -kIn}, {0, kThick - kFalls}, {kFalls, kThick}, {kWide - kRound, kThick}, {kWide, kThick - kRound}, {kWide, -0.4}};
            constexpr int kSides = static_cast<int>(std::size(kEdges)) - 1;
            const auto stone = [&](double top, double bottom, double less, const Modeller::Paint& paint) {
                model.mantle(kSides, 1, paint, [&](double across, double above) {
                    const int side = static_cast<int>(std::lround(across * kSides));
                    const Edge& edge = kEdges[west ? side : kSides - side];
                    return Vector{way * (edge.in + (edge.in > kWide / 2 ? -less : less)), bottom + (top - bottom) * above, edge.out - less};
                });
            };
            stone(0, tall, 0.5, paint_of(1, 0.6));
            for (int i = 0; i < kStones; i++) stone(tall * i / kStones + (i ? kJoint : 0), tall * (i + 1) / kStones - kJoint, 0, paint_of(4, 1));
            // The stone in the corner lies on the crown.
            ModelSpace level = space;
            level.down = {way, 0, 0};
            level.out = {0, 0, 1};
            Modeller(level, site.fine, to).block({std::min(0.0, way * kWide), -UpperStorey::kBehind, -1}, {std::max(0.0, way * kWide), kThick * up, 1}, 1.1, paint_of(4, 1));
        }
    }
}

}  // namespace beyond
