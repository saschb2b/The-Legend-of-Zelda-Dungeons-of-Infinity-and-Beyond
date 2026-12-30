// The walls of a room for an eye that goes around in it (view/closed_walls.h): one sees through them nowhere, those of the arcade show the piece of the game's
// drawing that belongs there, over a door they begin where it ends, and a carpet has four sides. Cliffs have ends, and there is ground below them. Under the
// open sky one sees over a wall, which is closed there, too, and nothing stands beside the floor.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/closed_walls.h"
#include "view/shaft_sides.h"
#include "view/upper_storey.h"
#include "view/wall_courses.h"
#include "view/windows.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr double kHigh = static_cast<double>(kWallHeight);
constexpr InnerWall kWall{12, 6, InnerWall::kNowhere};  // it stands alone, so it has four corners that stand out
constexpr int kInside = kHallRoof + kHallWall;
const int kFoot = kWall.top() + kWall.tall - 1;

Vector place_of(const Corner& corner) { return {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; }

// What an eye sees on one of its four sides, a right angle wide and high: whether there is anything.
class Sight {
public:
    static constexpr int kSize = 420;
    Sight(const Vector& eye, int way) : eye_(eye), ahead_{way == 1 ? 1.0 : way == 3 ? -1.0 : 0, way == 0 ? -1.0 : way == 2 ? 1.0 : 0, 0}, right_{-ahead_.y, ahead_.x, 0}, seen_(kSize * kSize) {}

    // Only what faces the eye: the graphics card leaves the rest out as well.
    void add(const Corner* quad) {
        constexpr double kNear = 0.5;
        Vector given[4], cut[6];
        int count = 0;
        for (int i = 0; i < 4; i++) {
            const Vector way = place_of(quad[i]) - eye_;
            given[i] = {dot(way, right_), way.z, dot(way, ahead_)};
        }
        for (int i = 0; i < 4; i++) {
            const Vector &a = given[i], &b = given[(i + 1) % 4];
            if (a.z >= kNear) cut[count++] = a;
            if ((a.z >= kNear) != (b.z >= kNear)) cut[count++] = a + (b - a) * ((kNear - a.z) / (b.z - a.z));
        }
        for (Vector* at = cut; at < cut + count; at++) *at = {(at->x / at->z + 1) * kSize / 2, (1 - at->y / at->z) * kSize / 2, 0};
        for (int i = 1; i + 1 < count; i++) fill(cut[0], cut[i + 1], cut[i]);
    }

    // How many places in it are bare, although the way there ends in a wall
    template <typename Ends>
    int bare(Ends&& ends) const {
        int count = 0;
        for (int i = 0; i < kSize * kSize; i++) {
            const Vector way = ahead_ + right_ * ((i % kSize + 0.5) * 2 / kSize - 1) + Vector{0, 0, 1 - (i / kSize + 0.5) * 2 / kSize};
            count += !seen_[static_cast<size_t>(i)] && ends(eye_, way);
        }
        return count;
    }

private:
    void fill(const Vector& a, const Vector& b, const Vector& c) {
        const auto side = [](const Vector& from, const Vector& to, double x, double y) { return (to.x - from.x) * (y - from.y) - (to.y - from.y) * (x - from.x); };
        const double all = side(a, b, c.x, c.y), little = -1e-9 * all;
        if (all <= 1e-12) return;
        const auto whole = [](double at) { return std::clamp(static_cast<int>(std::floor(at)), 0, kSize - 1); };
        for (int y = whole(std::min({a.y, b.y, c.y})); y <= whole(std::max({a.y, b.y, c.y})); y++) {
            for (int x = whole(std::min({a.x, b.x, c.x})); x <= whole(std::max({a.x, b.x, c.x})); x++) {
                const double across = x + 0.5, down = y + 0.5;
                if (side(a, b, across, down) >= little && side(b, c, across, down) >= little && side(c, a, across, down) >= little) seen_[static_cast<size_t>(y * kSize + x)] = 1;
            }
        }
    }

    Vector eye_, ahead_, right_;
    std::vector<uint8_t> seen_;
};

void test_gaps() {
    for (int kind = 0; kind < kWallKinds + kHouseKinds; kind++) {
        Room room = make_hall(kind, false);
        add_wall(room, kind, kWall);
        const BuiltHall built(room);
        const double base = built.relief.walls->base(), first = kInside * kTile - 2 * Walls::kUpright, last = (kHallSize - kInside) * kTile + 2 * Walls::kUpright;  // They lean back a little.
        const auto ends = [&](const Vector& eye, const Vector& way) {
            const double far = std::min(way.x > 0 ? (last - eye.x) / way.x : way.x < 0 ? (first - eye.x) / way.x : 1e9, way.y > 0 ? (last - eye.y) / way.y : way.y < 0 ? (first - eye.y) / way.y : 1e9);
            return eye.z + far * way.z < base + kHigh + ClosedWalls::kMore - 2;
        };
        int bare = 0;
        // One of them on each side of the wall in the middle, as high as he and higher than the walls of the game
        for (const Vector& eye : {Vector{67.3, 61.7, base + 20}, Vector{171.1, 187.9, base + 46}}) {
            for (int way = 0; way < 4; way++) {
                Sight sight(eye, way);
                for (size_t quad = 0; quad + 4 <= built.relief.corners.size(); quad += 4) sight.add(&built.relief.corners[quad]);
                bare += sight.bare(ends);
            }
        }
        // Here and there the corner of a stone has broken off.
        constexpr int kMost = 60;
        check(bare < kMost, "walls of kind " + std::to_string(kind) + ": one looks through them at " + std::to_string(bare) + " places");
    }
}

// Past its own tiles there is only stone, also of a hall that has another storey over it. A wall that looks out of the room would close the way into the next one.
void test_outside() {
    constexpr double kMiddle = kHallSize * kTile / 2.0, kLeast = 40;  // pixels, of a stone's face
    for (const CellGrid::Over over : {CellGrid::kDark, CellGrid::kStorey}) {
        const BuiltHall built(make_hall(0, false), {}, over);
        int outward = 0, inward = 0;
        for (size_t quad = 0; quad + 4 <= built.relief.corners.size(); quad += 4) {
            const Corner* const at = &built.relief.corners[quad];
            // It looks the other way (Graphics::kOneSided).
            const Vector away = cross(place_of(at[1]) - place_of(at[0]), place_of(at[2]) - place_of(at[0])), place = place_of(at[0]);
            const double wide = std::max(std::fabs(away.x), std::fabs(away.y));
            if (wide < kLeast || std::fabs(away.z) > wide) continue;
            const bool is_across = std::fabs(away.x) > std::fabs(away.y);
            ((is_across ? away.x * (place.x - kMiddle) : away.y * (place.y - kMiddle)) < 0 ? outward : inward)++;
        }
        check(inward > 100 && outward == 0, std::string(over == CellGrid::kDark ? "a hall" : "a hall with a storey over it") + ": " + std::to_string(outward) + " of " +
                                                std::to_string(outward + inward) + " stones look out of it");
    }
}

// As on the last floor of the game: there is a wall in the north and nothing but stars on the other sides.
void test_under_the_sky() {
    constexpr double kWide = kHallSize * kTile, kDeep = kInside * kTile, kIn = 6;
    Room room = make_hall(kLastWalls, false);
    for (int row = kInside; row < kHallSize; row++) {
        for (int column = 0; column < kHallSize; column++) room.at(Map::kWalls, column, row) = room.at(Map::kCeiling, column, row) = 0;
    }
    const BuiltHall built(room, {}, CellGrid::kSky);
    const std::vector<Corner>& corners = built.relief.corners;
    const double base = built.relief.walls->base();
    int beside = 0;
    double highest = base;
    for (const Corner& corner : corners) {
        const Vector at = place_of(corner);
        highest = std::max(highest, at.z);
        beside += at.z > base + 1 && at.y > kDeep + 2;
    }
    check(highest > base + kHigh - 4 && highest < base + kHigh + 4, "a wall under the sky ends at its own height, not at " + std::to_string(highest - base));
    check(beside == 0, std::to_string(beside) + " corners of a wall stand where there is none");
    const auto bare = [&](const Vector& eye, int way, const auto& ends) {
        Sight sight(eye, way);
        for (size_t quad = 0; quad + 4 <= corners.size(); quad += 4) sight.add(&corners[quad]);
        return sight.bare(ends);
    };
    // Down on it from the room, and on its end from outside
    const int above = bare({kWide / 2, kDeep + 40, base + kHigh + 40}, 0, [&](const Vector& eye, const Vector& way) {
        const Vector at = eye + way * ((base + kHigh - 3 - eye.z) / std::min(way.z, -1e-6));
        return at.x > kIn && at.x < kWide - kIn && at.y > kIn && at.y < kDeep - kIn;
    });
    const int aside = bare({-40, kDeep / 2, base + kHigh / 2}, 1, [&](const Vector& eye, const Vector& way) {
        const Vector at = eye + way * ((kIn - eye.x) / way.x);
        return at.y > kIn && at.y < kDeep - kIn && at.z > base + 2 && at.z < base + kHigh - 4;
    });
    check(above < 20 && aside < 20, "one sees into it from above at " + std::to_string(above) + " places and from its end at " + std::to_string(aside));
}

// The middle of a face of a wall: of its picture, how high it is, and the side of the room to which it belongs. It is one if it is upright.
struct Seen {
    double u = 0, v = 0, x = 0, y = 0, z = 0;
    int side = -1;
    explicit Seen(const Corner* quad) {
        for (int i = 0; i < 4; i++) {
            u += static_cast<double>(quad[i].u) / 4;
            v += static_cast<double>(std::fmod(quad[i].v, Relief::kMatter)) / 4;
            x += static_cast<double>(quad[i].x) / 4;
            y += static_cast<double>(quad[i].y) / 4;
            z += static_cast<double>(quad[i].z) / 4;
        }
        const double across = (static_cast<double>(quad[0].colour & 0xff) - 128) / 127, down = (static_cast<double>(quad[0].colour >> 8 & 0xff) - 128) / 127;
        if (std::max(std::fabs(across), std::fabs(down)) < 0.9) return;
        side = std::fabs(across) > 0.5 ? (across > 0 ? WallMark::kWest : WallMark::kEast) : down > 0 ? WallMark::kNorth : WallMark::kSouth;
    }
};

template <typename Each>
void each_face(const Relief& relief, const Each& each) {
    for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
        const Seen seen(&relief.corners[quad]);
        if (seen.side >= 0) each(&relief.corners[quad], seen);
    }
}

// The corner of a wall at its foot, as the sheet has it from this column of a block on (view_house_walls.cpp).
void draw_corner(Room& room, int kind, int column, int first) {
    for (int i = 0; i < 9; i++) room.at(Map::kWalls, column + i % 3, kFoot - 2 + i / 3) = sheet_tile(left_of(kind) + first + i % 3, top_of(kind) + i / 3);
}

void test_houses() {
    for (int kind = kWallKinds; kind < kWallKinds + kHouseKinds; kind++) {
        Room room = make_hall(kind, false);
        room.arcade = true;
        add_wall(room, kind, kWall);
        draw_corner(room, kind, kWall.left(), 14);
        draw_corner(room, kind, kWall.left() + kWall.wide - 3, 11);
        // Something stands before a wall that is as high as this.
        constexpr int kCovered = kInside + 9;
        room.at(Map::kDecor, kCovered, kHallRoof) = sheet_tile(62, 82);
        Door door;
        door.x = kInside * kTile;
        door.y = kHallRoof * kTile;
        door.down = -1;
        const BuiltHall built(room, {door});
        const std::string name = "house " + std::to_string(kind - kWallKinds);
        const double opens = kHigh * (1 - ClosedWalls::kRow / Door::kDeep), from = door.x + ClosedWalls::kLeft, to = door.x + ClosedWalls::kRight;
        int faces = 0, wrong = 0, over = 0;
        double lowest = 1e9, highest = 0;
        each_face(built.relief, [&](const Corner* quad, const Seen& seen) {
            faces++;
            const bool is_above = seen.z > kHigh, is_there = seen.side == WallMark::kNorth && seen.y < kInside * kTile;
            const int deep = is_above ? 2 : std::min(static_cast<int>(seen.z / kHigh * Walls::kDeep), 2);
            const int mark = Sheet::wall_mark(room.at(Map::kWalls, static_cast<int>(seen.u / kTile), static_cast<int>(seen.v / kTile)), false);
            const int should_be = WallMark::kStraight + seen.side * 6 + (Walls::kDeep - 1 - deep) * 2;
            wrong += mark < should_be || mark >= should_be + 2;
            over += is_above && static_cast<int>(seen.u / kTile) == kCovered && static_cast<int>(seen.v / kTile) == kHallRoof;
            if (!is_there || seen.x < from || seen.x > to) return;
            for (int i = 0; i < 4; i++) lowest = std::min(lowest, static_cast<double>(quad[i].z)), highest = std::max(highest, static_cast<double>(quad[i].z));
        });
        check(faces > 300 && wrong == 0, name + ": every piece of its walls is the one that belongs there, but for " + std::to_string(wrong) + " of " + std::to_string(faces));
        check(over == 0, name + ": and what stands before one does not go on over it");
        check(std::fabs(lowest - opens) < 0.01 && highest > kHigh + ClosedWalls::kMore - 0.01, name + ": over a door it begins at " + std::to_string(lowest) + " instead of " + std::to_string(opens));
        // The others are built of stones and wood (house_walls.h), and leave a door as free.
        room.arcade = false;
        const BuiltHall laid(room, {door});
        double foot = 1e9;
        each_face(laid.relief, [&](const Corner* quad, const Seen& seen) {
            if (seen.side != WallMark::kNorth || seen.y >= kInside * kTile || seen.x < from || seen.x > to) return;
            for (int i = 0; i < 4; i++) foot = std::min(foot, static_cast<double>(quad[i].z));
        });
        check(std::fabs(foot - opens) < 0.01, name + ": over a door its stones begin at " + std::to_string(foot) + " instead of " + std::to_string(opens));
    }
}

void test_carpet() {
    constexpr int kLeft = 8, kTop = 9, kWide = 5, kTall = 3;  // in the room, without the ceiling around it
    Room room = make_hall(0, false);
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    for (const bool around : {false, true}) {
        AllAround::set(around);
        ReliefBuilder builder(cells.grid, {}, false);
        GroundForm form;
        form.columns = form.rows = kHallSize;
        form.cloth.resize(kHallSize * kHallSize);
        for (int i = 0; i < kWide * kTall; i++) form.cloth[static_cast<size_t>((kTop + i / kWide) * kHallSize + kLeft + i % kWide)] = 1;
        builder.set_ground(true, std::vector<uint8_t>(kHallSize * kHallSize, 1), form, false);
        while (builder.step()) {}
        const Relief relief = builder.take();
        double sides[4] = {};  // so long are they: in the north, in the south, in the west and in the east
        for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
            const Corner* const at = &relief.corners[quad];
            const auto [low, high] = std::minmax({at[0].z, at[1].z, at[2].z, at[3].z});
            if (std::fabs(low) > 0.001f || std::fabs(high - GroundForm::kCloth) > 0.001f) continue;
            const Vector faces = cross(place_of(at[1]) - place_of(at[0]), place_of(at[3]) - place_of(at[0]));
            const double wide = std::max(std::fabs(static_cast<double>(at[0].x - at[1].x)), std::fabs(static_cast<double>(at[0].y - at[1].y)));
            sides[std::fabs(faces.y) > std::fabs(faces.x) ? (faces.y > 0 ? 0 : 1) : faces.x > 0 ? 2 : 3] += wide;
        }
        const std::string name = around ? "for an eye that goes around a carpet has " : "a carpet has ";
        check(sides[1] == kWide * kTile && sides[2] == kTall * kTile && sides[3] == kTall * kTile, name + "its sides in the south, in the west and in the east");
        check(sides[0] == (around ? kWide * kTile : 0), name + (around ? "one" : "none") + " in the north, " + std::to_string(sides[0]) + " pixels long");
    }
}

// The next room breaks the stones of a cliff by itself, so each has an end. The lowest ones stand a little beyond their tile, and so does the ground.
void test_cliffs(int kind) {
    constexpr int kWay = 12, kWide = 8;  // the first of so many rows of tiles of a way that leads out of the room, to the east
    constexpr double kEdge = kHallSize * kTile, kUnder = kWay * kTile, kBeyond = 2;
    Room room = make_hall(kind, false);
    for (int row = kWay; row < kWay + kWide; row++) {
        for (int column = kHallSize - kInside; column < kHallSize; column++) room.at(Map::kCeiling, column, row) = room.at(Map::kWalls, column, row) = 0;
    }
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    for (const bool around : {false, true}) {
        AllAround::set(around);
        ReliefBuilder builder(cells.grid, {}, true);
        while (builder.step()) {}
        const Relief relief = builder.take();
        const std::string name = around ? "for an eye that goes around " : "for the one above ";
        // The one that looks to the south is cut there, and that which looks to the north has whole stones, which reach beyond.
        bool closed = true, reaches = false, below = false, beside = false, open = false;
        for (double high = 3; high < kHigh - 3; high += 3) {
            bool found = false;
            for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
                const Corner* const at = &relief.corners[quad];
                const bool is_south = static_cast<double>(at[0].y) > (kWay + kWide / 2) * kTile;
                reaches |= is_south && static_cast<double>(at[0].x) > kEdge + 3 && static_cast<double>(at[0].z) > 3 && static_cast<double>(at[0].z) < kHigh - 3;
                if (is_south || std::any_of(at, at + 4, [](const Corner& corner) { return std::fabs(static_cast<double>(corner.x) - kEdge) > 0.05; })) continue;
                const auto [low, top] = std::minmax({at[0].z, at[1].z, at[2].z, at[3].z});
                const double wide = std::fabs(static_cast<double>(at[0].y - at[3].y));
                found |= static_cast<double>(low) <= high && static_cast<double>(top) >= high && wide >= 5;
            }
            closed &= found;
        }
        for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
            const Corner* const at = &relief.corners[quad];
            if (std::any_of(at, at + 4, [](const Corner& corner) { return corner.z >= 0 || corner.z < -1; })) continue;
            const auto has = [&](double x, double y) {
                return x >= static_cast<double>(at[1].x) && x < static_cast<double>(at[0].x) && y >= static_cast<double>(at[0].y) && y < static_cast<double>(at[2].y);
            };
            below |= has(kEdge - 30, kUnder - 6);
            beside |= has(kEdge - 30, kUnder + kBeyond);
            open |= has(kEdge - 30, kUnder + 2 * kTile);
        }
        check(closed == around && (reaches || !around), name + "the cliffs at the edge of a room have " + (around ? "ends" : "none"));
        check(below == around && beside == around && !open, name + "there is " + (around ? "ground" : "none") + " below them, and a little further");
        if (!around) continue;
        // Its walls in the south and at the sides come from two hands, and lean back each in its own way.
        constexpr double kAway = 40, kSouth = (kHallSize - kInside) * kTile;
        Sight west({kInside * kTile + kAway, kSouth - kAway, 20}, 3);
        for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
            const Corner* const at = &relief.corners[quad];
            const Corner turned[] = {at[0], at[3], at[2], at[1]};
            west.add(at);
            west.add(turned);
        }
        const int bare = west.bare([&](const Vector& eye, const Vector& way) {
            const double z = eye.z + way.z * kAway;
            return z > 1 && z < kHigh - 6;
        });
        check(bare == 0, "around the corner of a cliff " + std::to_string(bare) + " places are bare");
    }
}

// Where a room under the open sky has no cliff at its edge the next one begins, so nothing stands there.
void test_open_edge(int kind) {
    constexpr int kWay = 12, kWide = 8;  // the first of so many columns that lead out of the room, to the south
    constexpr double kEdge = kHallSize * kTile, kNear = kTile - 1;
    Room room = make_hall(kind, false);
    for (int row = kHallSize - kInside; row < kHallSize; row++) {
        for (int column = kWay; column < kWay + kWide; column++) room.at(Map::kCeiling, column, row) = room.at(Map::kWalls, column, row) = 0;
    }
    ReliefBuilder builder(read_cells(Sheet(), room.tiles()).grid, {}, true);
    while (builder.step()) {}
    const Relief relief = builder.take();
    int stones = 0;
    for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
        const Corner* const at = &relief.corners[quad];
        const bool is_there = std::all_of(at, at + 4, [](const Corner& corner) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y);
            return std::fabs(y - kEdge) < kNear && x > (kWay + 1) * kTile && x < (kWay + kWide - 1) * kTile;  // Those at its sides stand out a little.
        });
        stones += is_there && std::any_of(at, at + 4, [](const Corner& corner) { return corner.z > 4; });
    }
    check(stones == 0, std::to_string(stones) + " stones of a cliff stand where a room is open to the next one");
}

// Whoever goes through a door in a cliff walks into it, and the eye comes after him: no stone is left before the way, and all of those around it are.
void test_doors_in_cliffs(int kind) {
    constexpr double kAway = 40, kEdge = 3, kLine = kInside * kTile, kTop = kHigh * (1 - ClosedWalls::kRow / Door::kDeep);
    Door door;
    door.x = kLine - Door::kDeep, door.y = 14 * kTile, door.across = -1;
    const Room room = make_hall(kind, false);
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    ReliefBuilder builder(cells.grid, {}, true);
    builder.set_doors({door});
    while (builder.step()) {}
    const Relief relief = builder.take();
    const Vector eye{kLine + kAway, door.y + Door::kWide / 2, 14};
    Sight stones(eye, 3), nothing(eye, 3);
    for (const Relief::Part& part : relief.parts) {
        for (size_t quad = part.first; part.layer == Relief::kSteep && quad < part.first + part.count; quad++) {
            const Corner* const at = &relief.corners[4 * quad];
            const Corner turned[] = {at[0], at[3], at[2], at[1]};
            stones.add(at);
            stones.add(turned);
        }
    }
    const auto is_in = [&](const Vector& at, double less) { return at.y > door.y + ClosedWalls::kLeft + less && at.y < door.y + ClosedWalls::kRight - less && at.z < kTop - less; };
    const auto opens = [&](const Vector& from, const Vector& way) { return is_in(from + way * kAway, kEdge) && from.z + way.z * kAway > kEdge; };
    const auto stays = [&](const Vector& from, const Vector& way) {
        const Vector at = from + way * kAway;
        return at.z > 1 && at.z < kHigh - 6 && !is_in(at, -kEdge);
    };
    const int open = stones.bare(opens), all = nothing.bare(opens), bare = stones.bare(stays);
    check(all > 0 && open == all, "stones of a cliff are before a door at " + std::to_string(all - open) + " places");
    check(bare == 0, "and " + std::to_string(bare) + " are bare around it");
}

// The canvas of a wall holds only two sides of the way in which a stone looks, and the third is always up.
void test_ways() {
    const Vector up = unit({0.3, 0.2, 0.9}), down = unit({0.3, -0.2, -0.9}), deep{0, 0, -1};
    const auto are_same = [](const Vector& a, const Vector& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) < 1e-9; };
    const Vector told = WallCourses::told(down);
    check(are_same(WallCourses::told(up), up), "what looks up says so");
    check(told.z == 0 && std::fabs(std::hypot(told.x, told.y) - 1) < 1e-9 && told.x * down.y == told.y * down.x && told.x > 0, "what looks down says to which side");
    check(WallCourses::told(deep).z == 0, "and never that it looks up");
    AllAround::set(false);
    check(are_same(WallCourses::told(down), down), "for the eye above all is as it was");
    AllAround::set(true);
}

// What one sees of the light of a tall window in the air ends where a wall begins, and nowhere before that. Behind a wall it would be lost.
void test_light_in_air() {
    constexpr RoomWindow::Style kStyle = RoomWindow::kTall;
    constexpr double kNear = 6, kSteps = 4;  // before a wall, and as far as it looks for that from one place to the next, there and back
    const Room room = make_hall(0, false);
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    ReliefBuilder builder(cells.grid, {}, false);
    while (builder.step()) {}
    const Relief relief = builder.take();
    const Walls& walls = *relief.walls;
    RoomWindows windows = find_windows(room.tiles(), relief, cells.hangings, kStyle, 0);
    const std::vector<UpperStorey::Run> runs = find_upper_runs(walls);
    int sunny = 0, hidden = 0, early = 0, ends = 0, outside = 0;
    // Whether four places go around as those of a floor do for whoever stands on it (add_ground_below)
    const auto is_seen_from = [](const Vector& eye, const Vector& a, const Vector& b, const Vector& c) { return dot(cross(b - a, c - a), a - eye) > 0; };
    check(is_seen_from({4, 4, 30}, {8, 0, 0}, {0, 0, 0}, {0, 8, 0}), "a floor is seen from above");
    for (const bool steep : {true, false}) {
        if (!steep) windows.across *= 4, windows.down *= 4;  // so far that it gets to the walls on the other side
        end_at_walls(windows, walls);
        for (const RoomWindow& window : windows.all) {
            if (!window.sunny) continue;
            sunny++;
            const double half = static_cast<double>(shape_of(kStyle).half), tall = static_cast<double>(shape_of(kStyle).tall), out = UpperStorey::kBehind + static_cast<double>(shape_of(kStyle).deep);
            check(window.in_air.over_foot >= 0 && static_cast<double>(window.in_air.over_foot) < tall / 3, "most of a tall window throws its light over the wall below");
            // Looked at from the front a pane right in its wall is lost behind that, and so is what of its light is still in the opening.
            const double deep = static_cast<double>(shape_of(kStyle).deep), leaves = (static_cast<double>(windows.across) * window.out.x + static_cast<double>(windows.down) * window.out.y) * static_cast<double>(window.in_air.begins);
            const RoomWindow::Way pane = window.at(0, 0, deep);
            double gap = 1e9;
            for (const UpperStorey::Run& run : runs) {
                const bool is_north = run.side == WallFrame::kNorth;
                if (run.side == window.side) gap = std::min(gap, std::fabs((is_north ? pane.y : pane.x) - run.at));
            }
            check(gap > 0.2 && gap < 1, "a tall window lies a little before its wall: " + std::to_string(gap));
            check(leaves > deep && leaves < deep + 1, "its light begins right before the pane: " + std::to_string(leaves - deep));
            const auto place_of = [&](const Corner& corner) {
                const RoomWindow::Way from = window.at(static_cast<double>(corner.x) * half, static_cast<double>(corner.y) * tall, 0);
                const double fallen = static_cast<double>(corner.z) * tall;
                return Vector{from.x + static_cast<double>(windows.across) * fallen, from.y + static_cast<double>(windows.down) * fallen, from.z - fallen};
            };
            const std::array<Corner, 24> sides = shaft_sides();
            for (size_t i = 0; i < sides.size(); i += 4) outside += !is_seen_from(place_of({0, 0, 0.5f, 0, 0, 0}), place_of(sides[i]), place_of(sides[i + 1]), place_of(sides[i + 2]));
            for (int edge = 0; edge < 4; edge++) {
                const RoomWindow::Way from = window.at(edge % 2 ? half : -half, edge < 2 ? -tall : tall - static_cast<double>(window.in_air.over_foot), 0);
                const auto at = [&](double fallen) { return Vector{from.x + static_cast<double>(windows.across) * fallen, from.y + static_cast<double>(windows.down) * fallen, from.z - fallen}; };
                const auto is_hidden = [&](const Vector& place) {
                    Walls::Place foot;
                    if (!walls.find_foot(place.x, place.y, foot)) return false;
                    const double inside = std::hypot(foot.x - place.x, foot.y - place.y);
                    return place.z < walls.base() + kHigh * std::min(inside / kTile, 1.0) || (place.z > kHigh && inside > kTile);
                };
                const double all = from.z - walls.base(), last = all * static_cast<double>(window.in_air.reach[edge]);
                for (double fallen = 0; fallen < last; fallen += 0.5) {
                    const Vector place = at(fallen);
                    const double before = (place.x - from.x) * window.out.x + (place.y - from.y) * window.out.y;
                    hidden += before > out && is_hidden(place);
                }
                if (window.in_air.reach[edge] >= 1) continue;
                ends++;
                early += !is_hidden(at(last + kSteps + kNear / std::hypot(static_cast<double>(windows.across), static_cast<double>(windows.down), 1.0)));
            }
        }
    }
    check(sunny > 0 && ends > 0, "light in the air gets to walls in " + std::to_string(ends) + " places");
    check(hidden == 0, "of it " + std::to_string(hidden) + " places are behind a wall");
    check(early == 0, "and it ends too early at " + std::to_string(early));
    check(outside == 0, std::to_string(outside) + " of its sides are only seen from outside, where the eye is not");
}

// An interior wall standing in a room separates its dark upper storey (`part.above`) and closes its crown with finished stone (zero gaps when `above` is gone),
// while outer walls and an outer corner block keep their upper storey intact so no void opens behind them.
void test_inner_wall_crown() {
    Room room = make_hall(1, false);
    add_wall(room, 1, kWall);
    const BuiltHall built(room);
    const double base = built.relief.walls->base(), crown = base + kHigh;
    const double left = kWall.left() * kTile, right = (kWall.left() + kWall.wide) * kTile;
    const double top = kWall.top() * kTile, bottom = (kWall.top() + kWall.tall) * kTile;
    int above_parts = 0, high_kept_inner = 0;
    for (const Relief::Part& part : built.relief.parts) {
        if (part.above) {
            above_parts++;
            continue;
        }
        for (uint32_t at = part.first * 4; at < (part.first + part.count) * 4; at++) {
            const Corner& c = built.relief.corners[at];
            const bool on_inner = c.x > left - 2 && c.x < right + 2 && c.y > top - 2 && c.y < bottom + 2;
            high_kept_inner += on_inner && c.z > crown + 3;
        }
    }
    check(above_parts >= 4, "an interior wall separates its upper storey on all four sides: " + std::to_string(above_parts));
    check(high_kept_inner == 0, "when its upper storey is gone no corner of the interior wall rises above its crown: " + std::to_string(high_kept_inner));

    // Looking down onto the interior wall's crown without `part.above` shows a closed stone top with no gaps.
    Sight sight({(left + right) / 2, bottom + 30, crown + 60}, 0);
    for (const Relief::Part& part : built.relief.parts) {
        if (part.above) continue;
        for (uint32_t q = 0; q < part.count; q++) sight.add(&built.relief.corners[(part.first + q) * 4]);
    }
    constexpr double kIn = 4;
    const int bare = sight.bare([&](const Vector& eye, const Vector& way) {
        if (way.z >= -1e-6) return false;
        const Vector at = eye + way * ((crown - 2 - eye.z) / way.z);
        return at.x > left + kIn && at.x < right - kIn && at.y > top + kIn && at.y < bottom - kIn;
    });
    check(bare < 20, "its finished stone crown has no gaps from above: " + std::to_string(bare));

    // A hall with no interior wall (only outer walls and an outer L-corner) never marks any upper storey as `above`.
    Room l_room = make_hall(1, false);
    for (int row = 18; row < kHallSize; row++) {
        for (int column = 18; column < kHallSize; column++) l_room.at(Map::kCeiling, column, row) = sheet_tile(left_of(1) + 8, top_of(1) + 2);
    }
    const BuiltHall l_built(l_room);
    int l_above = 0;
    for (const Relief::Part& part : l_built.relief.parts) l_above += part.above;
    check(l_above == 0, "an outer L-corner never drops its upper storey: " + std::to_string(l_above));
}

}  // namespace

int main() {
    AllAround::set(true);
    test_light_in_air();
    test_gaps();
    test_outside();
    test_under_the_sky();
    test_inner_wall_crown();
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!is_crag(kind)) continue;
        test_cliffs(kind);
        test_open_edge(kind);
        test_doors_in_cliffs(kind);
    }
    test_ways();
    test_houses();
    test_carpet();
    return result();
}
