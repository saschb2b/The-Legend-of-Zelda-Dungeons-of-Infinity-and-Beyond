// The walls of a room that has a ceiling: steep faces, level tops and cut ends. This decides what becomes of every tile and answers
// where the model is. wall_faces.h makes the faces of it. Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/all_around.h"
#include "view/cells.h"

namespace beyond {

class Walls {
public:
    static constexpr int kDeep = 3;          // tiles. A wall is drawn three tiles deep and stands on the one beside the floor
    static constexpr int kReach = 3;         // it and its top are kept so many tiles around every floor
    static constexpr int kLowRows = 4;       // of a wall that lies south of a floor: three that rise and a level one
    static constexpr double kLowRise = 10;   // the height of such a wall
    static constexpr double kLean = 4;       // so many pixels a wall leans back that ends below an upper floor
    static constexpr double kAside = 12;     // and one at the side, so that more of it is seen. All others lean back one tile
    static constexpr double kUpright = 2;    // pixels that all of them lean back in a room that is seen from all around (closed_walls.h)
    static constexpr double kFall = -14;     // so far below the floor the outer sides of the model end
    static constexpr double kShaft = 44;     // and so far below the upper one the sides of a pit, where it is dark (relief_shaders.h)
    static constexpr double kCut = 5;        // pixels less at the outer edge of a top (wall_tops.cpp has the rest of it)

    enum Kind : uint8_t {
        kOpen,    // a floor, or a piece too narrow to rise
        kLow,     // south of a floor. The camera looks over it from behind
        kHigh,
        kEmpty,   // inside a mass, where nothing is built
        kBeyond,  // the same, but where a way to another room goes on
    };
    enum Way : uint8_t { kNoWay, kInside, kOutside, kWayEnds };  // a top over the way to the next room, and where that is
    enum Beneath : uint8_t { kNotBeneath, kSeen, kUnseen };      // floor below the upper one, and whether one may see it

    struct Tile {
        Kind kind = kEmpty;
        uint8_t depth = 0;     // rows from the floor north of a low wall. Of a high one: tiles to the lower floor, where rock slopes down to that
        uint8_t height = 0;    // of a high one, in pixels over its foot
        Way way = kNoWay;
        bool sunk = false;     // that way starts on the lower floor
        bool firm = false;     // part of a wall that rises
        bool inner = false;    // inside the room
        bool door = false;
        bool deep_door = false;  // that leads from the lower floor below this wall
        bool ragged = false;   // a floor's edge with holes in it
        bool dusk = false;     // of cliffs: their light ends here, at the model's edge
        // Only of the walls around a lower floor:
        bool ledge = false;    // solid, and nothing stands on it
        bool above = false;    // here a wall does
        bool pit = false;      // no floor,
        bool shaft = false;    // and none anywhere around it before the next wall,
        bool hole = false;     // but one with a hole in it above. Elsewhere the room just ends there
        bool painted = false;  // its wall has a picture here
        bool steps = false;    // of stairs
        Beneath beneath = kNotBeneath;
    };
    // Where four tiles meet.
    struct Point {
        float open = 1;        // light from above on the floor
        uint8_t near = 0;      // tiles to the nearest floor
        uint8_t out = 0;       // and to where the model ends
    };

    // Those of the upper floor. A room that has only the lower one is `tall`: its walls are drawn six tiles deep, and all six stand on
    // that floor as one wall. `closed` has the doorways as walls. `solid`: a wall goes on as far as the room does, instead of having an
    // outer side. `below` are the walls around the lower floor of a room that has both. They have to stay as long as these.
    Walls(const CellGrid& given, const CellGrid& closed, bool tall, bool solid, const Walls* below);
    // Those around such a lower floor. They end level with the upper one, with a ledge as wide as they are painted. Where the upper
    // floor has no wall under its edge, the lower one goes on beneath it.
    Walls(const CellGrid& given, const std::vector<Stairs>& stairs);

    // Where the model has what the flat picture shows at a point. False if that is the floor.
    struct Place { double x, y, z; };
    bool find_place(double x, double y, Place& place) const;
    // The point of the floor that is nearest to one in a wall. False if that is not in a wall.
    bool find_foot(double x, double y, Place& foot) const;
    // The nearest place that is so far from every wall. False if that is this one.
    bool find_room(double x, double y, double far, Place& place) const;
    // Where the wall that has its foot there has what the flat picture shows so many tiles further in: `across` or `down`, below 0 to the
    // west and to the north. `height` is that of its tile.
    Place on_wall(const Place& foot, double across, double down, int height) const;
    double height_at(double x, double y) const;  // of the model over its floor

    // --- For the faces -----------------------------------------------------------------------------------------------
    const Tile& tile(int column, int row) const { return has(column, row) ? tiles_[index(column, row)] : kOutsideTile; }
    const Point& point(int column, int row) const { return points_[static_cast<size_t>(row * (width_ + 1) + column)]; }
    Kind kind(int column, int row) const { return tile(column, row).kind; }
    // A floor, or a wall no higher than one's knees.
    bool lies(int column, int row) const { return kind(column, row) == kOpen || kind(column, row) == kLow; }
    bool has(int column, int row) const { return column >= 0 && row >= 0 && column < width_ && row < height_; }
    // Whether the wall of the upper floor goes on over this low one. It must be there all along, and no door may lead through.
    bool goes_under(int column, int row) const;
    // How high the lower edge of a row of a wall's picture is, as a part of its height.
    double part_of(double depth) const;

    int width() const { return width_; }
    int height() const { return height_; }
    double x() const { return x_; }
    double y() const { return y_; }
    double base() const { return base_; }  // where the floor is
    double high() const { return high_; }  // and how high walls rise over it
    double lean() const { return lean_; }  // of a face, in tiles,
    double lean_aside() const { return storey_ || around_ ? lean_ : kAside / kTile; }  // and of one that looks east or west
    int depth() const { return depth_; }   // tiles in the picture of a wall
    // Whether rock slopes down to the lower floor there over all of the ledge, instead of standing upright below its edge.
    bool slopes(int column, int row) const { return kind(column, row) == kHigh && tile(column, row).depth > 0; }
    bool is_lower() const { return base_ < 0; }  // they stand on the lower floor,
    bool is_storey() const { return storey_; }   // and there is an upper one
    bool is_around() const { return around_; }   // they are as high on all sides of a floor
    bool is_cliff() const { return cliff_; }     // it goes on as far as the room does, under the open sky
    const Walls* below() const { return below_; }

private:
    static const Tile kOutsideTile;
    Walls(const CellGrid& given, int depth, double lean);
    size_t index(int column, int row) const { return static_cast<size_t>(row * width_ + column); }
    Tile& tile_of(int column, int row) { return tiles_[index(column, row)]; }
    template <typename Mark>
    static void mark_blocks(const CellGrid& grid, uint16_t mask, uint16_t value, Mark&& mark);

    void open_shafts(CellGrid& solid);
    template <typename Each>
    void each_beside(size_t tile, Each&& each) const;
    void find_low();
    void find_empty(const CellGrid& given, const CellGrid& closed, bool solid);
    void empty_masses();
    void raise_masses();
    void open_ways(const CellGrid& given, const CellGrid& closed);
    void close_gaps();
    void close_holes();
    void show_beneath(CellGrid& solid);
    void close_doors(CellGrid& closed, const CellGrid& solid) const;
    void slope_down();  // wall_banks.cpp
    void measure();
    void measure_far();
    void measure_light();
    struct Offset { double across = 0, down = 0; };
    bool find_floor(double x, double y, Offset& way) const;  // the nearest one to a point in a wall, in tiles from there

    int width_, height_;       // tiles, with the rim
    double x_, y_;
    double base_ = 0, high_ = kWallHeight, lean_ = 1;
    int depth_ = kDeep, band_ = 0;  // so many tiles from the model's edge a way out leads through a wall
    bool storey_ = false, cliff_ = false;
    const bool around_ = AllAround::is_on();
    const Walls* below_ = nullptr;
    std::vector<Tile> tiles_;
    std::vector<Point> points_;
};

}  // namespace beyond
