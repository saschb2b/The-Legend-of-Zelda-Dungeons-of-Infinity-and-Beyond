// Where light gets into the rooms (view/windows.h): never through what is painted or hangs on a wall, never beside a door, and always onto a floor.
// Whatever is lit in a room (view/sunlight.h) is lit by the glass of a window that one sees, or by a hole above it, and houses have fires (view/fires.h).
// With a folder in KEPT it looks at all rooms of the game (view_test_room.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/fires.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/sunlight.h"
#include "view/upper_storey.h"
#include "view/windows.h"
#include "view_test_halls.h"
#include "view_test_room.h"
#include "view_wall_faces.h"

using namespace beyond;

namespace {

struct Sums {
    int rooms = 0, with_sun = 0, in_the_morning = 0, drawn = 0, built = 0, holes = 0, veiled = 0, fires = 0, wrong = 0;
};

// Whether the four corners of its frame lie on a wall that the camera sees.
bool is_on_wall(const RoomWindow& window, const WallFaceMap& faces) {
    const RoomWindow::Shape& shape = shape_of(window.style);
    for (const double across : {-1.0, 1.0}) {
        for (const double down : {-1.0, 1.0}) {
            if (!faces.has(window.at(across * (shape.half + shape.frame), down * (shape.tall + shape.frame), 0))) return false;
        }
    }
    return true;
}

// Far enough from every door, that a player never takes it for one or looks for one behind it.
double way_to_doors(const RoomWindow& window, const std::vector<Door>& doors) {
    double least = 1e6;
    for (const Door& door : doors) least = std::min(least, std::hypot(door.x + Door::kWide / 2 - window.middle.x, door.y + Door::kWide / 2 - window.middle.y));
    return least;
}

// Whether it is at the end of a wall that stands between two floors, where no sky can be behind it.
bool is_in_an_inner_wall(const RoomWindow& window, const Walls& walls) {
    constexpr double kBehind = 4 * kTile;
    const bool west = window.side == WallFrame::kWest;
    const int column = static_cast<int>(std::floor((window.middle.x - walls.x() - (west ? kBehind : 0)) / kTile)), row = static_cast<int>(std::floor((window.middle.y - walls.y() - (west ? 0 : kBehind)) / kTile));
    if (walls.kind(column, row) != Walls::kHigh) return false;
    const auto has_floor = [&](int way) {
        int x = column, y = row;
        while (walls.kind(x, y) == Walls::kHigh) (west ? y : x) += way;
        return walls.lies(x, y);
    };
    return has_floor(-1) && has_floor(1);
}

// From a lit place the line back to the sun goes through the glass of one of these windows, which looks into the picture.
bool is_from_a_window(const RoomWindows& windows, double x, double y, double z) {
    constexpr double kSoft = 3, kAtGlass = -1;
    return std::any_of(windows.all.begin(), windows.all.end(), [&](const RoomWindow& window) {
        const WallFrame::Side aside = windows.across < 0 ? WallFrame::kEast : WallFrame::kWest;
        if (!window.sunny || (!window.is_above() && window.side != WallFrame::kNorth && window.side != aside)) return false;
        const RoomWindow::Shape& shape = shape_of(window.style);
        // So far up that way it meets the plane of the glass.
        const RoomWindow::Way back{-windows.across, -windows.down, 1}, from{window.middle.x - x, window.middle.y - y, window.middle.z - z};
        const double way = dot(from, window.out) / dot(back, window.out);
        const RoomWindow::Way there = from_to(window.middle, {x + back.x * way, y + back.y * way, z + way});
        return way > kAtGlass && std::abs(dot(there, window.along)) < shape.half + kSoft && std::abs(dot(there, window.down)) < shape.tall + kSoft;
    });
}

// The parts of its glass whose light has to go through a wall on its way to a floor.
double through_walls(const RoomWindow& window, const RoomWindows& windows, const Walls& walls) {
    constexpr int kParts = 5;
    constexpr double kBefore = 8, kStairs = 3;
    const RoomWindow::Shape& shape = shape_of(window.style);
    int through = 0;
    for (int part = 0; part < kParts * kParts; part++) {
        const auto place = [&](int number, float half) { return ((number + 0.5) / kParts * 2 - 1) * half; };
        const RoomWindow::Way from = window.at(place(part % kParts, shape.half), place(part / kParts, shape.tall), 0);
        const double high = from.z - walls.base();
        bool stopped = false, beyond = false;
        for (double fallen = 1; fallen <= high; fallen++) {
            const RoomWindow::Way at{from.x + windows.across * fallen, from.y + windows.down * fallen, from.z - fallen};
            if (!window.is_above() && dot(from_to(window.middle, at), window.out) <= kBefore) continue;
            const bool is_floor = walls.kind(static_cast<int>(std::floor((at.x - walls.x()) / kTile)), static_cast<int>(std::floor((at.y - walls.y()) / kTile))) == Walls::kOpen;
            beyond = beyond || (stopped && is_floor);
            stopped = stopped || walls.height_at(at.x, at.y) > high - fallen + kStairs;
        }
        through += beyond;
    }
    return static_cast<double>(through) / (kParts * kParts);
}

// The places of a room that are lit from nowhere
std::vector<WallFrame::Place> find_unexplained(const RoomTiles& tiles, const RoomWindows& windows) {
    const Rectangle room{static_cast<float>(tiles.x), static_cast<float>(tiles.y), static_cast<float>(tiles.x + tiles.columns * kTile), static_cast<float>(tiles.y + tiles.rows * kTile)};
    std::vector<WallFrame::Place> wrong;
    for (float middle = room.top; middle < room.bottom; middle += 112) {
        const Sunlight light = sunlight_of(windows, room, 1, (room.left + room.right) / 2, middle);
        for (float y = room.top; y < room.bottom; y += 6) {
            for (float x = room.left; x < room.right; x += 6) {
                for (const float z : {0.0f, 20.0f, 40.0f}) {
                    if (light.through(x, y, z) > 0.4f && !is_from_a_window(windows, x, y, z)) wrong.push_back({x, y, z});
                }
            }
        }
    }
    return wrong;
}

// Its light goes through no wall, and nothing is lit without it.
void look_at_light(const std::string& name, const RoomTiles& tiles, const Relief& relief, const RoomWindows& windows, Sums& sums) {
    constexpr double kFew = 0.25;
    for (const RoomWindow& window : windows.all) {
        const double through = window.sunny ? through_walls(window, windows, *relief.walls_of(window.lower)) : 0;
        if (through <= kFew) continue;
        printf("%s: %.0f of 100 parts of the light at %.0f,%.0f,%.0f go through a wall\n", name.c_str(), through * 100, window.middle.x, window.middle.y, window.middle.z);
        sums.wrong++;
    }
    if (const std::vector<WallFrame::Place> places = find_unexplained(tiles, windows); !places.empty()) {
        printf("%s: %zu places are lit from nowhere, one is %.0f,%.0f,%.0f\n", name.c_str(), places.size(), places.front().x, places.front().y, places.front().z);
        sums.wrong++;
    }
}

void look_at(const std::string& name, const Room& room, int floor, uint32_t dice, Sums& sums) {
    static const Sheet sheet;
    const RoomTiles tiles = room.tiles();
    RoomCells cells = read_cells(sheet, tiles);
    const Relief relief = build_relief(cells.grid, {}, room.outdoors);
    if (!relief.indoors || !relief.walls) return;
    const RoomWindows windows = find_windows(tiles, relief, cells.hangings, windows_on(floor, room.house), dice);
    const WallFaceMap faces(relief);
    sums.rooms++;
    int sunny = 0;
    for (const RoomWindow& window : windows.all) {
        sunny += window.sunny;
        (window.is_above() ? sums.holes : window.drawn ? sums.drawn : sums.built)++;
        sums.veiled += window.veils > 0;
        constexpr double kFromDoors = 28;
        const bool good = window.is_above() || window.side == WallFrame::kSouth || is_on_wall(window, faces), far = window.is_above() || window.drawn || way_to_doors(window, room.doors) > kFromDoors;
        if (!good || !far) {
            printf("%s: a window at %.0f,%.0f,%.0f %s\n", name.c_str(), window.middle.x, window.middle.y, window.middle.z, good ? "is too near to a door" : "is not on its wall");
            sums.wrong++;
        }
        if (!window.is_above() && !window.drawn && is_in_an_inner_wall(window, *relief.walls_of(window.lower))) {
            printf("%s: a window at %.0f,%.0f is at the end of a wall between two floors\n", name.c_str(), window.middle.x, window.middle.y);
            sums.wrong++;
        }
    }
    sums.with_sun += sunny > 0;
    look_at_light(name, tiles, relief, windows, sums);
    if (room.house) {
        const RoomWindows morning = in_the_morning(windows, relief);
        sums.in_the_morning += std::any_of(morning.all.begin(), morning.all.end(), [](const RoomWindow& window) { return window.sunny; });
        look_at_light(name + " in the morning", tiles, relief, morning, sums);
    }
    std::vector<RoomFire> fires;
    if (room.house) fires = find_fires(build_props(std::move(cells.props), tiles.columns, tiles.rows, tiles.x, tiles.y, false));
    sums.fires += static_cast<int>(fires.size());
    constexpr int kMines = 10;  // no window under ground, and the shop there has nothing that burns
    if (room.house && floor != kMines && sunny == 0 && fires.empty()) {
        printf("%s: neither the sun nor a fire lights this house\n", name.c_str());
        sums.wrong++;
    }
    if (!std::getenv("TELL")) return;
    printf("%s: light falls %.1f,%.1f:", name.c_str(), windows.across, windows.down);
    for (const RoomWindow& window : windows.all) {
        constexpr const char* kSides[] = {"north", "south", "west", "east"};
        printf(" %s%s %.0f,%.0f,%.0f%s", window.is_above() ? "above" : kSides[window.side], window.drawn ? " drawn" : "", window.middle.x, window.middle.y, window.middle.z, window.sunny ? "" : " (sky)");
    }
    for (const RoomFire& fire : fires) {
        constexpr const char* kNames[] = {"hearth", "stove", "hot plate", "forge", "candle", "iron", "lava"};
        printf(" %s %.0f,%.0f,%.0f", kNames[fire.kind], fire.x, fire.y, fire.z);
    }
    printf("\n");
}

void test_files(const char* folder) {
    std::map<int, Sums> floors;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        const std::string name = entry.path().stem().string();
        Room room;
        if (entry.path().extension() != ".txt" || !read(entry.path().string(), room)) {
            check(false, entry.path().string() + " is no room");
            continue;
        }
        const int floor = std::atoi(name.c_str());
        // A roof may be broken in several ways.
        const uint32_t ways = windows_on(floor, room.house) == RoomWindow::kBroken ? 16 : 1;
        for (uint32_t dice = 0; dice < ways; dice++) look_at(name, room, floor, dice, floors[floor]);
    }
    int wrong = 0;
    for (const auto& [floor, sums] : floors) {
        printf("floor %2d: %3d rooms between walls, %3d with sun (%d in the morning), %3d drawn windows, %3d built, %3d holes (%d before curtains), %3d fires\n", floor, sums.rooms, sums.with_sun, sums.in_the_morning,
               sums.drawn, sums.built, sums.holes, sums.veiled, sums.fires);
        wrong += sums.wrong;
    }
    check(wrong == 0, "every window is on its wall and away from doors, and whatever is lit has its light from one or from a fire");
}

// The walls around a hall have windows, a wall that goes from there into it has none at its end.
void test_inner_walls() {
    for (const InnerWall& wall : {InnerWall{6, 12, InnerWall::kNorth}, InnerWall{12, 7, InnerWall::kWest}}) {
        Room room = make_hall(0, false);
        add_wall(room, 0, wall);
        const BuiltHall built(room);
        const RoomWindows windows = find_windows(room.tiles(), built.relief, built.cells.hangings, RoomWindow::kArched, 0);
        const auto is_in_it = [&](const RoomWindow& window) {
            const double x = window.middle.x / kTile - wall.left(), y = window.middle.y / kTile - wall.top();
            return x > 0 && y > 0 && x < wall.wide && y < wall.tall;
        };
        check(!windows.all.empty(), "a hall with a wall in it has windows");
        check(std::none_of(windows.all.begin(), windows.all.end(), is_in_it), "there is none at the end of a wall that goes into the hall from the " + std::string(wall.from == InnerWall::kNorth ? "north" : "west"));
    }
}

// The sun goes around a house: in the morning its light comes through the wall at the right.
void test_morning() {
    const Room room = make_hall(0, false);
    const BuiltHall built(room);
    const Walls& walls = *built.relief.walls;
    RoomWindows noon = find_windows(room.tiles(), built.relief, built.cells.hangings, RoomWindow::kArched, 0);
    const auto west = std::find_if(noon.all.begin(), noon.all.end(), [](const RoomWindow& window) { return window.side == WallFrame::kWest; });
    check(west != noon.all.end(), "a hall has a window at the left");
    if (west == noon.all.end()) return;
    RoomWindow east = *west;  // and this one another at the right, right across from it
    east.side = WallFrame::kEast;
    east.sunny = false;
    east.middle.x = 2 * walls.x() + walls.width() * kTile - east.middle.x;
    for (RoomWindow::Way* const way : {&east.along, &east.down, &east.out}) way->x = -way->x;
    noon.all.push_back(east);
    const RoomWindows morning = in_the_morning(noon, built.relief);
    check(morning.all.size() == noon.all.size() && morning.across < 0 && morning.down > 0, "then it falls to the left");
    check(morning.all.back().sunny && morning.all.back().fallen > 0, "through the window at the right");
    check(std::none_of(morning.all.begin(), morning.all.end(), [](const RoomWindow& window) { return window.sunny && window.side == WallFrame::kWest; }), "and through none at the left");
    check(find_unexplained(room.tiles(), morning).empty(), "and nothing else is lit");
}

// One in the upper storey of a hall stands upright behind the crown of the wall below. It begins there or in that wall, and its light gets over the sill and into
// the room.
void test_tall_windows() {
    constexpr RoomWindow::Style style = RoomWindow::kTall;
    const Room room = make_hall(0, false);
    const BuiltHall built(room);
    const RoomWindows windows = find_windows(room.tiles(), built.relief, built.cells.hangings, style, 0);
    const Walls& walls = *built.relief.walls;
    const double crown = walls.base() + walls.high();
    check(!windows.all.empty(), "a hall has tall windows");
    int sunny = 0;
    for (const RoomWindow& window : windows.all) {
        const RoomWindow::Shape& shape = shape_of(window.style);
        const double foot = window.at(0, shape.tall, 0).z, top = window.at(0, -shape.tall, 0).z;
        check(foot > crown && foot < crown + 4 && top > crown + 40, "it begins on the ledge of the wall and goes up high above that");
        check(window.down.z == -1 && window.out.z == 0, "it stands upright");
        const double back = UpperStorey::kBehind + static_cast<double>(shape.deep), lean = (window.side == WallFrame::kNorth ? walls.lean() : walls.lean_aside()) * kTile;
        const RoomWindow::Way before = window.at(0, 0, back + lean - 0.5), after = window.at(0, 0, back + lean + 0.5);
        check(walls.height_at(before.x, before.y) > 0 && walls.height_at(after.x, after.y) <= 0, "the crown of the wall is right before the storey that it is in");
        sunny += window.sunny;
        for (const double down : {0.2, -0.3, -0.9}) {
            const RoomWindow::Way from = window.at(0, down * static_cast<double>(shape.tall), 0);
            const double fallen = from.z - walls.base(), x = from.x + static_cast<double>(windows.across) * fallen, y = from.y + static_cast<double>(windows.down) * fallen;
            const bool is_floor = walls.lies(static_cast<int>(std::floor((x - walls.x()) / kTile)), static_cast<int>(std::floor((y - walls.y()) / kTile)));
            check(!window.sunny || is_floor, "its light falls on the floor");
        }
    }
    check(sunny > 0, "the storm stands behind one of them");
}

}  // namespace

int main() {
    test_inner_walls();
    test_morning();
    test_tall_windows();
    if (const char* const folder = std::getenv("KEPT")) test_files(folder);
    return result();
}
