// Houses, trees and furniture of the HD-2D view (view/sheet.h, view/props.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "draw/tiles.h"
#include "system_checks.h"
#include "tests/model_pack.h"
#include "view/all_around.h"
#include "view/cells.h"
#include "view/forms.h"
#include "view/modeller.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/rails.h"
#include "view/village_models.h"
#include "view/wood_grain.h"

using namespace beyond;

namespace {

constexpr int kSize = 24;                    // tiles of the room in both directions
constexpr double kLeft = 512, kTop = 256;    // of the room
constexpr double kEverything = 1e6;

using Quad = std::array<Corner, 4>;
using Place = std::tuple<int, int, bool>;    // column and row of a tile in the room, and whether it is overhead

bool is_overhead(const Corner& corner) { return corner.u >= Props::kOverhead / 2; }
double picture_x(const Corner& corner) { return corner.u - (is_overhead(corner) ? Props::kOverhead : 0); }
int across(const Corner& corner) { return static_cast<int>(corner.colour & 0xff) - 128; }  // the way it faces
int down(const Corner& corner) { return static_cast<int>(corner.colour >> 8 & 0xff) - 128; }
uint32_t rise(const Corner& corner) { return corner.colour >> 16 & 0xff; }  // over the foot of what stands like a card
uint32_t made_of(const Corner& corner) { return corner.colour >> 24; }
bool is_near(double a, double b, double far = 0.02) { return std::fabs(a - b) < far; }

Prop make(Prop::Shape shape, int rows = 0, int gap = 0, int across = 0) {
    Prop prop;
    prop.shape = shape;
    prop.rows = static_cast<uint8_t>(rows);
    prop.gap = static_cast<uint8_t>(gap);
    prop.across = static_cast<uint8_t>(across);
    return prop;
}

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

    PropCell& at(int plane, int column, int row) { return cells_[static_cast<size_t>((plane * kSize + row) * kSize + column)]; }
    // A block of tiles. What stands reaches down to `foot`, the block's lower edge if it is not given.
    void stand(int plane, int column, int row, int width, int height, int foot = 0, int gap = 0) {
        fill(plane, column, row, width, height, [&](int, int y) { return make(Prop::kStand, (foot ? foot : row + height) - row - y, gap); });
    }
    void front(int plane, int column, int row, int width, int height) {
        fill(plane, column, row, width, height, [&](int, int y) { return make(Prop::kFront, height - y); });
    }
    void all(int plane, int column, int row, int width, int height, const Prop& prop) {
        fill(plane, column, row, width, height, [&](int, int) { return prop; });
    }
    // A roof above a wall of two rows.
    void house(int column, int row, int width, int height) {
        all(Props::kOver, column, row, width, height, make(Prop::kRoof, 2));
        front(Props::kLower, column, row + height, width, 2);
    }
    // One that has a body of its own, as its tiles say (view/houses.h): a blue roof over plaster
    void built_house(int column, int row, int width, int height) {
        house(column, row, width, height);
        for (int y = 0; y < height + 2; y++) {
            for (int x = 0; x < width; x++) at(y < height ? Props::kOver : Props::kLower, column + x, row + y).tile = static_cast<uint16_t>((76 + y) * Sheet::kColumns + std::min(x, 6));
        }
    }
    // What the sheet has there.
    void copy(const Sheet& sheet, int plane, int column, int row, int width, int height, int from_column, int from_row) {
        fill(plane, column, row, width, height, [&](int x, int y) {
            return sheet.prop(static_cast<uint32_t>((from_row + y) * Sheet::kColumns + from_column + x), plane == Props::kOver ? Sheet::kOverhead : Sheet::kWall);
        });
    }

    Props build() const { return build_props(cells_, kSize, kSize, kLeft, kTop); }
    std::set<Place> tiles() const {
        std::set<Place> found;
        for (size_t i = 0; i < cells_.size(); i++) {
            const int at = static_cast<int>(i) % (kSize * kSize), plane = static_cast<int>(i) / (kSize * kSize);
            if (cells_[i].prop.shape != Prop::kFlat) found.insert({at % kSize, at / kSize, plane == Props::kOver});
        }
        return found;
    }

private:
    template <typename Make>
    void fill(int plane, int column, int row, int width, int height, Make&& prop_at) {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) at(plane, column + x, row + y).prop = prop_at(x, y);
        }
    }

    std::vector<PropCell> cells_;
};

// The quads of a group between two rows of pixels in the room.
std::vector<Quad> quads(const Props& props, Props::Group group, double from = -kEverything, double to = kEverything, Props::Kind kind = Props::kBodies) {
    const Props::Range range = props.between(group, kTop + from, kTop + to, kind);
    std::vector<Quad> found(range.count);
    // Only with its colours, and not with what wood says about its fibres (view/wood_grain.h)
    for (uint32_t i = 0; i < range.count; i++) std::transform(&props.corners[(range.first + i) * 4], &props.corners[(range.first + i) * 4] + 4, found[i].begin(), WoodGrain::without);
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

// How often each tile's picture is seen. The walls around the corners of a top stretch a single column of pixels.
std::map<Place, int> pictures(const std::vector<Quad>& some) {
    std::map<Place, int> shown;
    for (const Quad& quad : some) {
        const auto [left, right] = ends(quad, &Corner::u);
        const auto [top, bottom] = ends(quad, &Corner::v);
        const double from = left - (is_overhead(quad[0]) ? Props::kOverhead : 0);
        if (right - left > 1) shown[{static_cast<int>(std::lround((from - kLeft) / kTile)), static_cast<int>((top + 1 - kTop) / kTile), is_overhead(quad[0])}]++;
    }
    return shown;
}

std::set<int> rows_of(const std::map<Place, int>& shown) {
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
    expect(136, 20, Sheet::kOverhead, Prop::kStand, 4, "a pillar");
    expect(138, 20, Sheet::kFloor, Prop::kStand, 2, "its front");
    expect(126, 29, Sheet::kWall, Prop::kFlat, 0, "a hole between things that stand");
    expect(1, 0, Sheet::kWall, Prop::kStand, 2, "a block");
    expect(57, 0, Sheet::kWall, Prop::kBars, 4, "the bars of a prison");
    expect(10, 40, Sheet::kWall, Prop::kFlat, 0, "a wall");
    expect(42, 78, Sheet::kWall, Prop::kFront, 1, "the front of a hedge that stands around something");
    expect(90, 88, Sheet::kWall, Prop::kTop, 3, "the top of the castle's outer wall");
    expect(92, 86, Sheet::kWall, Prop::kSlope, 3, "its side");
    expect(134, 95, Sheet::kWall, Prop::kLog, 1, "a log of a bridge");
    expect(131, 98, Sheet::kWall, Prop::kLog, 2, "one that lies across the way");
    expect(113, 4, Sheet::kWall, Prop::kLow, 1, "a rail");
    expect(111, 4, Sheet::kFloor, Prop::kStep, 0, "a step before a platform");
    expect(114, 7, Sheet::kWall, Prop::kLow, 3, "a pillar of a low wall");
    expect(115, 9, Sheet::kWall, Prop::kLow, 1, "the foot of its front");
    expect(50, 6, Sheet::kWall, Prop::kStairs, 1, "a stair");
    expect(119, 80, Sheet::kWall, Prop::kSmall, 1, "crystals");
    check(Sheet::is_wall(tile(10, 40)) && !Sheet::is_wall(tile(3, 82)) && !Sheet::is_wall(0), "walls are something else than scenery");
    check(Sheet::is_doorway(tile(107, 41)) && !Sheet::is_doorway(tile(107, 45)), "and doorways are known");
    check(Sheet::is_rampart(tile(90, 90)) && Sheet::liquid(tile(93, 87)) == Liquid::kBlue, "so is the castle's wall with its moat");
    check(Sheet::liquid(tile(87, 1)) == Liquid::kBlue && Sheet::liquid(tile(93, 1)) == Liquid::kGreen && Sheet::liquid(tile(99, 1)) == Liquid::kRed,
          "and what flows");
    check(sheet.matter(tile(3, 78)) == Matter::kRoof && sheet.matter(tile(57, 0)) == Matter::kIron && sheet.matter(0) == Matter::kNone, "and what things are made of");

    check(sheet.prop(tile(3, 82) | kTileMirrored, Sheet::kWall).shape == Prop::kFront, "a mirrored tile is the same");
    check(sheet.prop(tile(3, 82) | kTileFlipped, Sheet::kWall).shape == Prop::kFlat, "but not one on its head");
    check(sheet.prop(0x7ffff, Sheet::kWall).shape == Prop::kFlat && sheet.matter(0x7ffff) == Matter::kNone, "and there is an end");
    check(sheet.prop(tile(64, 79), Sheet::kWall).gap == 0 && sheet.prop(tile(67, 79), Sheet::kWall).gap == 2, "some furniture stands higher in its tiles");
    check(sheet.prop(tile(99, 78), Sheet::kOverhead).across == 7 && sheet.prop(tile(38, 83), Sheet::kWall).across == 9, "crowns are round");
    bool edges = true;
    for (int at = 0; at < Sheet::kColumns * Sheet::kRows; at++) {
        const int column = at % Sheet::kColumns, row = at / Sheet::kColumns;
        edges = edges && Sheet::is_lava_edge(static_cast<uint32_t>(at)) == (column >= 118 && column < 126 && row >= 94);
    }
    check(edges && !Sheet::is_lava_edge(Sheet::kFullTile), "only the edges of lava are left out");
    bool shadows = true;
    for (int at = 0; at < Sheet::kColumns * Sheet::kRows; at++) {
        const int column = at % Sheet::kColumns, row = at / Sheet::kColumns;
        const bool below_stone = column == 35 && (row == 79 || row == 80), below_wood = row == 81 && column >= 35 && column <= 37;
        shadows = shadows && Sheet::is_gate_shadow(static_cast<uint32_t>(at)) == (below_stone || below_wood);
    }
    check(shadows, "and the shadows of the gates");
}

// --- Whole pieces ----------------------------------------------------------------------------------------------------

void test_pieces() {
    const Sheet sheet;
    bool inside = true, whole = true, feet = true, spots = true;
    int found = 0, steps = 0;
    for (const Piece& piece : kPieceTable) {
        // What has a body of its own has a test of its own, too (view_houses.cpp).
        if (piece.below || !piece.width || find_village_body(piece.left, piece.top)) continue;
        constexpr int kColumn = 8, kRow = 6;
        Room room;
        for (int at = 0; at < piece.width * piece.height; at++) {
            Prop prop = sheet.prop(static_cast<uint32_t>(piece.tile(at)), Sheet::kWall);
            if (!prop.piece) prop = sheet.prop(static_cast<uint32_t>(piece.tile(at)), Sheet::kFloor);
            room.at(Props::kUpper, kColumn + at % piece.width, kRow + at / piece.width).prop = prop;
        }
        const Props props = room.build();
        const double left = kLeft + kColumn * kTile, top = kTop + kRow * kTile, foot = top + piece.height * kTile;
        // Trees and bushes grow, as many quads (plants.h).
        const std::vector<Quad> shown = quads(props, Props::kOnUpper);
        const bool grows = !quads(props, Props::kOnUpper, -kEverything, kEverything, Props::kPlants).empty();
        if (shown.empty() && !grows) {
            whole = false;
            continue;
        }
        found++;
        steps += piece.step;
        whole = whole && props.cell(Props::kUpper, kColumn, kRow).whole;
        for (const Quad& quad : shown) {
            for (const Corner& corner : quad) {
                const double down = corner.v - (corner.v >= Modeller::kPlain ? Modeller::kPlain : 0);
                const bool own = corner.u >= Props::kOnCanvas || (corner.u >= left && corner.u <= left + piece.width * kTile && down >= top && down <= foot);
                inside = inside && own && corner.z >= 0;
            }
        }
        feet = feet && !quads(props, Props::kFeetUpper).empty();
        Spot spot;
        const Solid& body = piece.parts[0];
        if (grows || !props.find_spot(left + (body.left + body.right) / 2.0, top + (body.top + body.front) / 2.0, false, spot)) continue;
        const double least = piece.shape == ThingShape::kPlate || piece.shape == ThingShape::kGlobeStand ? 1.5 : 3;
        spots = spots && spot.step == piece.step && (body.is_card() ? spot.z == 0 : spot.z > least) && spot.order >= spot.foot;
    }
    check(whole && found > 45, "whole pieces of furniture are built at once");
    check(inside, "each of them shows only its own picture");
    check(feet, "and touches the floor");
    check(spots && steps == 4, "what lies on one is as high as its top, and one walks over plates, stands and two of the others");
}

// A room has its furniture either way round. The other one is built as if one saw it in a mirror, with its picture.
void test_mirrored_pieces() {
    const Sheet sheet;
    constexpr int kColumn = 8, kRow = 6;
    bool same = true, spots = true;
    int found = 0;
    for (const Piece& piece : kPieceTable) {
        if (!piece.is_furniture()) continue;
        Room rooms[2];
        for (int at = 0; at < piece.width * piece.height; at++) {
            const int across = at % piece.width, row = kRow + at / piece.width;
            const uint32_t shown = static_cast<uint32_t>(piece.tile(at));
            rooms[0].at(Props::kUpper, kColumn + across, row).prop = sheet.prop(shown, Sheet::kWall);
            rooms[1].at(Props::kUpper, kColumn + piece.width - 1 - across, row).prop = sheet.prop(shown | kTileMirrored, Sheet::kWall);
        }
        const Props props[2] = {rooms[0].build(), rooms[1].build()};
        const double middle = kLeft + (kColumn + piece.width / 2.0) * kTile;
        using Seen = std::array<long, 5>;
        std::vector<Seen> seen[2];
        for (const int turned : {0, 1}) {
            const auto across = [&](float at) { return std::lround((turned ? 2 * middle - static_cast<double>(at) : static_cast<double>(at)) * 100); };
            const auto as_it_is = [](float at) { return std::lround(static_cast<double>(at) * 100); };
            const auto shown = [&](float u) { return u < Props::kOnCanvas ? across(u) : as_it_is(u); };
            for (const Quad& quad : quads(props[turned], Props::kOnUpper)) {
                for (const Corner& corner : quad) seen[turned].push_back({across(corner.x), as_it_is(corner.y), as_it_is(corner.z), shown(corner.u), as_it_is(corner.v)});
            }
            std::sort(seen[turned].begin(), seen[turned].end());
        }
        // A bush among them grows instead.
        found += !seen[0].empty();
        same = same && seen[0] == seen[1];
        for (int at = 0; at < piece.width * piece.height; at++) {
            const double aside = (at % piece.width + 0.5 - piece.width / 2.0) * kTile, down = kTop + (kRow + at / piece.width + 0.5) * kTile;
            Spot spot, other;
            const bool there = props[0].find_spot(middle + aside, down, false, spot);
            spots = spots && there == props[1].find_spot(middle - aside, down, false, other) && spot.z == other.z && spot.order == other.order;
        }
    }
    check(same && found >= 40, "furniture that a room has the other way round has the same body");
    check(spots, "and what lies on it is as high");
}

// Blocks are tiles, but one of them can be pushed and is a thing. Nobody shall see which.
void test_blocks() {
    const Sheet sheet;
    const Piece& block = kPieceTable[sheet.prop(tile(1, 0), Sheet::kWall).piece - 1];
    const Form* const pushed = std::find_if(std::begin(kFormTable), std::end(kFormTable), [](const Form& form) { return std::string(form.object) == "oPushBlock"; });
    check(pushed != std::end(kFormTable) && pushed->shape == block.shape && block.shape != ThingShape::kNone, "a block looks like one that can be pushed");
    check(pushed->width == block.width * kTile && pushed->rows() == block.height * kTile, "and stands at the same place of its picture");

    constexpr int kColumn = 4, kRow = 6;
    Room room(20);
    for (int at = 0; at < 4; at++) room.at(Props::kUpper, kColumn + at % 2, kRow + at / 2).prop = sheet.prop(tile(1 + at % 2, at / 2), Sheet::kWall);
    const Props props = room.build();
    const auto stands_at = [&](double left, double foot) { return props.has_shape(block.shape, kLeft + left * kTile, kTop + foot * kTile, false); };
    check(stands_at(kColumn, kRow + 2) && !stands_at(kColumn + 1, kRow + 2) && !stands_at(kColumn, kRow + 1) && !stands_at(kColumn + 0.1, kRow + 2),
          "it is found where it stands, and nowhere else");
}

// The front of a cell lies on several layers. It is built as a whole, and only that of which too little is there stays as it is drawn.
void test_cells() {
    const Sheet sheet;
    const auto lay = [&](Room& room, int column, int row, int tiles, bool is_open) {
        for (int at = 0; at < tiles; at++) {
            const int half = tiles / 2;
            room.copy(sheet, Props::kOver, column + at, row, 1, 1, at == 0 ? 56 : at == tiles - 1 ? 61 : 57, 0);
            if (at < 3 || at >= tiles - 3 || (is_open && (at == half - 1 || at == half))) continue;
            room.copy(sheet, Props::kOver, column + at, row + 1, 1, 2, 57, 1);
            room.copy(sheet, Props::kUpper, column + at, row + 3, 1, 1, 57, 3);
            room.copy(sheet, Props::kUpper, column + at, row + 4, 1, 1, 61, 3);
        }
    };
    const auto middles = [&](const Props& props, int column) {
        int found = 0;
        for (const Quad& quad : quads(props, Props::kOnUpper)) {
            bool inside = true;
            for (const Corner& corner : quad) inside = inside && std::fabs(static_cast<double>(corner.x) - kLeft - column * kTile) < 7 && corner.z < 24;
            found += inside;
        }
        return found;
    };
    Room open, closed, torn;
    lay(open, 4, 6, 14, true);
    lay(closed, 4, 6, 14, false);
    lay(torn, 4, 6, 14, false);
    torn.at(Props::kOver, 9, 6).prop = {};
    const Props way = open.build(), bars = closed.build(), rest = torn.build();
    check(!all_quads(way).empty() && middles(way, 11) == 0, "one goes through the front of an open cell");
    check(middles(bars, 11) > 0, "but not through bars");
    check(all_quads(way).size() > 400 && all_quads(rest).size() < 200, "and what is left of one is shown as it is drawn");
    check(quads(bars, Props::kOnUpper, 0, 11 * kTile - 1).empty(), "all of it stands where its stones do");
}

void test_boxes_side_by_side() {
    const Solid box{Solid::kBox, Matter::kStone, 0, 32, 0, 15, 26, 32, 0, 11};
    const auto count_sides = [&](int left, int right) {
        SolidFaces faces;
        SolidPlace place{0, 32, 0, 0, 0, 32, 0};
        place.joined[0] = left;
        place.joined[1] = right;
        add_solids(&box, 1, place, faces);
        int sides = 0;
        for (size_t i = 0; i + 4 <= faces.corners.size(); i += 4) {
            const Corner* const quad = &faces.corners[i];
            sides += std::all_of(quad, quad + 4, [&](const Corner& corner) { return corner.x == quad[0].x; });
        }
        return sides;
    };
    const int alone = count_sides(-1, -1);
    check(alone > 0 && count_sides(0, -1) * 2 == alone && count_sides(0, 32) == 0, "boxes that touch show no sides between them");
}

// --- Single tiles ----------------------------------------------------------------------------------------------------

void test_every_tile() {
    Room room(12);
    room.house(8, 13, 7, 5);
    room.stand(Props::kLower, 18, 14, 4, 4);
    room.all(Props::kUpper, 6, 4, 8, 2, make(Prop::kTop, 1));
    room.front(Props::kUpper, 6, 6, 8, 1);
    std::set<Place> tiles;
    bool once = true;
    for (const auto& [where, count] : pictures(all_quads(room.build()))) {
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
    room.all(Props::kOver, 14, 4, 6, 4, make(Prop::kRoof, 2));
    struct Picture {
        int left, top, right, bottom;
    };
    const Picture whole[] = {{4, 4, 8, 9}, {8, 6, 12, 10}, {14, 4, 20, 8}};
    bool right_there = true;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        const double left = std::min(picture_x(quad[0]), picture_x(quad[1])), right = std::max(picture_x(quad[0]), picture_x(quad[1]));
        const auto [top, bottom] = ends(quad, &Corner::v);
        if (right - left < 1) continue;
        const int column = static_cast<int>(std::lround((left - kLeft) / kTile)), row = static_cast<int>(std::lround((top - kTop) / kTile));
        const Picture& picture = whole[column < 8 ? 0 : column < 14 ? 1 : 2];
        const auto is_at = [&](double value, double start, int place, bool end) {
            return is_near(std::fabs(value - start - place * kTile), end ? PropBuilder::kInset : 0);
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
    std::set<std::tuple<double, double, double>> there;
    std::vector<Corner> beyond;
    uint32_t lowest = 255;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            if (corner.x < kLeft) beyond.push_back(corner);
            else there.insert({corner.x, corner.u, corner.v});
            if (corner.x >= kLeft + 12 * kTile) lowest = std::min(lowest, rise(corner));
        }
    }
    bool mirrored = !beyond.empty();
    double leftmost = kLeft;
    for (const Corner& corner : beyond) {
        mirrored = mirrored && there.count({2 * kLeft - corner.x, corner.u, corner.v});
        leftmost = std::min<double>(leftmost, corner.x);
    }
    check(mirrored && leftmost == kLeft - 3 * kTile, "beyond the edge of the room its scenery goes on in a mirror for three tiles");
    check(lowest == kTile, "a tree that the lower edge cuts off goes on for one more row");
}

void test_house() {
    Room room(0);
    room.house(8, 4, 7, 6);
    const Props props = room.build();
    const double foot = kTop + 12 * kTile, eaves = kLowerFloor + 16 * kPropRise;
    std::set<long> wall;
    double lowest = 1e6, highest = -1e6, back = 1e6, front = -1e6;
    for (const Quad& quad : quads(props, Props::kOnLower)) {
        for (const Corner& corner : quad) {
            if (is_overhead(corner)) {
                lowest = std::min<double>(lowest, corner.z);
                highest = std::max<double>(highest, corner.z);
                back = std::min<double>(back, corner.y);
                front = std::max<double>(front, corner.y);
            } else if (corner.y == foot && down(corner) == 127) {
                wall.insert(std::lround(corner.z * 100));
            }
        }
    }
    check(wall == std::set<long>{std::lround(kLowerFloor * 100), std::lround((kLowerFloor + 8 * kPropRise) * 100), std::lround(eaves * 100)},
          "a wall stands on the ground");
    check(is_near(lowest, eaves) && highest > eaves + 8, "and carries a roof that slopes");
    check(back == kTop + 6 * kTile && front == foot, "above the ground that the house stands on");

    // Someone in the doorway
    const double behind = 6 * kTile - 1, inside = 11 * kTile, before = 12 * kTile + 1;
    check(quads(props, Props::kOnLower, -kEverything, behind).empty(), "who is behind a house is drawn before it");
    bool walls = true, roofs = true;
    for (const auto& [where, count] : pictures(quads(props, Props::kOnLower, -kEverything, inside))) walls = walls && !std::get<2>(where);
    for (const auto& [where, count] : pictures(quads(props, Props::kOnLower, inside, before))) roofs = roofs && std::get<2>(where);
    check(walls && roofs, "who is in the doorway comes after the wall and before the roof");
    check(quads(props, Props::kOnLower, before).empty(), "and who is in front of it after both");
    check(props.walls.size() == 1 && props.walls[0].order == kTop + 6 * kTile && props.walls[0].foot == foot, "it is known where the wall really stands");
    check(props.walls.size() == 1 && props.walls[0].count == 2 * 7 + 2 * 6, "with its front and both sides");

    Spot spot;
    check(props.find_roof(kLeft + 8 * kTile, kTop + 7 * kTile, spot) && is_near(spot.z, eaves) && spot.y == kTop + 9 * kTile, "what hangs at the edge of a roof lies on it");
    check(props.find_roof(kLeft + 11.5 * kTile, kTop + 6 * kTile, spot) && spot.z > eaves + 8 && !props.find_roof(kLeft + 7 * kTile, kTop + 7 * kTile, spot),
          "and so does what lies on its ridge");
    check(props.blocks(kLeft + 11 * kTile, kTop + 11.5 * kTile, 10, true) && !props.blocks(kLeft + 11 * kTile, kTop + 11.5 * kTile, 60, true) &&
          !props.blocks(kLeft + 20 * kTile, kTop + 11.5 * kTile, 10, true), "a house keeps the light from what is inside, but not from what is over it");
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
    room.all(Props::kUpper, 4, 8, 8, 3, make(Prop::kTop, 1));
    room.front(Props::kUpper, 4, 11, 8, 1);
    room.stand(Props::kUpper, 16, 8, 4, 4);
    const Props props = room.build();
    const auto find = [&](double x, double y, bool lower, Spot& spot) { return props.find_spot(kLeft + x, kTop + y, lower, spot); };
    Spot spot;
    check(find(6 * kTile, 9 * kTile + 3, false, spot) && is_near(spot.z, 8 * kPropRise), "goods lie on the counter");
    check(spot.y == kTop + 10 * kTile + 3 && spot.foot == kTop + 9 * kTile + 3 && spot.order == kTop + 12 * kTile, "at their place on it, and in front of it");
    check(!spot.step, "but nobody gets up there");
    check(!spot.wall && find(6 * kTile, 11 * kTile + 3, false, spot) && spot.wall, "and only its front is a wall");
    const double end = kTop + 12 * kTile;
    check(find(17 * kTile, 9 * kTile, false, spot) && spot.y == end && spot.z == 0 && spot.foot == end && spot.order == end,
          "on what stands they share its foot");
    check(!find(14 * kTile, 9 * kTile, false, spot), "on the floor there is nothing special");
    check(!find(6 * kTile, 9 * kTile, true, spot), "nor on the other floor");
    check(!find(-5, 9 * kTile, false, spot) && !find(6 * kTile, kSize * kTile + 5, false, spot), "nor outside of the room");
}

void test_heights() {
    for (const bool bars : {false, true}) {
        Room room;
        if (bars) {
            for (int row = 0; row < 4; row++) room.all(Props::kUpper, 4, 6 + row, 3, 1, make(Prop::kBars, 4 - row));
        } else {
            room.stand(Props::kUpper, 4, 6, 3, 4, 0, 2);
        }
        const Props props = room.build();
        const double foot = kTop + 10 * kTile - (bars ? 0 : 2);
        std::set<uint32_t> rises;
        bool there = true;
        for (const Quad& quad : quads(props, Props::kOnUpper)) {
            for (const Corner& corner : quad) {
                rises.insert(rise(corner));
                there = there && corner.y == foot && (made_of(corner) & kIsCard);
            }
        }
        check(there, "furniture stands where its picture ends");
        check(rises == (bars ? std::set<uint32_t>{27, 20, 13, 7, 0} : std::set<uint32_t>{30, 22, 14, 6, 0}), bars ? "bars are lower" : "and nothing of it is below its foot");
        Spot spot;
        check(props.find_spot(kLeft + 5 * kTile, kTop + 8 * kTile, false, spot) && spot.y == foot && spot.foot == foot, "what lies on it shares that");
    }
}

void test_crown() {
    Room room;
    for (int column = 0; column < 8; column++) {
        for (int row = 0; row < 8; row++) room.at(Props::kUpper, 4 + column, 4 + row).prop = make(Prop::kStand, 8 - row, 0, 1 + column);
    }
    bool round = true;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            const double aside = corner.x - kLeft - 8 * kTile;
            round = round && (aside < 0 ? across(corner) < 0 : aside > 0 ? across(corner) > 0 : across(corner) == 0) && (rise(corner) > 47 ? down(corner) < 0 : down(corner) >= 0);
        }
    }
    check(round, "a crown is round: its light says so");
}

// --- The castle and the mines ----------------------------------------------------------------------------------------

void test_castle_wall() {
    Room room;
    const Sheet sheet;
    constexpr int kColumn = 6, kRow = 4, kRows = 9;
    room.copy(sheet, Props::kUpper, kColumn, kRow, 1, kRows, 92, 85);
    const double high = 3 * kTile * kPropRise;
    double at_top = -1, at_foot = -1;
    for (const Quad& quad : quads(room.build(), Props::kOnUpper)) {
        for (const Corner& corner : quad) {
            if (corner.y != kTop + (kRow + 7) * kTile || across(corner) < 100) continue;
            if (is_near(corner.z, high)) at_top = corner.x;
            if (corner.z == 0) at_foot = corner.x;
        }
    }
    check(at_top == kLeft + kColumn * kTile && at_foot == at_top + kTile, "the side of the castle's wall leans outwards");
}

void test_logs() {
    Room room(0);
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) room.at(Props::kUpper, 6 + column, 8 + row).prop = make(Prop::kLog, 1);
    }
    const Props props = room.build();
    double lowest = 1e6, highest = -1e6;
    for (const Quad& quad : quads(props, Props::kReachingUp)) {
        lowest = std::min<double>(lowest, ends(quad, &Corner::z).first);
        highest = std::max<double>(highest, ends(quad, &Corner::z).second);
    }
    check(highest > kLogHigh - 0.5 && highest < kLogHigh + 1.3 && lowest > -4, "the logs of a bridge are level with the upper floor");
    Spot spot;
    check(props.find_spot(kLeft + 7.5 * kTile, kTop + 10 * kTile, false, spot) && spot.step && spot.z > 2 && spot.z < kLogHigh, "whoever crosses it walks on them");
    check(!props.find_spot(kLeft + 7.5 * kTile, kTop + 10 * kTile, true, spot), "but not who is below it");
}

// Both have their pictures on one canvas, where the bridge hides those of the rail below it.
void test_rail_below_a_bridge() {
    constexpr int kMines = 9, kColumn = 10, kBridge = 8, kWide = 4;
    Room room(0);
    Prop rail = make(Prop::kLow, 1, 0, RailTile::kAlong);
    rail.kind = kMines;
    room.all(Props::kLower, kColumn, 4, 1, 12, rail);
    const auto count = [&]() {
        int beside = 0, below = 0;
        for (const Quad& quad : quads(room.build(), Props::kOnLower)) {
            for (const Corner& corner : quad) {
                if (corner.u >= Props::kOnCanvas) continue;
                const double row = (corner.v - (corner.v >= Modeller::kPlain ? Modeller::kPlain : 0) - kTop) / kTile;
                (row > kBridge && row < kBridge + kWide ? below : beside)++;
            }
        }
        return std::pair{beside, below};
    };
    const auto [free, middle] = count();
    room.all(Props::kUpper, kColumn - 3, kBridge, 7, kWide, make(Prop::kLog, 1));
    const auto [beside, below] = count();
    check(free > 0 && middle > 0 && beside == free + middle && below == 0, "a rail below a bridge has the colours of the rail beside it");
}

// --- In order --------------------------------------------------------------------------------------------------------

void test_rows() {
    Room room;
    room.house(2, 1, 7, 6);
    room.stand(Props::kUpper, 12, 3, 4, 10);
    room.all(Props::kUpper, 18, 12, 5, 6, make(Prop::kTop, 1));
    room.front(Props::kUpper, 18, 18, 5, 1);
    room.copy(Sheet(), Props::kUpper, 2, 12, 8, 10, 93, 76);
    const Props props = room.build();
    size_t sum = 0;
    bool whole = true, near = true, known = true;
    for (const Props::Kind kind : {Props::kPlants, Props::kBodies, Props::kWood}) {
        for (int group = 0; group < Props::kGroups; group++) {
            const Props::Group own = static_cast<Props::Group>(group);
            const size_t all = quads(props, own, -kEverything, kEverything, kind).size();
            size_t pieces = 0;
            for (int from = -20; from < 400; from += 5) {
                const std::vector<Quad> some = quads(props, own, from, from + 5, kind);
                pieces += some.size();
                for (const Quad& quad : some) {
                    const auto [north, south] = ends(quad, &Corner::y);
                    const Props::Spread& spread = props.spreads[group];
                    near = near && south - kTop - from <= Props::kDeepest;
                    known = known && (kind == Props::kBodies || (north - kTop + spread.north >= static_cast<float>(from) && south - kTop - spread.south <= static_cast<float>(from + 5)));
                }
            }
            whole = whole && pieces == all;
            sum += all;
        }
    }
    // What the picture shows of all that grows is the same as what is there, and the wood of each row comes before its leaves.
    size_t grows = 0, shown = 0;
    bool ordered = true;
    for (int group = 0; group < Props::kGroups; group++) {
        const Props::Group own = static_cast<Props::Group>(group);
        const Props::Range wood = props.between(own, -kEverything, kEverything, Props::kWood), leaves = props.between(own, -kEverything, kEverything, Props::kPlants);
        uint32_t next_wood = wood.first, next_leaves = leaves.first;
        grows += wood.count + leaves.count;
        props.each_grown(own, -kEverything, kEverything, [&](const Props::Range& piece) {
            const bool is_trunk = piece.first >= wood.first && piece.first < wood.first + wood.count;
            uint32_t& next = is_trunk ? next_wood : next_leaves;
            ordered = ordered && piece.first == next;
            next += piece.count;
            shown += piece.count;
        });
    }
    check(ordered && shown == grows && grows > 0, "all that grows is drawn once, wood and leaves in turn: " + std::to_string(shown) + " of " + std::to_string(grows) + " quads");
    check(whole, "rows split the scenery without gaps");
    check(sum * 4 == props.corners.size() && sum > 500, "and nothing is outside of all groups");
    check(near, "nothing reaches so far south of its row that it would be missing in the picture");
    check(known && props.spreads[Props::kOnUpper].north > 10, "and it is known how far from its row anything grows");
}

// For an eye that goes around the player the shades come after all bodies.
void test_shades() {
    Room room(0);
    room.built_house(2, 1, 8, 6);
    room.copy(Sheet(), Props::kUpper, 2, 12, 8, 10, 93, 76);
    const Props above = room.build();
    AllAround::set(true);
    const Props around = room.build();
    AllAround::set(false);
    size_t sum = 0, shades = 0;
    bool apart = true, mixed = false;
    for (const Props::Kind kind : {Props::kPlants, Props::kBodies, Props::kWood, Props::kShades}) {
        for (int group = 0; group < Props::kGroups; group++) {
            const std::vector<Quad> all = quads(around, static_cast<Props::Group>(group), -kEverything, kEverything, kind);
            sum += all.size();
            if (kind == Props::kShades) shades += all.size();
            if (kind != Props::kBodies && kind != Props::kShades) continue;
            for (const Quad& quad : all) apart = apart && is_soft(quad[0]) == (kind == Props::kShades);
            if (kind != Props::kBodies) continue;
            for (const Quad& quad : quads(above, static_cast<Props::Group>(group))) mixed = mixed || is_soft(quad[0]);
        }
    }
    check(shades > 0 && apart, "from behind no shade is among the bodies, and only shades are among those: " + std::to_string(shades));
    check(sum * 4 == around.corners.size(), "and nothing is outside of all of them");
    check(mixed && !above.has_shades() && above.between(Props::kOnUpper, -kEverything, kEverything, Props::kShades).count == 0, "from above they stay where they are");
    size_t of_houses = 0;
    for (const Props::Whole& whole : around.wholes) {
        for (uint32_t at = whole.first; at < whole.first + whole.count; at++) of_houses += whole.house >= 0 && around.quads[at].kind == Props::kShades ? around.quads[at].count : 0;
    }
    check(of_houses > 0, "those of a house go with it: " + std::to_string(of_houses));
}

// Corner storage spans multiple 4096-corner chunks cleanly, including bodies and parted shades straddling a boundary.
void test_chunked_corners() {
    const auto make_quad = [](float x, float y, uint32_t colour) {
        return std::array<Corner, 4>{{{x, y, 1, colour, 0, 0}, {x + 4, y, 1, colour, 1, 0},
                                      {x, y + 4, 0, colour, 0, 1}, {x + 4, y + 4, 0, colour, 1, 1}}};
    };
    const uint32_t solid_col = 0xff808080u;
    const uint32_t shade_col = (static_cast<uint32_t>(Matter::kShade) << 24) | 0x00808080u;
    for (const bool around : {false, true}) {
        AllAround::set(around);
        Props props;
        props.width = 16;
        props.height = 16;
        props.cells.resize(static_cast<size_t>(Props::kPlanes * props.width * props.height));
        PropBuilder builder(props, true);
        // 1020 single quads (4080 corners), then a 20-quad body straddling the 4096 boundary with alternating solid/shade quads.
        for (int i = 0; i < 1020; i++) {
            const auto q = make_quad(static_cast<float>(i % 16) * 4, static_cast<float>(i / 16), solid_col);
            Corner arr[4] = {q[0], q[1], q[2], q[3]};
            builder.add({Props::kOnUpper, 2, PropBuilder::kBodyTurn, 32, static_cast<double>(i)}, arr);
        }
        std::vector<Corner> mixed;
        for (int i = 0; i < 20; i++) {
            const auto q = make_quad(static_cast<float>(i) * 4, 80, (i % 2) ? shade_col : solid_col);
            mixed.insert(mixed.end(), q.begin(), q.end());
        }
        builder.add_body({Props::kOnUpper, 5, PropBuilder::kBodyTurn, 80, 0}, mixed);
        builder.finish();
        const auto bodies = quads(props, Props::kOnUpper, -kEverything, kEverything, Props::kBodies);
        const auto shades = quads(props, Props::kOnUpper, -kEverything, kEverything, Props::kShades);
        check(props.corners.size() == (1020 + 20) * 4, "chunked corner pool preserves every quad across chunk boundaries");
        if (around) {
            check(bodies.size() == 1030 && shades.size() == 10, "part_shades splits a body straddling a chunk boundary");
        } else {
            check(bodies.size() == 1040 && shades.empty(), "without around mode all quads stay in bodies across chunk boundaries");
        }
    }
#if defined(__3DS__)
    {
        // Verify Props::chunked writes identical quads to CornerChunks without contiguous props.corners.
        Props flat, chunked;
        flat.width = chunked.width = 16;
        flat.height = chunked.height = 16;
        flat.cells.resize(static_cast<size_t>(Props::kPlanes * 16 * 16));
        chunked.cells.resize(static_cast<size_t>(Props::kPlanes * 16 * 16));
        chunked.chunked = true;
        PropBuilder fb(flat, true), cb(chunked, true);
        for (int i = 0; i < 1050; i++) {
            const auto q = make_quad(static_cast<float>(i % 16) * 4, static_cast<float>(i / 16), (i % 3) ? solid_col : shade_col);
            Corner arr[4] = {q[0], q[1], q[2], q[3]};
            fb.add({Props::kOnUpper, 2, PropBuilder::kBodyTurn, 32, static_cast<double>(i)}, arr);
            cb.add({Props::kOnUpper, 2, PropBuilder::kBodyTurn, 32, static_cast<double>(i)}, arr);
        }
        fb.finish();
        cb.finish();
        bool same = chunked.corners.empty() && chunked.corner_count() == flat.corners.size();
        for (size_t i = 0; same && i < flat.corners.size() / 4; ++i) {
            const Corner* a = flat.quad_at(i);
            const Corner* b = chunked.quad_at(i);
            for (int c = 0; c < 4; ++c) {
                same = same && a[c].x == b[c].x && a[c].y == b[c].y && a[c].z == b[c].z && a[c].colour == b[c].colour;
            }
        }
        check(same, "3DS Props::CornerChunks matches contiguous corners quad-for-quad");
    }
#endif
    AllAround::set(false);
}

}  // namespace

int main() {
    open_models();
    test_sheet();
    test_pieces();
    test_mirrored_pieces();
    test_blocks();
    test_cells();
    test_boxes_side_by_side();
    test_every_tile();
    test_pictures_end();
    test_edges_of_the_room();
    test_house();
    test_tree_beside_a_terrace();
    test_places();
    test_heights();
    test_crown();
    test_castle_wall();
    test_logs();
    test_rail_below_a_bridge();
    test_rows();
    test_shades();
    test_chunked_corners();
    return result();
}
