#include "view/mines_rock.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/corner_light.h"
#include "view/paint_box.h"
#include "view/rocks.h"
#include "view/solids.h"
#include "view/storey_mason.h"
#include "view/upper_storey.h"
#include "view/vector.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

enum Salt { kAcross = 701, kDown, kDeeper, kSplit, kTone, kOut, kAside, kUp, kWhere, kLarge };  // what a number is thrown for

// A flat face with a few corners. There are thousands of them around a large room, so nothing here asks for memory.
struct Shape {
    static constexpr int kMost = 8;  // of a triangle that is cut off at four lines
    Vector at[kMost];
    int count = 0;

    void add(const Vector& place) {
        if (count < kMost) at[count++] = place;
    }
    // Most of those of a small place are, so nobody cuts them.
    bool is_beside(double left, double top, double right, double bottom) const {
        const auto all = [&](auto&& is_out) { return std::all_of(at, at + count, is_out); };
        return all([&](const Vector& one) { return one.x <= left; }) || all([&](const Vector& one) { return one.x >= right; }) || all([&](const Vector& one) { return one.y <= top; }) ||
               all([&](const Vector& one) { return one.y >= bottom; });
    }
    double size() const {  // as one sees it from above
        double size = 0;
        for (int i = 0; i < count; i++) size += (at[i].x * at[(i + 1) % count].y - at[(i + 1) % count].x * at[i].y) / 2;
        return std::fabs(size);
    }
};

// What lies on one side of a line that goes along x or y
void cut(Shape& shape, double Vector::*way, double line, bool is_beyond) {
    double over[Shape::kMost] = {};
    bool all = true;
    for (int i = 0; i < shape.count; i++) {
        over[i] = (shape.at[i].*way - line) * (is_beyond ? 1 : -1);
        all = all && over[i] >= 0;
    }
    if (all) return;
    Shape rest;
    for (int i = 0; i < shape.count; i++) {
        const int next = (i + 1) % shape.count;
        if (over[i] >= 0) rest.add(shape.at[i]);
        if ((over[i] >= 0) != (over[next] >= 0)) rest.add(shape.at[i] + (shape.at[next] - shape.at[i]) * (over[i] / (over[i] - over[next])));
    }
    shape = rest;
}

// In pieces with four corners, two above and two below
void put(std::vector<Corner>& to, const Shape& shape, const Modeller::Paint& paint) {
    const Vector way = cross(shape.at[1] - shape.at[0], shape.at[2] - shape.at[0]), facing = unit(way.z < 0 ? way * -1.0 : way);
    const uint32_t colour = body_colour(facing.x, facing.y, 255 * paint.light, paint.matter | paint.flags);
    const auto add = [&](const Vector& place) {
        to.push_back({static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.z), colour, static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)});
    };
    const int last = shape.count - 1;
    for (int i = 1; i < last; i += 2) {
        add(shape.at[0]);
        add(shape.at[i]);
        add(i + 2 <= last ? shape.at[i + 2] : (shape.at[last] + shape.at[0]) * 0.5);
        add(shape.at[i + 1]);
    }
}

}  // namespace

Modeller::Paint rock_of_the_mines(double light, int tone) {
    Modeller::Paint paint = wall_paint(kMinesWalls, tone, light);
    paint.foot = 1;
    return paint;
}

// Its faces meet at places that are always the same. None is higher than the walls that stand on it.
bool lay_broken_rock(const StoreySite& site, int part, std::vector<Corner>& to) {
    constexpr double kLightest = 0.26, kDeepest = 3.2, kLeast = 0.02;
    const double each = site.fine ? 12 : 17;
    const WallMass mass(site.walls);
    const std::vector<WallMass::Place> places = mass.places(site.runs, WallMass::kBeside, part);
    const double high = mass.top();
    const auto meets = [&](int column, int row) {
        const auto moved = [&](int which) { return 0.7 * (chance(column, row, which) - 0.5); };
        return Vector{(column + moved(kAcross)) * each, (row + moved(kDown)) * each, high - 0.3 - kDeepest * chance(column, row, kDeeper)};
    };
    const auto cell = [&](double place) { return static_cast<int>(std::floor(place / each)); };
    const Modeller::Paint rock = rock_of_the_mines(1);
    std::vector<Vector> above, below;  // where the faces of a row meet
    for (const WallMass::Place& place : places) {
        const double low = high - kDeepest - 0.6;
        put(to, {{{place.left, place.top, low}, {place.right, place.top, low}, {place.right, place.bottom, low}, {place.left, place.bottom, low}}, 4}, rock_of_the_mines(kLightest * 0.5, 1));
        const int first = cell(place.left) - 1, last = cell(place.right) + 1, top = cell(place.top) - 1, bottom = cell(place.bottom) + 1;
        const auto all_of = [&](int row, std::vector<Vector>& to_places) {
            to_places.clear();
            for (int column = first; column <= last + 1; column++) to_places.push_back(meets(column, row));
        };
        all_of(top, below);
        for (int row = top; row <= bottom; row++) {
            above.swap(below);
            all_of(row + 1, below);
            for (int column = first; column <= last; column++) {
                const size_t at = static_cast<size_t>(column - first);
                const Vector &a = above[at], &b = above[at + 1], &c = below[at + 1], &d = below[at];
                const bool falls = chance(column, row, kSplit) < 0.5;
                for (const bool other : {false, true}) {
                    Shape face = falls ? (other ? Shape{{a, c, d}, 3} : Shape{{a, b, c}, 3}) : other ? Shape{{b, c, d}, 3} : Shape{{a, b, d}, 3};
                    if (face.is_beside(place.left, place.top, place.right, place.bottom)) continue;
                    cut(face, &Vector::x, place.left, true);
                    cut(face, &Vector::x, place.right, false);
                    cut(face, &Vector::y, place.top, true);
                    cut(face, &Vector::y, place.bottom, false);
                    if (face.count < 3 || face.size() < kLeast) continue;
                    Modeller::Paint paint = rock;
                    paint.light *= kLightest * (0.90 + 0.55 * chance(column, row, kTone + 40 * other));
                    put(to, face, paint);
                }
            }
        }
    }
    mass.lose_in_the_dark(places, to);
    return part + 1 < mass.bands();
}

void break_edges(const StoreySite& site, std::vector<Corner>& to) {
    constexpr int kRocks = 5;
    constexpr double kInside = 2.6, kLight = 0.5;  // so far before that end
    const WallMass mass(site.walls);
    const double high = site.walls.high(), low = mass.top() - site.walls.base(), lean = kTile * site.walls.lean_aside();
    ModelSpace space{};
    space.corner = {0, 0, site.walls.base()};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    space.light = 1;
    Modeller model(space, false, to);
    for (const WallMass::End& end : mass.ends()) {
        for (const bool is_west : {true, false}) {  // of the floor that it stands beside
            if (!(is_west ? end.leans_right : end.leans_left)) continue;
            const double foot = is_west ? end.right : end.left, way = is_west ? -1 : 1;
            const int dice = static_cast<int>(foot) * 31 + static_cast<int>(end.at);
            for (int i = 0; i < kRocks; i++) {  // from below
                // None rises over the crown: they stay in the light on the way to another room, when what stands up there is dark already.
                const double large = 4 + 1.6 * chance(dice, i, kLarge), up = std::min(low + (high - low) * (i + 0.3 + 0.4 * chance(dice, i, kWhere)) / kRocks, high - large);
                add_rock(model, {foot + way * lean * up / high, end.at - kInside, up - 1.4 * large}, {large, 0.8 * large, 2.4 * large}, rock_of_the_mines(kLight), dice + i, true);
            }
        }
    }
}

static int dice_of(const StoreySite& site, const UpperStorey::Run& run) { return static_cast<int>(site.dice % 1000003) + 7 * static_cast<int>(run.side) + static_cast<int>(run.from); }

std::vector<double> find_breaks(const StoreySite& site, const UpperStorey::Run& run) {
    constexpr double kApart = 34;
    const double wide = run.to - run.from, left = run.side == WallFrame::kWest ? -run.to : run.from;
    const int many = static_cast<int>(wide / kApart);
    std::vector<double> places;
    for (int i = 0; i < many; i++) places.push_back(left + wide * (i + 0.2 + 0.6 * chance(dice_of(site, run), i, kWhere)) / many);
    return places;
}

bool raise_raw_rock(const StoreySite& site, int wall, std::vector<Corner>& to) {
    constexpr double kWide = 17, kTall = 14, kHigh = 126, kStands = 1.4;  // Of its lower edge, out of the wall. It lies on the crown below.
    constexpr double kLeans = 0.2, kUpright = 50, kBeside = 34;           // With every pixel up to there, and less so beside a corner, where it meets another wall.
    if (static_cast<size_t>(wall) >= site.runs.size()) return false;
    const UpperStorey::Run& run = site.runs[static_cast<size_t>(wall)];
    const StoreyMason mason(site, run, to, {});
    mason.flat(run.from, run.to, 0, mason.top(), -8, mason.stone(0, 0));
    const int dice = dice_of(site, run);
    const double left = mason.left_end(run.from, run.to), wide = run.to - run.from;
    const bool west = run.side == WallFrame::kWest;  // From the room its north is at the right.
    const bool turns[2] = {(west ? run.ends : run.begins) < 0, (west ? run.begins : run.ends) < 0};
    const int columns = std::max(static_cast<int>(std::lround(wide / kWide)), 1), rows = static_cast<int>(kHigh / kTall);
    const auto leans = [&](double up) { return kLeans * std::min(up, kUpright); };
    const auto beside_a_corner = [&](double x) { return std::min(run.begins != 0 ? x - left : kBeside, run.ends != 0 ? left + wide - x : kBeside) / kBeside; };  // of one in the north
    const size_t first = to.size();
    Modeller model = mason.at(1);
    model.mantle(columns, rows, rock_of_the_mines(0.62), [&](double across, double above) {
        const int column = static_cast<int>(std::lround(across * columns)), row = static_cast<int>(std::lround(above * rows)), which = column + 100 * row;
        const double rough = column > 0 && column < columns ? 1 : 0, is_foot = row == 0 ? 1 : 0, up = kHigh * above, over = mason.is_north() ? leans(up) * eased(beside_a_corner(left + wide * across)) : 0;
        const double out = kStands + over - rough * (1 - is_foot) * 7 * chance(dice, which, kOut) + rough * is_foot * chance(dice, which, kOut);
        // Around a corner it goes on to the face of the other wall.
        const double more = column == 0 && turns[0] ? -kStands : column == columns && turns[1] ? kStands : 0;
        return Vector{left + wide * across + more + rough * 8 * (chance(dice, which, kAside) - 0.5), out, up + rough * (1 - is_foot) * 7 * (chance(dice, which, kUp) - 0.5)};
    });
    int number = 0;
    for (const double x : find_breaks(site, run)) {
        const double large = 4.5 + 4 * chance(dice, number, kLarge);
        add_rock(model, {x, -0.5, -1}, {large, large * 0.6, large * 1.2}, rock_of_the_mines(0.66), dice + number++, true);
    }
    darken(to, first, [&](const Corner& corner) { return 1 - eased((static_cast<double>(corner.z) - site.walls.base() - site.walls.high()) / (kHigh * 0.86)); });
    mason.finish();
    return static_cast<size_t>(wall) + 1 < site.runs.size();
}

}  // namespace beyond
