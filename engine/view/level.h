// The game's own data about its present floor: where the rooms lie and what kind they are, their stairs, doors and waterfalls, and the
// maps with their tiles. The title has such a floor before there is a game (kept_floor.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "script/names.h"
#include "view/cells.h"
#include "view/door.h"
#include "view/room_cells.h"
#include "view/wall_frame.h"
#include "view/ways.h"
#include "world/layers.h"

namespace beyond {

class KeptFloor;
class World;

class Level {
public:
    // With `kept` that is the floor, whatever the game does: as one large room, or in the rooms that the game has there.
    explicit Level(World& world, const KeptFloor* kept = nullptr, bool in_rooms = false);

    struct Room {
        double x = 0, y = 0;                             // in the engine's room
        int column = 0, row = 0, columns = 0, rows = 0;  // its tiles on the maps
        bool is_outdoors = false;                        // the village itself
        bool is_house = false;                           // one of those there or in the town of the dwarves
        double right() const { return x + columns * kTile; }
        double bottom() const { return y + rows * kTile; }
        bool operator==(const Room& other) const {
            return x == other.x && y == other.y && column == other.column && row == other.row && columns == other.columns &&
                rows == other.rows;
        }
    };

    int floor() const;
    int here() const;   // the number of the player's room
    int next() const;   // and of the one that is being entered, -1 for none
    int rooms() const;  // how many the floor has
    bool find_player(double& x, double& y) const;  // Where the player stands. False if nobody is there
    bool find_room(int index, Room& room) const;
    std::vector<Room> open_rooms() const;  // those under the open sky
    std::vector<Stairs> stairs_of(int index) const;
    std::vector<Door> doors() const;      // of the rooms that are awake
    std::vector<Door> all_doors() const;  // the game sends the things in a room to sleep when the player leaves it
    std::vector<Door> holes() const;      // that somebody has blown into the castle's wall. No room is built after them
    // From all rooms to all others of the floor: through doors, over the edge between two under the open sky, into houses and by warps
    std::vector<Way> ways() const;
    std::vector<Rectangle> falls() const;     // the ceiling above waterfalls
    std::vector<Rectangle> curtains() const;  // and all that their water hides
    std::vector<Rectangle> hung() const;  // where lights and curtains may be on a wall
    std::vector<Rectangle> ponds() const;  // water that is a thing and no tile
    std::vector<Rectangle> stalls() const;  // the rugs from which somebody sells something
    std::vector<Rectangle> chests() const;  // those that one sees
    const TileMapThing* find_map(int map) const;  // RoomTiles::Map. nullptr if the game has not made it yet
    Instance* first(int object) const;            // the first one there, or nullptr
    const Value* global(Name name) const;         // what a global variable of the game says about the floor, or nullptr
    bool is_kept() const { return kept_ && !in_rooms_; }  // the large one, around which the land goes on
    bool snows() const;  // whether it is winter in the village. The game says so (NovaSeasons.gml), and not while somebody is there
    bool is_last_evening() const;  // and whether the old year ends there, or the new one begins: then it stays evening
    bool is_dark(int index) const;  // whether the game keeps a room dark, so that only the player's lamp lights it
    bool is_calm() const;           // Nobody is awake who fights the player. A chicken does not
    // Those of its rooms, but not in the south, where they lie on a low wall
    struct WallLamp {
        double x, y;           // the middle of its picture
        WallFrame::Side side;  // of its room
    };
    std::vector<WallLamp> wall_lamps() const;

private:
    // The game's own names for what this reads.
    struct Known {
        explicit Known(Names& names);
        Name current_room, next_room, level, index, rooms, x, y, column, row, columns, rows, layout, stairs, height, number, width, high;
        Name kind, sort, passage, status, secret, floor, opened, light, house, warp, shop, shop_width, shop_high, snow, fireworks, dark, location;
        Name maps[RoomTiles::kMaps];
    };
    template <typename Take>
    void each_of(int object, Take&& take) const;  // also those that sleep
    const Value* room_data(int index) const;
    bool read_door(Instance& instance, Door& door) const;

    World& world_;
    const KeptFloor* const kept_;
    const bool in_rooms_;
    const Known known_;
    const int player_, waterfall_, pond_, shop_, door_, wall_door_, wall_light_, curtain_, house_door_, chest_, large_chest_, enemy_, chicken_;  // objects, or -1
};

}  // namespace beyond
