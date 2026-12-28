// Rooms as tiles, for the tests of what is built from them (view_rooms.cpp, view_stones.cpp, view_feet.cpp, view_windows.cpp): how they are written
// down, and what one sees of their walls.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "view/relief.h"
#include "view/room_cells.h"
#include "view/vector.h"
#include "view/wall_frame.h"

namespace beyond {

using Map = RoomTiles::Map;

struct Thing {
    bool curtain = false;
    double x = 0, y = 0;
    WallFrame::Side side = WallFrame::kNorth;
};

// What the game lets nobody walk through
struct Obstacle {
    double left = 0, top = 0, right = 0, bottom = 0;
    int level = 1;       // 0 on the lower floor, 1 on the upper one, 2 on both
    bool thing = false;  // one of the game's objects, and no wall or tile
};

struct Room {
    int columns = 0, rows = 0;
    bool outdoors = false, house = false, arcade = false, dark = false;
    std::array<std::vector<uint32_t>, RoomTiles::kMaps> maps;
    std::vector<Door> doors;
    std::vector<Thing> things;
    std::vector<Obstacle> obstacles;
    std::vector<Stairs> stairs;

    void begin(int wide, int tall) {
        columns = wide;
        rows = tall;
        for (std::vector<uint32_t>& map : maps) map.assign(static_cast<size_t>(columns * rows), 0);
    }
    uint32_t& at(Map map, int column, int row) { return maps[map][static_cast<size_t>(row * columns + column)]; }
    RoomTiles tiles() const {
        RoomTiles all;
        for (size_t map = 0; map < maps.size(); map++) all.maps[map] = {maps[map].data(), columns, rows};
        all.columns = columns;
        all.rows = rows;
        all.is_outdoors = outdoors;
        all.is_arcade = arcade;
        all.doors = doors;
        constexpr float kSide = 4 * kTile;  // as in level.cpp
        for (const Thing& thing : things) {
            const float x = static_cast<float>(thing.x), y = static_cast<float>(thing.y);
            all.hung.push_back({x, y, x + kSide, y + kSide});
        }
        return all;
    }
};

inline Door read_door(std::istringstream& words) {
    double left = 0, top = 0, right = 0;
    int level = 1, status = 0;
    Door door;
    words >> door.x >> door.y >> left >> top >> right >> level >> status;
    constexpr double kBeside = 20, kPast = 50;  // as in level.cpp
    if (left < -kBeside) door.across = -1;
    else if (right > kPast) door.across = 1;
    else door.down = top < -kBeside ? -1 : 1;
    door.lower = level != 1;
    door.status = static_cast<Door::Status>(status);
    door.secret = door.status == Door::kSecret;
    return door;
}

inline Thing read_thing(std::istringstream& words, bool curtain) {
    Thing thing;
    std::string side;
    words >> thing.x >> thing.y >> side;
    thing.curtain = curtain;
    enum { kTop = 1, kBottom, kLeft };  // the walls as the game counts them. The right one comes last
    const auto is = [&](const char* word, int number) { return side == word || side == std::to_string(number); };
    thing.side = is("Top", kTop) ? WallFrame::kNorth : is("Bottom", kBottom) ? WallFrame::kSouth : is("Left", kLeft) ? WallFrame::kWest : WallFrame::kEast;
    return thing;
}

// A file as the command "keep" of the staged scripts prints it (engine/tools/stage).
inline bool read(const std::string& name, Room& room) {
    std::ifstream file(name);
    int columns = 0, rows = 0, kind = 0, sort = 0;
    std::string line;
    if (!std::getline(file, line) || !(std::istringstream(line) >> columns >> rows >> kind >> sort) || columns <= 0 || rows <= 0) return false;
    room.begin(columns, rows);
    constexpr int kVillage = 4, kTownOfDwarves = 5;
    room.outdoors = kind == kVillage && sort == 0;
    room.house = (kind == kVillage || kind == kTownOfDwarves) && sort == 1;
    size_t map = 0;
    while (std::getline(file, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        if (what == "map" && map < room.maps.size()) {
            size_t at = 0;
            unsigned long tile = 0, count = 0;
            for (char star = 0; words >> tile >> star >> count;) {
                for (; count > 0 && at < room.maps[map].size(); count--) room.maps[map][at++] = static_cast<uint32_t>(tile);
            }
            map++;
        } else if (what == "dark") {
            room.dark = true;
        } else if (what == "door") {
            room.doors.push_back(read_door(words));
        } else if (what == "light" || what == "curtain") {
            room.things.push_back(read_thing(words, what == "curtain"));
        } else if (what == "solid") {
            Obstacle obstacle;
            int number = 0;
            std::string name;
            words >> obstacle.left >> obstacle.top >> obstacle.right >> obstacle.bottom >> obstacle.level >> number >> name;
            obstacle.thing = !number && name != "none";
            room.obstacles.push_back(obstacle);
        } else if (what == "stair") {
            constexpr int kToNorth = 8;  // as the game counts them
            Stairs stairs;
            int number = 0;
            words >> stairs.x >> stairs.y >> stairs.height >> number;
            stairs.north = number == kToNorth;
            room.stairs.push_back(stairs);
        }
    }
    // Of a door that somebody has found the wall is gone, unless it was only an illusion.
    for (Door& door : room.doors) {
        const int column = static_cast<int>(door.x) / kTile + (door.across > 0 ? 0 : 1), row = static_cast<int>(door.y) / kTile + (door.down > 0 ? 0 : 1);
        const bool is_there = door.status == Door::kFound && column >= 0 && row >= 0 && column < columns && row < rows && map == room.maps.size();
        if (is_there && Sheet::is_wall(room.at(door.lower ? Map::kWallsLower : Map::kWalls, column, row))) door.secret = true;
    }
    return map == room.maps.size();
}

// Corners that lie nowhere near the room. A single one draws a stripe over the whole picture.
inline int count_astray(const std::string& name, const Room& room, const Relief& relief) {
    constexpr double kAround = 100, kHighest = 100, kDeepest = 200;
    int count = 0;
    for (const Corner& corner : relief.corners) {
        const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z);
        if (x > -kAround && x < room.columns * kTile + kAround && y > -kAround && y < room.rows * kTile + kAround && z > -kDeepest && z < kHighest) continue;
        if (!count++) printf("%s: a corner of a wall lies at %g,%g,%g\n", name.c_str(), x, y, z);
    }
    return count;
}

// --- What one sees ----------------------------------------------------------------------------------------------------

// What the camera sees of the walls and floors of one screen, twice as fine as the game's pixels. It stands far to the south and looks
// down.
class Coverage {
public:
    Coverage(double middle_x, double middle_y) : x_(middle_x), y_(middle_y), covered_(static_cast<size_t>(kWide * kTall), kNothing) {}

    void add(const Corner (&around)[4]) {
        Spot spots[4];
        for (int i = 0; i < 4; i++) spots[i] = spot_of({static_cast<double>(around[i].x), static_cast<double>(around[i].y), static_cast<double>(around[i].z)});
        add(spots[0], spots[1], spots[2]);
        add(spots[0], spots[2], spots[3]);
    }
    // The number of places that nothing covers although they lie inside. `is_open` says where one may look down past the floor, and
    // `is_outside` where a place lies between walls that is as empty as what is around the room.
    template <class IsOpen, class IsOutside>
    int count_holes(const IsOpen& is_open, const IsOutside& is_outside, double& x, double& y) {
        for (int i = 0; i < kWide; i++) fill(i, 0), fill(i, kTall - 1);
        for (int i = 0; i < kTall; i++) fill(0, i), fill(kWide - 1, i);
        for (int i = 0; i < kWide * kTall; i++) {
            const Vector floor = floor_at(i % kWide, i / kWide);
            if (covered_[static_cast<size_t>(i)] == kNothing && is_outside(floor.x, floor.y)) fill(i % kWide, i / kWide);
        }
        int holes = 0;
        for (int i = 0; i < kWide * kTall; i++) {
            if (covered_[static_cast<size_t>(i)] != kNothing) continue;
            const Vector floor = floor_at(i % kWide, i / kWide);
            if (is_open(floor.x, floor.y)) continue;
            if (!holes++) x = floor.x, y = floor.y;
        }
        return holes;
    }

private:
    static constexpr int kFine = 2, kMargin = 40, kWide = (256 + 2 * kMargin) * kFine, kTall = (224 + 2 * kMargin) * kFine;
    static constexpr double kCos = 0.829, kSin = 0.559, kAway = 460;
    enum : uint8_t { kNothing, kCovered, kOutside };
    struct Spot { double x, y; };

    Spot spot_of(const Vector& at) const {
        const double right = at.x - x_, down = at.y - y_, far = kAway - down * kSin - at.z * kCos;
        return {(128 + kMargin + right * kAway / far) * kFine, (112 + kMargin + (down * kCos - at.z * kSin) * kAway / far) * kFine};
    }
    // The place on the upper floor that lies there
    Vector floor_at(int x, int y) const {
        const double across = ((x + 0.5) / kFine - 128 - kMargin) / kAway, below = ((y + 0.5) / kFine - 112 - kMargin) / kAway;
        const double down = below * kAway / (kCos + below * kSin), far = kAway - down * kSin;
        return {x_ + across * far, y_ + down, 0};
    }
    void add(const Spot& a, const Spot& b, const Spot& c) {
        const double turn = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::abs(turn) < 1e-9) return;
        const auto low = [](double p, double q, double r, int least) { return std::max(static_cast<int>(std::floor(std::min({p, q, r}) - 0.5)), least); };
        const auto high = [](double p, double q, double r, int most) { return std::min(static_cast<int>(std::ceil(std::max({p, q, r}) - 0.5)), most); };
        constexpr double kLittle = -0.02;  // where two of them meet
        for (int y = low(a.y, b.y, c.y, 0); y <= high(a.y, b.y, c.y, kTall - 1); y++) {
            for (int x = low(a.x, b.x, c.x, 0); x <= high(a.x, b.x, c.x, kWide - 1); x++) {
                const auto beside = [&](const Spot& p, const Spot& q) { return ((q.x - p.x) * (y + 0.5 - p.y) - (q.y - p.y) * (x + 0.5 - p.x)) / turn; };
                if (beside(a, b) >= kLittle && beside(b, c) >= kLittle && beside(c, a) >= kLittle) covered_[static_cast<size_t>(y * kWide + x)] = kCovered;
            }
        }
    }
    void fill(int from_x, int from_y) {
        std::vector<std::pair<int, int>> open{{from_x, from_y}};
        while (!open.empty()) {
            const auto [x, y] = open.back();
            open.pop_back();
            if (x < 0 || y < 0 || x >= kWide || y >= kTall || covered_[static_cast<size_t>(y * kWide + x)] != kNothing) continue;
            covered_[static_cast<size_t>(y * kWide + x)] = kOutside;
            for (const auto& [across, down] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) open.push_back({x + across, y + down});
        }
    }

    double x_, y_;
    std::vector<uint8_t> covered_;
};

// Places where one sees the dark behind the world through a gap between stones.
inline int count_holes(const std::string& name, const Room& room, const CellGrid& grid, const Relief& relief) {
    constexpr int kScreenWide = 256, kScreenTall = 224;
    int count = 0;
    for (int top = 0; top == 0 || top + kScreenTall / 2 < room.rows * kTile; top += kScreenTall) {
        for (int left = 0; left == 0 || left + kScreenWide / 2 < room.columns * kTile; left += kScreenWide) {
            Coverage coverage(left + kScreenWide / 2, top + kScreenTall / 2);
            for (size_t i = 0; i + 3 < relief.corners.size(); i += 4) coverage.add({relief.corners[i], relief.corners[i + 1], relief.corners[i + 2], relief.corners[i + 3]});
            const auto column_of = [&](double x) { return static_cast<int>(std::floor((x - grid.x) / kTile)); };
            const auto row_of = [&](double y) { return static_cast<int>(std::floor((y - grid.y) / kTile)); };
            const auto is_open = [&](double x, double y) {
                for (int at = 0; at < 9; at++) {
                    const int column = column_of(x) + at % 3 - 1, row = row_of(y) + at / 3 - 1;
                    if (!grid.has(column, row)) return true;
                    if (!(grid.cell(column, row) & (kCellCover | kCellBed)) || (grid.cell(column, row) & (kCellRagged | kCellWater))) return true;
                }
                return false;
            };
            const auto is_outside = [&](double x, double y) {
                const int column = column_of(x), row = row_of(y);
                return relief.walls->kind(column, row) == Walls::kEmpty && (!relief.below || relief.below->kind(column, row) == Walls::kEmpty);
            };
            double x = 0, y = 0;
            const int holes = coverage.count_holes(is_open, is_outside, x, y);
            if (holes) printf("%s: %d holes, the first near %.0f,%.0f\n", name.c_str(), holes, x, y);
            count += holes;
        }
    }
    return count;
}

}  // namespace beyond
