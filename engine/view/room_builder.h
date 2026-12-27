// One room of the game as a raised model, and how it is built: a step at a time, so that a room that is only near does not hold up a
// picture. As soon as it has its shape it can be shown. The floors in it are painted last (ground_work.h).
#pragma once

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "view/fires.h"
#include "view/free_pools.h"
#include "view/ground_reader.h"
#include "view/ground_work.h"
#include "view/hall.h"
#include "view/height_map.h"
#include "view/level.h"
#include "view/meadow_builder.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/relief_builder.h"
#include "view/room_cells.h"
#include "view/shown_tiles.h"
#include "view/upper_storey.h"
#include "view/wall_stones.h"
#include "view/windows.h"

namespace beyond {

class Surroundings;
class Uplands;

struct RoomModel {
    int index = -1, floor = -1;                        // the game's numbers for them
    Level::Room place;
    double left = 0, top = 0, right = 0, bottom = 0;   // in the engine's room
    float present = 0;                                 // from 0 to 1: one that comes into the picture lights up, one that left it fades
    float dark = 0;                                    // While it is not there at all, a window that shows more than the game's picture has the black
                                                       //   shape of it: this gets there before it lights up, and goes away after it
    float ways[Relief::kWaySides] = {1, 1, 1, 1, 1, 1};  // how much light is on its ways to each side: nothing where another room is
    bool is_house = false, has_door = false;           // in the village or in the town of the dwarves
    const Hall* hall = nullptr;                        // what makes one of it, or nullptr
    bool snows = false;                                // it lies under the open sky, and it is winter there (snow.h),
    bool evening = false;                              // on the evening on which the year ends (lanterns.h)
    TiltedCamera::Sides land;                          // For a window that shows so much more than the game's picture there is some beyond it (surroundings.h).
    TiltedCamera::Sides uplands;                       // That of the village goes so far (uplands.h).
    double door_x = 0, door_y = 0;                     // the middle of the way out to the south, and a little before it
    int roof_column = -1, roof_row = -1;               // a tile of its ceiling, counted from its corner. -1 for none
    int stones = 0;                                    // the number in Graphics of what the tops of its walls show instead (wall_stones.h). 0: nothing
    Pixels stone_picture;                              // that picture, for its skin (skins.h),
    Pixels stone_skin;                                 // or that skin, if somebody has painted it: the same place with SkinPainter::kBestFine texels for a
                                                       //   pixel, as skin_painter.h says what they mean
    int rampart = 0;                                   // the same of the stones of the castle's outer wall (rampart_stones.h)
    Liquid liquids[2] = {};                            // that lie on its lower floor and on the upper one
    struct Pools {
        int texture = 0;                               // how deep they are (free_pools.h). 0: there are none,
        Rectangle place;                               // or in this part of the engine's room
    };
    Pools pools[2];                                    // of a liquid that lies free on its lower floor and on the upper one
    Rectangle lava;                                    // around all of it, below the lower floor. Empty for none
    int serial = 0;                                    // another number for every room that was built
    bool is_old = false;                               // some of its tiles are others now: it only stays until there is a new one
    uint32_t looked = 0;                               // RoomModels::changes() when it was last compared with
    uint64_t mark = 0;                                 //   the tiles that it was built from (room_cells.h)
    uint64_t floors = 0;                               // and of those that one walks on (ground_reader.h)
    CellGrid grid;                                     // what the relief was built from
    Relief relief;                                     // both without their corners, which the graphics processor has
    Props props;
    Meadow meadow;
    ShownTiles shown;                                  // what these three show of its flat pictures
    int relief_mesh = 0, props_mesh = 0, meadow_mesh = 0;  // numbers in Graphics. 0 for a meadow without anything, or among the scenery
    GroundModel ground[2];                             // of the lower floor and of the upper one,
    std::unique_ptr<GroundWork> work;                  // and what of them is not painted yet. nullptr: they are done
    size_t corners = 0;                                // of its meshes, for bytes()
    std::vector<Doorway> doorways;
    RoomWindows windows;
    UpperStorey storey;                                // what rises over its walls,
    float rises = 0;                                   // how much of that is there, only in the room that one is in,
    float above = 0, around = 1;                       // and how much light is on it and on the solid stone around it (RoomModels::Passing).
    bool passes = false;                               // whether one is on the way from one hall to another
    std::vector<RoomFire> fires;
    RoomHeights heights;                               // of all that stands still in it, for its shadows (shade_maps.h)

    void remove(Graphics& graphics) const;             // what the graphics processor has of it
    size_t bytes() const;                              // about so many does all of this take
    float keeps() const { return std::max(ground[0].keeps, ground[1].keeps); }  // GroundModel::keeps
    // The room with what of the land beyond it belongs to its model, or with all of that as at the title
    Rectangle with_land(bool of_title = false) const;
    uint16_t cell_at(double x, double y) const {       // what the grid knows of a place in the room
        return grid.cell(static_cast<int>((x - grid.x) / kTile), static_cast<int>((y - grid.y) / kTile));
    }
};

class RoomBuilder {
public:
    // These have to stay until it is done. `leaves` and `sight` are for the PropBuilder, and `beside` is what a window shows beside the game's picture.
    RoomBuilder(const Sheet& sheet, const TilePictures& pictures, const Grit& grit, const Level& level, Graphics& graphics, int index, const Level::Room& place, bool leaves,
                const PlantSight& sight = {}, const TiltedCamera::Sides& beside = {});
    ~RoomBuilder();
    RoomBuilder(const RoomBuilder&) = delete;
    RoomBuilder& operator=(const RoomBuilder&) = delete;

    // False if nothing was left to do. `old` is the room as it was before some of its tiles changed, if there is one. It stays until this one is done,
    // which then takes over what is painted there, wherever that is still right.
    bool step(const RoomModel* old = nullptr);
    bool has_shape() const { return stage_ >= kFloors; }  // whether only the floors are missing: with them the model can go on by itself
    float takes() const;  // the next step, in thousandths of a millisecond on a PC (spare_time.h)
    RoomModel& model() { return *model_; }
    const RoomModel& model() const { return *model_; }
    bool has_cells() const { return stage_ > kRead; }  // whether the model says what it is built from
    std::unique_ptr<RoomModel> take(RoomModel* old = nullptr);

    static RoomTiles tiles_of(const Level& level, int index, const Level::Room& place);

private:
    enum Stage { kRead, kLowerGround, kLowerForm, kUpperGround, kUpperForm, kPools, kStones, kRelief, kAtWalls, kScenery, kMeadow, kOrder, kReliefMesh, kSceneryMesh, kStorey, kMeadowMesh, kFloors, kDone };
    void read_tiles();
    bool adjoins(bool right) const;
    bool read_floor(bool upper, const RoomModel* old);
    void find_ground(bool upper, GroundPlan ground, const RoomModel* old);
    void let_in_rain(bool upper);
    void lay_tiles(GroundModel& model);
    bool paint_pools();
    int send(std::vector<Corner>& corners);
    bool add_to_walls();
    void find_door();
    StoreySite site_of_storey() const;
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
    const bool is_seen_beside_;
    Stage stage_ = kRead;
    int kind_ = -1;  // of dungeon that the ceiling belongs to
    RoomCells cells_;  // until both floors are read
    std::unique_ptr<GroundReader> reader_;  // of the one in hand
    std::unique_ptr<FreePools> pools_;  // on one of them,
    int pools_on_ = 0;                  // and which that is
    std::unique_ptr<RoomModel> model_;
    std::unique_ptr<ReliefBuilder> relief_;
    std::unique_ptr<PropBuilder> props_;
    std::unique_ptr<StoreyBuilder> storey_;  // of a hall
    std::unique_ptr<Surroundings> around_;  // only that of the title has any, and the game's first floor in some windows,
    std::unique_ptr<Uplands> uplands_;      // where the village has these
    std::unique_ptr<MeadowBuilder> meadow_;
    std::vector<Hanging> hangings_;
    std::vector<RockCrystal> crystals_;
    std::vector<Trophy> trophies_;
    std::vector<Pilaster> pilasters_;
    size_t at_walls_ = 0;  // so many of what hangs or stands at walls are there
    std::vector<GrassEdge> grass_;
};

}  // namespace beyond
