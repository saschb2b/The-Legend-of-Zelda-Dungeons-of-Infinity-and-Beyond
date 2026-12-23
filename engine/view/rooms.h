// The rooms on screen as raised models, built from the game's own level data and from the tiles that it has put on its maps.
//
// Mostly there are one or two: the one that the player is in, and during a change the next one. But sometimes the camera flies over a
// whole floor, and then every room that it sees needs a model. All of them lie in the same room of the engine.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "script/names.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/sheet.h"
#include "world/layers.h"

namespace beyond {

class World;

struct RoomModel {
    int index = -1, floor = -1;                        // the game's numbers for them
    double left = 0, top = 0, right = 0, bottom = 0;   // in the engine's room
    int column = 0, row = 0;                           // of its first tile on the maps
    bool shown = false;                                // whether the picture needs it, and not only one that may come soon
    bool is_house = false, has_door = false;           // in the village or in the town of the dwarves
    double door_x = 0, door_y = 0;                     // the middle of the way out to the south, and a little before it
    std::vector<uint8_t> cells;                        // what the relief was built from
    Relief relief;                                     // both without their corners, which the graphics processor has
    Props props;
    int relief_mesh = 0, props_mesh = 0;               // numbers in Graphics
};

class RoomModels {
public:
    RoomModels(World& world, Graphics& graphics);

    // Before a picture with its upper left corner here: the rooms that are needed, built anew if their tiles have changed.
    void update(double x, double y);
    void clear();
    const std::vector<RoomModel>& all() const { return models_; }
    const RoomModel* current() const { return find(current_index()); }  // or nullptr
    int place() const { return current_floor() * 1000 + current_index(); }  // another number for every room of the game

    // Calls `draw(room, part)` for every room in the picture and all parts of its relief in one pass that reach between two rows.
    template <typename Draw>
    void each_part(Relief::Pass pass, double top, double bottom, Draw&& draw) const {
        for (const RoomModel& room : models_) {
            if (!room.shown) continue;
            for (const Relief::Part& part : room.relief.parts) {
                if (part.pass == pass && part.bottom >= top && part.top <= bottom) draw(room, part);
            }
        }
    }
    // Draws the scenery of a group whose feet lie between two rows, with the present shader.
    void draw_props(Props::Group group, double from, double to, int texture) const;
    bool has_props(Props::Group group, double from, double to) const;
    // Calls `draw(room, wall)` for the walls of houses among them.
    template <typename Draw>
    void each_wall(Props::Group group, double from, double to, Draw&& draw) const {
        for (const RoomModel& room : models_) {
            if (!room.shown) continue;
            for (const Props::Wall& wall : room.props.walls) {
                if (wall.group == group && wall.order >= from && wall.order < to) draw(room, wall);
            }
        }
    }

    double height_at(double x, double y, bool lower) const;
    uint8_t cell_at(double x, double y) const;  // what the relief knows of a tile, 0 outside of all rooms
    bool has_floor(double x, double y) const;   // false over holes and deep water, as the game sees it
    bool is_low(double x, double y) const;      // whether only the lower floor is there
    // A thing stands on a tile with some of these bits. Gives the part of the picture beyond the nearest edge of such tiles that it
    // reaches, to one of the four sides. False if it reaches none.
    bool find_opening(uint8_t bits, double x, double y, const Rectangle& thing, Rectangle& opening) const;
    bool find_spot(double x, double y, bool lower, Spot& spot) const;

    // The tile maps that hold scenery, from the back to the front. The last ones are over the player.
    static constexpr int kPropMaps = 10, kFirstOverhead = 8;
    int prop_map(const TileMapThing& map) const;  // its number among these, -1 for another one
    const TileMapThing* prop_map(int number) const { return maps_[number]; }  // nullptr if the game has not made it yet
    // Shows only the scenery of such a map, or only the rest with the floor going on where the scenery was.
    TileChoice only_props(int number) const { return {&layers_[number], &choose_prop, version_}; }
    TileChoice without_props(int number) const { return {&layers_[number], &choose_bare, version_}; }

private:
    enum { kFloorLower, kWallsLower, kDecorLower, kFloor, kSteps, kStepsDecor, kWalls, kDecor, kHigher, kHighest, kCeiling, kMaps };
    static_assert(kHighest + 1 == kPropMaps && kHigher == kFirstOverhead);

    // The game's own names for what this reads.
    struct Known {
        explicit Known(Names& names);
        Name current_room, next_room, level, index, rooms, x, y, column, row, columns, height_in_tiles, layout, stairs, height, number, width;
        Name kind, sort;
        Name maps[kMaps];
    };
    // Where the level data puts a room.
    struct Place {
        double x = 0, y = 0;
        int column = 0, row = 0, columns = 0, rows = 0;
        bool is_house = false;
        const Value* stairs = nullptr;
    };
    // What each tile of a room is, for the relief with its rim and for the scenery.
    struct Cells {
        std::vector<uint8_t> relief;
        std::vector<PropCell> props;
    };
    struct PropLayer {
        const RoomModels* models;
        int number;
    };

    const Value* global(Name name) const;
    int current_index() const;
    int next_index() const;
    int current_floor() const;
    bool find_place(int room, Place& place) const;
    const RoomModel* find(int index) const;
    const RoomModel* room_at(double x, double y) const;
    bool is_same(const RoomModel& model, bool tiles_changed) const;
    bool is_near(double left, double top, double right, double bottom, double margin) const;

    uint32_t tile(int map, int column, int row) const;
    uint32_t tile_at(int map, double x, double y) const;  // in the room
    Cells read_cells(const Place& place) const;
    void read_props(const Place& place, std::vector<PropCell>& props) const;
    bool is_waterfall(double x, double y) const;

    bool want(int index);
    void build(int index, const Place& place);
    static void find_door(RoomModel& model);
    void drop(size_t place);
    bool holds_prop(int number, int column, int row) const;
    static uint32_t choose_prop(const void* layer, int column, int row, uint32_t tile);
    static uint32_t choose_bare(const void* layer, int column, int row, uint32_t tile);

    World& world_;
    Graphics& graphics_;
    const Sheet sheet_;
    const Known known_;
    const int waterfall_;                       // the object, or -1
    const TileMapThing* maps_[kMaps] = {};
    PropLayer layers_[kPropMaps];
    std::vector<RoomModel> models_;
    double x_ = 0, y_ = 0;                      // the upper left corner of the picture
    uint32_t changes_ = 0;                      // of all maps when the models were last compared with them
    uint32_t version_ = 0;                      // of the models
};

}  // namespace beyond
