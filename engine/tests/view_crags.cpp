// Rock that nobody has hewn (view/crags.h): its boulders lie in the rows of the drawing, cover the wall and nothing else, stand on the floor,
// and are always the same. And the band of them along the upper edges of a cliff (view/crests.h).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/crags.h"
#include "view/crests.h"
#include "view/prop_builder.h"
#include "view/wall_courses.h"
#include "view/walls.h"

using namespace beyond;

namespace {

using Wall = Crag::Wall;
using Lump = Crag::Lump;

// Large ones above, small ones below
constexpr Crag::Row kRows[] = {{13.5, 16, 0.8, 3.6, 1, 4}, {9.5, 8.6, 0.66, 2.8, 1.4, 4}, {8, 8, 0.6, 2.6, 1, 4, true}, {8.5, 8, 0.5, 2, 0.6, 2.8}, {8.5, 8, 0.4, 1.6, 0, 1.6, true}};
constexpr Crag::Pattern kPattern{kRows, 5};

struct Example {
    std::string name;
    Wall wall;
};

std::vector<Example> examples() {
    std::vector<Example> all;
    for (const double tall : {12.0, 34.0, 58.0}) {
        for (const Crag::Side side : {Crag::kFlat, Crag::kInner, Crag::kOuter}) {
            Wall wall;
            wall.tall = tall;
            wall.top = tall > 20 ? 14 : 0;
            wall.sideways = tall > 20 ? 1 : 0.38;
            wall.pattern = &kPattern;
            wall.all = tall;
            wall.first = {100, side == Crag::kInner ? -0.2 : side == Crag::kOuter ? 0.2 : 0, side};
            wall.last = {260, side == Crag::kInner ? 0.2 : side == Crag::kOuter ? -0.2 : 0, side};
            wall.seed = static_cast<int>(tall) * 4 + side;
            all.push_back({"a wall " + std::to_string(static_cast<int>(tall)) + " high with ends of kind " + std::to_string(side), wall});
        }
    }
    return all;
}

// Of a face as one looks straight at the wall. It is less than 0 if one looks at its back.
double area_of(const Lump& lump, const Crag::Face& face) {
    double area = 0;
    for (int i = 0; i < face.count; i++) {
        const Crag::Point &a = lump.points[static_cast<size_t>(face.first + i)], &b = lump.points[static_cast<size_t>(face.first + (i + 1) % face.count)];
        area += (a.along * b.up - b.along * a.up) / 2;
    }
    return area;
}

void test_cover() {
    constexpr double kHigher = 3;  // what ends below something goes on a little behind it
    for (const Example& example : examples()) {
        const Wall& wall = example.wall;
        const double high = wall.tall + (wall.top > 0 ? 0 : kHigher), wide = wall.last.at - wall.first.at;
        int rows = 0;
        const double expected = high * (wide + (wall.last.moves - wall.first.moves) * high / 2);
        double sum = 0, least = 0, out = 0, deep = 0, gap = 0, highest = 0;
        for (const Lump& lump : Crag::build(wall, 0, 400)) {
            rows = std::max(rows, (lump.number & 7) + 1);
            for (const Crag::Face& face : lump.faces) {
                const double area = area_of(lump, face);
                if (!face.is_edge) sum += area, least = std::min(least, area);
            }
            for (const Crag::Point& point : lump.points) {
                out = std::max(out, point.out);
                deep = std::min(deep, point.out);
                highest = std::max(highest, point.up + point.raised);
                if (point.up < 1e-6 && wall.sideways == 1) gap = std::min(gap, point.out);
            }
        }
        // An outer corner stands out a little to the side.
        check(std::fabs(sum - expected) < 0.02 * expected, example.name + " is covered once: " + std::to_string(sum) + " of " + std::to_string(expected));
        check(least > -1.5, example.name + " shows no back of a stone: " + std::to_string(least));
        check(out < 4.2 && deep >= -wall.top - 5, example.name + " reaches from " + std::to_string(deep) + " to " + std::to_string(out));
        check(gap > -1e-6, example.name + " stands on the floor");
        check(highest < high + 2.5, example.name + " ends at " + std::to_string(highest));
        check_same(rows, wall.tall > 50 ? 5 : wall.tall > 30 ? 3 : 1, "rows of boulders in " + example.name);
    }
}

bool are_same(const Lump& a, const Lump& b) {
    const auto is_same = [](const Crag::Point& one, const Crag::Point& other) {
        return one.along == other.along && one.up == other.up && one.out == other.out && one.raised == other.raised && one.joint == other.joint;
    };
    return a.along == b.along && a.up == b.up && a.faces.size() == b.faces.size() && std::equal(a.points.begin(), a.points.end(), b.points.begin(), b.points.end(), is_same);
}

// Every tile of a wall adds its own part.
void test_parts() {
    for (const Example& example : examples()) {
        const std::vector<Lump> all = Crag::build(example.wall, 0, 400);
        size_t found = 0;
        bool same = true;
        for (double from = 64; from < 296; from += 24) {
            for (const Lump& lump : Crag::build(example.wall, from, from + 24)) {
                const auto whole = std::find_if(all.begin(), all.end(), [&](const Lump& one) { return one.number == lump.number; });
                same = same && whole != all.end() && are_same(*whole, lump);
                found++;
            }
        }
        check(same && found >= all.size(), example.name + " is the same in parts");
    }
}

// The two halves of a tall wall are built one after the other, and are one rock.
void test_halves() {
    Wall wall = examples()[6].wall, upper = wall;
    upper.begins = upper.tall = wall.all / 2;
    for (Crag::End* const end : {&upper.first, &upper.last}) end->at += end->moves * upper.begins;
    const std::vector<Lump> whole = Crag::build(wall, 0, 400), half = Crag::build(upper, 0, 400);
    const auto find_first = [](const std::vector<Lump>& lumps) { return std::find_if(lumps.begin(), lumps.end(), [](const Lump& one) { return (one.number & 7) == 0; }); };
    const auto one = find_first(whole), other = find_first(half);
    check(one != whole.end() && other != half.end() && one->number == other->number && std::fabs(one->up - other->up - upper.begins) < 1e-6 && std::fabs(one->along - other->along) < 1e-6,
          "the upper half of a wall has the boulders of the whole one");
}

// Two walls beside each other must not look alike. Those above are the largest, as in the drawing.
void test_sizes() {
    Wall wall = examples()[6].wall;
    const std::vector<Lump> first = Crag::build(wall, 0, 400);
    wall.seed++;
    const std::vector<Lump> second = Crag::build(wall, 0, 400);
    size_t same = 0;
    for (size_t i = 0; i < std::min(first.size(), second.size()); i++) same += are_same(first[i], second[i]);
    check(first.size() > 60 && same == 0, std::to_string(first.size()) + " boulders, " + std::to_string(same) + " of them again in the next wall");
    double sum[5] = {}, least = 1000, most = 0;
    int count[5] = {};
    for (const Lump& lump : first) {
        double area = 0;
        for (const Crag::Face& face : lump.faces) area += face.is_edge ? 0 : area_of(lump, face);
        const int row = lump.number & 7;
        sum[row] += area;
        count[row]++;
        if (row != 2 || lump.along < 116 || lump.along > 244) continue;  // not the rest of one at the wall's end
        least = std::min(least, area);
        most = std::max(most, area);
    }
    check(sum[0] / count[0] > 1.7 * sum[1] / count[1] && sum[0] / count[0] > 2 * sum[4] / count[4], "those above are the largest: " + std::to_string(sum[0] / count[0]) + ", then " + std::to_string(sum[1] / count[1]) + " and " + std::to_string(sum[4] / count[4]));
    check(most > least * 1.4, "and no two of a row are the same: " + std::to_string(least) + " to " + std::to_string(most));
}

// An eye below the edge must see the same outline filled from the other side.
void test_undersides() {
    Wall wall = examples().front().wall;
    wall.lies = wall.closed = true;
    wall.sideways = 0;
    const auto stones = Crag::build(wall, 0, 400);
    bool solid = !stones.empty();
    for (const Lump& lump : stones) {
        double above = 0, below = 0;
        for (const Crag::Face& face : lump.faces) {
            const double area = area_of(lump, face);
            if (lump.points[static_cast<size_t>(face.first)].raised < 0) below -= area;
            else above += area;
        }
        solid = solid && above > 0 && std::fabs(above - below) < 1e-5;
    }
    check(solid, "each boulder has an underside as broad as its top");
}

// A hill in a room, seen as growth.h does: its upper edges, and the middle of every tile between them
constexpr double kHigh = 34, kSteep = 0.674;  // how far something moves up in the picture for every pixel of its height
constexpr int kLeft = 14, kTop = 12, kRight = 44, kBottom = 34;
std::vector<GrassEdge> hill() {
    std::vector<GrassEdge> edges;
    for (int row = kTop; row < kBottom; row++) {
        for (int column = kLeft; column < kRight; column++) {
            const double left = column * kTile, right = left + kTile, top = row * kTile, bottom = top + kTile;
            const bool north = row == kTop, south = row == kBottom - 1, west = column == kLeft, east = column == kRight - 1;
            if (north) edges.push_back({left, top, right, top, kHigh, 0, true});
            if (south) edges.push_back({left, bottom, right, bottom, kHigh});
            if (west) edges.push_back({left, top, left, bottom, kHigh, -1});
            if (east) edges.push_back({right, top, right, bottom, kHigh, 1});
            if (!north && !south && !west && !east) edges.push_back({left + 4, top + 4, left + 4, top + 4, kHigh});
        }
    }
    return edges;
}

// Boulders lie along the edges on all sides, hide nothing that the cliff does not hide, and nothing grows below them.
void test_band() {
    std::vector<GrassEdge> edges = hill(), others = edges;
    const size_t before = edges.size();
    const Rectangle room{0, 0, 512, 384};
    const Crest crest(edges, room), other(others, room);
    Relief relief, again;
    crest.add_to(relief);
    other.add_to(again);
    check(!relief.corners.empty() && relief.corners.size() < 24000 && relief.corners.size() == again.corners.size(), "a band of boulders has " + std::to_string(relief.corners.size()) + " corners");
    bool same = true, in_order = true, known = true;
    double area = 0, highest = 0, least = 1e9, beside = 1e9, behind = 1e9;
    uint32_t next = 0;
    float from = -1e9f;
    for (const Relief::Part& part : relief.parts) {
        in_order = in_order && part.pass == Relief::kRoof && part.layer == Relief::kSteep && part.first == next && part.top >= from;
        next = part.first + part.count;
        from = part.top;
        for (size_t i = part.first * size_t{4}; i < next * size_t{4}; i++) {
            const Corner& corner = relief.corners[i];
            const auto turn = [&](size_t step) {  // twice the area of a triangle, as one sees it from above
                const Corner &one = relief.corners[i + step], &following = relief.corners[i + step + 1];
                return std::fabs((one.x - corner.x) * (following.y - corner.y) - (following.x - corner.x) * (one.y - corner.y));
            };
            if (i % 4 == 0) area += static_cast<double>(turn(1) + turn(2)) / 2;
            same = same && corner.x == again.corners[i].x && corner.y == again.corners[i].y && corner.colour == again.corners[i].colour;
            in_order = in_order && corner.y >= part.top && corner.y <= part.bottom;
            const double tone = corner.u - WallCourses::kPlain - WallCourses::kRoof;
            known = known && tone > 0 && tone < kTones && tone - std::floor(tone) < 0.6 && std::fmod(corner.v, Relief::kMatter) < 1;
            highest = std::max(highest, corner.z - kHigh);
            least = std::min(least, static_cast<double>(corner.z) - kHigh);
            beside = std::min({beside, corner.x - kLeft * 8.0, kRight * 8.0 - corner.x, kBottom * 8.0 - corner.y});
            behind = std::min(behind, corner.y - kSteep * (corner.z - kHigh) - kTop * 8.0);
        }
    }
    check(same, "it is the same every time");
    check(in_order && next == relief.corners.size() / 4, "its parts follow each other from the north to the south, and know where they end");
    check(known, "each has a tone of the rock, and knows how far its joints are");
    check(least > -1e-6 && highest > 3 && highest < 9, "it lies on the turf and is " + std::to_string(highest) + " high");
    check(beside > -1.5, "it reaches " + std::to_string(-beside) + " over the edge");
    check(behind > -3, "and hides no more than " + std::to_string(-behind) + " rows behind it");
    const double whole = 21.0 * 2 * (kBottom - kTop) * kTile + (21.0 + 11.0) * (kRight - kLeft) * kTile;
    check(std::fabs(area) > 0.55 * whole && std::fabs(area) < whole, "it covers " + std::to_string(std::fabs(area) / whole) + " of its ground");
    size_t bare = 0;
    double closest = 1e9;
    for (const GrassEdge& edge : edges) {
        check(edge.rocky == (edge.x0 != edge.x1 || edge.y0 != edge.y1), "an edge knows that boulders lie on it");
        if (edge.rocky) continue;
        bare++;
        for (const Corner& corner : relief.corners) closest = std::min(closest, std::hypot(corner.x - edge.x0, corner.y - edge.y0));
    }
    check(edges.size() < before && bare > 300 && closest > 0.8, std::to_string(bare) + " tiles of turf are left, the nearest " + std::to_string(closest) + " beside a boulder");
}

void test_snow() {
    CellGrid grid;
    grid.width = 64, grid.height = 48;
    grid.cells.resize(64 * 48, kCellInner);
    for (int row = kTop; row < kBottom; row++) {
        for (int column = kLeft; column < kRight; column++) grid.cell(column, row) |= kCellWall;
    }
    for (const bool around : {false, true}) {
        AllAround::set(around);
        const Walls walls(grid, grid, false, true, nullptr);
        auto edges = hill();
        const Crest crest(edges, {0, 0, 512, 384});
        for (const bool fine : {false, true}) {
            Props props;
            props.width = grid.width, props.height = grid.height;
            props.snows = true;
            PropBuilder builder(props, fine);
            crest.add_snow(builder, fine, walls);
            builder.finish();
            double lowest = 1e6, highest = -1e6;
            bool north = false, south = false, east = false, west = false;
            for (const Corner& corner : props.corners) {
                lowest = std::min(lowest, static_cast<double>(corner.z));
                highest = std::max(highest, static_cast<double>(corner.z));
                if (corner.z < kHigh + 1) continue;
                north = north || corner.y < kTop * kTile + 5;
                south = south || corner.y > kBottom * kTile - 5;
                west = west || corner.x < kLeft * kTile + 5;
                east = east || corner.x > kRight * kTile - 5;
            }
            check(north && south && east && west, "snow settles along all four edges of the cliff");
            check(lowest < kHigh && lowest > kHigh - 2.1 && highest > kHigh + 4 && highest < kHigh + 11, "it meets the turf and rises over the boulders");
        }
        AllAround::set(false);
    }
}

// A cliff that goes on in the next room. Its boulders are whole where the model of either room ends.
void test_ends() {
    constexpr int kRows = 24, kReaches = kRim * kTile;
    const Rectangle room{0, 0, 256, kRows * kTile};
    std::vector<GrassEdge> edges;
    for (int row = -kRim; row < kRows + kRim; row++) edges.push_back({100, row * double{kTile}, 100, (row + 1) * double{kTile}, kHigh, 1});
    Relief relief;
    Crest(edges, room).add_to(relief);
    int cut = 0, between = 0;
    for (size_t i = 0; i < relief.corners.size(); i += 4) {
        float top = 1e9f, bottom = -1e9f;
        for (size_t k = 0; k < 4; k++) top = std::min(top, relief.corners[i + k].y), bottom = std::max(bottom, relief.corners[i + k].y);
        for (const int end : {-kReaches, kReaches, kRows * kTile - kReaches, kRows * kTile + kReaches}) cut += top <= static_cast<float>(end) && bottom >= static_cast<float>(end);
        between += top > kReaches && bottom < kRows * kTile - kReaches;
    }
    check(cut == 0 && between > 100, "where a room ends no boulder is cut in half: " + std::to_string(cut) + ", and " + std::to_string(between) + " faces lie between those places");
}

}  // namespace

int main() {
    test_band();
    test_snow();
    test_ends();
    test_cover();
    test_parts();
    test_halves();
    test_sizes();
    test_undersides();
    return result();
}
