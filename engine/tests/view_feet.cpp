// Where the game lets its hero walk there is floor: nothing that has a height stands there, and he is not drawn over what lies on a low wall. What
// is in his way has a body. In a hall of every kind of dungeon all that can be on a wall is on each of the four. With a folder in KEPT it goes
// through whole floors, a file for each room as the command "keep" of the staged scripts prints it (engine/tools/stage), with all that is solid there.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/camera.h"
#include "view/carvings.h"
#include "view/doorways.h"
#include "view/hangings.h"
#include "view/height_map.h"
#include "view/models.h"
#include "view/pieces.h"
#include "view/pilasters.h"
#include "view/prop_builder.h"
#include "view/wall_pictures.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr double kFall = 0.6745;            // something is seen so much further north for each pixel of its height
constexpr double kLow = 2, kOverHim = 26;   // pixels. What is lower is no obstacle, and below what is higher he passes
constexpr int kBeside = 8, kNorth = 14, kSouth = 2, kFeet = 8;  // the game's box around his place, and how much of it his feet take
constexpr int kMostInside = 2, kMostUnder = 1;

// --- Where he can be -------------------------------------------------------------------------------------------------

// On his way out he is between the posts of a door.
bool is_leaving(const Door& door, int x, int y) {
    if (door.inside(x, y) > 0) return true;
    if (door.across ? y <= door.y || y >= door.y + Door::kWide : x <= door.x || x >= door.x + Door::kWide) return false;
    if (door.across) return door.across < 0 ? x - kBeside < door.x + Door::kDeep : x + kBeside > door.x;
    return door.down < 0 ? y - kNorth < door.y + Door::kDeep : y + kSouth > door.y;
}

// One storey of a room.
class Ground {
public:
    Ground(const Room& room, bool upper) : wide_(room.columns * kTile), tall_(room.rows * kTile), free_(static_cast<size_t>(wide_ * tall_)), inside_(free_.size()) {
        find_free(room, upper);
        find_reached(room, upper);
        find_covered();
    }
    // How far a place lies inside of all that his feet can cover. 0 beside that
    int inside(double x, double y) const {
        const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
        return has(column, row) ? inside_[at(column, row)] : 0;
    }
    // So many rows of him lie over what one sees at a place, although he stands north of `row`.
    int over(double x, double y, double row) const {
        constexpr int kHigh = 20, kHalf = 6;  // what one sees of him
        const int column = static_cast<int>(std::floor(x)), last = static_cast<int>(std::floor(std::min(row, y + kHigh))) - kSouth;
        for (int own = last; own + kSouth > y; own--) {
            for (int aside = -kHalf; aside <= kHalf; aside++) {
                if (has(column + aside, own) && free_[at(column + aside, own)]) return static_cast<int>(own + kSouth - y);
            }
        }
        return 0;
    }

private:
    bool has(int x, int y) const { return x >= 0 && y >= 0 && x < wide_ && y < tall_; }
    size_t at(int x, int y) const { return static_cast<size_t>(y * wide_ + x); }

    void find_free(const Room& room, bool upper) {
        constexpr int kEdge = 3 * kTile;  // nobody is nearer to the end of a room
        const std::vector<uint32_t>& floor = room.maps[upper ? Map::kFloor : Map::kFloorLower];
        const std::vector<uint32_t>& above = room.maps[Map::kFloor];  // below that nobody is seen
        for (int y = kEdge; y < tall_ - kEdge; y++) {
            for (int x = kEdge; x < wide_ - kEdge; x++) {
                const bool leaves = std::any_of(room.doors.begin(), room.doors.end(), [&](const Door& door) { return door.lower != upper && is_leaving(door, x, y); });
                const size_t tile = static_cast<size_t>(y / kTile * room.columns + x / kTile);
                free_[at(x, y)] = !leaves && floor[tile] && (upper || !above[tile]);
            }
        }
        for (const Obstacle& obstacle : room.obstacles) {
            if (obstacle.level == (upper ? 0 : 1)) continue;
            const int left = static_cast<int>(std::floor(obstacle.left)) - kBeside + 1, right = static_cast<int>(std::ceil(obstacle.right)) + kBeside;
            const int top = static_cast<int>(std::floor(obstacle.top)) - kSouth + 1, bottom = static_cast<int>(std::ceil(obstacle.bottom)) + kNorth;
            for (int y = std::max(top, 0); y < std::min(bottom, tall_); y++) {
                for (int x = std::max(left, 0); x < std::min(right, wide_); x++) free_[at(x, y)] = 0;
            }
        }
    }
    // Only what he can walk to from a door or a stair. A storey without any is reached by falling.
    void find_reached(const Room& room, bool upper) {
        std::vector<std::pair<int, int>> open;
        std::vector<uint8_t> reached(free_.size());
        const auto go = [&](int x, int y) {
            if (!has(x, y) || !free_[at(x, y)] || reached[at(x, y)]) return;
            reached[at(x, y)] = 1;
            open.push_back({x, y});
        };
        const auto start = [&](double x, double y) {
            constexpr int kAround = 10;
            for (int i = 0; i < (2 * kAround + 1) * (2 * kAround + 1); i++) go(static_cast<int>(x) + i % (2 * kAround + 1) - kAround, static_cast<int>(y) + i / (2 * kAround + 1) - kAround);
        };
        for (const Door& door : room.doors) {
            if (door.lower == upper) continue;
            constexpr double kMiddle = Door::kWide / 2.0, kStep = 18;  // that he takes into the room
            if (door.across) start(door.across < 0 ? door.x + Door::kDeep + kStep : door.x - kStep, door.y + kMiddle);
            else start(door.x + kMiddle, door.down < 0 ? door.y + Door::kDeep + kStep + kBeside : door.y - kStep + kBeside);
        }
        for (const Stairs& stairs : room.stairs) {
            start(stairs.x + 2 * kTile, stairs.y - kBeside);
            start(stairs.x + 2 * kTile, stairs.y + stairs.height + kNorth);
        }
        if (open.empty()) return;
        while (!open.empty()) {
            const auto [x, y] = open.back();
            open.pop_back();
            go(x + 1, y), go(x - 1, y), go(x, y + 1), go(x, y - 1);
        }
        free_ = reached;
    }
    void find_covered() {
        constexpr int kFar = 60;
        for (int y = 0; y < tall_; y++) {
            for (int x = 0; x < wide_; x++) {
                if (!free_[at(x, y)]) continue;
                for (int down = y + kSouth - kFeet; down < y + kSouth; down++) {
                    for (int across = x - kBeside; across < x + kBeside; across++) inside_[at(across, down)] = kFar;
                }
            }
        }
        const int count = wide_ * tall_;
        for (int i = 0; i < 2 * count; i++) {
            const bool back = i >= count;
            const int place = back ? 2 * count - 1 - i : i, x = place % wide_, y = place / wide_, step = back ? 1 : -1;
            int& here = inside_[at(x, y)];
            if (has(x + step, y)) here = std::min(here, inside_[at(x + step, y)] + 1);
            if (has(x, y + step)) here = std::min(here, inside_[at(x, y + step)] + 1);
        }
    }

    int wide_, tall_;
    std::vector<uint8_t> free_;
    std::vector<int> inside_;
};

struct Storeys {
    Ground upper, lower;
    explicit Storeys(const Room& room) : upper(room, true), lower(room, false) {}
    const Ground& of(bool is_lower) const { return is_lower ? lower : upper; }
};

// --- What stands there -----------------------------------------------------------------------------------------------

struct Reach {
    int inside = 0, over = 0;
    double x = 0, y = 0, z = 0;  // of what reaches in furthest
    size_t faces = 0;

    void take(const Reach& other) {
        if (other.inside > inside) inside = other.inside, x = other.x, y = other.y, z = other.z;
        over = std::max(over, other.over);
        faces += other.faces;
    }
    bool is_good() const { return inside <= kMostInside && over <= kMostUnder; }
};

// How far faces reach in, whose corners go around them. `behind`: he is drawn over them wherever he stands.
Reach reach_of(const Storeys& storeys, const Relief& relief, const Corner* corners, size_t faces, bool lower, bool behind) {
    Reach reach;
    reach.faces = faces;
    const Ground& ground = storeys.of(lower);
    const double floor = lower ? static_cast<double>(kLowerFloor) : 0;
    const auto far = [](const Corner& a, const Corner& b) { return std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y), static_cast<double>(a.z - b.z)); };
    for (; faces > 0; faces--, corners += 4) {
        const int flags = static_cast<int>(corners[0].colour >> 24), matter = flags & (kLies - 1);
        const bool is_card = flags & kIsCard;
        if (matter == Matter::kShade || matter == Matter::kLeaves || (!is_card && (flags & kLies))) continue;
        const int across = std::max(static_cast<int>(std::ceil(std::max(far(corners[0], corners[1]), far(corners[3], corners[2])))), 1);
        const int down = std::max(static_cast<int>(std::ceil(std::max(far(corners[0], corners[3]), far(corners[1], corners[2])))), 1);
        for (int i = 0; i < (across + 1) * (down + 1); i++) {
            const double s = static_cast<double>(i % (across + 1)) / across, t = static_cast<double>(i / (across + 1)) / down;
            const auto part = [&](const auto& of) { return (1 - t) * ((1 - s) * of(corners[0]) + s * of(corners[1])) + t * ((1 - s) * of(corners[3]) + s * of(corners[2])); };
            const double x = part([](const Corner& corner) { return static_cast<double>(corner.x); }), y = part([](const Corner& corner) { return static_cast<double>(corner.y); });
            // The colour of a card says how high its picture stands.
            const double z = part([&](const Corner& corner) { return static_cast<double>(corner.z) + (is_card ? (corner.colour >> 16 & 0xff) * kSolidRise : 0); });
            const Reach one{ground.inside(x, y), behind ? ground.over(x, y - (z - floor) * kFall, y) : 0, x, y, z, 0};
            if (one.inside <= reach.inside && one.over <= reach.over) continue;
            const double high = z - std::max(relief.height_at(x, y, lower), floor);
            if (high > kLow && high < kOverHim) reach.take(one);
        }
    }
    return reach;
}

bool is_lower(int group) { return group == Props::kOnLower || group == Props::kReachingUp || group == Props::kHungLower; }

// `low`: it is on a wall in the south, over which he looks. On the others he may well be before what hangs there.
Reach reach_of(const Storeys& storeys, const Relief& relief, const Props& props, bool low) {
    Reach reach;
    for (int group = 0; group < Props::kGroups; group++) {
        if (group == Props::kFeetLower || group == Props::kFeetUpper) continue;
        const Props::Range range = props.between(static_cast<Props::Group>(group), -1e6, 1e6);
        const bool behind = low && (group == Props::kHungLower || group == Props::kHungUpper);
        reach.take(reach_of(storeys, relief, props.corners.data() + static_cast<size_t>(range.first) * 4, range.count, relief.tall || is_lower(group), behind));
    }
    return reach;
}

Props props_for(const Room& room) {
    Props props;
    props.width = room.columns;
    props.height = room.rows;
    return props;
}

template <class Add>
Reach reach_of_one(const Storeys& storeys, const Relief& relief, const Room& room, bool low, const Add& add) {
    Props props = props_for(room);
    PropBuilder to(props);
    add(to);
    to.finish();
    return reach_of(storeys, relief, props, low);
}

// Those that change while one looks at them are drawn by themselves.
Reach reach_of_picture(const Storeys& storeys, const Relief& relief, const WallPicture& picture, double x, double y) {
    WallFrame frame;
    if (!picture.find_frame(*relief.walls_of(false), x, y, frame)) return {};
    std::vector<Corner> corners;
    picture.add_faces(frame, picture.shape_of(frame, relief.wall_kind), true, corners);
    for (size_t i = 0; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);
    const bool lower = relief.tall || (frame.is_standing() && relief.below);
    return reach_of(storeys, relief, corners.data(), corners.size() / 4, lower, picture.side == WallFrame::kSouth && !frame.is_near());
}

// --- A hall of our own -----------------------------------------------------------------------------------------------

constexpr WallFrame::Side kSides[] = {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest, WallFrame::kEast};
using Found = std::map<std::string, Reach>;

// The upper left tile of what is in the middle of a wall and so many tiles long
struct Start {
    int column, row;
};
Start start_on(WallFrame::Side side, bool lower, int along) {
    const int first = kHallRoof + (lower ? kHallWall : 0), last = kHallSize - first - kHallWall, middle = (kHallSize - along) / 2;
    if (side == WallFrame::kNorth || side == WallFrame::kSouth) return {middle, side == WallFrame::kNorth ? first : last};
    return {side == WallFrame::kWest ? first : last, middle};
}

Pilaster pilaster_on(WallFrame::Side side, bool lower, int kind) {
    const Start start = start_on(side, lower, Pilaster::kAlong);
    Pilaster pilaster;
    pilaster.side = side;
    pilaster.lower = lower;
    pilaster.kind = kind;
    pilaster.column = pilaster.foot_column = start.column;
    pilaster.row = pilaster.foot_row = start.row;
    if (side == WallFrame::kNorth || side == WallFrame::kSouth) pilaster.foot_row += side == WallFrame::kNorth ? Pilaster::kDeep : -1;
    else pilaster.foot_column += side == WallFrame::kWest ? Pilaster::kDeep : -1;
    return pilaster;
}

Doorway doorway_on(WallFrame::Side side, bool lower, int kind, DoorLook look) {
    const Start start = start_on(side, lower, Doorway::kColumns);
    Doorway doorway;
    doorway.kind = kind;
    doorway.look = look;
    doorway.door.x = start.column * kTile;
    doorway.door.y = start.row * kTile;
    doorway.door.lower = lower;
    if (side == WallFrame::kNorth || side == WallFrame::kSouth) doorway.door.down = side == WallFrame::kNorth ? -1 : 1;
    else doorway.door.across = side == WallFrame::kWest ? -1 : 1;
    return doorway;
}

void hang_all(const Storeys& storeys, const Relief& relief, const Room& room, WallFrame::Side side, int kind, Found& found) {
    constexpr int kLong = 4;  // tiles
    const Start start = start_on(side, false, kLong);
    const bool turned = side == WallFrame::kWest || side == WallFrame::kEast, low = side == WallFrame::kSouth;
    for (int style = 0; style < kMuralStyles; style++) {
        Hanging hanging;
        hanging.carving = find_mural(kind, style);
        hanging.model = find_mural_model(kind, style);
        hanging.side = side;
        hanging.map = Map::kDecor;
        hanging.column = start.column;
        hanging.row = start.row;
        hanging.wide = kLong * kTile;
        hanging.tall = kHallWall * kTile;
        if (hanging.carving || hanging.model) found["decorations"].take(reach_of_one(storeys, relief, room, low, [&](PropBuilder& to) { add_hanging(to, hanging, relief, 0, 0); }));
    }
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.side != side || (picture.kind != WallPicture::kLit && picture.kind != WallPicture::kCurtain)) continue;
        // The picture of a light begins one tile below the upper edge of the wall, and that of a curtain ends one before it.
        const int before = picture.is_light() ? (side == WallFrame::kNorth || side == WallFrame::kWest) : -(side == WallFrame::kSouth || side == WallFrame::kEast);
        found[picture.is_light() ? "lights" : "curtains"].take(reach_of_picture(storeys, relief, picture, (start.column + (turned ? before : 0)) * kTile, (start.row + (turned ? 0 : before)) * kTile));
    }
}

void test_halls() {
    const char* const names[] = {"in the north", "in the south", "in the west", "in the east"};
    Found found[4];
    for (int at = 0; at < 2 * kFloorKinds; at++) {
        const int kind = at / 2, level = at % 2 ? 0 : 1;
        const bool two = level == 0;
        Room room = make_hall(kind, two);
        const double size = kHallSize * kTile, edge = (kHallRoof + kHallWall * (two ? 2 : 1)) * kTile;
        room.obstacles = {{0, 0, size, edge, level}, {0, size - edge, size, size, level}, {0, 0, edge, size, level}, {size - edge, 0, size, size, level}};
        const BuiltHall built(room);
        const Storeys storeys(room);
        for (size_t i = 0; i < 4; i++) {
            const WallFrame::Side side = kSides[i];
            const auto add = [&](const char* what, const auto& one) { found[i][what].take(reach_of_one(storeys, built.relief, room, side == WallFrame::kSouth, one)); };
            add("pillars", [&](PropBuilder& to) { add_pilaster(to, pilaster_on(side, two, kind), built.relief, 0, 0); });
            for (const DoorLook look : {DoorLook::kFramed, DoorLook::kExit, DoorLook::kBlown}) {
                Doorway doorway = doorway_on(side, two, kind, look);
                add("doors", [&](PropBuilder& to) { add_doorway(to, doorway, built.relief); });
            }
            if (!two) hang_all(storeys, built.relief, room, side, kind, found[i]);
        }
    }
    for (size_t i = 0; i < 4; i++) {
        check(found[i].size() == 5, std::string("everything has its place ") + names[i]);
        for (const auto& [what, reach] : found[i]) {
            check(reach.faces > 100 * kFloorKinds && reach.is_good(), what + " " + names[i] + " reach " + std::to_string(reach.inside) + " pixels over the floor, and he stands on " + std::to_string(reach.over));
        }
    }
}

// In a room as high as the picture that ends a few rows behind the foot of the southern wall. There one still sees what burns on it, and yet it does
// not burn before the feet of whoever stands there.
void test_flames() {
    constexpr int kRows = 8, kBeforeFeet = 3;
    constexpr double kMean = 0.71, kMost = 0.85, kSeen = 0.8;  // parts of the height that a flame has at most
    int lamps = 0;
    for (const bool two : {false, true}) {
        const BuiltHall built(make_hall(0, two));
        const double foot = (kHallSize - kHallRoof - kHallWall) * kTile, floor = two ? static_cast<double>(kLowerFloor) : 0;
        TiltedCamera camera;
        camera.x = (kHallSize * kTile - TiltedCamera::kWidth) / 2;
        camera.y = foot + kRows - TiltedCamera::kHeight;
        camera.aim(1);
        for (const WallPicture& picture : kWallPictureTable) {
            if (picture.kind != WallPicture::kLit || picture.side != WallFrame::kSouth) continue;
            const Start start = start_on(picture.side, false, 4);
            WallFrame frame;
            if (!picture.find_frame(*built.relief.walls_of(false), start.column * kTile, start.row * kTile, frame) || frame.is_standing() != two) continue;
            lamps++;
            for (int i = 0; i < WallPicture::kFlames; i++) {
                const Vector at = WallPicture::flame(frame, i);
                const TiltedCamera::Point low = camera.project(at.x, at.y, at.z), edge = camera.project(at.x, foot - (two ? kHallWall * kTile : 0), floor);
                const double high = WallPicture::flame_height(frame) * low.size, tip = low.y - kMean * high;
                check(TiltedCamera::kHeight - tip > kSeen * (low.y - tip), "a flame in the south is seen where a room is as high as the picture");
                check(edge.y - (low.y - kMost * high) < kBeforeFeet, "and does not burn before the feet of whoever stands there");
                if (std::getenv("TELL")) printf("flame at %.1f,%.1f: %.1f rows below the foot, its tip %.1f, the edge of the picture %.1f\n", at.y - foot, at.z, low.y - edge.y, tip - edge.y, TiltedCamera::kHeight - edge.y);
            }
        }
    }
    check(lamps == 2, "there is a lamp in the south, and one over a lower floor");
}

// Over the way out of a lower floor the game draws an arrow, on the last tiles of its wall.
void test_lamp_over_door() {
    constexpr int kFirst = kHallSize - kHallRoof - 2 * kHallWall, kWide = 4;
    constexpr double kMost = 0.85;
    const Start start = start_on(WallFrame::kSouth, false, kWide);
    Room room = make_hall(0, true);
    for (int row = kFirst; row < kFirst + kHallWall; row++) {
        for (const int column : {start.column + 1, start.column + 2}) room.at(Map::kWallsLower, column, row) = 0;
    }
    const BuiltHall built(room);
    TiltedCamera camera;
    camera.x = (kHallSize * kTile - TiltedCamera::kWidth) / 2;
    camera.y = kHallSize * kTile - TiltedCamera::kHeight;
    camera.aim(1);
    int lamps = 0;
    for (const WallPicture& picture : kWallPictureTable) {
        WallFrame frame;
        if (picture.kind != WallPicture::kLit || picture.side != WallFrame::kSouth || !picture.find_frame(*built.relief.walls_of(false), start.column * kTile, start.row * kTile, frame) || !frame.is_over_door()) continue;
        lamps++;
        for (int i = 0; i < WallPicture::kFlames; i++) {
            const Vector at = WallPicture::flame(frame, i);
            const TiltedCamera::Point low = camera.project(at.x, at.y, at.z), arrow = camera.project(at.x, (kFirst + kHallWall) * kTile, 0);
            const double tip = low.y - kMost * WallPicture::flame_height(frame) * low.size;
            check(tip > arrow.y, "the flames of a lamp over a door do not hide its arrow");
            if (std::getenv("TELL")) printf("flame over a door at %.1f,%.1f: its tip %.1f rows below the arrow\n", at.y - kFirst * kTile, at.z, tip - arrow.y);
        }
    }
    check(lamps == 1, "there is a lamp over a door");
}

// --- Whole floors ----------------------------------------------------------------------------------------------------

// What he goes over, up or into because that is what it is for, and what only lies about: cups, bottles and bones.
bool is_way(const PropCell& cell) {
    constexpr int kHouses = 82, kHousesEnd = 90, kHouseColumns = 16;  // where the sheet has the fronts of the shops in the mines, with their doors
    if (cell.upon || (cell.prop.piece && kPieceTable[cell.prop.piece - 1].step)) return true;
    const int column = cell.tile % Sheet::kColumns, row = cell.tile / Sheet::kColumns;
    switch (cell.prop.shape) {
        case Prop::kStairs: case Prop::kStep: case Prop::kLog: case Prop::kBuilt: return true;
        case Prop::kFront: case Prop::kTop: return column < kHouseColumns && row >= kHouses && row < kHousesEnd;
        default: return false;
    }
}

// Whether an obstacle has a body where he can touch its edges.
bool has_body(const Storeys& storeys, const RoomHeights& heights, const Obstacle& obstacle, bool lower) {
    constexpr int kFar = 16, kFew = 8;  // so far behind its edge the body may begin, and along so many pixels there may be none
    const HeightMap& map = lower ? heights.lower : heights.upper;
    int touched = 0, bare = 0;
    const auto look = [&](double x, double y, int across, int down) {
        if (!storeys.of(lower).inside(x - across * kLow, y - down * kLow)) return;
        touched++;
        bool found = false;
        for (int far = 0; far < kFar && !found; far++) found = map.at(x + across * (far + 0.5), y + down * (far + 0.5)) > kLow;
        bare += !found;
    };
    for (double x = obstacle.left + 0.5; x < obstacle.right; x++) look(x, obstacle.top, 0, 1), look(x, obstacle.bottom, 0, -1);
    for (double y = obstacle.top + 0.5; y < obstacle.bottom; y++) look(obstacle.left, y, 1, 0), look(obstacle.right, y, -1, 0);
    return bare <= kFew || bare * 3 < touched;
}
// So many obstacles have none. The game's objects have bodies of their own, which are not here.
int count_bare(const std::string& name, const Room& room, const RoomCells& cells, const Relief& relief, const Storeys& storeys) {
    Props props = props_for(room);
    props.cells = cells.props;
    PropBuilder to(props);
    while (to.step()) {}
    for (Doorway doorway : cells.doorways) add_doorway(to, doorway, relief);
    to.finish();
    RoomHeights heights;
    heights.begin(relief, cells.grid, {0, 0, static_cast<float>(room.columns * kTile), static_cast<float>(room.rows * kTile)});
    heights.add(props);
    int bare = 0;
    for (const Obstacle& obstacle : room.obstacles) {
        for (const bool lower : {false, true}) {
            if (obstacle.thing || obstacle.level == (lower ? 1 : 0) || (lower ? heights.lower : heights.upper).rises.empty() || has_body(storeys, heights, obstacle, lower)) continue;
            printf("%s: there is no body at %.0f,%.0f, %.0f wide and %.0f deep\n", name.c_str(), obstacle.left, obstacle.top, obstacle.right - obstacle.left, obstacle.bottom - obstacle.top);
            bare++;
        }
    }
    return bare;
}

void look_at(const std::string& name, const Room& room, Found& found, int& bare) {
    static const Sheet sheet;
    const RoomCells cells = read_cells(sheet, room.tiles());
    const Relief relief = build_relief(cells.grid, room.stairs, room.outdoors);
    if (!relief.indoors || !relief.walls) return;
    const Storeys storeys(room);
    const auto note = [&](const char* what, const Reach& reach) {
        if (!reach.is_good()) printf("%s: %s, %d inside at %.0f,%.0f,%.0f and %d under him\n", name.c_str(), what, reach.inside, reach.x, reach.y, reach.z, reach.over);
        found[what].take(reach);
    };
    const auto add = [&](const char* what, bool low, const auto& one) { note(what, reach_of_one(storeys, relief, room, low, one)); };
    for (const Hanging& hanging : cells.hangings) add("decorations", hanging.side == WallFrame::kSouth, [&](PropBuilder& to) { add_hanging(to, hanging, relief, 0, 0); });
    for (const Pilaster& pilaster : cells.pilasters) add("pillars", pilaster.side == WallFrame::kSouth, [&](PropBuilder& to) { add_pilaster(to, pilaster, relief, 0, 0); });
    for (Doorway doorway : cells.doorways) add("doors", doorway.door.down > 0, [&](PropBuilder& to) { add_doorway(to, doorway, relief); });
    for (const Thing& thing : room.things) {
        for (const WallPicture& picture : kWallPictureTable) {
            if (picture.side != thing.side || picture.kind != (thing.curtain ? WallPicture::kCurtain : WallPicture::kLit)) continue;
            note(thing.curtain ? "curtains" : "lights", reach_of_picture(storeys, relief, picture, thing.x, thing.y));
        }
    }
    Props props = props_for(room);
    props.cells = cells.props;
    for (PropCell& cell : props.cells) {
        if (is_way(cell)) cell = {};
    }
    PropBuilder to(props);
    while (to.step()) {}
    to.finish();
    note("furniture", reach_of(storeys, relief, props, false));
    bare += count_bare(name, room, cells, relief, storeys);
}

int test_files(const char* folder) {
    Found found;
    int rooms = 0, bare = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        Room room;
        if (!read(entry.path().string(), room)) {
            check(false, entry.path().string() + " is no room");
            continue;
        }
        look_at(entry.path().stem().string(), room, found, bare);
        rooms++;
    }
    for (const auto& [what, reach] : found) check(reach.is_good(), what + " of " + std::to_string(rooms) + " rooms reach " + std::to_string(reach.inside) + " pixels over the floor, and he stands on " + std::to_string(reach.over));
    check(bare * 50 <= rooms, "of all that is in his way " + std::to_string(bare) + " have no body here. Long blocks that a switch raises are things");
    return result();
}

}  // namespace

int main() {
    if (const char* const folder = std::getenv("KEPT")) return test_files(folder);
    test_halls();
    test_flames();
    test_lamp_over_door();
    return result();
}
