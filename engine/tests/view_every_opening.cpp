// Every opening that one sees in a lit room gives its light (view/windows.h, view/openings.h). It falls in straight and gets to a floor, or it is the soft one of what one
// sees in it (soft_through), and nobody has to ask why one of a row has none. In a dark room it is night behind all of them. Behind what is solid there is no pattern, as seen
// from its window (window_walls.h), and everywhere else there is all of it.
// With a folder in KEPT it asks that of all rooms of the game (view_test_room.h) and counts them for each floor. With TELL it has a line for every opening, too, with its share
// of the light: how much it gives of what one gives that the sun stands behind and nothing solid before.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/openings.h"
#include "view/relief_builder.h"
#include "view/room_cells.h"
#include "view/storey_sewers.h"
#include "view/sunlight.h"
#include "view/upper_storey.h"
#include "view/window_light.h"
#include "view/window_uniforms.h"
#include "view/window_walls.h"
#include "view/windows.h"
#include "view_test_halls.h"
#include "view_test_room.h"

using namespace beyond;

namespace {

constexpr double kPictureWide = 256, kPictureTall = 224;

struct Sums {
    int rooms = 0, dark = 0, with = 0, behind = 0, openings = 0, straight = 0, soft = 0, night = 0, before_dark = 0, wrong = 0, crowded = 0;
    double least = 1;    // share of the light
    double longest = 0;  // that what is solid before the windows of a room took to find, in milliseconds
    std::map<std::string, std::string> rooms_wrong;  // what is wrong there
};

const char* name_of(RoomWindow::Style style) {
    constexpr const char* kNames[] = {"none", "lattice", "arched", "barred", "stained", "pointed", "slit", "grate", "broken roof", "rift", "tall", "yard", "passage", "street", "gap", "breach", "lake", "cleft", "narrow"};
    return kNames[style];
}
const char* name_of(WallFrame::Side side) {
    constexpr const char* kSides[] = {"north", "south", "west", "east"};
    return kSides[side];
}

// All of a room that has to do with its light, as its builder puts it together (RoomBuilder)
struct Lit {
    RoomTiles tiles;
    RoomCells cells;
    Relief relief;
    RoomWindows windows;
    std::vector<UpperStorey::Opening> through;  // the storey
    int missing = 0;                            // of what that has built and no light knows of
    double took = 0;                            // to find what is solid before them, in milliseconds

    Lit(const Room& room, int floor, uint32_t lot) : tiles(room.tiles()), cells(read_cells(sheet(), tiles)) {
        const Hall* const hall = Hall::of(floor, room.outdoors, room.house);
        ReliefBuilder builder(cells.grid, room.stairs, room.outdoors);
        if (hall && hall->surround) builder.stand_in_stone();
        while (builder.step()) {}
        relief = builder.take();
        if (!relief.walls || !relief.indoors) return;
        RoomWindow::Style style = hall && hall->windows != RoomWindow::kNone ? hall->windows : windows_on(floor, room.house);
        if (opening_of(style) && (room.dark || (hall && hall->opens && style != RoomWindow::kLake))) style = RoomWindow::kNone;
        windows = find_windows(tiles, relief, cells.hangings, style, lot);
        if (hall && (hall->opens || hall->shows)) open_storey(room, *hall, lot);
        const auto began = std::chrono::steady_clock::now();
        windows.walls = find_light_walls(windows, relief);
        took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    }
    void open_storey(const Room& room, const Hall& hall, uint32_t lot) {
        StoreySite site(*relief.walls, marks(room), relief.wall_kind);
        site.is_dark = room.dark;
        site.dice = lot;
        site.find_taken(tiles);
        if (hall.shows) add_soft(windows, hall.windows, hall.shows(site));
        for (const UpperStorey::Run& run : site.runs) {
            if (hall.windows != RoomWindow::kStreet || room.dark) break;
            for (const SewerBay& bay : lay_sewer_bays(site, run)) {
                const auto is_there = [&](const RoomWindow& window) { return window.side == run.side && std::fabs((run.side == WallFrame::kNorth ? window.middle.x : window.middle.y) - bay.middle) < 2; };
                missing += bay.what == SewerBay::kInlet && std::none_of(windows.all.begin(), windows.all.end(), is_there);
            }
        }
        if (!hall.opens) return;
        through = hall.opens(site);
        let_in(windows, *relief.walls, hall.windows, through);
    }
    static const Sheet& sheet() {
        static const Sheet kSheet;
        return kSheet;
    }
    // As RoomBuilder::site_of_storey has them
    std::vector<UpperStorey::Mark> marks(const Room& room) const {
        using Mark = UpperStorey::Mark;
        std::vector<Mark> all;
        const auto mark = [&](WallFrame::Side side, double x, double y, Mark::What what) {
            const bool north = side == WallFrame::kNorth;
            all.push_back({side, north ? x : y, north ? y : x, what});
        };
        for (const RoomWindow& window : windows.all) mark(window.side, window.middle.x, window.middle.y, window.style == RoomWindow::kStained ? Mark::kStained : RoomWindow::is_tall(window.style) ? Mark::kWindow : Mark::kOpening);
        for (const Doorway& doorway : cells.doorways) {
            const Door& door = doorway.door;
            const WallFrame::Side side = door.across < 0 ? WallFrame::kWest : door.across > 0 ? WallFrame::kEast : door.down < 0 ? WallFrame::kNorth : WallFrame::kSouth;
            mark(side, static_cast<double>(door.x) + 16, static_cast<double>(door.y) + 12, Mark::kOpening);
        }
        for (const Pilaster& pilaster : cells.pilasters) {
            if (!pilaster.lower) mark(pilaster.side, (pilaster.column + pilaster.columns() / 2.0) * kTile, (pilaster.row + pilaster.rows() / 2.0) * kTile, Mark::kPillar);
        }
        constexpr double kMiddle = 16;  // of a lamp and of what hangs there (level.cpp)
        for (const Thing& thing : room.things) {
            const bool north = thing.side == WallFrame::kNorth;
            if (thing.side != WallFrame::kSouth) mark(thing.side, thing.x + (north ? kMiddle : 0), thing.y + (north ? 0 : kMiddle), thing.curtain ? Mark::kCurtain : Mark::kLamp);
        }
        return all;
    }
    Rectangle place() const { return {static_cast<float>(tiles.x), static_cast<float>(tiles.y), static_cast<float>(tiles.x + tiles.columns * kTile), static_cast<float>(tiles.y + tiles.rows * kTile)}; }

    // The light of this window alone
    Sunlight light_of(const RoomWindow& window) const {
        RoomWindows alone = windows;
        alone.all = {window};
        const float x = static_cast<float>(window.middle.x), y = static_cast<float>(window.middle.y);
        return windows.is_below(window) ? sunlight_below(alone, x, y) : sunlight_of(alone, place(), 1, x, y);
    }
    // How high all that is solid rises there: walls, which stand upright for the light, and the upper floor over the lower one
    double solid_at(double x, double y) const {
        const Walls& upper = *relief.walls;
        const Walls::Kind kind = upper.kind(static_cast<int>(std::floor((x - upper.x()) / kTile)), static_cast<int>(std::floor((y - upper.y()) / kTile)));
        const double above = kind == Walls::kEmpty || kind == Walls::kBeyond ? upper.high() : upper.height_at(x, y);
        if (above > 0 || !relief.below) return upper.base() + above;
        const Walls& lower = *relief.below;
        const Walls::Tile& tile = lower.tile(static_cast<int>(std::floor((x - lower.x()) / kTile)), static_cast<int>(std::floor((y - lower.y()) / kTile)));
        if (tile.steps || (tile.kind == Walls::kOpen && tile.beneath == Walls::kNotBeneath)) return lower.base();
        return tile.kind == Walls::kHigh || tile.kind == Walls::kLow ? lower.base() + lower.height_at(x, y) : 0;
    }
    // Of the places of a floor that its light would lie on if nothing were in its way: how many are behind something, how many of these have it all the same, and how many
    // others do not
    struct Behind { int places = 0, hidden = 0, shown = 0, lost = 0; };
    Behind behind(const RoomWindow& window) const {
        constexpr double kStep = 2, kFurthest = 260, kOver = 1;
        constexpr float kLeast = 0.2f;
        const Sunlight light = light_of(window);
        const bool side = window.pitch > 0 && window.side != WallFrame::kNorth;
        const bool east = window.side == WallFrame::kEast && (side || window.style == RoomWindow::kStained);
        const double across = static_cast<double>(side ? light.down : light.across) * (east ? -1 : 1), down = static_cast<double>(side ? light.across : light.down);
        Sunlight bare = light;
        bare.standing = 0;
        const RoomWindow::Way &middle = window.middle, &out = window.out;
        double foot = 0;
        while (foot < 80 && solid_at(middle.x + out.x * foot, middle.y + out.y * foot) > solid_at(middle.x, middle.y) - 1) foot += 1;
        Behind all;
        for (double y = middle.y - kFurthest; y <= middle.y + kFurthest; y += kStep) {
            for (double x = middle.x - kFurthest; x <= middle.x + kFurthest; x += kStep) {
                const double floor = solid_at(x, y);
                if ((floor != 0 && floor != static_cast<double>(kLowerFloor)) || (x - middle.x) * out.x + (y - middle.y) * out.y < foot) continue;
                const float at_x = static_cast<float>(x), at_y = static_cast<float>(y), at_z = static_cast<float>(floor);
                if (bare.through(at_x, at_y, at_z) < kLeast) continue;
                const double near = static_cast<double>(light.near), grown = 1 + near * (middle.z - floor);
                const double right = (across + near * (x - middle.x)) / grown, away = (down + near * (y - middle.y)) / grown;
                bool is_hidden = false;
                for (double up = 1; !is_hidden && up < middle.z - floor + 110; up++) {
                    const double back_x = x - right * up, back_y = y - away * up;
                    if ((back_x - middle.x) * out.x + (back_y - middle.y) * out.y < foot) break;
                    is_hidden = solid_at(back_x, back_y) > floor + up + kOver;
                }
                const float there = light.through(at_x, at_y, at_z);
                all.places++;
                all.hidden += is_hidden;
                all.shown += is_hidden && there >= kLeast;
                all.lost += !is_hidden && there < kLeast / 2;
            }
        }
        return all;
    }

    // How many places of a floor have the light of this window alone, each three pixels from the next
    int reaches(const RoomWindow& window) const {
        constexpr float kStep = 3, kFurthest = 230, kLeast = 0.2f;
        const Walls& walls = *relief.walls_of(window.lower);
        const float x = static_cast<float>(window.middle.x), y = static_cast<float>(window.middle.y);
        const Sunlight light = light_of(window);
        int places = 0;
        for (float down = -kFurthest; down <= kFurthest; down += kStep) {
            for (float across = -kFurthest; across <= kFurthest; across += kStep) {
                const int column = static_cast<int>(std::floor((static_cast<double>(x + across) - walls.x()) / kTile)), row = static_cast<int>(std::floor((static_cast<double>(y + down) - walls.y()) / kTile));
                if (walls.kind(column, row) == Walls::kOpen) places += light.through(x + across, y + down, static_cast<float>(walls.base())) > kLeast;
            }
        }
        return places;
    }
};

// How strong the soft light of a style is beside the one that falls in straight
double soft_share(RoomWindow::Style style) {
    const Colour soft = soft_through(style), straight = light_through(style).hue;
    return static_cast<double>(std::max({soft.red, soft.green, soft.blue}) / std::max({straight.red, straight.green, straight.blue}));
}

// The shaders have room for some of them only. How many that is at most in one picture, wherever the camera is.
int most_in_a_picture(const Lit& room) {
    const Rectangle place = room.place();
    int most = 0;
    for (double top = static_cast<double>(place.top); top <= std::max(static_cast<double>(place.bottom) - kPictureTall, static_cast<double>(place.top)); top += 16) {
        for (double left = static_cast<double>(place.left); left <= std::max(static_cast<double>(place.right) - kPictureWide, static_cast<double>(place.left)); left += 16) {
            for (const bool below : {false, true}) {
                const auto in_picture = [&](const RoomWindow& window) {
                    return window.sunny && window.pitch == 0 && room.windows.is_below(window) == below && window.middle.x > left - 16 && window.middle.x < left + kPictureWide + 16 && window.middle.y > top - 60 && window.middle.y < top + kPictureTall;
                };
                most = std::max(most, static_cast<int>(std::count_if(room.windows.all.begin(), room.windows.all.end(), in_picture)));
            }
        }
    }
    return most;
}

// ShaderSet may leave out every window only if the constants in both short shaders are what Look would have sent.
void test_uniforms(const std::string& name, const Sunlight& light, const Sunlight& lower, const Rounds& rounds) {
    const WindowUniforms panes(light, lower, rounds);
    const RoomWindow::Shape& shape = shape_of(panes.style);
    const bool constant = static_cast<int>(panes.style) == 0 && shape.half == 0 && shape.tall == 0 && panes.count == 0 && panes.below == 0 && panes.passing == 0;
    check(panes.empty() == constant, name + ": the shader has the pane, light from below and passing light that this room asks for");
    if (light.has_sun() || lower.has_sun() || rounds.is_there()) check(!panes.empty(), name + ": window light needs the whole shader");
}

void test_choices() {
    Sunlight light;
    test_uniforms("outside", {}, {}, {});
    check(WindowUniforms({}, {}, {}).empty(), "the grove can use the short shaders");
    light.count = 1;
    test_uniforms("a window below", {}, light, {});
    test_uniforms("a window above", light, {}, {});
    Rounds rounds;
    rounds.style = RoomWindow::kPassage;
    rounds.behind = 3;
    test_uniforms("the prison at night", {}, {}, rounds);
    for (int kind = 1; kind < RoomWindow::kStyles; kind++) {
        const auto style = static_cast<RoomWindow::Style>(kind);
        const Opening* const opening = opening_of(style);
        if (opening && opening->carried > 0) check(style == RoomWindow::kPassage, "only the bars of the prison are in front of a lantern");
        light.count = 0;
        light.style = style;
        test_uniforms("without sun", light, {}, {});
    }
}

void look_at(const std::string& name, const Room& room, int floor, uint32_t lot, Sums& sums) {
    const Lit lit(room, floor, lot);
    test_uniforms(name, sunlight_of(lit.windows, lit.place(), 1, 0, 0), sunlight_below(lit.windows, 0, 0), {});
    if (!lit.relief.walls || !lit.relief.indoors) return;
    constexpr int kFew = 8;  // places
    constexpr double kLeast = 0.35;  // of the light that its neighbour gives, or one has to see why
    const bool tells = std::getenv("TELL") != nullptr;
    int here = 0, bad = 0;
    const auto wrong = [&](const std::string& what) {
        bad++;
        std::string& all = sums.rooms_wrong[name];
        if (all.find(what) == std::string::npos) all += (all.empty() ? "" : "; ") + what;
    };
    for (const RoomWindow& window : lit.windows.all) {
        if (window.sunny && !window.is_seen()) wrong("light falls in where one sees no opening");
        if (!window.is_seen()) continue;
        here++;
        const int places = window.sunny ? lit.reaches(window) : 0;
        const Lit::Behind behind = window.sunny && !room.dark && !window.is_above() ? lit.behind(window) : Lit::Behind{};
        const bool gives = window.gives_light() && !room.dark;
        const double share = !gives ? 0 : !window.sunny ? soft_share(window.style) : behind.places ? 1 - static_cast<double>(behind.hidden) / behind.places : 1;
        if (gives) sums.least = std::min(sums.least, share);
        if (gives && !window.sunny && share < kLeast) wrong(std::string(name_of(window.style)) + " " + name_of(window.side) + " gives next to nothing, and nobody sees why");
        if (tells) {
            printf("%s: %s %s%s at %.0f,%.0f,%.0f %s, %d places, share %.2f%s\n", name.c_str(), name_of(window.style), window.is_above() ? "above" : name_of(window.side), window.drawn ? ", drawn," : "", window.middle.x, window.middle.y,
                   window.middle.z, room.dark ? "before the night" : !window.gives_light() ? "before the dark" : window.sunny ? "straight" : "soft", places, share,
                   !gives || share > 0.99 ? "" : window.sunny ? ": something solid has the rest" : ": its light goes past this side");
        }
        // The faces of walls are as good as upright, and so is what is found: a few places at an edge may be on the other side of it.
        const int few = 4 + behind.places / 25;
        sums.behind += behind.hidden > few;
        if (tells && behind.hidden > 0) printf("%s: %d of its %d places on a floor are behind something, %d of them have its pattern, %d others do not; %d walls\n", name.c_str(), behind.hidden, behind.places, behind.shown, behind.lost, static_cast<int>(lit.windows.walls.size()));
        if (behind.shown > few) wrong(std::to_string(behind.shown) + " of " + std::to_string(behind.places) + " places behind a wall have the pattern of a window in the " + name_of(window.side));
        if (behind.lost > few) wrong(std::to_string(behind.lost) + " of " + std::to_string(behind.places) + " places of a window in the " + name_of(window.side) + " have lost their light to a wall that is not there");
        if (!window.gives_light()) sums.before_dark++;
        else if (room.dark) sums.night++;
        else if (!window.sunny) sums.soft++;
        else if (places > kFew) sums.straight++;
        else wrong(std::string(name_of(window.style)) + " " + name_of(window.side) + " lights nothing");
    }
    for (const UpperStorey::Opening& one : lit.through) {
        if (!one.outside) here++, sums.before_dark++;
    }
    // A row of identical arches takes one slot in its own array, even when it crosses the whole room.
    const Sunlight light = sunlight_of(lit.windows, lit.place(), 1, 0, 0);
    if (light.rows.size() > Sunlight::kRows) sums.crowded++, wrong(std::to_string(light.rows.size()) + " rows of arches in one picture");
    if (lit.missing > 0) wrong(std::to_string(lit.missing) + " of its storey give no light");
    if (const int most = room.dark ? 0 : most_in_a_picture(lit); most > Sunlight::kMost) sums.crowded++, wrong(std::to_string(most) + " in one picture");
    sums.rooms++;
    sums.longest = std::max(sums.longest, lit.took);
    sums.dark += room.dark;
    sums.with += here > 0;
    sums.openings += here;
    sums.wrong += bad > 0;
}

void test_files(const char* folder) {
    std::map<int, Sums> floors;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const std::filesystem::path& file : files) {
        const std::string name = file.stem().string();
        Room room;
        if (file.extension() != ".txt" || !read(file.string(), room)) {
            check(false, file.string() + " is no room");
            continue;
        }
        const int floor = std::atoi(name.c_str());
        look_at(room.house ? name + " (house)" : name, room, floor, dice_of(room.tiles()), floors[room.house ? 100 + floor : floor]);
    }
    int wrong = 0;
    double longest = 0;
    for (const auto& [floor, sums] : floors) {
        longest = std::max(longest, sums.longest);
        printf("%s %2d: %3d rooms, %2d dark, %3d with openings | %3d openings: %3d straight, %2d soft, %3d before the night, %3d before the dark, %2d with a wall in their way, least share %.2f | %2d rooms wrong, %d crowded\n", floor >= 100 ? "houses of" : "floor    ", floor % 100, sums.rooms, sums.dark,
               sums.with, sums.openings, sums.straight, sums.soft, sums.night, sums.before_dark, sums.behind, sums.least, sums.wrong, sums.crowded);
        for (const auto& [name, what] : sums.rooms_wrong) printf("    %s: %s\n", name.c_str(), what.c_str());
        wrong += sums.wrong;
    }
    printf("What is solid before the windows of a room is found in %.2f ms at most\n", longest);
    check(wrong == 0, "every opening of a lit room gives its light");
}

// A hall of every floor, with one floor and with two, by day and in the dark
void test_halls() {
    constexpr int kFloors = 13;
    for (int floor = 1; floor <= kFloors; floor++) {
        for (const bool two : {false, true}) {
            Room room = make_hall(std::min(floor - 1, kLastWalls), two);
            const std::string name = "a hall of floor " + std::to_string(floor) + (two ? " with two floors" : "");
            Sums lit, dark;
            look_at(name, room, floor, 0, lit);
            room.dark = true;
            look_at(name, room, floor, 0, dark);
            check(lit.rooms == 1 && lit.wrong == 0, name + ": every opening gives its light" + (lit.wrong ? ", but " + lit.rooms_wrong[name] : ""));
            check(dark.straight + dark.soft == 0 && dark.crowded == 0, name + ": in the dark none does");
        }
    }
    // One that is behind a wall for its own light, or on the side without the sun, has a soft one. What one never sees has none, and nothing but the dark is behind a grating.
    RoomWindow window;
    window.style = RoomWindow::kLattice;
    window.side = WallFrame::kEast;
    check(window.gives_light() && !window.sunny, "a window on the shady side gives light, too");
    window.side = WallFrame::kSouth;
    check(!window.is_seen() && !window.gives_light(), "but not one that nobody sees");
    window.side = WallFrame::kNorth, window.style = RoomWindow::kBarred;
    check(window.is_seen() && !window.gives_light(), "and none before the dark");
    for (int style = RoomWindow::kLattice; style < RoomWindow::kStyles; style++) {
        const Colour soft = soft_through(static_cast<RoomWindow::Style>(style));
        check(std::max({soft.red, soft.green, soft.blue}) > 0.3f && std::max({soft.red, soft.green, soft.blue}) < 1.2f, std::string("what comes softly through one that is ") + name_of(static_cast<RoomWindow::Style>(style)) + " is seen and does not glare");
    }
}

}  // namespace

int main() {
    test_choices();
    test_halls();
    if (const char* const folder = std::getenv("KEPT")) test_files(folder);
    return result();
}
