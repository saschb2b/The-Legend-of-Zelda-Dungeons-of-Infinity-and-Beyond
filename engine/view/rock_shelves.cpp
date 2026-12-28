#include "view/rock_shelves.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/fangs.h"
#include "view/paint_box.h"
#include "view/wall_ridges.h"

namespace beyond {
namespace {

using Place = WallMass::Place;

double mix(double a, double b, double by) { return a + (b - a) * by; }

// Along a broken edge, a and b are on its north side and c and d on its south side.
void face(Modeller& model, Vector a, Vector b, Vector c, Vector d, Modeller::Paint paint) {
    paint.foot = 1;
    model.surface(1, 1, paint, [&](double across, double below) { return below < 0.5 ? (across < 0.5 ? a : b) : (across < 0.5 ? c : d); });
}

struct Shelf {
    double left, right, top, bottom;
    bool west;  // the wall is on the left
};

// There is room for beds of rock where the wall goes on along one side only. Between two walls, or south of the room, the stone stays low.
std::vector<Shelf> take_shelves(std::vector<Place>& places) {
    std::vector<Shelf> shelves;
    size_t kept = 0;
    for (size_t i = 0; i < places.size();) {
        const Place& a = places[i];
        size_t last = i;
        while (last + 1 < places.size() && places[last + 1].top == a.top && places[last + 1].bottom == a.bottom && places[last].right == places[last + 1].left) last++;
        const Place& b = places[last];
        if (a.meets_left != b.meets_right && b.right - a.left >= 38) {
            shelves.push_back({a.left, b.right, a.top, a.bottom, a.meets_left});
        } else {
            for (size_t j = i; j <= last; j++) places[kept++] = places[j];
        }
        i = last + 1;
    }
    places.resize(kept);
    return shelves;
}

// A piece that has fallen onto the step. Its broken top is off centre, and the foot is dark on the side away from the wall.
void boulder(Modeller& model, int kind, const RockLots& any, Vector at, double width, bool fine) {
    const double lean = any.around(20, 0.32), height = width * mix(0.52, 0.92, any(21));
    const auto point = [&](double x, double y, double z) { return at + Vector{width * (x + lean * z), width * y, height * z}; };
    const Vector left = point(-1, 0, 0), right = point(1, 0.1, 0), a = point(-0.67, -0.74, 0), b = point(0.34, -0.63, 0);
    const Vector c = point(-0.48, 0.75, 0), d = point(0.61, 0.55, 0);
    const Vector p = point(-0.39, -0.45, 0.76), q = point(0.19, -0.42, 0.88), r = point(-0.50, 0.06, 1), s = point(0.32, 0.24, 0.75);
    const auto paint = [&](double light) { return tinted(kind, own_paint(kind, light), any(22)); };
    face(model, left, right, point(-0.54, 0.91, 0), point(0.71, 0.74, 0), paint(0.07));
    face(model, a, b, p, q, paint(0.28));
    face(model, a, p, left, r, paint(0.49));
    face(model, q, b, s, right, paint(0.18));
    face(model, p, q, r, s, paint(0.51));
    face(model, left, r, (left + c) * 0.5, c, paint(0.28));
    face(model, s, right, d, (right + d) * 0.5, paint(0.15));
    if (fine) {
        const Vector m = r + (c - r) * 0.24, n = s + (d - s) * 0.14;
        face(model, r, s, m, n, paint(0.48));
        face(model, m, n, c, d, paint(0.21));
    } else face(model, r, s, c, d, paint(0.27));
}

// A cross section from the wall to the dark. Each bed turns up a little, then breaks off in a narrow rim and a much steeper face.
// A thin winding crack splits the first bed. The ends come up to meet the low rock around them.
struct Point { double out, down, light; };
constexpr Point kProfile[] = {{0, 0, 0.17}, {0.062, 1.8, 0.12}, {0.071, 2.4, 0.23}, {0.144, 0.8, 0.45}, {0.174, 1.3, 0.16}, {0.23, 7.4, 0.12},
                              {0.30, 8, 0.30}, {0.39, 5.3, 0.49}, {0.43, 6.4, 0.16}, {0.48, 12, 0.10}, {0.56, 13, 0.27},
                              {0.69, 10.1, 0.46}, {0.72, 11.6, 0.18}, {0.82, 16, 0.16}, {1, 0, 0}};
using Line = std::array<Vector, std::size(kProfile)>;

Line broken_edge(const StoreySite& site, const Shelf& shelf, double y, bool end) {
    Line line;
    const RockLots any(static_cast<int>(shelf.left * 512 + y), site.dice);
    const double wide = shelf.right - shelf.left, sign = shelf.west ? 1 : -1;
    const double z = site.walls.base() + Walls::kLowRise;
    // The ledges turn together. Leave room for both lips of a crack even where two beds come closest.
    const double bend = 0.029 * std::sin(y / 14 + shelf.left) + any.around(99, 0.008);
    for (size_t i = 0; i < line.size(); i++) {
        const Point& point = kProfile[i];
        const int seed = static_cast<int>(i) * 6;
        const bool inside = !end && i && i + 1 < line.size();
        const int bed = i < 3 ? 0 : i < 5 ? 1 : i < 9 ? 2 : 3;
        const double turn = bend + any.around(100 + bed, bed == 0 ? 0.018 : 0.024);
        const double out = point.out + (inside ? turn + (bed ? any.around(seed, 0.007) : 0) : 0);
        const double deep = inside ? std::max(0.1, point.down + any.around(seed + 1, 1.15)) : 0;
        const double shift = inside ? any.around(104 + bed, 1.4) + (bed ? any.around(seed + 2, 0.45) : 0) : 0;
        line[i] = {(shelf.west ? shelf.left : shelf.right) + sign * out * wide, y + shift, z - deep};
    }
    return line;
}

}  // namespace

void lay_shelves(const StoreySite& site, std::vector<Place>& here, std::vector<Place>& beside, Modeller& model) {
    const std::vector<Shelf> rows = take_shelves(here), others = take_shelves(beside);
    for (const Shelf& row : rows) {
        const auto ends = [&](bool north) {
            return std::none_of(others.begin(), others.end(), [&](const Shelf& next) {
                return next.left == row.left && next.right == row.right && next.west == row.west && (north ? next.bottom == row.top : next.top == row.bottom);
            });
        };
        const bool first = ends(true), last = ends(false);
        const Line a = broken_edge(site, row, row.top, first), b = broken_edge(site, row, row.bottom, last);
        const RockLots any(static_cast<int>(row.left * 512 + row.top), site.dice);
        for (size_t i = 0; i + 1 < a.size();) {
            const bool rim = i == 3 || i == 7 || i == 11;
            const size_t j = i + (!site.fine && rim ? 2 : 1);
            const int seed = static_cast<int>(i) + 32;
            const double light = kProfile[i].light * (rim && !site.fine ? 0.55 : mix(0.56, 1.08, any(seed)));
            const auto paint = tinted(site.kind, own_paint(site.kind, light, !rim && i < 5), any(seed + 16));
            if (row.west) face(model, a[i], a[j], b[i], b[j], paint);
            else face(model, a[j], a[i], b[j], b[i], paint);
            i = j;
        }
        if (first || last || any(1) > 0.54) continue;
        const size_t on = any(2) < 0.37 ? 5 : any(2) < 0.8 ? 6 : 10;
        const Vector at = (a[on] + b[on]) * 0.5;
        boulder(model, site.kind, any, at, mix(2.4, 5.6, any(3)), site.fine);
    }
}

namespace {

// One broken plate. All eight points of the groove belong to the plates beside it as well.
// Where the rock has flaked away, the rim is lower and further in. A few chips lie in those hollows.
using Ring = std::array<Vector, 8>;
void plate(const StoreySite& site, Modeller& model, const RockLots& any, const Ring& groove) {
    Vector heart = (groove[0] + groove[2] + groove[4] + groove[6]) * 0.25;
    const double height = mix(1.2, 3.94, any(1)), tilt = any.around(2, 0.14), tint = any(3);
    const Modeller::Paint stone = tinted(site.kind, own_paint(site.kind), tint);
    const auto paint = [&](double light) {
        Modeller::Paint lit = stone;
        lit.light = light;
        return lit;
    };
    const bool bevel = site.fine && height > 2.5;  // A low lip has room for only one face.
    Ring lip, shoulder;
    for (size_t i = 0; i < groove.size(); i++) {
        const int seed = 8 + static_cast<int>(i) * 4;
        const Vector out = groove[i] - heart;
        const double reach = (i % 2 ? 0.92 : 0.85) + any.around(seed, 0.075);
        lip[i] = heart + out * reach;
        lip[i].z = std::clamp(height + out.x * tilt + any.around(seed + 1, 0.75), 1.0, 4.0);
        shoulder[i] = heart + out * mix(reach, 1, 0.46);
        shoulder[i].z = lip[i].z * mix(0.52, 0.91, any(seed + 2));
    }
    heart.z = height;
    for (size_t i = 0; i < groove.size(); i++) {
        const size_t j = (i + 1) % groove.size();
        const int seed = static_cast<int>(i);
        const double light = mix(0.28, 0.49, any(42 + seed));
        if (bevel) {
            face(model, groove[i], groove[j], shoulder[i], shoulder[j], paint(light));
            face(model, shoulder[i], shoulder[j], lip[i], lip[j], paint(mix(0.44, 0.76, any(52 + seed))));
        } else face(model, groove[i], groove[j], lip[i], lip[j], paint(light + 0.08));
    }
    const double light = mix(0.44, 0.63, any(4));
    for (size_t i = 0; i < groove.size(); i += 2) {
        face(model, lip[i], lip[i + 1], lip[(i + 7) % 8], heart, paint(light + any.around(62 + static_cast<int>(i), 0.06)));
    }
}

}  // namespace

// Where the crown goes on to the next wall, the grain runs along it. Each fracture runs across only part of its width.
// The outer plates reach a different way into the backs of the teeth. They never reach the tips.
void close_in_rock(const StoreySite& site, const WallFill::Place& place, Modeller& model) {
    const double wide = place.right - place.left, high = place.bottom - place.top;
    const int columns = std::max(1, static_cast<int>(std::lround(wide / 14))), rows = std::max(1, static_cast<int>(std::ceil(high / (columns == 1 ? 14 : 20))));
    const double w = wide / columns, h = high / rows;
    const int seed = (place.first * 64 + place.first_row) * 4096;
    const int last = rows * 2;
    const auto point = [&](int x, int y) {
        const RockLots any(seed + x * 256 + y, site.dice);
        const double along = y * 0.5 * h, across = x * 0.5 * w;
        const double into = mix(2.4, 6.7, any(2));
        const double dx = !x ? (place.meets_left ? -into : 0) : x == 2 * columns ? (place.meets_right ? into : 0) :
            w * (0.17 * std::sin(along / 10 + place.first) + any.around(3, 0.115));
        const double over = place.ends ? 0 : mix(2.4, 6.7, any(6));
        const double dy = !y ? 0 : y == last ? over : h * (0.14 * std::sin(x * 1.8 + y * 0.72) + any.around(4, 0.09));
        const bool inside = y && y != last && x && x < 2 * columns;
        return Vector{place.left + across + dx, place.top + along + dy, inside ? mix(0.25, 1, any(5)) : 0};
    };
    // A cross break ends against the unbroken lip on the other side. On that side it meets the middle of a plate.
    for (int row = 0; row <= rows; row++) {
        for (int column = 0; column < columns; column++) {
            const int x = column * 2, y = row * 2 - column % 2;
            const int a = std::max(y, 0), b = std::min(y + 2, last);
            if (a >= b) continue;
            const auto midway = [&](int at) { return b == a + 2 ? point(at, a + 1) : (point(at, a) + point(at, b)) * 0.5; };
            const RockLots any(seed + 1987 + column * 128 + row, site.dice);
            plate(site, model, any, {point(x, a), point(x + 1, a), point(x + 2, a), midway(x + 2),
                                     point(x + 2, b), point(x + 1, b), point(x, b), midway(x)});
        }
    }
    if (w < 7 || h < 7) return;
    for (int row = 1; row < rows; row++) {
        const RockLots any(seed + 2719 + row, site.dice);
        if (row > 1 && any(1) > 0.36) continue;
        const Vector chip = point(columns, row * 2) + Vector{any.around(3, 1.2), 0.1, 0};
        boulder(model, site.kind, any, chip, mix(1.35, 2.42, any(2)), site.fine);
    }
}

// In a thin wall the two sides already meet. Follow the remaining strip between the two rows of teeth.
void close_rock_ridges(const StoreySite& site, Modeller& model) {
    const Walls& walls = site.walls;
    constexpr int kHalf = Walls::kReach;
    for (int column = kHalf; column < walls.width() - kHalf; column++) {
        for (int row = 0; row < walls.height(); row++) {
            if (!walls.lies(column - kHalf - 1, row) || !walls.lies(column + kHalf, row) || walls.kind(column, row) != Walls::kHigh) continue;
            const int at = row * WallRidges::kPieces;
            if (!WallRidges::between_crowns(walls, column, at)) continue;
            int first = at, last = at;
            while (first && WallRidges::between_crowns(walls, column, first - 1)) first--;
            while (last < walls.height() * WallRidges::kPieces && WallRidges::between_crowns(walls, column, last)) last++;
            const double middle = walls.x() + column * kTile;
            WallFill::Place place;
            place.left = middle - Walls::kCut;
            place.right = middle + Walls::kCut;
            place.top = walls.y() + WallRidges::line_of(first);
            place.bottom = walls.y() + WallRidges::line_of(last);
            place.first = column;
            place.first_row = first / WallRidges::kPieces;
            place.meets_left = place.meets_right = true;
            if (place.bottom - place.top > 3 * kTile) close_in_rock(site, place, model);
            row = (last - 1) / WallRidges::kPieces;
        }
    }
}

}  // namespace beyond
