// One room of the game as a raised model, and how it is built: a step at a time, so that a room that is only near does not hold up a
// picture.
#pragma once

#include <memory>
#include <vector>

#include "view/level.h"
#include "view/meadow_builder.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/relief_builder.h"
#include "view/room_cells.h"
#include "view/wall_stones.h"
#include "view/wear.h"

namespace beyond {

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
    CellGrid grid;                                     // what the relief was built from
    Relief relief;                                     // both without their corners, which the graphics processor has
    Props props;
    Meadow meadow;
    int relief_mesh = 0, props_mesh = 0, meadow_mesh = 0;  // numbers in Graphics. 0 for a meadow without anything, or among the scenery
    int wear[2] = {};                                  // and those of what is painted over the lower floor and the upper one (wear.h). 0: nothing
    std::vector<Doorway> doorways;

    void remove(Graphics& graphics) const;             // what the graphics processor has of it
    uint16_t cell_at(double x, double y) const {       // what the grid knows of a place in the room
        return grid.cell(static_cast<int>((x - grid.x) / kTile), static_cast<int>((y - grid.y) / kTile));
    }
};

class RoomBuilder {
public:
    // These have to stay until it is done. `leaves` is for the PropBuilder.
    RoomBuilder(const Sheet& sheet, const Level& level, Graphics& graphics, int index, const Level::Room& place, bool leaves);
    ~RoomBuilder();
    RoomBuilder(const RoomBuilder&) = delete;
    RoomBuilder& operator=(const RoomBuilder&) = delete;

    bool step();  // false if nothing was left to do
    RoomModel& model() { return *model_; }
    const RoomModel& model() const { return *model_; }
    bool has_cells() const { return stage_ > kRead; }  // whether the model says what it is built from
    std::unique_ptr<RoomModel> take() { return std::move(model_); }

    static RoomTiles tiles_of(const Level& level, int index, const Level::Room& place);

private:
    enum Stage { kRead, kWear, kStones, kRelief, kScenery, kMeadow, kOrder, kReliefMesh, kSceneryMesh, kMeadowMesh, kDone };
    void read_tiles();
    bool paint_wear();
    void find_door();
    void find_roof(const RoomTiles& tiles);
    void lay_ponds();
    void paint_stones();

    const Sheet& sheet_;
    const Level& level_;
    Graphics& graphics_;
    const bool leaves_;
    Stage stage_ = kRead;
    int kind_ = -1;  // of dungeon that the ceiling belongs to
    std::unique_ptr<RoomModel> model_;
    std::unique_ptr<ReliefBuilder> relief_;
    std::unique_ptr<PropBuilder> props_;
    std::unique_ptr<MeadowBuilder> meadow_;
    std::vector<Hanging> hangings_;
    std::vector<GrassEdge> grass_;
    std::unique_ptr<WearPainter> wear_[2];
};

}  // namespace beyond
