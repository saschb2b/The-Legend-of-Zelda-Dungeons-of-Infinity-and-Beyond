#include "view/level.h"

#include <algorithm>

#include "view/kept_floor.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {
// The global variables that hold the maps, in the order of RoomTiles::Map.
constexpr const char* kMapNames[RoomTiles::kMaps] = {
    "TMID_Floor_Lower", "TMID_Walls_Lower", "TMID_Decor_Lower", "TMID_Floor_Upper", "TMID_StairMonuments", "TMID_StairMonumentsDecor",
    "TMID_Walls_Upper", "TMID_Decor_Upper", "TMID_Tiles_Higher", "TMID_Tiles_Highest", "TMID_Tiles_Ceiling", "TMID_Water_Lower",
    "TMID_Water_Upper", "TMID_Lava",
};
constexpr int kLongestSide = 512;       // tiles. No room of the game is nearly as large
// Numbers of the game
constexpr int kStairsToTheNorth = 8, kVillage = 4, kTownOfDwarves = 5, kOutdoors = 0, kHouse = 1, kUpperFloor = 1, kOnRug = 0;
}  // namespace

Level::Known::Known(Names& names)
    : current_room(names.number("CurrentRoomIndex")), next_room(names.number("TransitionRoomIndex")), level(names.number("Level")),
      index(names.number("Index")), rooms(names.number("Rooms")), x(names.number("x")), y(names.number("y")), column(names.number("TileX")),
      row(names.number("TileY")), columns(names.number("TileW")), rows(names.number("TileH")), layout(names.number("Template")),
      stairs(names.number("Stairs")), height(names.number("height")), number(names.number("gid")), width(names.number("W")), high(names.number("H")),
      kind(names.number("TemplateClass")), sort(names.number("TemplateSubClass")), passage(names.number("PassageArea")),
      status(names.number("Status")), secret(names.number("SecretType")), floor(names.number("FloorLevel")), opened(names.number("Opened")),
      light(names.number("LightingFrame")),
      house(names.number("House_RoomIndex")), warp(names.number("Warp_DestRoomIndex")), shop(names.number("ShopType")),
      shop_width(names.number("ShopW")), shop_high(names.number("ShopH")), snow(names.number("NovaSnow")), fireworks(names.number("NovaFireworks")), dark(names.number("Lighting")), location(names.number("Location")) {
    for (int map = 0; map < RoomTiles::kMaps; map++) maps[map] = names.number(kMapNames[map]);
}

Level::Level(World& world, const KeptFloor* kept, bool in_rooms)
    : world_(world), kept_(kept), in_rooms_(in_rooms), known_(world.memory.names), player_(find_object(world.game, "oLink")),
      waterfall_(find_object(world.game, "oWaterfall")), pond_(find_object(world.game, "oGemPondWater")), shop_(find_object(world.game, "oShop")),
      door_(find_object(world.game, "oDoor")), wall_door_(find_object(world.game, "oCastleWallDoor")),
      wall_light_(find_object(world.game, "oWallLight")), curtain_(find_object(world.game, "oCurtain")), house_door_(find_object(world.game, "oHouseDoor")),
      chest_(find_object(world.game, "oItem_Treasure")), large_chest_(find_object(world.game, "oTreasureLarge")), enemy_(find_object(world.game, "oEnemy")),
      chicken_(find_object(world.game, "oEnemy_Chicken")) {}

const Value* Level::global(Name name) const { return kept_ ? kept_->global(name) : world_.scripts.globals().find(name); }
Instance* Level::first(int object) const { return object < 0 ? nullptr : kept_ ? kept_->first(object) : world_.first(object); }
int Level::here() const { return kept_ ? 0 : read_whole(global(known_.current_room), -1); }
int Level::next() const { return kept_ ? -1 : read_whole(global(known_.next_room), -1); }
int Level::floor() const { return kept_ ? 0 : read_whole(read_member(global(known_.level), known_.index), -1); }
int Level::rooms() const { return kept_ ? in_rooms_ ? KeptFloor::kRooms : 1 : read_length(read_member(global(known_.level), known_.rooms)); }
bool Level::snows() const {
    constexpr int kFloorOfTheVillage = 6;
    return !kept_ && floor() == kFloorOfTheVillage && read_number(global(known_.snow), 0) > 0.5;
}
bool Level::is_last_evening() const { return snows() && read_number(global(known_.fireworks), 0) > 0.5; }
bool Level::is_dark(int index) const { return read_number(read_member(room_data(index), known_.dark), 0) > 0.5; }
bool Level::is_calm() const {
    bool is_calm = true;
    if (!kept_) world_.lists.each(enemy_, [&](Instance& instance) { is_calm = is_calm && instance.object == chicken_; });
    return is_calm;
}
const Value* Level::room_data(int index) const { return read_item(read_member(global(known_.level), known_.rooms), index); }
const TileMapThing* Level::find_map(int map) const {
    if (in_rooms_ && map == RoomTiles::kFloorLower) map = RoomTiles::kFloor;  // the same lies there, where nobody sees it
    return kept_ ? kept_->find_map(map) : world_.layers.find_tile_map(read_whole(global(known_.maps[map]), -1));
}

bool Level::find_room(int index, Room& room) const {
    if (kept_) {
        // The first one is that in the south, where the hero comes from.
        const int rows = KeptFloor::kRows / rooms(), row = KeptFloor::kRows - (index + 1) * rows;
        room = {KeptFloor::kLeft, KeptFloor::kTop + row * kTile, 0, row, KeptFloor::kColumns, rows, false, false};
        return index >= 0 && index < rooms();
    }
    const Value* const data = room_data(index);
    const auto whole = [&](Name name) { return read_whole(read_member(data, name), 0); };
    room.x = read_number(read_member(data, known_.x), 0);
    room.y = read_number(read_member(data, known_.y), 0);
    room.column = whole(known_.column);
    room.row = whole(known_.row);
    room.columns = whole(known_.columns);
    room.rows = whole(known_.rows);
    const int kind = whole(known_.kind), sort = whole(known_.sort);
    room.is_outdoors = kind == kVillage && sort == kOutdoors;
    room.is_house = (kind == kVillage || kind == kTownOfDwarves) && sort == kHouse;
    return room.columns > 0 && room.rows > 0 && room.columns <= kLongestSide && room.rows <= kLongestSide;
}

std::vector<Level::Room> Level::open_rooms() const {
    std::vector<Room> open;
    for (int index = 0; index < rooms(); index++) {
        Room room;
        if (find_room(index, room) && room.is_outdoors) open.push_back(room);
    }
    return open;
}

bool Level::find_player(double& x, double& y) const {
    bool found = false;
    world_.lists.each(player_, [&](const Instance& player) { found = true, x = player.x, y = player.y; });
    return found;
}

std::vector<Stairs> Level::stairs_of(int index) const {
    const Value* const list = read_member(read_member(room_data(index), known_.layout), known_.stairs);
    std::vector<Stairs> stairs;
    for (int i = 0; i < read_length(list); i++) {
        const Value* const data = read_item(list, i);
        const auto whole = [&](Name name) { return read_whole(read_member(data, name), 0); };
        stairs.push_back({whole(known_.x), whole(known_.y), whole(known_.height), whole(known_.number) == kStairsToTheNorth});
    }
    return stairs;
}

// False for one that leads nowhere.
bool Level::read_door(Instance& instance, Door& door) const {
    // The game keeps the way behind the frame, on the side that it leads to.
    const Value* const passage = instance.find(known_.passage);
    const double left = read_number(read_item(passage, 0), instance.x) - instance.x,
        top = read_number(read_item(passage, 1), instance.y) - instance.y;
    const double right = read_number(read_item(passage, 2), instance.x) - instance.x;
    if (left == 0 && right == 0) return false;
    door.x = instance.x;
    door.y = instance.y;
    constexpr double kBeside = 20, kPast = 50;
    if (left < -kBeside) door.across = -1;
    else if (right > kPast) door.across = 1;
    else door.down = top < -kBeside ? -1 : 1;
    door.lower = read_whole(instance.find(known_.floor), kUpperFloor) != kUpperFloor;
    door.status = static_cast<Door::Status>(std::clamp(read_whole(instance.find(known_.status), 0), 0, static_cast<int>(Door::kUnused)));
    // The game counts a wall that is only an illusion with the doors that somebody has found. It stays a wall for whoever looks at it.
    constexpr int kIllusion = 2;
    door.secret = door.status == Door::kSecret || read_whole(instance.find(known_.secret), -1) == kIllusion;
    // Its picture shows whether there is light here, and in the next room.
    constexpr int kFromLightToLight = 0, kFromDarkToLight = 2;
    const int light = read_whole(instance.find(known_.light), 1);
    door.lit = light == kFromLightToLight || light == kFromDarkToLight;
    door.id = instance.id;
    return true;
}

std::vector<Door> Level::doors() const {
    std::vector<Door> doors;
    if (kept_) return doors;
    world_.lists.each(door_, [&](Instance& instance) {
        Door door;
        if (read_door(instance, door)) doors.push_back(door);
    });
    return doors;
}

std::vector<Door> Level::all_doors() const {
    std::vector<Door> doors = this->doors();
    if (kept_) return doors;
    world_.lists.each_asleep([&](Instance& instance) {
        Door door;
        if (instance.object == door_ && read_door(instance, door)) doors.push_back(door);
    });
    return doors;
}

std::vector<Door> Level::holes() const {
    if (kept_) return kept_->holes();
    std::vector<Door> holes;
    world_.lists.each(wall_door_, [&](Instance& instance) {
        Door door;
        if (read_number(instance.find(known_.opened), 0) < 0.5 || !read_door(instance, door)) return;
        door.hole = true;
        holes.push_back(door);
    });
    return holes;
}

template <typename Take>
void Level::each_of(int object, Take&& take) const {
    if (kept_) return;
    world_.lists.each(object, take);
    world_.lists.each_asleep([&](Instance& instance) {
        if (instance.object == object) take(instance);
    });
}

std::vector<Way> Level::ways() const {
    std::vector<Room> places(static_cast<size_t>(rooms()));
    for (size_t i = 0; i < places.size(); i++) {
        if (!find_room(static_cast<int>(i), places[i])) places[i] = {};
    }
    const auto room_at = [&](double x, double y) {
        for (size_t i = 0; i < places.size(); i++) {
            if (x >= places[i].x && y >= places[i].y && x < places[i].right() && y < places[i].bottom()) return static_cast<int>(i);
        }
        return -1;
    };
    std::vector<Way> ways;
    const auto add = [&](const Way& way) {
        if (way.from >= 0 && way.to >= 0 && way.to < static_cast<int>(places.size()) && way.from != way.to) ways.push_back(way);
    };
    const auto add_both = [&](const Way& way) {
        add(way);
        add({way.to, way.from, way.end_x, way.end_y, way.x, way.y, way.detour});
    };
    for (const Door& door : all_doors()) {
        // The next room is the first one behind the frame.
        constexpr double kStep = 16, kLongest = 256, kSecret = 2000, kLocked = 300;
        const double x = door.x + (door.across ? Door::kDeep : Door::kWide) / 2.0, y = door.y + (door.across ? Door::kWide : Door::kDeep) / 2.0;
        Way way{room_at(x, y), -1, x, y, x, y, door.status == Door::kSecret ? kSecret : door.status == Door::kLocked ? kLocked : 0};
        for (double far = kStep; far <= kLongest && (way.to < 0 || way.to == way.from); far += kStep) {
            way.end_x = x + door.across * far;
            way.end_y = y + door.down * far;
            way.to = room_at(way.end_x, way.end_y);
        }
        add(way);
    }
    each_of(house_door_, [&](Instance& door) {
        const int house = read_whole(door.find(known_.house), -1);
        if (house < 0 || house >= static_cast<int>(places.size())) return;
        const Room& inside = places[static_cast<size_t>(house)];
        add_both({room_at(door.x, door.y), house, door.x, door.y, (inside.x + inside.right()) / 2, inside.bottom(), 0});
    });
    for (size_t i = 0; i < places.size(); i++) {
        const Room& one = places[i];
        const auto middle = [](double a, double b) { return (a + b) / 2; };
        const int warp = read_whole(read_member(room_data(static_cast<int>(i)), known_.warp), -1);
        if (warp >= 0 && warp < static_cast<int>(places.size())) {
            const Room& there = places[static_cast<size_t>(warp)];
            add_both({static_cast<int>(i), warp, middle(one.x, one.right()), middle(one.y, one.bottom()), middle(there.x, there.right()), middle(there.y, there.bottom()), 0});
        }
        for (size_t j = i + 1; one.is_outdoors && j < places.size(); j++) {
            const Room& other = places[j];
            if (!other.is_outdoors) continue;
            const double left = std::max(one.x, other.x), right = std::min(one.right(), other.right()), top = std::max(one.y, other.y), bottom = std::min(one.bottom(), other.bottom());
            if (left > right || top > bottom || (left == right && top == bottom)) continue;  // they don't touch, or only at a corner
            add_both({static_cast<int>(i), static_cast<int>(j), middle(left, right), middle(top, bottom), middle(left, right), middle(top, bottom), 0});
        }
    }
    return ways;
}

// The game cuts two rows out of the ceiling above each. That is the part that is asked for here.
std::vector<Rectangle> Level::falls() const {
    std::vector<Rectangle> falls;
    each_of(waterfall_, [&](Instance& fall) {
        const float x = fall.x, y = fall.y;
        falls.push_back({x, y, x + static_cast<float>(read_number(fall.find(known_.width), 0)), y + 2 * kTile});
    });
    return falls;
}

std::vector<Rectangle> Level::curtains() const {
    std::vector<Rectangle> curtains;
    each_of(waterfall_, [&](Instance& fall) {
        const float x = fall.x, y = fall.y, wide = static_cast<float>(read_number(fall.find(known_.width), 0)), high = static_cast<float>(read_number(fall.find(known_.high), 0));
        curtains.push_back({x, y, x + wide, y + high + static_cast<float>(kFallFoam)});
    });
    return curtains;
}

std::vector<Rectangle> Level::ponds() const {
    std::vector<Rectangle> ponds;
    each_of(pond_, [&](Instance& pond) {
        const float x = pond.x, y = pond.y;
        ponds.push_back({x, y, x + static_cast<float>(read_number(pond.find(known_.width), 0)), y + static_cast<float>(read_number(pond.find(known_.high), 0))});
    });
    return ponds;
}

// Other shops have a counter.
std::vector<Rectangle> Level::stalls() const {
    std::vector<Rectangle> stalls;
    each_of(shop_, [&](Instance& shop) {
        if (read_whole(shop.find(known_.shop), -1) != kOnRug) return;
        const float x = shop.x, y = shop.y;
        stalls.push_back({x, y, x + static_cast<float>(read_number(shop.find(known_.shop_width), 0)), y + static_cast<float>(read_number(shop.find(known_.shop_high), 0))});
    });
    return stalls;
}

std::vector<Rectangle> Level::chests() const {
    std::vector<Rectangle> chests;
    for (const int object : {chest_, large_chest_}) {
        const float half = object == chest_ ? kTile : 2 * kTile;
        each_of(object, [&](Instance& chest) {
            const float x = chest.x, y = chest.y;  // its middle
            if (chest.visible) chests.push_back({x - half, y - kTile, x + half, y + kTile});
        });
    }
    return chests;
}

std::vector<Rectangle> Level::hung() const {
    constexpr float kSide = 4 * kTile;  // the longer one of all their pictures
    std::vector<Rectangle> hung;
    for (const int object : {wall_light_, curtain_}) {
        each_of(object, [&](Instance& thing) {
            const float x = thing.x, y = thing.y;
            hung.push_back({x, y, x + kSide, y + kSide});
        });
    }
    return hung;
}

std::vector<Level::WallLamp> Level::wall_lamps() const {
    constexpr int kTop = 1, kLeft = 3, kRight = 4;  // numbers of the game
    constexpr double kMiddle = 16;                  // of its longer side
    std::vector<WallLamp> lamps;
    each_of(wall_light_, [&](Instance& lamp) {
        const int side = read_whole(lamp.find(known_.location), 0);
        const double x = lamp.x, y = lamp.y;
        if (side == kTop) lamps.push_back({x + kMiddle, y, WallFrame::kNorth});
        if (side == kLeft || side == kRight) lamps.push_back({x, y + kMiddle, side == kLeft ? WallFrame::kWest : WallFrame::kEast});
    });
    return lamps;
}

}  // namespace beyond
