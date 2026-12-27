// The meadow of the HD-2D view (view/meadow.h), where it grows (view/growth.h), and the way of the player through it (view/trail.h).
#include <algorithm>
#include <cmath>
#include <utility>

#include "system_checks.h"
#include "view/matter.h"
#include "view/meadow_builder.h"
#include "view/meadow_pictures.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/prop_builder.h"
#include "view/trail.h"

using namespace beyond;

namespace {

bool is_near(double a, double b, double far) { return std::fabs(a - b) <= far; }

// A card as the shader reads it from its corners (kMeadowCorner).
struct Unpacked {
    double wide, high, number, lean, hue, light;
    int kind, corner, count, picture;
    bool mirrored;
};
Unpacked unpack(const Corner& corner) {
    Unpacked found{};
    const int size = static_cast<int>(corner.u), shape = static_cast<int>(corner.colour >> 24);
    found.wide = size % 64 / 8.0;
    found.high = size / 64 % 128 / 8.0;
    found.number = size / 8192 / 63.0;
    found.lean = (static_cast<double>(corner.colour >> 16 & 0xff) - 128) / 16;
    found.hue = (corner.colour & 0xff) / 255.0;
    found.light = (corner.colour >> 8 & 0xff) / 255.0;
    found.kind = shape % 8;
    found.corner = shape / 8 % 4;
    found.count = shape / 32 + 1;
    found.picture = static_cast<int>(-1 - corner.v) / 2;
    found.mirrored = static_cast<int>(-corner.v) % 2 == 0;
    return found;
}

void test_packing() {
    MeadowCard card;
    card.kind = MeadowCard::kFrond;
    card.x = 100;
    card.wide = 3.5;
    card.high = 9.25;
    card.lean = -2.5;
    card.count = 7;
    card.number = 0.4;
    card.hue = 0.8;
    card.light = 0.6;
    std::vector<Corner> corners;
    card.add_to(corners);
    check(corners.size() == 4, "a card has four corners");
    bool same = true;
    for (int i = 0; i < 4; i++) {
        const Unpacked found = unpack(corners[static_cast<size_t>(i)]);
        same = same && corners[static_cast<size_t>(i)].x == 100 && found.wide == 3.5 && found.high == 9.25 && found.lean == -2.5 && found.count == 7 && found.kind == MeadowCard::kFrond &&
            found.corner == i && is_near(found.number, 0.4, 0.01) && is_near(found.hue, 0.8, 0.003) && is_near(found.light, 0.6, 0.003);
    }
    check(same, "all of them lie at its root and carry the same numbers");
    card.wide = card.high = card.lean = 1000;
    card.count = 1000;
    corners.clear();
    card.add_to(corners);
    const Unpacked most = unpack(corners[2]);
    check(most.wide > 7 && most.high > 15 && most.lean > 7 && most.count == 8 && most.kind == MeadowCard::kFrond, "too large numbers do not reach into others");
    check(corners[2].u < 1 << 24, "a float holds them exactly");
    bool below = true, known = true;
    for (int number = 0; number < MeadowPictures::kCount; number++) {
        for (const bool mirrored : {false, true}) {
            card = MeadowPictures::card(number);
            card.mirrored = mirrored;
            corners.clear();
            card.add_to(corners);
            const Unpacked found = unpack(corners[1]);
            below = below && corners[1].v < 0;  // plants have none like that
            // The last ones are what the shader shows in the rain instead of those before them.
            known = known && found.mirrored == mirrored && found.picture == (number < MeadowPictures::kCount - MeadowPictures::kFlowers ? number : number - MeadowPictures::kFlowers);
        }
    }
    check(below, "nothing else that grows looks like a card");
    check(known, "every picture is shown by the card that is drawn there");
}

// In the lighter qualities the meadow comes among the scenery (PropBuilder::finish).
void test_order() {
    Planter planter(512, 200);
    for (int i = 0; i < 100; i++) {
        planter.go_to(i % 3 == 0 ? Meadow::kOnLower : i % 3 == 1 ? Meadow::kOnUpper : Meadow::kOnWalls, i % 3 == 0 ? kLowerFloor : 0);
        planter.add_blade(512 + i, 512 + i * 1.7, 5, 0, 1);
    }
    const Meadow meadow = planter.take();
    Props props;
    props.y = 512;
    props.width = props.height = 25;
    props.cells.assign(static_cast<size_t>(props.width * props.height * Props::kPlanes), {});
    PropBuilder builder(props);
    while (builder.step()) {}
    PlantCorner corner;
    builder.add_plant({Props::kOnUpper, 10, PropBuilder::kBodyTurn, 592, 0}, std::vector<Corner>(4, corner.packed()));
    builder.finish(meadow);
    check(props.corners.size() == meadow.corners.size() + 4, "nothing gets lost");
    bool same = true;
    for (const Props::Group group : {Props::kOnLower, Props::kOnUpper, Props::kOnWalls}) {
        const Meadow::Layer layer = group == Props::kOnLower ? Meadow::kOnLower : group == Props::kOnUpper ? Meadow::kOnUpper : Meadow::kOnWalls;
        for (double to = 500; to < 720; to += 1.5) {
            const Props::Range there = props.between(group, 500, to, Props::kPlants), alone = meadow.between(layer, 490, to - Meadow::kInFront);
            const bool has_plant = group == Props::kOnUpper && to > 592;
            same = same && there.count == alone.count + has_plant;
        }
    }
    check(same, "and up to every row there are as many cards as in the meadow, a little before the feet of who stands there");
}

void test_lines() {
    int found = 0;
    bool right = true;
    for (int grows = 0; grows < 255; grows++) {
        const GrowthLine* const line = line_of(static_cast<uint8_t>(grows));
        if (!line) continue;
        found++;
        const double middle = kTile / 2.0;
        right = right && !line->has_grass(middle + line->path_x * kTile, middle + line->path_y * kTile);
        right = right && line->has_grass(middle - line->path_x * kTile, middle - line->path_y * kTile);
        right = right && !line->has_grass(middle - line->path_x * kTile, middle - line->path_y * kTile, 100);
    }
    check(found == 24, "all edges of both paths have a line");
    check(right, "and grass on one side of it");
}

// A room full of grass with a path, a wall, a pond and a tree
struct Room {
    static constexpr int kSize = 24;
    CellGrid grid;
    Props props;
    Room() {
        grid.width = grid.height = kSize + 2 * kRim;
        grid.x = grid.y = 512 - kRim * kTile;
        grid.cells.assign(static_cast<size_t>(grid.width * grid.height), kCellCover);
        grid.matters.assign(grid.cells.size() * CellGrid::kStoreys, Matter::kGrass);
        props.width = props.height = kSize;
        props.x = props.y = 512;
        props.cells.assign(static_cast<size_t>(kSize * kSize * Props::kPlanes), {});
        for (int row = 0; row < kSize; row++) {
            grid.matters[grid.cells.size() * CellGrid::kUpper + grid.at(12 + kRim, row + kRim)] = Matter::kEarth;
            grid.cell(0 + kRim, row + kRim) |= kCellWall;
        }
        grid.cell(20 + kRim, 20 + kRim) |= kCellWater;
        props.trunks.push_back({512 + 50, 512 + 100, 8, false});
    }
    Meadow grow(const std::vector<GrassEdge>& edges = {}) const {
        MeadowBuilder builder(grid, props, edges);
        while (builder.step()) {}
        return builder.take();
    }
};

void test_meadow() {
    const Room room;
    const Meadow meadow = room.grow(), again = room.grow();
    const size_t cards = meadow.corners.size() / 4;
    check(cards > 400 && cards < 4000, "a room of grass has some cards, but not too many");
    check(meadow.corners.size() == again.corners.size() && meadow.corners[99].x == again.corners[99].x, "they are the same every time");
    bool in_order = true, free = true, stands = true, low = true;
    int open = 0, beside = 0;
    for (size_t i = 0; i < meadow.corners.size(); i += 4) {
        const Corner& corner = meadow.corners[i];
        const Unpacked card = unpack(corner);
        const double x = corner.x - 512.0, y = corner.y - 512.0;
        if (i > 0) in_order = in_order && std::ceil((corner.y - meadow.top) / Meadow::kRow) >= std::ceil((meadow.corners[i - 4].y - meadow.top) / Meadow::kRow);
        const int column = static_cast<int>(std::floor(x / kTile)), row = static_cast<int>(std::floor(y / kTile));
        stands = stands && corner.z == 0 && row >= -1 && row <= Room::kSize && column >= -4 && column < Room::kSize + 4;
        // What lies on the ground may lie anywhere, and a tuft may lean a little over the edge of its tile.
        if (card.kind == MeadowCard::kLying) continue;
        const double inside = std::min(x - column * kTile, (column + 1) * kTile - x);
        if (inside > 2) free = free && column != 12 && column != 0 && !(column == 20 && row == 20 && y - row * kTile > 2 && (row + 1) * kTile - y > 2);
        free = free && std::hypot((x - 50) / 1.35, y - 100) >= 7.9;
        // Between the roots of the tree nothing grows, and right before them only low blades.
        const double across = std::fabs(x - 50) / 20, before = y - 100 - 12.8 * std::sqrt(std::max(1 - across * across, 0.0));
        if (card.kind == MeadowCard::kBlades && across < 0.85 && y > 100) low = low && before > 0 && card.high < 2.6 + 1.9 * before;
        if (column > 15 && column < 23) open++;
        else if (column == 1) beside++;
    }
    check(in_order, "they come from north to south");
    check(stands, "and stand on the floor of the room, or a little beside it where its picture goes on");
    check(free, "none stands on a path, in a wall, in water or in a tree");
    check(low, "and before a tree it is low, so that one sees its roots");
    check(open > 0 && beside > 2 * Room::kSize && beside > 4 * open / 7, "along a wall grass is thick, and in the open there is only a little here and there");

    const double end = meadow.top + meadow.rows * Meadow::kRow;
    const Props::Range all = meadow.between(Meadow::kOnUpper, -1e9, 1e9), upper = meadow.between(Meadow::kOnUpper, -1e9, 600), lower = meadow.between(Meadow::kOnUpper, 600, end);
    check(all.count * 4 == meadow.corners.size() && all.first == 0, "all of them lie on the upper floor");
    check(upper.count + lower.count == all.count && lower.first == upper.count, "a part of them follows on the other");
    check(meadow.between(Meadow::kOnLower, -1e9, 1e9).count == 0 && Meadow().between(Meadow::kOnUpper, 0, 100).count == 0, "and there may be none");
}

// Below each bush lies its stump, two by two tiles. What stood there as well would come out between the leaves.
void test_hedge() {
    constexpr int kColumn = 1, kFirst = 4, kBushes = 6;
    const auto count = [&](bool grown, Growth stump) {
        Room room;
        for (int i = 0; i < 2 * 2 * kBushes && grown; i++) {
            room.props.cells[static_cast<size_t>((Props::kUpper * Room::kSize + kFirst + i / 2) * Room::kSize + kColumn + i % 2)].grows = i % 4 ? kGrowsPart : stump;
        }
        const Meadow meadow = room.grow();
        int stands = 0, stumps = 0;
        for (size_t i = 0; i < meadow.corners.size(); i += 4) {
            const Unpacked card = unpack(meadow.corners[i]);
            const double x = (meadow.corners[i].x - 512.0) / kTile - kColumn, y = (meadow.corners[i].y - 512.0) / kTile - kFirst;
            stumps += card.kind == MeadowCard::kStump;
            stands += card.kind != MeadowCard::kLying && card.kind != MeadowCard::kStump && x > 0.3 && x < 1.7 && y > 0.3 && y < 2 * kBushes - 0.3;
        }
        return std::make_pair(stands, stumps);
    };
    for (const Growth kind : {kGrowsStump, kGrowsPetalStump}) {
        check(count(true, kind) == std::make_pair(0, kBushes) && count(false, kind).first > 20, "nothing but its stump grows below a bush");
    }
}

// Around a bush in blossom, where the ground is bare
void test_petals() {
    constexpr int kColumn = 8, kRow = 10;
    const auto yellow = std::find_if(std::begin(kPieceTable), std::end(kPieceTable), [](const Piece& piece) { return piece.left == 45 && piece.top == 76; });
    const auto count = [&](bool grown) {
        Room room;
        std::fill(room.grid.matters.begin(), room.grid.matters.end(), Matter::kEarth);
        for (int i = 0; i < yellow->width * yellow->height && grown; i++) {
            Prop& prop = room.props.cells[static_cast<size_t>((Props::kUpper * Room::kSize + kRow + i / yellow->width) * Room::kSize + kColumn + i % yellow->width)].prop;
            prop.shape = Prop::kStand;
            prop.piece = static_cast<uint8_t>(yellow - std::begin(kPieceTable) + 1);
            prop.at = static_cast<uint8_t>(i);
        }
        const Meadow meadow = room.grow();
        int found = 0;
        for (size_t i = 0; i < meadow.corners.size(); i += 4) {
            const Corner& corner = meadow.corners[i];
            const Unpacked card = unpack(corner);
            if (card.kind != MeadowCard::kLying || card.count != MeadowCard::kPetal) continue;
            found++;
            const double across = corner.x - 512.0 - (kColumn + yellow->width / 2.0) * kTile, down = corner.y - 512.0 - (kRow + yellow->height) * kTile;
            check(std::fabs(across) < 14 && down > -6 && down < 10 && card.hue > MeadowCard::kGoldenPetal, "a petal lies before its bush and has the colour of its flowers");
        }
        return found;
    };
    const int fallen = count(true);
    check(fallen > 0 && fallen <= 5 && count(false) == 0, "a bush in blossom has lost a few petals");
}

// Moss along the walls of a room, and doors in them
void test_doors() {
    Room room;
    std::fill(room.grid.matters.begin(), room.grid.matters.end(), Matter::kStone);
    for (int i = 0; i < Room::kSize; i++) {
        for (int deep = 0; deep < 3; deep++) {
            room.grid.cell(i + kRim, deep + kRim) |= kCellWall;
            room.grid.cell(Room::kSize - 1 - deep + kRim, i + kRim) |= kCellWall;
        }
    }
    Flora::Wayside mossy;
    mossy.much = 40;  // in every tile beside a wall
    mossy.moss = 1;
    const auto grow = [&](std::vector<Door> doors) {
        const std::vector<GrassEdge> edges;
        MeadowBuilder builder(room.grid, room.props, edges, mossy, {}, std::move(doors));
        while (builder.step()) {}
        return builder.take();
    };
    constexpr double kEast = 512 + Room::kSize * kTile - Door::kDeep;
    const std::vector<Door> doors = {{512 + 24, 512, 0, -1}, {512 + 96, 512, 0, -1}, {kEast, 512 + 64, 1, 0}, {kEast, 512 + 128, 1, 0}};
    const Meadow without = grow({}), with = grow(doors);
    size_t at_doors = 0, stays = 0;
    for (size_t i = 0; i < without.corners.size(); i += 4) {
        const Corner& root = without.corners[i];
        if (std::any_of(doors.begin(), doors.end(), [&](const Door& door) { return door.is_bare(root.x, root.y); })) at_doors++;
        else stays += stays * 4 < with.corners.size() && with.corners[stays * 4].x == root.x && with.corners[stays * 4].y == root.y;
    }
    check(at_doors > 8 && stays > 20, "moss grows along a wall");
    check(stays == with.corners.size() / 4 && stays + at_doors == without.corners.size() / 4, "but not at a door, and all other moss stays where it is");
    const Door &north = doors[0], &east = doors[2];
    check(north.is_bare(north.x + 16, north.y + 26) && north.is_bare(north.x + 2, north.y + 25) && !north.is_bare(north.x + 16, north.y + 40) && !north.is_bare(north.x - 6, north.y + 25), "at the leaf and at the posts, but not further away");
    check(east.is_bare(east.x - 2, east.y + 16) && !east.is_bare(east.x - 16, east.y + 16) && !east.is_bare(east.x - 2, east.y + 40), "and the same in a wall at the side");
}

// The upper edge of a cliff, once as one sees it from the south and once from the side
void test_lip() {
    constexpr double kHigh = 34;
    const auto count = [&](const GrassEdge& edge) {
        const Meadow meadow = Room().grow({edge});
        const Props::Range range = meadow.between(Meadow::kOnWalls, -1e6, 1e6);
        int below = 0;
        for (size_t i = range.first * 4; i < (range.first + range.count) * 4; i += 4) {
            const Corner& root = meadow.corners[i];
            if (root.z > kHigh - 0.1) continue;
            below++;
            check(root.z > kHigh - 4 && root.z + unpack(root).high > kHigh, "what grows below the edge reaches over it");
        }
        return below;
    };
    int south = 0, aside = 0;
    for (int column = 4; column < 20; column++) {
        const double x = 512 + column * kTile, y = 512 + 8 * kTile;
        south += count({x, y, x + kTile, y, kHigh});
        aside += count({x, y, x, y + kTile, kHigh, 1}) + count({x, y, x + kTile, y, kHigh, 0, true});
    }
    check(south > 16 && aside == 0, "from the south no edge of grass is a line");
}

void test_trail() {
    Trail trail;
    check(trail.at(0).lies == 0 && trail.at(Trail::kPoints - 1).lies == 0, "nobody has walked anywhere yet");
    int64_t time = 1000;
    for (int i = 0; i < 100; i++) trail.follow(100 + i * 1.5, 200, time++);
    check(trail.at(0).x == 248.5f && trail.at(0).lies == 1, "the present place comes first");
    bool falls = true, follows = true;
    for (int i = 1; i < Trail::kPoints; i++) {
        falls = falls && trail.at(i).lies <= trail.at(i - 1).lies;
        follows = follows && trail.at(i).x <= trail.at(i - 1).x && trail.at(i).y == 200;
    }
    check(falls && follows, "the older a place is the more its grass has got up again");
    check(trail.at(2).x < 220 && trail.at(2).lies > 0.5f, "on a straight way they are far apart");
    trail.follow(248.5, 201.5, time++);
    trail.follow(248.5, 203, time++);
    check(trail.at(1).x == 248.5f && trail.at(1).y == 200, "a bend has a place of its own");
    for (int i = 0; i < Trail::kLies + 10; i++) trail.follow(248.5, 203, time++);
    check(trail.at(0).lies == 1 && trail.at(1).lies == 0, "at last only that lies where he stands");
    for (int i = 0; i < 2000; i++) trail.follow(248.5 + std::sin(i * 0.2) * 20, 203 + std::cos(i * 0.2) * 20, time++);
    check(trail.at(Trail::kPoints - 1).lies == 0 && trail.at(1).lies > 0.9f, "whoever walks in circles leaves only the last places");
    trail.follow(1000, 1000, time++);
    check(trail.at(1).x == 1000 && trail.at(2).lies == 0, "a jump leaves none");
}

}  // namespace

int main() {
    test_packing();
    test_order();
    test_lines();
    test_meadow();
    test_hedge();
    test_petals();
    test_doors();
    test_lip();
    test_trail();
    return result();
}
