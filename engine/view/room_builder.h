// One room of the game as a raised model, and how it is built: a step at a time, so that a room that is only near does not hold up a
// picture.
#pragma once

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "view/fires.h"
#include "view/ground_painter.h"
#include "view/ground_reader.h"
#include "view/level.h"
#include "view/meadow_builder.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/relief_builder.h"
#include "view/room_cells.h"
#include "view/skin_painter.h"
#include "view/wall_stones.h"
#include "view/windows.h"

namespace beyond {

class Surroundings;

// What one walks on, on one floor of a room, as the graphics processor and the skins of walls want it.
struct GroundModel {
    Pixels picture;                 // as ground_painter.h makes it. Empty for a room without any that is known
    GroundSkin skin;
    int paint = 0, texture = 0;     // both of them. 0: nothing
    int tiles = 0;                  // a block with those tiles that show nothing else
    std::vector<uint8_t> is_whole;  // which these are,
    std::vector<uint8_t> is_mostly; // and all whose shine comes from the ground
    float keeps = 0;                // how deep the prints of feet are there (GroundStyle::keeps)
    uint64_t sum = 0;               // another one for another picture

    void remove(Graphics& graphics) const;  // what the graphics processor has of it
};

// What was painted for a room that is built anew. As long as one walks on the same tiles there, it stays as it is.
struct PaintedGround {
    int index = -1, floor = -1;     // of the room
    uint64_t floors = 0;            // RoomModel::floors
    GroundModel ground[2];
};

struct RoomModel {
    int index = -1, floor = -1;                        // the game's numbers for them
    Level::Room place;
    double left = 0, top = 0, right = 0, bottom = 0;   // in the engine's room
    float present = 0;                                 // from 0 to 1: one that comes into the picture lights up, one that left it fades
    bool is_house = false, has_door = false;           // in the village or in the town of the dwarves
    double door_x = 0, door_y = 0;                     // the middle of the way out to the south, and a little before it
    int roof_column = -1, roof_row = -1;               // a tile of its ceiling, counted from its corner. -1 for none
    int stones = 0;                                    // the number in Graphics of what the tops of its walls show instead (wall_stones.h). 0: nothing
    Pixels stone_picture;                              // that picture, for its skin (skins.h),
    Pixels stone_skin;                                 // or that skin, if somebody has painted it: the same place with SkinPainter::kBestFine texels for a
                                                       //   pixel, as skin_painter.h says what they mean
    int rampart = 0;                                   // the same of the stones of the castle's outer wall (rampart_stones.h)
    Liquid liquids[2] = {};                            // that lie on its lower floor and on the upper one
    Rectangle lava;                                    // around all of it, below the lower floor. Empty for none
    int serial = 0;                                    // another number for every room that was built
    uint64_t mark = 0;                                 // of the tiles that it was built from (room_cells.h)
    uint64_t floors = 0;                               // and of those that one walks on (ground_reader.h)
    CellGrid grid;                                     // what the relief was built from
    Relief relief;                                     // both without their corners, which the graphics processor has
    Props props;
    Meadow meadow;
    int relief_mesh = 0, props_mesh = 0, meadow_mesh = 0;  // numbers in Graphics. 0 for a meadow without anything, or among the scenery
    GroundModel ground[2];                             // of the lower floor and of the upper one
    std::vector<Doorway> doorways;
    RoomWindows windows;
    std::vector<RoomFire> fires;

    void remove(Graphics& graphics) const;             // what the graphics processor has of it
    float keeps() const { return std::max(ground[0].keeps, ground[1].keeps); }  // GroundModel::keeps
    uint16_t cell_at(double x, double y) const {       // what the grid knows of a place in the room
        return grid.cell(static_cast<int>((x - grid.x) / kTile), static_cast<int>((y - grid.y) / kTile));
    }
};

class RoomBuilder {
public:
    // These have to stay until it is done. `leaves` and `sight` are for the PropBuilder.
    RoomBuilder(const Sheet& sheet, const TilePictures& pictures, const Grit& grit, const Level& level, Graphics& graphics, int index, const Level::Room& place, bool leaves,
                const PlantSight& sight = {});
    ~RoomBuilder();
    RoomBuilder(const RoomBuilder&) = delete;
    RoomBuilder& operator=(const RoomBuilder&) = delete;

    void keep(PaintedGround painted) { painted_ = std::move(painted); }  // before the first step
    bool step();  // false if nothing was left to do
    RoomModel& model() { return *model_; }
    const RoomModel& model() const { return *model_; }
    bool has_cells() const { return stage_ > kRead; }  // whether the model says what it is built from
    std::unique_ptr<RoomModel> take() { return std::move(model_); }

    static RoomTiles tiles_of(const Level& level, int index, const Level::Room& place);

private:
    enum Stage { kRead, kLowerGround, kUpperGround, kGround, kStones, kRelief, kAtWalls, kScenery, kMeadow, kOrder, kReliefMesh, kSceneryMesh, kMeadowMesh, kDone };
    void read_tiles();
    void find_ground(bool upper);
    void lay_tiles(GroundModel& model);
    bool paint_ground();
    void send_ground(const GroundPainter& painter, GroundModel& model);
    bool add_to_walls();
    void find_door();
    void find_roof(const RoomTiles& tiles);
    void lay_ponds();
    void paint_stones();

    const Sheet& sheet_;
    const TilePictures& pictures_;
    const Grit& grit_;
    const Level& level_;
    Graphics& graphics_;
    const bool leaves_;
    const PlantSight sight_;
    Stage stage_ = kRead;
    int kind_ = -1;  // of dungeon that the ceiling belongs to
    RoomCells cells_;  // until both floors are read
    std::unique_ptr<RoomModel> model_;
    std::unique_ptr<ReliefBuilder> relief_;
    std::unique_ptr<PropBuilder> props_;
    std::unique_ptr<Surroundings> around_;  // only that of the title has any
    std::unique_ptr<MeadowBuilder> meadow_;
    std::vector<Hanging> hangings_;
    std::vector<RockCrystal> crystals_;
    std::vector<Trophy> trophies_;
    std::vector<Pilaster> pilasters_;
    size_t at_walls_ = 0;  // so many of what hangs or stands at walls are there
    std::vector<GrassEdge> grass_;
    std::unique_ptr<GroundPainter> ground_[2];
    int sent_ = 0;  // so many rows of texels of the one in hand
    PaintedGround painted_;
};

}  // namespace beyond
