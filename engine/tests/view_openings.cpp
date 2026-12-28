// Openings in upper storeys (view/openings.h): how large one is, where its light falls, and that the light of a lamp close behind it spreads from there. And the light of
// whoever goes by behind them (view/rounds.h).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/openings.h"
#include "view/lake_panes.h"
#include "view/rounds.h"
#include "view/sunlight.h"
#include "view/upper_storey.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr float kSoft = 2.6f;  // so close to its edge there is half of the light
const Rectangle kRoom{0, 0, 512, 448};

// The first wall in which it may be
WallFrame::Side side_of(const Opening& opening) { return opening.in_north ? WallFrame::kNorth : opening.in_west ? WallFrame::kWest : WallFrame::kEast; }

// One in that wall, whose crown is so high.
RoomWindow opening_at(RoomWindow::Style style, double x, double y, double crown) {
    RoomWindow window;
    window.style = style;
    window.side = side_of(*opening_of(style));
    window.sunny = true;
    window.middle = {x, y, crown - static_cast<double>(shape_of(style).below)};
    const bool north = window.side == WallFrame::kNorth;
    window.along = north ? RoomWindow::Way{1, 0, 0} : RoomWindow::Way{0, window.side == WallFrame::kWest ? -1.0 : 1.0, 0};
    window.down = {0, 0, -1};
    window.out = north ? RoomWindow::Way{0, 1, 0} : RoomWindow::Way{window.side == WallFrame::kWest ? 1.0 : -1.0, 0, 0};
    return window;
}

Sunlight light_of(const RoomWindow& window) {
    const Opening& opening = *opening_of(window.style);
    const float out = opening.steep(), aside = out * opening.source.aside;
    RoomWindows windows;
    windows.across = window.side == WallFrame::kNorth ? aside : out * static_cast<float>(window.out.x);
    windows.down = window.side == WallFrame::kNorth ? out : aside;
    windows.near = opening.near();
    windows.all = {window};
    return sunlight_of(windows, kRoom, 1, 256, 224);
}

// Where along a line something is lit
struct Span {
    float from = 1e6f, to = -1e6f;
    float wide() const { return to - from; }
    void add(float at) { from = std::min(from, at), to = std::max(to, at); }
};

// From its lamp a line goes through every place of it, and nowhere else is any light.
void test_lines(RoomWindow::Style style, const std::string& what) {
    constexpr double kX = 200, kY = 40, kCrown = 34, kBeside = 14, kBelowCrown = 26;
    constexpr int kSteps = 34;
    const Opening& opening = *opening_of(style);
    const RoomWindow window = opening_at(style, kX, kY, kCrown);
    const Sunlight light = light_of(window);
    const double behind = static_cast<double>(opening.source.behind), above = static_cast<double>(opening.source.above);
    const double half = static_cast<double>(opening.shape.half) + kBeside, tall = static_cast<double>(opening.shape.tall) + kBeside;
    // The last of it lies below the crown of a tree, if one ends it (view/leaf_shade.h).
    const double last = window.middle.y + (window.middle.z + static_cast<double>(opening.shape.tall)) * static_cast<double>(light.down);
    int lit = 0, dark = 0, inside = 0, outside = 0;
    for (int i = 0; i <= kSteps; i++) {
        for (int j = 0; j <= kSteps; j++) {
            const double across = half * (2.0 * i / kSteps - 1), down = tall * (2.0 * j / kSteps - 1);
            const float away = opening.outside_of(static_cast<float>(across), static_cast<float>(down));
            const RoomWindow::Way at = window.at(across, down, 0);
            if (std::fabs(away) < kSoft || (opening.source.is_near && down <= -above)) continue;
            for (const double height : {0.0, 9.0, 21.0}) {
                // On from the lamp through that place, down to this height
                const double part = opening.source.is_near ? (window.middle.z + above - height) / (above + down) : 0, fallen = at.z - height;
                const RoomWindow::Way spread = window.at(across * part, 0, behind * (part - 1));
                const double x = opening.source.is_near ? spread.x : at.x + static_cast<double>(light.across) * fallen, y = opening.source.is_near ? spread.y : at.y + static_cast<double>(light.down) * fallen;
                if (opening.leaves > 0 && y + static_cast<double>(light.down) * height > last - kBelowCrown) continue;
                const bool is_lit = light.through(static_cast<float>(x), static_cast<float>(y), static_cast<float>(height)) > 0.05f;
                (away < 0 ? inside : outside)++;
                (away < 0 ? lit : dark) += is_lit == (away < 0);
            }
        }
    }
    check(inside > 60 && outside > 200, what + ": both have been asked for");
    check(lit == inside, what + ": every line from the light through the opening is lit, down to the floor");
    check(dark == outside, what + ": and no other");
}

// What their pages say of the light on the floor: from where to where it lies before its wall, and how broad it is there.
void test_places() {
    // So far out of its wall and along it
    const auto spans = [](RoomWindow::Style style, double crown, float from_wall) {
        const RoomWindow window = opening_at(style, 200, 200, crown);
        const Sunlight light = light_of(window);
        const auto through = [&](float along, float out) {
            const RoomWindow::Way at = window.at(static_cast<double>(along) * (window.along.x + window.along.y), 0, static_cast<double>(out));
            return light.through(static_cast<float>(at.x), static_cast<float>(at.y), 0) > 0.03f;
        };
        Span out, across;
        for (float far = 0; far < 200; far += 0.5f) {
            for (float along = -120; along < 120; along += 0.5f) {
                if (!through(along, far)) continue;
                out.add(far);
                if (std::fabs(far - from_wall) < 0.1f) across.add(along);
            }
        }
        return std::pair(out, across);
    };
    const auto [yard, yard_wide] = spans(RoomWindow::kYard, 56, 48);
    check(yard.from > 40 && yard.from < 48 && yard.to > 74 && yard.to < 84, "that of the yard lies from 45 to 80 before its wall");
    check(yard_wide.wide() > 58 && yard_wide.wide() < 74, "and is twice as broad as its arch");
    const auto [street, street_wide] = spans(RoomWindow::kStreet, 34, 56);
    check(street.from > 36 && street.from < 44 && street.to > 66 && street.to < 76, "that of the street lies from 40 to 72 before its wall");
    check(street_wide.wide() > 28 && street_wide.wide() < 42, "and is as broad as its arch");
    const auto [passage, passage_wide] = spans(RoomWindow::kPassage, 34, 60);
    check(passage.from > 40 && passage.from < 48 && passage.to > 94 && passage.to < 106, "that of the passage lies from 45 to 100 before its wall");
    check(passage_wide.wide() > 52 && passage_wide.wide() < 66, "and is more than twice as broad as what it comes through");
    const auto [sun, sun_wide] = spans(RoomWindow::kGap, 34, 100);
    check(sun.from > 70 && sun.from < 80 && sun.to > 124 && sun.to < 134, "that of the morning lies from 77 to 127 before the wall in the east");
    check(sun_wide.wide() > 9 && sun_wide.wide() < 16, "and is a narrow band");
    const auto [wood, wood_wide] = spans(RoomWindow::kBreach, 34, 50);
    check(wood.from > 11 && wood.from < 17 && wood.to > 76 && wood.to < 86, "that of the breach lies from 14 to 78 before its wall, where the crown of the tree ends it");
    check(wood_wide.wide() > 40 && wood_wide.wide() < 52, "and is as broad as that");
    const auto [lake, lake_wide] = spans(RoomWindow::kLake, 34, 50);
    check(lake.from > 28 && lake.from < 36 && lake.to > 89 && lake.to < 98, "that of the lake lies from 33 to 93 before its wall");
    check(lake_wide.wide() > 31 && lake_wide.wide() < 40, "and is as broad as its arch");
    const auto [snow, snow_near] = spans(RoomWindow::kCleft, 34, 42);
    const auto [snow_again, snow_far] = spans(RoomWindow::kCleft, 34, 90);
    check(snow.from > 32 && snow.from < 42 && snow.to > 106 && snow.to < 114 && snow_again.to == snow.to, "that of the cleft lies from 36 to 110 before its wall");
    check(snow_near.wide() < 9 && snow_far.wide() > 15 && snow_far.wide() < 21, "narrow at its beginning and wider further out, as the cleft is");
    const auto [storm, storm_wide] = spans(RoomWindow::kNarrow, 34, 60);
    check(storm.from > 32 && storm.from < 40 && storm.to > 94 && storm.to < 102, "that of the second storm lies where the first one's does in the castle");
    check(storm_wide.wide() > 10 && storm_wide.wide() < 17, "and is half as broad");
}

void test_shapes() {
    for (int style = RoomWindow::kTall + 1; style < RoomWindow::kStyles; style++) {
        const Opening* const opening = opening_of(static_cast<RoomWindow::Style>(style));
        check(opening != nullptr, "every style after the tall window has its numbers");
        if (!opening) continue;
        const RoomWindow::Shape& shape = opening->shape;
        check(&shape_of(static_cast<RoomWindow::Style>(style)) == &shape && &light_through(static_cast<RoomWindow::Style>(style)) == &opening->light, "and all others get them from there");
        check(shape.below + shape.tall < 0, "it stands over the ledge");
        check(opening->arch() <= opening->round && opening->arch() <= 2 * shape.tall, "its corners are no rounder than it is large");
        const float sways = opening->bend.sways;
        check(opening->outside_of(0, 0) < 0 && opening->outside_of(shape.half + sways + 1, 0) > 0 && opening->outside_of(0, -shape.tall - 1) > 0 && opening->outside_of(0, shape.tall + 1) > 0, "its middle is in it, and what is beyond its size is not");
        check((opening->bend.narrows > 0) == (opening->outside_of(shape.half - sways - 0.5f, shape.tall - 0.5f) > 0) && (opening->round > 1) == (opening->outside_of(shape.half - 0.5f, 0.5f - shape.tall) > 0), "its upper corners are as round as it says, those at its foot are not");
        if (opening->round > shape.half && sways <= 0) check(opening->outside_of(0, 0.5f - shape.tall) < 0 && opening->outside_of(shape.half / 2, 0.5f - shape.tall) > 0, "and one that has a point ends in that");
        check(opening->in_north + opening->in_west + opening->in_east > 0 && opening->panes.others < 1 && opening->apart > 0, "it has a wall");
        check(!opening->source.is_near || opening->source.above > shape.tall + 5, "its lamp stands higher than its top, or its light would never come down");
    }
    check(!opening_of(RoomWindow::kTall) && !opening_of(RoomWindow::kLattice) && !opening_of(RoomWindow::kNone), "all other windows are as they were");
}

// Of a hall with everything that hangs in one: straight out of a wall, over its crown, and not more of them than it says.
void test_rooms() {
    for (int number = RoomWindow::kTall + 1; number < RoomWindow::kStyles; number++) {
        const RoomWindow::Style style = static_cast<RoomWindow::Style>(number);
        if (style == RoomWindow::kLake) continue;  // the actual bays are tested in test_own_openings
        const Opening& opening = *opening_of(style);
        const Room room = make_hall(0, false);
        const BuiltHall built(room);
        const Walls& walls = *built.relief.walls;
        const RoomWindows windows = find_windows(room.tiles(), built.relief, built.cells.hangings, style, 0);
        const WallFrame::Side side = side_of(opening);
        size_t sunny = 0;
        for (const RoomWindow& window : windows.all) {
            sunny += window.sunny;
            check(window.style == style && window.side == side && window.sunny, "it is in the wall in which its floor wants it");
            check(window.at(0, static_cast<double>(opening.shape.tall), 0).z > walls.base() + walls.high() + 1.9, "and all of it over the ledge");
        }
        check(sunny >= 1 && sunny == windows.all.size(), "a large room has some, and each of them gives its light");
        const float out = side == WallFrame::kNorth ? windows.down : side == WallFrame::kWest ? windows.across : -windows.across, aside = side == WallFrame::kNorth ? windows.across : windows.down;
        check(windows.near == opening.near() && out == opening.steep() && aside == out * opening.source.aside, "its light falls out of that wall as its line says");
        check(opening_through(windows) == &opening && opening_through({}) == nullptr, "and the room knows whose light it has");
        if (opening.strays <= 0) continue;
        // Which way it does falls by lot.
        const auto along = [&](uint32_t dice) { return find_windows(room.tiles(), built.relief, built.cells.hangings, style, dice).all.front().middle.x / kTile - kHallSize / 2.0; };
        check(std::fabs(along(0)) > 1.5 && std::fabs(along(0) + along(16)) < 0.5 && along(0) == along(1), "what nobody has built is not in the middle of its wall");
    }
}

// What hangs all along the wall below is no reason against one that a storey builds into itself, as roots are in the sewers. A crack is.
void test_hung_walls() {
    constexpr int kFirst = kHallRoof + kHallWall, kMiddle = kHallSize / 2 - 1, kRow = kHallRoof + 1;
    const auto in_the_north = [](const Room& room, RoomWindow::Style style) {
        const BuiltHall built(room);
        std::vector<double> found;
        for (const RoomWindow& window : find_windows(room.tiles(), built.relief, built.cells.hangings, style, 0).all) {
            if (window.sunny && window.side == WallFrame::kNorth) found.push_back(window.middle.x / kTile);
        }
        return found;
    };
    Room room = make_hall(0, false);
    for (int column = kFirst; column < kHallSize - kFirst; column++) room.at(Map::kDecor, column, kRow) = sheet_tile(60, 100);
    check(in_the_north(room, RoomWindow::kNarrow).empty(), "a window that this view builds has a bare wall below it");
    const std::vector<double> before = in_the_north(room, RoomWindow::kStreet);
    check(before.size() == 1 && std::fabs(before[0] - kHallSize / 2.0) < 1, "an inlet of the sewers is over the middle of a wall with roots");
    for (const int at : {0, 1, 2, 3}) room.at(Map::kDecor, kMiddle + at % 2, kRow + at / 2) = sheet_tile(94 + at % 2, 8 + at / 2);
    const double half = static_cast<double>(shape_of(RoomWindow::kStreet).half) / kTile;
    for (const double x : in_the_north(room, RoomWindow::kStreet)) check(x + half < kMiddle - 1 || x - half > kMiddle + 3, "and none is near a crack");
}

// What carries a storey stands on the pilasters of the wall below. So what that opens lies between two of them, and which two falls by lot.
void test_pilasters() {
    constexpr int kKind = 4, kFirst = 4 + 6 * kKind, kApart = 6, kMiddle = kHallSize / 2;  // Where the sheet has those of the sewers, and tiles between two of them
    Room room = make_hall(kKind, false);
    for (const int at : {kMiddle - kApart, kMiddle, kMiddle + kApart}) {
        for (int i = 0; i < 8; i++) room.at(i < 6 ? Map::kDecor : Map::kWater, at - 1 + i % 2, kHallRoof + i / 2) = sheet_tile(152 + i % 2, kFirst + i / 2);
    }
    const BuiltHall built(room);
    check(built.cells.pilasters.size() == 3, "three pilasters stand in the north");
    const auto along = [&](RoomWindow::Style style, uint32_t dice) {
        const RoomWindows windows = find_windows(room.tiles(), built.relief, built.cells.hangings, style, dice);
        return windows.all.empty() ? 0 : windows.all.front().middle.x / kTile - kMiddle;
    };
    check(std::fabs(along(RoomWindow::kStreet, 0) + kApart / 2.0) < 0.05 && std::fabs(along(RoomWindow::kStreet, 32) - kApart / 2.0) < 0.05, "an inlet lies between two of them, on one side or on the other");
    const RoomWindows inlet = find_windows(room.tiles(), built.relief, built.cells.hangings, RoomWindow::kStreet, 0);
    check(inlet.across == 0 && inlet.down == opening_of(RoomWindow::kStreet)->steep(), "and its light falls straight between them, on the head of none");
}

// What is on the walls of a hall, and two windows that the game has drawn on them, one in the north and one in the west
std::vector<Hanging> with_windows(std::vector<Hanging> hangings, RoomWindow::Style style) {
    for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kWest}) {
        Hanging drawn;
        drawn.side = side;
        drawn.window = style;
        drawn.column = side == WallFrame::kNorth ? kHallSize / 2 - 2 : kHallRoof;
        drawn.row = side == WallFrame::kNorth ? kHallRoof : kHallSize / 2 - 2;
        drawn.wide = 4 * kTile;
        drawn.tall = kHallWall * kTile;
        hangings.push_back(drawn);
    }
    return hangings;
}

RoomWindows with_arches(RoomWindows windows, const Walls& walls) {
    std::vector<UpperStorey::Mark> marks;
    for (const RoomWindow& pane : windows.all) {
        const bool north = pane.side == WallFrame::kNorth;
        marks.push_back({pane.side, north ? pane.middle.x : pane.middle.y, north ? pane.middle.y : pane.middle.x, UpperStorey::Mark::kStained});
    }
    const auto arches = LakePanes::openings(StoreySite(walls, marks, 8));
    let_in(windows, walls, RoomWindow::kLake, arches);
    return windows;
}

// The windows of the Water Temple that the game has drawn keep their light below its arches.
void test_long_hall() {
    Room half = make_hall(8, false), hall;
    hall.begin(kHallSize * 2, kHallSize);
    for (int row = 0; row < kHallSize; row++) {
        for (int column = 0; column < hall.columns; column++) {
            const int from = column < kHallSize / 2 ? column : column >= kHallSize * 3 / 2 ? column - kHallSize : kHallSize / 2 + column % 2;
            for (const Map map : {Map::kWalls, Map::kCeiling, Map::kFloor}) hall.at(map, column, row) = half.at(map, from, row);
        }
    }
    const BuiltHall built(hall);
    const RoomWindows all = with_arches(find_windows(hall.tiles(), built.relief, {}, RoomWindow::kLake, 0), *built.relief.walls);
    const Sunlight above = sunlight_of(all, kRoom, 1, 256, 112), below = sunlight_below(all, 256, 112);
    check(above.style == RoomWindow::kLake && above.count > 0, "a long hall has the light of the arches");
    bool seen[4] = {};
    int bays = 0;
    for (const Sunlight::Row& row : above.rows) {
        seen[row.side] = true;
        bays += row.count;
        for (int i = 0; i < row.count; i++) {
            const float along = row.first + row.pitch * static_cast<float>(i) + above.across * above.panes[0].z;
            const float across = row.wall + (row.side == WallFrame::kEast ? -1 : 1) * above.down * above.panes[0].z;
            const float day = row.side == WallFrame::kNorth ? above.through(along, across, 0) : above.through(across, along, 0);
            check(day >= 0.29f, "under every bay the light reaches the floor");
            Sunlight shaded = above;
            shaded.rows = {row};
            shaded.side = row.side;
            shaded.fish = row.first + row.pitch * static_cast<float>(i);
            shaded.shadow = 1;
            const float dark = row.side == WallFrame::kNorth ? shaded.through(along, across, 0) : shaded.through(across, along, 0);
            check(dark == 0, "when the fish hides that bay its light goes out");
        }
    }
    check(seen[WallFrame::kNorth] && seen[WallFrame::kWest] && seen[WallFrame::kEast], "the lake lies all around the hall");
    check(bays > static_cast<int>(above.rows.size()), "one row can carry several bays");
    check(below.style == RoomWindow::kStained && below.count > 0, "and keeps the blossoms of coloured glass in its lower wall");
}

void test_below() {
    const Room room = make_hall(0, false);
    const BuiltHall built(room);
    const std::vector<Hanging> hangings = with_windows(built.cells.hangings, RoomWindow::kStained);
    const auto windows_with = [&](RoomWindow::Style style) { return find_windows(room.tiles(), built.relief, hangings, style, 0); };
    const RoomWindows alone = windows_with(RoomWindow::kNone), all = with_arches(windows_with(RoomWindow::kLake), *built.relief.walls), without = with_arches(find_windows(room.tiles(), built.relief, {}, RoomWindow::kLake, 0), *built.relief.walls);
    const auto count = [](const RoomWindows& windows, bool drawn) {
        return std::count_if(windows.all.begin(), windows.all.end(), [&](const RoomWindow& window) { return window.sunny && window.drawn == drawn; });
    };
    check(count(alone, true) == 2 && count(alone, false) == 0 && !alone.below.is_there(), "two windows that the game has drawn have light");
    const float further = all.below.down / alone.down;
    check(count(all, true) == 2 && count(all, false) >= 1 && std::fabs(all.below.across - further * alone.across) < 0.001f, "below arches they keep it, and it falls the same way");
    check(!without.below.is_there() && sunlight_below(without, 128, 112).count == 0, "without them there is one light");
    const Opening& lake = *opening_of(RoomWindow::kLake);
    Sunlight through = light_of(opening_at(RoomWindow::kLake, 110, 40, 34));
    const auto at_middle = [&] { return through.through(through.panes[0].x, through.panes[0].y, 0); };
    const float clear = at_middle();
    through.panes[0].daylight = 0.5f;
    check(clear > 0 && std::fabs(at_middle() - clear / 2) < 0.001f, "the edge of the fish softens the arch's light");
    through.panes[0].daylight = 0;
    check(at_middle() == 0, "when the arch goes dark it gives no light to whoever stands below");
    check(lake.has_middle && lake.upright.apart * 2 == lake.shape.half && lake.level.apart * 3 == lake.shape.tall * 2, "three leads upright and two across");
    check(further > 1.3f && further < lake.below + 0.001f, "but further, as far as it gets to a floor");
    check(all.down == lake.steep() && all.near == lake.near() && all.across > 0 && all.below.across > 0, "that of the arches falls more steeply, to the same side");
    const Sunlight above = sunlight_of(all, kRoom, 1, 128, 112), below = sunlight_below(all, 128, 112), usual = sunlight_of(alone, kRoom, 1, 128, 112);
    check(above.style == RoomWindow::kLake && above.count == Sunlight::kMost && below.style == RoomWindow::kStained && below.count == 2 && below.wide == 0, "each kind has a light of its own");
    int lit = 0;
    for (const Sunlight::Row& row : above.rows) lit += row.count;
    check(lit == count(all, false) && lit > above.count, "even windows beyond the six nearest have light");
    float most = 0;
    for (float y = 40; y < 216; y += 2) {
        for (float x = 40; x < 216; x += 2) most = std::max(most, below.through(x, y, 0));
    }
    check(most > 0.5f, "the colours lie on the floor");
    for (int j = 0; j < below.count; j++) {
        const Sunlight::Pane &here = below.panes[j], &before = usual.panes[j];
        const double out = static_cast<double>(before.y) - before.window.middle.y, now = static_cast<double>(here.y) - here.window.middle.y;
        check(std::fabs(now - out * static_cast<double>(further)) < 0.5, "so much further from their window");
    }
}

// The light of the prison comes through its gratings until a storey is above them. From then on it comes through that, and they are dark.
void test_gratings() {
    const Room room = make_hall(0, false);
    const BuiltHall built(room);
    const std::vector<Hanging> hangings = with_windows(built.cells.hangings, RoomWindow::kBarred);
    const auto lit = [&](RoomWindow::Style style) {
        const RoomWindows windows = find_windows(room.tiles(), built.relief, hangings, style, 0);
        return std::count_if(windows.all.begin(), windows.all.end(), [](const RoomWindow& window) { return window.sunny && window.drawn; });
    };
    check(lit(RoomWindow::kBarred) == 2, "without a storey the gratings of the prison have light");
    check(lit(RoomWindow::kPassage) == 0 && lit(RoomWindow::kNone) == 0, "below one they have none");
}

// Storeys that say themselves where their openings are: the light comes in right there, and only where something is outside.
void test_own_openings() {
    const auto let = [](int floor, const Hall& hall, const BuiltHall& built, RoomWindows& windows) {
        const StoreySite site(*built.relief.walls, {}, floor - 1);
        const UpperStorey storey = build_upper_storey(site, hall);
        let_in(windows, site.walls, hall.windows, storey.openings);
        return storey;
    };
    for (const bool two : {false, true}) {
        const BuiltHall built(make_hall(1, two));
        const double floor = built.relief.walls->base();
        for (int number = 1; number < 14; number++) {
            const Hall* const hall = Hall::of(number, false, false);
            if (!hall || !hall->opens || !opening_of(hall->windows)) continue;
            const std::string what = "floor " + std::to_string(number) + ": ";
            RoomWindows windows;
            const UpperStorey storey = let(number, *hall, built, windows);
            const Opening* const opening = opening_through(windows);
            const auto outside = std::count_if(storey.openings.begin(), storey.openings.end(), [](const UpperStorey::Opening& one) { return one.outside; });
            check(opening && outside > 0 && windows.all.size() == static_cast<size_t>(outside) && windows.near == opening->near(), what + "light comes in through what is open to the outside");
            if (!opening) continue;
            for (const RoomWindow& window : windows.all) {
                const auto same = [&](const UpperStorey::Opening& one) {
                    const bool north = one.side == WallFrame::kNorth;
                    const RoomWindow::Way face = window.at(0, 0, static_cast<double>(opening->shape.deep));
                    const bool width = window.pitch > 0 ? std::fabs(one.half * 2 + 9 - static_cast<double>(window.pitch)) < 0.01 : std::fabs(one.half - static_cast<double>(opening->shape.half)) < 4.5;
                    return one.outside && one.side == window.side && one.at == (north ? face.x : face.y) && std::fabs(one.across - (north ? face.y : face.x)) < 0.01 &&
                           one.foot + one.high / 2 == window.middle.z && one.high == 2 * static_cast<double>(opening->shape.tall) && width;
                };
                check(std::any_of(storey.openings.begin(), storey.openings.end(), same), what + "each where the storey has built it, and as large as that");
            }
            const RoomWindow& first = windows.all.front();
            // Measure this one alone. The light from a side wall can cross it.
            if (first.pitch > 0) windows.all.resize(1);
            const Sunlight light = sunlight_of(windows, kRoom, 1, static_cast<float>(first.middle.x), static_cast<float>(first.middle.y));
            Span out;
            for (float before = 0; before < 140; before += 0.5f) {
                const double along = first.pitch > 0 ? static_cast<double>(before * opening->source.aside) : 0;
                const RoomWindow::Way at = first.at(2 + along, 0, static_cast<double>(before));
                if (light.through(static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(floor)) > 0.1f) out.add(before);
            }
            check(out.wide() > 24 && out.from > 20 && out.to < 125, what + "and its light lies on the floor before it, from " + std::to_string(out.from) + " to " + std::to_string(out.to));
        }
    }
    const BuiltHall hall(make_hall(0, false));
    const Walls& walls = *hall.relief.walls;
    RoomWindows none, one;
    let_in(none, walls, RoomWindow::kPassage, {{WallFrame::kNorth, 100, 40, 38, 14, 11.5, false}});
    check(none.all.empty() && none.near == 0, "through one that leads to a passage only that light falls that goes by there");
    const double face = 40, foot = walls.base() + walls.high() + 2, high = 2 * static_cast<double>(shape_of(RoomWindow::kCleft).tall);
    let_in(one, walls, RoomWindow::kCleft, {{WallFrame::kNorth, 100, face, foot, high, 8, true}, {WallFrame::kNorth, 160, face, foot, high, 8, false}});
    check(one.all.size() == 1 && one.all[0].sunny && one.all[0].middle.x == 100 && one.all[0].middle.z == foot + high / 2, "a storey may build any kind of them, wherever it wants");
}

// He goes by at 10 pixels a second, 40 behind the bars and 40 over the ledge.
void test_rounds() {
    constexpr RoomWindow::Style kStyle = RoomWindow::kPassage;
    const Opening& opening = *opening_of(kStyle);
    UpperStorey storey;
    storey.crown = 34;
    constexpr double kFace = 60, kApart = 41;
    const auto open = [&](WallFrame::Side side, double at, double across, bool outside) { storey.openings.push_back({side, at, across, 39, 14, 11.5, outside}); };
    for (int i = 0; i < 9; i++) open(WallFrame::kNorth, 60 + i * kApart, kFace, false);
    open(WallFrame::kNorth, 100, kFace + 60, false);  // in a wall further in the south
    open(WallFrame::kWest, 181, kFace, false);
    open(WallFrame::kNorth, 182, kFace, true);  // Nobody goes by behind that.
    const float glass = static_cast<float>(kFace) - opening.shape.deep;
    const auto at = [&](float x) {
        Lamp lamp;
        lamp.x = x;
        lamp.y = glass - 40;
        lamp.z = 74;
        lamp.colour = {1.5f, 1.0f, 0.5f};
        return rounds_of(lamp, kStyle, storey, 0);
    };
    const Rounds here = at(183);  // right behind one of them
    check(here.is_there() && here.behind == 40 && std::fabs(here.above - 28) < 0.01f, "somebody goes by with a lantern");
    check(std::fabs(here.row[0] - 183) < 0.01f && std::fabs(std::fabs(here.row[1] - 183) - 41) < 0.01f && std::fabs(std::fabs(here.row[3] - 183) - 82) < 0.01f, "the openings are those that are nearest to him");
    Span out, across;
    for (float y = glass; y < 300; y += 0.5f) {
        if (here.through(183, y, 0) > 0.10f) out.add(y - glass);
    }
    check(out.from > 40 && out.from < 48 && out.to > 94 && out.to < 106, "the light through the one before him lies from 45 to 100 before the wall");
    for (float x = 145; x < 221; x += 0.5f) {
        if (here.through(x, glass + 50, 0) > 0.30f) across.add(x);
    }
    check(across.wide() > 45 && across.wide() < 66 && std::fabs((across.from + across.to) / 2 - 183) < 1.5f, "it is twice as broad as that, with him in its middle");
    // When he goes on by a pixel it goes the other way, by more than that.
    const auto edge_of = [&](const Rounds& rounds, float before) {
        for (float x = 125; x < 260; x += 0.05f) {
            if (rounds.through(x, glass + before, 0) > 0.2f) return x;
        }
        return 0.0f;
    };
    const Rounds next = at(186);
    for (const float before : {50.0f, 90.0f}) {
        const float moves = (edge_of(next, before) - edge_of(here, before)) / 3;
        check(moves < -1.0f && moves > -2.6f, "it wanders against his way, at 10 to 26 pixels in a second");
    }
    check(here.through(183, glass + 60, 0) > here.through(183, glass + 95, 0) * 1.3f && here.through(183, glass + 60, 0) > here.through(183 - 41 - 45, glass + 60, 0), "further away from him there is less of it");
    check(here.through(183, glass + 3, 0) == 0 && here.through(183, glass - 10, 60) == 0, "right before the wall and behind it there is none");
    // Through each of the row goes the same light as from a lamp that stands there: that is how the lighter qualities draw it.
    const RoomWindow second = here.opening(1);
    const float part = (74.0f - 0) / 28, x = here.x + (here.row[1] - here.x) * part, y = here.y + here.behind * part;
    check(second.middle.z == 46 && here.through(x, y, 0) > 0.2f, "the line from the lantern through the middle of the next one gets to the floor");
    check(!rounds_of({}, kStyle, storey, 0).is_there() && !Rounds().is_there() && Rounds().through(183, glass + 60, 0) == 0, "without a light there is none");
    Lamp lamp;
    lamp.x = 183, lamp.y = glass - 40, lamp.z = 74, lamp.colour = {1, 1, 1};
    check(!rounds_of(lamp, RoomWindow::kTall, storey, 0).is_there() && !rounds_of(lamp, kStyle, {}, 0).is_there(), "nor on a floor that has no such openings");
}

}  // namespace

int main() {
    test_shapes();
    test_lines(RoomWindow::kYard, "the yard");
    test_lines(RoomWindow::kPassage, "the passage");
    test_lines(RoomWindow::kStreet, "the street");
    test_lines(RoomWindow::kGap, "the morning");
    test_lines(RoomWindow::kBreach, "the wood");
    test_lines(RoomWindow::kLake, "the lake");
    test_lines(RoomWindow::kCleft, "the snow");
    test_lines(RoomWindow::kNarrow, "the second storm");
    test_places();
    test_rooms();
    test_hung_walls();
    test_pilasters();
    test_below();
    test_long_hall();
    test_gratings();
    test_own_openings();
    test_rounds();
    return result();
}
