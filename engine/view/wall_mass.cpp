#include "view/wall_mass.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/camera.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/corner_light.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/wall_fill.h"
#include "view/wall_styles.h"

namespace beyond {

using Run = UpperStorey::Run;

namespace {

// Whose stones nobody has cut smooth: all that is laid here for such a wall is made of single stones, as long as its own.
bool is_rough(const StoreySite& site) { return wall_roughness(site.kind) > 0.5; }
constexpr double kRoughLong = 16;
double mix(double a, double b, double part) { return a + (b - a) * part; }

}  // namespace

bool WallMass::is_built(const Walls& walls, int column, int row) {
    const Walls::Kind kind = walls.kind(column, row);
    return walls.has(column, row) && kind != Walls::kEmpty && kind != Walls::kBeyond;
}

bool WallMass::comes_last(const Walls& walls, int column, int row) {
    return is_built(walls, column, row - 1) && !is_built(walls, column, row) && !is_built(walls, column - 1, row) && !is_built(walls, column + 1, row);
}

double WallMass::light_down(const Walls& walls, double z) {
    constexpr double kLit = 24, kLost = 18;  // so far below the crown it is as light as that, and from there on it gets lost
    return 1 - eased((walls.base() + walls.high() - kLit - z) / kLost);
}

bool WallMass::lies_deep(const Walls& walls) {
    constexpr double kDeep = 30;
    return walls.high() - Walls::kLowRise > kDeep;
}

std::pair<double, double> WallMass::last_part(const Walls& walls, int column, int row) {
    constexpr double kAtFoot = 6;
    if (comes_last(walls, column, row)) return {0, kTile};
    if (is_built(walls, column, row) || !walls.lies(column, row - 1)) return {0, 0};
    const auto ends = [&](int beside) { return walls.kind(beside, row - 1) == Walls::kHigh && !is_built(walls, beside, row); };
    if (is_built(walls, column - 1, row) && ends(column + 1)) return {kTile - kAtFoot, kTile};
    if (is_built(walls, column + 1, row) && ends(column - 1)) return {0, kAtFoot};
    return {0, 0};
}

namespace {

// Which tiles of a row are built: the last one up to each, and the first one from there on. A large room has thousands of them, and this is asked for every corner.
class BuiltRows {
public:
    BuiltRows(const Walls& walls, bool lies_deep) : walls_(walls), wide_(walls.width()), rows_(static_cast<size_t>(wide_ * walls.height())) {
        for (int row = 0; row < walls.height(); row++) {
            Nearest* const all = &rows_[static_cast<size_t>(row * wide_)];
            for (int column = 0, last = -kNowhere; column < wide_; column++) all[column].before = last = has_light(column, row, lies_deep) ? column : last;
            for (int column = wide_ - 1, next = kNowhere; column >= 0; column--) all[column].after = next = all[column].before == column ? column : next;
        }
    }
    // To the nearest wall or floor, as far as it matters
    double way_to(double x, double y, double far) const {
        const int reach = static_cast<int>(far) / kTile + 1;
        const int column = std::clamp(static_cast<int>(std::floor((x - walls_.x()) / kTile)), 0, wide_ - 1), row = static_cast<int>(std::floor((y - walls_.y()) / kTile));
        double least = 1e6;  // squared
        for (int line = std::max(row - reach, 0); line <= std::min(row + reach, walls_.height() - 1); line++) {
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
    // Deep in a shaft none comes from the high walls around that.
    bool has_light(int column, int row, bool lies_deep) const { return WallMass::is_built(walls_, column, row) && !(lies_deep && walls_.kind(column, row) == Walls::kHigh); }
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

std::vector<WallMass::Place> WallMass::places(const std::vector<Run>& runs, double beside, int band, double fades) const {
    constexpr double kDark = 0.02, kUnder = 0.1;
    struct Found {
        int row, column;
        Place place;
    };
    std::vector<Found> found;
    const bool deep = lies_deep(walls_);
    const BuiltRows built(walls_, deep);
    const WallFill fill(walls_, runs);
    const auto light_at = [&](double x, double y) {
        // Only an eye that stands beyond the wall at a side sees where it ends there.
        const double past = std::max({y - south(), x_of(-kWide) - x + kFades, x - x_of(walls_.width() + kWide) + kFades});
        return std::max(1 - eased(built.way_to(x, y, fades) / fades), deep ? 0 : beside * (1 - eased(past / kFades)));
    };
    const int first = band < 0 ? 0 : band * kBand, last = band < 0 ? rows(fades) : std::min(first + kBand, rows(fades));
    for (int row = std::max(first - 1, 0); row < std::min(last + 1, rows(fades)); row++) {  // with those that are beside the band
        const double middle = y_of(row) + kTile / 2.0;
        const auto [west, east] = seen_between(runs, middle, false);
        const auto is_built = [&](int column, int line) { return WallMass::is_built(walls_, column, line) || fill.at(column, line); };
        for (int column = -kWide; column < walls_.width() + kWide; column++) {
            if (is_built(column, row)) continue;
            const bool meets_left = is_built(column - 1, row), meets_right = is_built(column + 1, row), meets_top = is_built(column, row - 1), meets_bottom = is_built(column, row + 1);
            // The sides of walls are cut back a little, those of the stone between them are not.
            const double left = std::max(x_of(column) - (WallMass::is_built(walls_, column - 1, row) ? Walls::kCut : 0), west);
            const double right = std::min(x_of(column + 1) + (WallMass::is_built(walls_, column + 1, row) ? Walls::kCut : 0), east);
            const double top = y_of(row) - (meets_top ? Walls::kCut : 0), bottom = y_of(row + 1) + (meets_bottom ? Walls::kCut : 0), place = (left + right) / 2;
            if (left >= right || is_behind(runs, place, middle)) continue;
            const auto add = [&](double from, double to, bool is_last) {
                Place here{from, top, to, bottom, {light_at(from, top), light_at(to, top), light_at(from, bottom), light_at(to, bottom)},
                           meets_left && from == left, meets_top, meets_right && to == right, meets_bottom};
                // Under what comes after it, never over what has its dark already: that would be a line of light.
                const auto under = [&](bool meets, int beside_it, int below_it) {
                    const auto [begins, ends] = last_part(walls_, beside_it, below_it);
                    const bool other = begins < ends;
                    return !meets && (is_last == other ? beside_it > column || below_it > row : other) ? kUnder : 0;
                };
                here.under_left = from > left ? (is_last ? 0 : kUnder) : under(meets_left, column - 1, row);
                here.under_right = to < right ? (is_last ? 0 : kUnder) : under(meets_right, column + 1, row);
                here.under_top = under(meets_top, column, row - 1), here.under_bottom = under(meets_bottom, column, row + 1);
                if (*std::max_element(std::begin(here.light), std::end(here.light)) > kDark) found.push_back({row, column, here});
            };
            const auto [begins, ends] = last_part(walls_, column, row);
            const bool is_parted = begins < ends && ends - begins < kTile;
            const double cut = is_parted ? std::clamp(x_of(column) + (begins > 0 ? begins : ends), left, right) : right;
            if (left < cut) add(left, cut, begins < ends && begins <= 0);
            if (cut < right) add(cut, right, begins > 0);
        }
    }
    // Where nothing comes beside it, the dark over it would end before that.
    std::vector<Place> places;
    for (const Found& here : found) {
        if (here.row < first || here.row >= last) continue;
        const auto comes = [&](int column, int row) {
            const auto other = std::lower_bound(found.begin(), found.end(), std::pair{row, column}, [](const Found& a, const std::pair<int, int>& b) { return std::pair{a.row, a.column} < b; });
            return other != found.end() && other->row == row && other->column == column;
        };
        places.push_back(here.place);
        Place& place = places.back();
        if (!comes(here.column - 1, here.row)) place.under_left = 0;
        if (!comes(here.column + 1, here.row)) place.under_right = 0;
        if (!comes(here.column, here.row - 1)) place.under_top = 0;
        if (!comes(here.column, here.row + 1)) place.under_bottom = 0;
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
            ends.push_back({x_of(first) - more(first - 1), x_of(last + 1) + more(last + 1), y_of(row + 1) - Walls::kCut, walls_.lies(first - 1, row), walls_.lies(last + 1, row), row, first, last});
        }
    }
    return ends;
}

std::vector<WallMass::Back> WallMass::backs(const std::vector<Run>& runs) const {
    std::vector<Back> backs;
    const WallFill fill(walls_, runs);
    const auto is_high = [&](int column, int row) { return walls_.kind(column, row) == Walls::kHigh; };
    for (const int ahead : {-1, 1}) {
        for (int column = 0; column < walls_.width(); column++) {
            const int beside = column + ahead;
            const double at = ahead < 0 ? x_of(column) + Walls::kCut : x_of(column + 1) - Walls::kCut;
            const auto is_back = [&](int row) {
                if (!is_high(column, row) || walls_.tile(column, row).sunk || !walls_.has(beside, row) || walls_.kind(beside, row) != Walls::kEmpty || fill.at(beside, row)) return false;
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
    for (const Place& place : places) {
        if (*std::min_element(std::begin(place.light), std::end(place.light)) >= 1) continue;
        for (int i = 0; i < 4; i++) {
            to.push_back({static_cast<float>(i % 2 ? place.right : place.left), static_cast<float>(i / 2 ? place.bottom : place.top), static_cast<float>(top()), body_colour(0, 0, 255 * (1 - place.light[i]), Matter::kShade), 0, 0});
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
    // Where one of them ends and the next one begins. `uneven`: so far from there at most, as a part of their length, and differently in every row
    struct Lines {
        double start, size, uneven = 0;
        int row = 0;
        double at(int number) const { return start + (number + uneven * (chance(number, row, kUneven) - 0.5)) * size; }
        static constexpr int kUneven = 83;
    };
    Span span;
    Lines lines;
    int first, last;

    Row(const Span& all, const Lines& there)
        : span(all), lines(there), first(static_cast<int>(std::floor((span.from - lines.start) / lines.size))), last(static_cast<int>(std::ceil((span.to - lines.start) / lines.size)) - 1) {
        if (lines.uneven > 0) {
            first += line(first) > span.from ? -1 : line(first + 1) <= span.from ? 1 : 0;
            last += line(last) >= span.to ? -1 : line(last + 1) < span.to ? 1 : 0;
        }
        if (span.meets_from && first < last && line(first + 1) - span.from < kLeast) first++;
        if (span.meets_to && first < last && span.to - line(last) < kLeast) last--;
    }
    double line(int number) const { return lines.at(number); }
    double begin(int number) const {
        const double joint = line(number) + kJoint;
        return (number == first && line(number) > span.from) || joint <= span.from ? span.from - span.under_from : joint;
    }
    double end(int number) const { return number < last ? line(number + 1) : line(number + 1) > span.to ? span.to + span.under_to : span.to; }
};

}  // namespace

bool lay_slabs(const StoreySite& site, int part, std::vector<Corner>& to) { return lay_slabs(site, part, WallMass::kFades, to); }

bool lay_slabs(const StoreySite& site, int part, double fades, std::vector<Corner>& to) {
    constexpr double kLightest = 0.36;          // Tops are as dark as that at their outer edge (wall_tops.cpp).
    constexpr double kDeep = 10.5;              // of one slab,
    const bool rough = is_rough(site);
    const double long_as = rough ? kRoughLong : 24;  // and so long is it
    const WallMass mass(site.walls);
    const std::vector<WallMass::Place> places = mass.places(site.runs, WallMass::kBeside, part, fades);
    ModelSpace space{};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    Modeller model(space, false, to);
    // What looks up here has no more light than the rest.
    const auto paint_of = [&](double light) {
        Modeller::Paint paint = own_paint(site.kind, light, true);
        paint.foot = 1;
        return paint;
    };
    const Modeller::Paint joint = paint_of(kLightest * 0.28);
    const double south = mass.south();
    const auto piece = [&](double left, double top, double right, double bottom, const Modeller::Paint& paint) {
        model.surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, top + (bottom - top) * below, mass.top()}; });
    };
    for (const WallMass::Place& place : places) piece(place.left - place.under_left, place.top - place.under_top, place.right + place.under_right, place.bottom + place.under_bottom, joint);
    for (const WallMass::Place& place : places) {
        // Its courses go along the wall in the south, and in every second one the joints are moved by half a slab.
        const Row courses({place.top, place.bottom, place.meets_top, place.meets_bottom, place.under_top, place.under_bottom}, {south, kDeep});
        for (int course = courses.first; course <= courses.last; course++) {
            const Row slabs({place.left, place.right, place.meets_left, place.meets_right, place.under_left, place.under_right}, {course % 2 ? long_as / 2 : 0, long_as, rough ? 0.5 : 0, course});
            for (int slab = slabs.first; slab <= slabs.last; slab++) {
                const double left = slabs.begin(slab), top = courses.begin(course), right = slabs.end(slab), bottom = courses.end(course);
                // No two of them are quite alike.
                const double own = std::fabs(std::fmod(std::sin(slabs.line(slab) * 0.713 + course * 5.31) * 43.7585, 1));
                if (left < right && top < bottom) piece(left, top, right, bottom, tinted(site.kind, paint_of(kLightest * (0.84 + 0.32 * own)), std::fmod(own * 7, 1)));
            }
        }
    }
    mass.lose_in_the_dark(places, to);
    return part + 1 < mass.bands(fades);
}

namespace {

// Where the stone goes on level with their crown (wall_fill.h) nobody sees an end.
std::vector<WallMass::End> seen_ends(const StoreySite& site, const WallFill& fill) {
    std::vector<WallMass::End> ends = WallMass(site.walls).ends();
    ends.erase(std::remove_if(ends.begin(), ends.end(), [&](const WallMass::End& end) { return fill.goes_on(end.first, end.last, end.row); }), ends.end());
    return ends;
}

// The stones inside a wall, up to its broken edge: between two lines, which are `line_at(right, z)` so high over the floor, and never beyond `limits`. So much of the dark
// is seen on each side of a joint, and at their foot.
template <typename Line>
void lay_courses(const StoreySite& site, double high, double joint, double foot, const std::pair<double, double>& limits, const Line& line_at, Modeller& model) {
    constexpr double kLight = 0.86, kFoot = 0.8, kTall = 11.8, kBroken = 1.5;  // the last: of the edge of its top (wall_tops.cpp)
    const bool rough = is_rough(site);
    const double long_as = rough ? kRoughLong : 25.5, start = rough ? (line_at(false, high) + line_at(true, high)) / 2 : 0;
    const double low = WallMass(site.walls).top() - site.walls.base();
    const int rows = std::max(static_cast<int>(std::lround((high - low) / kTall)), 1);
    const auto paint_of = [&](double light) {
        Modeller::Paint paint = own_paint(site.kind, light, true);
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
    piece(high - kBroken, low, line_at, paint_of(kLight * 0.35));
    for (int row = 0; row < rows; row++) {
        const double upper = high - (high - low) * row / rows, lower = high - (high - low) * (row + 1) / rows;
        const Row stones({line_at(false, upper), line_at(true, upper), true, true}, {start + (row % 2 ? long_as / 2 : 0), long_as, rough ? 0.3 : 0, row});
        for (int stone = stones.first; stone <= stones.last; stone++) {
            const auto end_at = [&](bool right, double z) {
                return right ? stone == stones.last ? line_at(true, z) : stones.line(stone + 1) - joint : stone == stones.first ? line_at(false, z) : stones.line(stone) + joint;
            };
            const Modeller::Paint paint = rough ? paint_of(kLight * (0.78 + 0.34 * chance(stone, row, static_cast<int>(std::lround(start))))) : tinted(site.kind, paint_of(kLight), chance(stone, row, 79));
            piece(std::min(upper - joint, high - kBroken), lower + (row + 1 < rows ? joint : foot), end_at, paint);
        }
    }
}

// One has to see that they are stones: without them the edge of such a wall stands in the air (edge_walls).
void lose_down(const StoreySite& site, size_t first, std::vector<Corner>& to) {
    darken(to, first, [&](const Corner& corner) { return 0.45 + 0.55 * WallMass::light_down(site.walls, static_cast<double>(corner.z)); });
}

}  // namespace

void close_walls(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kAnywhere = 1e9, kJoint = 0.26;
    const WallFill fill(site.walls, site.runs);
    fill.lay(site, to);
    const WallMass mass(site.walls);
    const double high = site.walls.high(), lean = kTile * site.walls.lean_aside() / high;
    const size_t first = to.size();
    // An end there, whose sides are at these places
    const auto close = [&](double at_row, const std::pair<double, double>& limits, const auto& side_at) {
        ModelSpace space{};
        space.corner = {0, at_row, site.walls.base()};
        space.right = {1, 0, 0};
        space.down = {0, 0, -1};
        space.out = {0, 1, 0};
        Modeller model(space, false, to);
        lay_courses(site, high, kJoint, kJoint, limits, side_at, model);
    };
    for (const WallMass::End& end : seen_ends(site, fill)) {
        // What rises at the side stands on the crown of such a wall, and hides what of its end lies beyond that.
        close(end.at, mass.seen_between(site.runs, end.at + kTile / 2.0, true), [&](bool right, double z) {
            const double back = (right ? end.leans_right : end.leans_left) ? lean * z : 0;  // to a line below its pale ledge (edge_walls), down to the foot of that
            return right ? end.right - back : end.left + back;
        });
    }
    for (const WallFill::Place& place : fill.places()) {
        if (place.ends) close(place.bottom, {-kAnywhere, kAnywhere}, [&](bool right, double) { return right ? place.right : place.left; });
    }
    lose_down(site, first, to);
}

void back_walls(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kAnywhere = 1e9, kJoint = 0.6;  // One looks along this side, and thinner ones would be dotted lines.
    const size_t first = to.size();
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
    lose_down(site, first, to);
}

namespace {

// Nobody has cut a ledge for a wall of rough stones. Each of its courses ends in one more stone, as high as that: worn all around, one reaches further in than the next, and where
// two meet it is dark.
void lay_rough_edge(Modeller& model, const StoreySite& site, double whole, double tall, double way, int number) {
    constexpr int kSides = 5, kUneven = 71;
    constexpr double kShort = 3.6, kMore = 3.4, kIn = 2.2, kJoint = 0.35, kLeast = 2, kTallest = 13;
    const auto lay = [&](double top, double bottom, double wide, double thick, double sinks, const Modeller::Paint& paint, int rows) {
        // From the end of the wall inwards, and out of it. Towards the next stone it gets smaller all around.
        const double in[] = {0, 0, 0.30 * wide, 0.72 * wide, wide, 0.8 * wide}, out[] = {-kIn, 0.25 * thick, thick, 0.94 * thick, 0.25 * thick, -0.8};
        model.mantle(kSides, rows, paint, [&](double across, double above) {
            const int from_left = static_cast<int>(std::lround(across * kSides)), side = way > 0 ? from_left : kSides - from_left;
            const double worn = rows > 1 ? std::pow(std::fabs(2 * above - 1), 3) : 0;
            return Vector{way * (sinks + mix(in[side], 0.45 * wide, 0.40 * worn)), bottom + (top - bottom) * above, side > 0 && side < kSides ? mix(out[side], -0.5, 0.75 * worn) : out[side]};
        });
    };
    lay(0, tall, 0.8 * kShort, 0.2, 0, painted(PaintBox::of_wall(site.kind, 0), Matter::kStone, 0.5, 0.8), 1);
    const WallStyle style = wall_style(site.kind, WallPart::kUpper);
    for (int i = std::max(style.count - 2, 0), stone = 0; i >= 0 && i < style.count; i--) {  // The last course lies on its top.
        const WallCourse& course = style.courses[i];
        const double from = (1 - course.high) * whole, to_foot = std::min((1 - course.low) * whole, tall);
        const int pieces = std::max(static_cast<int>(std::lround((to_foot - from) / kTallest)), 1);  // The rock itself is a course as high as the wall.
        for (int piece = 0; piece < pieces; piece++, stone++) {
            const double top = from + (to_foot - from) * piece / pieces + kJoint, bottom = from + (to_foot - from) * (piece + 1) / pieces - kJoint;
            const auto dice = [&](int about) { return chance(number, stone, kUneven + about); };
            if (bottom - top < kLeast) continue;
            lay(top, bottom, kShort + kMore * (0.3 * dice(0) + (stone % 2 ? 0 : 0.7)), course.out + course.cut.bulge + 0.5 + 0.5 * dice(1), 0.8 * dice(2),
                painted(PaintBox::of_wall(site.kind, course.front), Matter::kStone, 0.80 + 0.20 * dice(3), 0.7), site.fine ? 4 : 2);
        }
    }
}

// `beam`: what it is of, if not of the stone of its wall
void lay_edges(const StoreySite& site, const Modeller::Paint* beam, std::vector<Corner>& to) {
    // As wide as the ledge of the low wall, whose top ends a little before it as well. Along the end of one that is as high as two floors that would be a beam
    // which somebody has leant there, so it is only a narrow edge.
    struct Form {
        double wide, thick, falls;
    };
    constexpr Form kLedge{5.9, 2.1, 1.7}, kEdge{1.7, 0.35, 0.3};
    constexpr double kRound = 0.6, kIn = 2.2, kJoint = 0.22, kUnder = 1, kLight = 0.72, kFoot = 0.8;
    const Form& form = site.walls.is_lower() ? kEdge : kLedge;
    constexpr double kPale = 1.5;  // It lies free, so it has more light than the end of the wall below it.
    const int stones = beam ? 1 : 2;
    const WallMass mass(site.walls);
    const double high = site.walls.high(), lean = kTile * site.walls.lean_aside(), slope = std::hypot(lean, high), up = high / slope, back = lean / slope;
    const double tall = (high - (mass.top() - site.walls.base())) / up + 0.3;  // down to the ledge of the low wall, and a little into that
    const auto paint_of = [&](double light) {
        Modeller::Paint paint = beam ? *beam : own_paint(site.kind, light);
        paint.foot = kFoot;
        return paint;
    };
    for (const WallMass::End& end : seen_ends(site, WallFill(site.walls, site.runs))) {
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
            if (is_rough(site)) {
                lay_rough_edge(model, site, slope, tall, way, static_cast<int>(std::lround(end.at)) * 2 + west);
                continue;
            }
            // From the end of the wall inwards
            struct Edge {
                double in, out;
            };
            const Edge edges[] = {{0, -kIn}, {0, form.thick - form.falls}, {form.falls, form.thick}, {form.wide - kRound, form.thick}, {form.wide, form.thick - kRound}, {form.wide, -0.4}};
            constexpr int kSides = static_cast<int>(std::size(edges)) - 1;
            const auto stone = [&](double top, double bottom, double less, const Modeller::Paint& paint) {
                model.mantle(kSides, 1, paint, [&](double across, double above) {
                    const int side = static_cast<int>(std::lround(across * kSides));
                    const Edge& edge = edges[west ? side : kSides - side];
                    return Vector{way * (edge.in + (edge.in > form.wide / 2 ? -less : less)), bottom + (top - bottom) * above, edge.out - less};
                });
            };
            if (!beam) stone(kUnder, tall, 0.5, paint_of(0.4));  // the dark of its joints, which nobody sees over its upper end
            for (int i = 0; i < stones; i++) stone(tall * i / stones + (i ? kJoint : 0), tall * (i + 1) / stones - kJoint, 0, paint_of(kPale));
            // The stone in the corner lies on the crown. Beside a narrow edge it would be the head of that beam.
            if (form.wide < kLedge.wide) continue;
            ModelSpace level = space;
            level.down = {way, 0, 0};
            level.out = {0, 0, 1};
            Modeller(level, site.fine, to).block({std::min(0.0, way * kLedge.wide), -UpperStorey::kBehind, -1}, {std::max(0.0, way * kLedge.wide), form.thick * up, 1}, 1.1, paint_of(kPale));
        }
    }
}

}  // namespace

void edge_walls(const StoreySite& site, std::vector<Corner>& to) { lay_edges(site, nullptr, to); }
void edge_with_beams(const StoreySite& site, const Modeller::Paint& beam, std::vector<Corner>& to) { lay_edges(site, &beam, to); }

}  // namespace beyond
