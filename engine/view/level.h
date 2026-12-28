// The game's own data about its present floor: where the rooms lie and what kind they are, their stairs, doors and waterfalls, and the
// maps with their tiles. The title has such a floor before there is a game (kept_floor.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "script/names.h"
#include "view/cells.h"
#include "view/door.h"
#include "view/hours.h"
#include "view/room_cells.h"
#include "view/season.h"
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
        enum Made { kForNothing, kForGuests, kForTreasure } made = kForNothing;  // what the game has made it for: whoever sells or heals, or something to take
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
    bool find_player(double& x, double& y) const;  // Where the player stands whose picture this is. False if nobody is there
    bool find_room(int index, Room& room) const;
    std::vector<Room> open_rooms() const;  // those under the open sky
    std::vector<Stairs> stairs_of(int index) const;
    std::vector<Door> doors() const;      // of the rooms that are awake, wherever there is a player,
    bool sees(const Door& door) const;    // and whether it is one for whoever's picture this is. In its room there may only be another player (world/party.h)
    std::vector<Door> all_doors() const;  // the game sends the things in a room to sleep when the player leaves it
    std::vector<Rectangle> beside_gates() const;  // freestanding objects beside a doorway, in the floor plane
    std::vector<Door> holes() const;      // that somebody has blown into the castle's wall. No room is built after them
    // From all rooms to all others of the floor: through doors, over the edge between two under the open sky, into houses and by warps
    std::vector<Way> ways() const;
    std::vector<Rectangle> falls() const;     // the ceiling above waterfalls
    std::vector<Rectangle> curtains() const;  // and all that their water hides
    std::vector<Rectangle> hung() const;  // where lights and curtains may be on a wall
    struct HungRoots {
        Rectangle at;
        WallFrame::Side side;  // of its room, or of a part of that
    };
    std::vector<HungRoots> hung_roots() const;  // only those curtains
    std::vector<Rectangle> ponds() const;  // water that is a thing and no tile
    std::vector<Rectangle> stalls() const;  // the rugs from which somebody sells something
    bool is_swept(const Room& room) const;  // whether somebody sells or heals there, or keeps a treasure that one sees
    std::vector<Rectangle> signs() const;   // on the roofs of the shops in the village, as the flat picture has them
    std::vector<Rectangle> chests() const;  // those that one sees
    std::vector<Rectangle> standing() const;  // what never leaves its place on a floor: bowls of fire, crystals that are switches, and all chests
    const TileMapThing* find_map(int map) const;  // RoomTiles::Map. nullptr if the game has not made it yet
    Instance* first(int object) const;            // the first one there, or nullptr
    const Value* global(Name name) const;         // what a global variable of the game says about the floor, or nullptr
    bool is_kept() const { return kept_ && !in_rooms_; }  // the large one, around which the land goes on
    bool snows() const;  // whether it is winter in the village. The game says so (NovaSeasons.gml), and not while somebody is there
    bool is_last_evening() const;  // and whether the old year ends there, or the new one begins: then it stays evening
    Hour hour() const;  // what time it is there, and what weather. Everywhere else it is noon,
    Hour hour_outside() const;  // or as late as it is in the village for who is on his way to it. Its last evening of the year does not count
    Season season() const;         // of all other times of the year in the village,
    Mealtime mealtime() const;     // what they eat now in the houses there,
    Season season_of_the_year() const;  // and what it is by the calendar, wherever one is
    bool has_pumpkins() const;     // whether they stand in the place of all pots
    bool can_show_light(int index) const;  // the game knows that room and it is no secret
    bool is_dark(int index) const;  // whether the game keeps a room dark, so that only the player's lamp lights it
    bool is_arcade(int index) const;  // whether it is the hall with the machines in the village
    bool is_calm() const;           // Nobody is awake who fights the player. A chicken does not
    bool is_shop(int index) const;  // whether somebody sells something in a room
    // Those of its rooms, but not in the south, where they lie on a low wall
    struct WallLamp {
        double x, y;           // the middle of its picture
        WallFrame::Side side;  // of its room
    };
    std::vector<WallLamp> wall_lamps() const;
    std::vector<WallLamp> wall_curtains() const;  // The same for what hangs over a wall until a sword cuts it. In the sewers and the ruins that is roots

private:
    // The game's own names for what this reads.
    struct Known {
        explicit Known(Names& names);
        Name current_room, next_room, level, index, rooms, x, y, column, row, columns, rows, layout, stairs, height, number, width, high;
        Name kind, sort, passage, connected, status, secret, floor, opened, light, house, warp, shop, shop_width, shop_high, snow, fireworks, hour, adventure, dark, hidden, arcade, location, spring, summer, autumn, pumpkins;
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
    const int player_, waterfall_, pond_, shop_, door_, wall_door_, wall_light_, curtain_, house_door_, sign_, chest_, large_chest_, torch_, crystal_, item_, enemy_, chicken_;  // objects, or -1
    struct Curtain {
        int sprite;
        WallFrame::Side side;
    };
    std::vector<Curtain> curtains_;  // what the game draws for one of roots
};

}  // namespace beyond
