// Houses, trees and furniture of the HD-2D view (view/sheet.h, view/props.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/props.h"
#include "view/relief.h"

using namespace beyond;

namespace {

constexpr int kSize = 24;                    // tiles of the room in both directions
constexpr double kLeft = 512, kTop = 256;    // of the room
constexpr double kEverything = 1e6;

using Quad = std::array<Corner, 4>;
using Shown = std::map<std::tuple<int, int, bool>, int>;  // column and row of a tile in the room, whether it is overhead, and how often

uint32_t kind(const Corner& corner) { return corner.colour >> 8 & 0xff; }
bool is_overhead(const Corner& corner) { return kind(corner) & 1; }
bool is_copy(const Corner& corner) { return kind(corner) & 2; }
uint32_t rise(const Corner& corner) { return corner.colour >> 16 & 0xff; }  // over the foot of what stands
bool is_near(double a, double b) { return std::fabs(a - b) < 0.001; }

// A small room to put scenery into.
class Room {
public:
    // Everything is on the upper floor, or only the rows before `upper`.
    explicit Room(int upper = kSize) : cells_(static_cast<size_t>(Props::kPlanes * kSize * kSize)) {
        for (int plane = 0; plane < Props::kPlanes; plane++) {
            for (int row = 0; row < upper; row++) {
                for (int column = 0; column < kSize; column++) at(plane, column, row).cover = true;
            }
        }
    }

    // A block of tiles. What stands reaches down to `foot`, the block's lower edge if it is not given.
    void stand(int plane, int column, int row, int width, int height, int foot = 0, int gap = 0) {
        fill(plane, column, row, width, height, [&](int down) {
            return Prop{Prop::kStand, static_cast<uint8_t>((foot ? foot : row + height) - row - down), static_cast<uint8_t>(gap)};
        });
    }
    void front(int plane, int column, int row, int width, int height) {
        fill(plane, column, row, width, height, [&](int down) { return Prop{Prop::kFront, static_cast<uint8_t>(height - down)}; });
    }
    void bars(int plane, int column, int row, int width, int height) {
        fill(plane, column, row, width, height, [&](int down) { return Prop{Prop::kBars, static_cast<uint8_t>(height - down)}; });
    }
    void top(int plane, int column, int row, int width, int height, Prop::Shape shape, uint8_t rows) {
        fill(plane, column, row, width, height, [&](int) { return Prop{shape, rows}; });
    }
    // A roof above a wall of two rows.
    void house(int column, int row, int width, int height) {
        top(Props::kOver, column, row, width, height, Prop::kRoof, 2);
        front(Props::kLower, column, row + height, width, 2);
    }

    Props build() const { return build_props(cells_, kSize, kSize, kLeft, kTop); }
    // The tiles that have scenery, and whether it is overhead.
    std::set<std::tuple<int, int, bool>> tiles() const {
        std::set<std::tuple<int, int, bool>> found;
        for (int plane = 0; plane < Props::kPlanes; plane++) {
            for (int row = 0; row < kSize; row++) {
                for (int column = 0; column < kSize; column++) {
                    if (cells_[index(plane, column, row)].prop.shape != Prop::kFlat) found.insert({column, row, plane == Props::kOver});
                }
            }
        }
        return found;
    }

private:
    static size_t index(int plane, int column, int row) { return static_cast<size_t>((plane * kSize + row) * kSize + column); }
    PropCell& at(int plane, int column, int row) { return cells_[index(plane, column, row)]; }
    template <typename Make>
    void fill(int plane, int column, int row, int width, int height, Make&& make) {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) at(plane, column + x, row + y).prop = make(y);
        }
    }

    std::vector<PropCell> cells_;
};

// The quads of a group between two rows of pixels in the room.
std::vector<Quad> quads(const Props& props, Props::Group group, double from = -kEverything, double to = kEverything) {
    const Props::Range range = props.between(group, kTop + from, kTop + to);
    std::vector<Quad> found(range.count);
    for (uint32_t i = 0; i < range.count; i++) std::copy_n(&props.corners[(range.first + i) * 4], 4, found[i].begin());
    return found;
}

std::vector<Quad> all_quads(const Props& props) {
    std::vector<Quad> found;
    for (const Props::Group group : {Props::kOnLower, Props::kReachingUp, Props::kOnUpper}) {
        const std::vector<Quad> some = quads(props, group);
        found.insert(found.end(), some.begin(), some.end());
    }
    return found;
}

std::pair<float, float> ends(const Quad& quad, float Corner::*number) {
    const auto [least, most] = std::minmax_element(quad.begin(), quad.end(), [&](const Corner& a, const Corner& b) { return a.*number < b.*number; });
    return {(*least).*number, (*most).*number};
}

// The tiles whose pictures are seen. The walls around the corners of a top stretch a single column of pixels.
Shown pictures(const std::vector<Quad>& some) {
    Shown shown;
    for (const Quad& quad : some) {
        const auto [left, right] = ends(quad, &Corner::u);
        const auto [top, bottom] = ends(quad, &Corner::v);
        if (right <= left) continue;
        shown[{static_cast<int>(std::lround((left - kLeft) / kTile)), static_cast<int>((top + 1 - kTop) / kTile), is_overhead(quad[0])}]++;
    }
    return shown;
}

std::set<int> rows_of(const Shown& shown) {
    std::set<int> rows;
    for (const auto& [tile, count] : shown) rows.insert(std::get<1>(tile));
    return rows;
}

uint32_t tile(int column, int row) { return static_cast<uint32_t>(row * Sheet::kColumns + column); }

// --- The sheet -------------------------------------------------------------------------------------------------------

void test_sheet() {
    const Sheet sheet;
    const auto expect = [&](int column, int row, Sheet::Use use, Prop::Shape shape, int rows, const char* what) {
        const Prop prop = sheet.prop(tile(column, row), use);
        check(prop.shape == shape && prop.rows == rows, std::string("the sheet knows ") + what);
    };
    expect(3, 78, Sheet::kOverhead, Prop::kRoof, 2, "the blue roof");
    expect(3, 82, Sheet::kWall, Prop::kFront, 2, "its wall");
    expect(3, 83, Sheet::kWall, Prop::kFront, 1, "the lower half of that");
    expect(94, 76, Sheet::kOverhead, Prop::kStand, 10, "a tree of the forest");
    expect(94, 85, Sheet::kWall, Prop::kStand, 1, "its foot");
    expect(82, 80, Sheet::kWall, Prop::kTop, 1, "a counter");
    expect(82, 80, Sheet::kFloor, Prop::kFlat, 0, "a carpet of the same tile");
    expect(136, 20, Sheet::kOverhead, Prop::kTop, 2, "a pillar");
    expect(138, 20, Sheet::kFloor, Prop::kFront, 2, "its front");
    expect(126, 29, Sheet::kWall, Prop::kFlat, 0, "a hole between things that stand");
    expect(34, 1, Sheet::kWall, Prop::kStep, 1, "the pedestal of a Kinstone");
    expect(34, 3, Sheet::kWall, Prop::kFront, 1, "its front");
    expect(30, 1, Sheet::kWall, Prop::kStand, 3, "the fountain beside it on the sheet");
    expect(57, 0, Sheet::kWall, Prop::kBars, 4, "the bars of a prison");
    expect(10, 40, Sheet::kWall, Prop::kFlat, 0, "a wall");
    check(Sheet::is_wall(tile(10, 40)) && !Sheet::is_wall(tile(3, 82)) && !Sheet::is_wall(0), "walls are something else than scenery");
    check(Sheet::is_doorway(tile(107, 41)) && !Sheet::is_doorway(tile(107, 45)), "and doorways are known");

    check(sheet.prop(tile(3, 82) | kTileMirrored, Sheet::kWall).shape == Prop::kFront, "a mirrored tile is the same");
    check(sheet.prop(tile(3, 82) | kTileFlipped, Sheet::kWall).shape == Prop::kFlat, "but not one on its head");
    check(sheet.prop(0x7ffff, Sheet::kWall).shape == Prop::kFlat, "and there is an end");
    check(sheet.prop(tile(64, 79), Sheet::kWall).gap == 0 && sheet.prop(tile(67, 79), Sheet::kWall).gap == 2, "some furniture stands higher in its tiles");

    const Prop crown = sheet.prop(tile(99, 78), Sheet::kOverhead), beside = sheet.prop(tile(38, 83), Sheet::kWall);
    check(crown.ball == Ball::kTree && crown.column == 6, "a crown is a ball");
    check(beside.ball == Ball::kBush && beside.column == 0, "and so is each of the bushes that lie side by side");
}

// --- Faces -----------------------------------------------------------------------------------------------------------

void test_every_tile() {
    Room room(12);
    room.house(8, 13, 7, 5);
    room.stand(Props::kLower, 18, 14, 4, 4);
    room.top(Props::kUpper, 6, 4, 8, 2, Prop::kTop, 1);
    room.front(Props::kUpper, 6, 6, 8, 1);
    const Shown shown = pictures(all_quads(room.build()));
    std::set<std::tuple<int, int, bool>> tiles;
    bool once = true;
    for (const auto& [where, count] : shown) {
        tiles.insert(where);
        // Close to the edge of the room there is a copy beyond it.
        once = once && count == (std::get<0>(where) >= kSize - 3 ? 2 : 1);
    }
    check(tiles == room.tiles(), "every tile of scenery is shown");
    check(once, "once");
}

void test_pictures_end() {
    Room room;
    room.stand(Props::kUpper, 4, 4, 4, 5);
    room.stand(Props::kUpper, 8, 6, 4, 4);  // another one right beside it
    room.top(Props::kOver, 14, 4, 6, 4, Prop::kRoof, 2);
    struct Picture {
        int left, top, right, bottom;
    };
    const Picture whole[] = {{4, 4, 8, 9}, {8, 6, 12, 10}, {14, 4, 20, 8}};
    bool right_there = true;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        const auto [left, right] = ends(quad, &Corner::u);
        const auto [top, bottom] = ends(quad, &Corner::v);
        if (left == right) continue;
        const int column = static_cast<int>(std::lround((left - kLeft) / kTile)), row = static_cast<int>(std::lround((top - kTop) / kTile));
        const Picture& picture = whole[column < 8 ? 0 : column < 14 ? 1 : 2];
        const auto is_at = [&](float value, double start, int place, bool end) {
            return std::fabs(std::fabs(value - start - place * kTile) - (end ? 0.13 : 0)) < 0.001;
        };
        right_there = right_there && is_at(left, kLeft, column, column == picture.left) && is_at(right, kLeft, column + 1, column + 1 == picture.right) &&
                      is_at(top, kTop, row, row == picture.top) && is_at(bottom, kTop, row + 1, row + 1 == picture.bottom);
    }
    check(right_there, "a picture ends a little before the pixels beside it");
}

void test_edges_of_the_room() {
    Room room;
    room.stand(Props::kUpper, 0, 4, 4, 4);
    room.stand(Props::kUpper, 12, kSize - 2, 4, 2, kSize + 2);
    float leftmost = 1e6f;
    uint32_t lowest = 255;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            if (corner.x < leftmost) {
                leftmost = corner.x;
                check(is_copy(corner) == (corner.x < kLeft), "what lies beyond the edge of the room is a copy");
            }
            if (corner.x >= kLeft + 12 * kTile) lowest = std::min(lowest, rise(corner));
        }
    }
    check(leftmost == kLeft - 3 * kTile, "which goes on for three tiles");
    check(lowest == kTile, "a tree that the lower edge cuts off goes on for one more row");
}

void test_house() {
    Room room(0);
    room.house(8, 4, 7, 6);
    const Props props = room.build();
    const std::vector<Quad> house = quads(props, Props::kOnLower);
    const float foot = kTop + 12 * kTile;
    const double eaves = kLowerFloor + 16 * kPropRise;
    std::set<long> wall;
    float lowest = 1e6f, highest = -1e6f, back = 1e6f, front = -1e6f;
    for (const Quad& quad : house) {
        for (const Corner& corner : quad) {
            if (is_overhead(corner)) {
                lowest = std::min(lowest, corner.z);
                highest = std::max(highest, corner.z);
                back = std::min(back, corner.y);
                front = std::max(front, corner.y);
            } else if (corner.y == foot && quad[0].x != quad[1].x) {
                wall.insert(std::lround(corner.z * 100));
            }
        }
    }
    check(wall == std::set<long>{std::lround(kLowerFloor * 100), std::lround((kLowerFloor + 8 * kPropRise) * 100), std::lround(eaves * 100)},
          "a wall stands on the ground");
    check(is_near(lowest, eaves) && highest > eaves + 8, "and carries a roof that slopes");
    check(back == kTop + 6 * kTile && front == foot, "above the ground that the house stands on");

    // Someone in the doorway.
    const double behind = 6 * kTile - 1, inside = 11 * kTile, before = 12 * kTile + 1;
    check(quads(props, Props::kOnLower, -kEverything, behind).empty(), "who is behind a house is drawn before it");
    bool walls = true, roofs = true;
    for (const auto& [where, count] : pictures(quads(props, Props::kOnLower, -kEverything, inside))) walls = walls && !std::get<2>(where);
    for (const auto& [where, count] : pictures(quads(props, Props::kOnLower, inside, before))) roofs = roofs && std::get<2>(where);
    check(walls && roofs, "who is in the doorway comes after the wall and before the roof");
    check(quads(props, Props::kOnLower, before).empty(), "and who is in front of it after both");
    check(props.walls.size() == 1 && props.walls[0].order == kTop + 6 * kTile && props.walls[0].foot == foot, "it is known where the wall really stands");
    check(props.walls.size() == 1 && props.walls[0].count == 2 * 7 + 2 * 6, "with its front and both sides");
}

void test_tree_beside_a_terrace() {
    Room room(10);
    room.stand(Props::kOver, 8, 8, 8, 5, 18);
    room.stand(Props::kLower, 8, 13, 8, 5);
    const Props props = room.build();
    const std::vector<Quad> reaching = quads(props, Props::kReachingUp);
    check(rows_of(pictures(reaching)) == std::set<int>{8, 9}, "a tree that stands below rises in front of the upper floor");
    bool low = true;
    for (const Quad& quad : reaching) low = low && ends(quad, &Corner::z) == std::pair<float, float>(kLowerFloor, kLowerFloor);
    check(low, "but it does not stand there");
    check(quads(props, Props::kOnUpper).empty(), "nor is it drawn there");
    check(rows_of(pictures(quads(props, Props::kOnLower))) == std::set<int>{10, 11, 12, 13, 14, 15, 16, 17}, "the rest of it is on the lower floor");
}

void test_places() {
    Room room;
    room.top(Props::kUpper, 4, 8, 8, 3, Prop::kTop, 1);
    room.front(Props::kUpper, 4, 11, 8, 1);
    room.stand(Props::kUpper, 16, 8, 4, 4);
    room.top(Props::kUpper, 4, 14, 4, 3, Prop::kStep, 1);
    room.front(Props::kUpper, 4, 17, 4, 1);
    const Props props = room.build();
    const auto find = [&](double x, double y, bool lower, Spot& spot) { return props.find_spot(kLeft + x, kTop + y, lower, spot); };
    Spot spot;
    check(find(6 * kTile, 9 * kTile + 3, false, spot) && is_near(spot.z, 8 * kPropRise), "goods lie on the counter");
    check(spot.y == kTop + 10 * kTile + 3 && spot.foot == kTop + 9 * kTile + 3 && spot.order == kTop + 12 * kTile, "at their place on it, and in front of it");
    check(!spot.step, "but Link does not get up there");
    check(!spot.wall && find(6 * kTile, 11 * kTile + 3, false, spot) && spot.wall, "and only its front is a wall");
    check(find(6 * kTile, 15 * kTile, false, spot) && spot.step && is_near(spot.z, 8 * kPropRise), "as he does on a pedestal");
    const double end = kTop + 12 * kTile;
    check(find(17 * kTile, 9 * kTile, false, spot) && spot.y == end && spot.z == 0 && spot.foot == end && spot.order == end,
          "on what stands they share its foot");
    check(!find(14 * kTile, 9 * kTile, false, spot), "on the floor there is nothing special");
    check(!find(6 * kTile, 9 * kTile, true, spot), "nor on the other floor");
    check(!find(-5, 9 * kTile, false, spot) && !find(6 * kTile, kSize * kTile + 5, false, spot), "nor outside of the room");
}

void test_gap() {
    Room room;
    room.stand(Props::kUpper, 4, 6, 3, 4, 0, 2);
    const Props props = room.build();
    std::set<uint32_t> rises;
    const double foot = kTop + 10 * kTile - 2;
    bool there = true, whole = true;
    for (const Quad& quad : quads(props, Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            rises.insert(rise(corner));
            there = there && corner.y == foot;
            if (rise(corner) == 0) whole = whole && std::fabs(corner.v - foot) < 0.2;
        }
    }
    check(there, "furniture stands where its picture ends");
    check(rises == std::set<uint32_t>{30, 22, 14, 6, 0} && whole, "and nothing of it is below its foot");
    Spot spot;
    check(props.find_spot(kLeft + 5 * kTile, kTop + 8 * kTile, false, spot) && spot.y == foot && spot.foot == foot, "what lies on it shares that");
}

void test_bars() {
    Room room;
    room.bars(Props::kUpper, 4, 6, 3, 4);
    std::set<uint32_t> rises;
    bool there = true;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            rises.insert(rise(corner));
            there = there && corner.y == kTop + 10 * kTile;
        }
    }
    check(there && rises == std::set<uint32_t>{27, 20, 13, 7, 0}, "bars stand like furniture, only lower");
}

void test_rows() {
    Room room;
    room.house(2, 1, 7, 6);
    room.stand(Props::kUpper, 12, 3, 4, 10);
    room.top(Props::kUpper, 18, 12, 5, 6, Prop::kTop, 1);
    room.front(Props::kUpper, 18, 18, 5, 1);
    const Props props = room.build();
    size_t sum = 0;
    for (const Props::Group group : {Props::kOnLower, Props::kReachingUp, Props::kOnUpper}) {
        const size_t whole = quads(props, group).size();
        size_t pieces = 0;
        for (int from = -20; from < 400; from += 5) pieces += quads(props, group, from, from + 5).size();
        check(pieces == whole, "rows split the scenery without gaps");
        sum += whole;
    }
    check(sum * 4 == props.corners.size(), "and nothing is outside of all groups");
}

void test_middle() {
    Room room;
    room.stand(Props::kUpper, 4, 4, 4, 5);
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            const double beside = static_cast<int>(corner.colour >> 24) - 128, middle = kLeft + 6 * kTile;
            check(is_near(corner.x, middle + beside), "every corner knows the middle of what stands");
        }
    }
}

}  // namespace

int main() {
    test_sheet();
    test_every_tile();
    test_pictures_end();
    test_edges_of_the_room();
    test_house();
    test_tree_beside_a_terrace();
    test_places();
    test_gap();
    test_bars();
    test_rows();
    test_middle();
    return result();
}
