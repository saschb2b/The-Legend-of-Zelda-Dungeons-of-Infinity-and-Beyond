// The faces of the walls of a room (walls.h) and of the floors between them, as quads that say where each corner is in the room, where
// its picture is in the flat one, and what the light needs to know there.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/wall_beams.h"
#include "view/wall_courses.h"
#include "view/wall_drawing.h"
#include "view/wall_fill.h"
#include "view/wall_ridges.h"
#include "view/wall_stones.h"
#include "view/walls.h"

namespace beyond {

class WallFaces {
public:
    // A corner of a relief, where its surface falls so far to the right and down (relief.h).
    static Corner corner(double x, double y, double z, double across, double down, double open, double lit, double u, double v);
    // Added to u: tops and outer sides show the stones of walls, and u and v say where in their picture. And some go down into a pit.
    static constexpr float kRoof = WallCourses::kRoof, kPit = 65536;

    enum Part {
        kLowerPart,  // of a room that has a lower floor: that floor, low walls and what rises from it, with the picture of the lower floor
        kPlain,      // floors, faces and low walls with the picture that has no ceiling yet. Of a tall room the rest
        kBetween,    // the faces of kLowerPart again, with what the upper picture has there
        kTops,
        kWays,       // tops and southern ends of the ways past the room's border
        kOver,       // floors and faces again, with what is drawn over the player
    };

    // The four corners of a quad are its upper right one, the upper left, the lower left and the lower right. Red and green of their
    // colours are the normal, blue the light from above, alpha how much of all light is there. Floors go to `level`, the edge of the
    // upper floor, which that hides, to `under`, and everything else to `steep`. `courses` has the stones of high walls. Without it they
    // are plain and show the game's drawing, in houses with the help of `drawing`. `kind` is that of the dungeon.
    WallFaces(const Walls& walls, WallCourses* courses, const WallDrawing* drawing, int kind, std::vector<Corner>& under, std::vector<Corner>& level, std::vector<Corner>& steep)
        : walls_(walls), courses_(courses), drawing_(drawing), kind_(kind), under_(under), level_(level), steep_(steep), runs_(static_cast<size_t>(3 * walls.width())) {}

    void stand_in_stone();  // The outer sides end on solid stone, as high as low walls are, and behind some of them it is as high as they are (wall_fill.h).
    // Rows that lie together in one part of a relief (relief.h)
    static constexpr int kPartRows = 16;
    // Adds a row of tiles, from the back to the front. `only` says for each tile of the room whether it counts.
    void add_row(int row, Part part, const std::vector<uint8_t>& only);

    enum Side { kSouth, kEast, kWest, kNorth };
    // Where a face ends on one side, along the wall in tiles from the start of its own: at its foot, and which way it goes from there as far
    // as the other wall leans that it meets. A face that ends at an outer corner stays on its tile.
    struct Stop { double foot; int way = 0; bool outer = false; };
    struct Face { Side way; Stop from, to; };
    struct Faces { Face each[2]; int count = 0; };
    // Those that a tile of a high wall has. For what lies on them as well (wall_soot.h)
    Faces find_faces(int column, int row) const;

private:
    struct Rows { int first, last; };           // of the picture of a wall, from its foot
    // A straight wall over several tiles: from the first to the last, counted along it.
    struct Run { int first = 0, last = -1; WallCourses::Run wall; };
    // A low wall south of a floor: the row and the columns of its foot, how many rows it has, its sides where the floor goes on there, and its crown,
    // which `turns` with them or not.
    struct Steps { int row = 0, first = 0, last = 0, rows = 0; WallCourses::Run wall, sides[2], crown; int side_count = 0; bool turns[2] = {true, true}; };
    // A piece of a wall's picture: how far from its own place it is taken from, in pixels, and which row it is. What is next to it there may be what is
    // next to it on the wall, even if that is taken from another place: `before` it, towards the foot, and `behind` it.
    struct Piece {
        int across = 0, down = 0, row = 0;
        bool before = false, behind = false;
        bool is_under(const Piece& other) const { return (across == other.across && down == other.down && row + 1 == other.row) || (behind && other.before); }
    };
    struct Four { double at[4]; };              // a number for each corner: north west, north east, south west, south east
    // What a tile shows of a brick that has a joint on all of its sides: how much light that keeps, from where on and how much of its length, and on
    // which side it has an edge instead. The shader knows bricks by their light (kOnStone in stone_shaders.h).
    struct Brick {
        double lit = 0, from = 0, much = 0.5;
        int edge = 0, row = 0;  // the latter counted from the lower floor on
        struct Place { double u, v; };
        Place at(double along, double beside) const;  // from 0 to 1 on its tile, for WallCourses::kPlain
    };
    static Brick half_a_brick(int along, int course, int seed);
    // In tiles. `turned`: its stones lie along the other way.
    struct Top { double left, right, top, bottom, z; int column, row; WallStones::Spot stones; bool turned; Brick brick; bool is_rock = false, is_edge = false, is_ground = false; double open = -1; };

    static void add(std::vector<Corner>& to, const Corner (&quad)[4]);
    double room_x(double column) const { return walls_.x() + column * kTile; }
    double room_y(double row) const { return walls_.y() + row * kTile; }

    bool ends(int column, int row) const { return walls_.has(column, row) && walls_.kind(column, row) == Walls::kEmpty; }
    bool drops(int column, int row) const;
    bool meets_stairs(int column, int row) const;
    bool is_ledge(int column, int row) const;
    bool ends_ledge(int column, int row) const;
    bool is_wide_ledge(int column, int row) const;
    bool is_over_pit(int column, int row) const;
    bool is_upright(int column, int row) const;
    bool has_face(int column, int row) const;
    bool lies_behind(int column, int row) const;
    bool is_level(int column, int row) const;
    bool ends_top(int column, int row, int next_column, int next_row) const;
    static double lean_of_ledge(double z);
    double leaning(int column, int row, double z) const;
    double low_rise(int column, int row) const;
    double rise_of(int column, int row) const;
    double light_on_top(double column, double row) const;
    double left_of_day(double column, double row) const;
    double leans_over(int column, int row, int side) const;

    // Floors and low walls
    void add_floors(int row, Part part, const std::vector<uint8_t>& only);
    void add_floor(int from, int to, int row);
    void add_dark(int from, int to, int row);
    void add_ragged(int column, int row);
    void add_low(int column, int row);
    void add_low_edge(int column, int row, int side);
    void add_low_tops(int row, bool ways);
    void add_low_side(int column, int row, Side way);
    // Faces
    bool is_straight(int column, int row, int across, int down, int depth) const;
    int find_picture(int column, int row, int across, int down, int& depth) const;
    bool ends_near(int column, int row, Side way) const;
    Piece find_piece(int column, int row, Side way, int deep) const;
    void add_faces(int column, int row, Rows rows, bool behind);  // `behind`: only what the other wall of a corner covers, and otherwise the rest
    void add_face(int column, int row, const Face& face, Rows rows);
    double height_of(int column, int row, Side way) const;
    void add_end(int column, int row, Side way, int side);
    void add_cheek(int column, int row, Side way, int side);
    void add_sheer(int column, int row, Side way, double low, bool pit, bool hidden);
    void add_sheers(int column, int row, double low);
    // Walls of stones (wall_runs.cpp)
    bool find_next(int column, int row, Side way, int step, Face& face) const;
    const Run& run_of(int column, int row, const Face& face, Rows rows);
    struct Stretch { bool starts, stops; int first, last; };
    Stretch stretch_of(const Run& run, int column, int row, bool south) const;
    void add_stones(int column, int row, const Face& face, Rows rows);
    bool has_beam(int column, int row) const;
    void add_crowns(int column, int row);
    void add_crown(const WallCourses::Run& wall, int column, int row, double from, double to);
    void find_steps();
    bool find_side(Steps& steps, int side) const;
    bool ends_crown(Steps& steps, WallCourses::Way way) const;
    bool add_steps(int column, int row, bool top);
    void add_bed(int row, double from, double to);
    // Tops and outer sides
    void add_top(int column, int row);
    void lighten(Top& top) const;
    void add_top_piece(const Top& top, double left, double right, double upper, double lower, double across, double down, const Four& fall);
    bool has_bricks() const { return courses_ && courses_->count(WallPart::kLower) && !courses_->is_rock(WallPart::kLower); }
    struct Edge { int across = 0, down = 0, far = 0; };
    Edge find_edge(int column, int row) const;
    Brick find_brick(int column, int row, bool& turned) const;
    void add_boulder(int column, int row);
    bool slopes(int column, int row) const { return walls_.below() ? walls_.below()->slopes(column, row) : walls_.slopes(column, row); }
    Brick find_fill(int column, int row, bool& turned) const;
    void add_whole_edges(int column, int row, const Top& top, double lower);
    void add_side(int column, int row, Side way, double rise);
    void add_sides(int row);
    bool is_backed(int column, int row, Side way);
    void add_ridge(int column, int row, const WallRidges::Face& face);
    void add_ledge(int column, int row, double top, const WallRidges::Face& face);
    bool is_filled(int column, int row) const { return fill_ && fill_->at(column, row); }
    void add_ridges(int first, int last);
    void add_beam(int column, int row);

    const Walls& walls_;
    WallCourses* const courses_;
    const WallDrawing* const drawing_;
    const int kind_;
    // The part that is added now
    bool has_stones_ = false, tops_ = false, in_stone_ = false;
    std::unique_ptr<WallFill> fill_;            // null where no such gap can be
    CellGrid::Storey storey_ = CellGrid::kUpper;
    const std::vector<uint8_t>* only_ = nullptr;
    std::vector<Corner>& under_;
    std::vector<Corner>& level_;
    std::vector<Corner>& steep_;
    std::vector<uint8_t> backed_;               // for every tile the outer sides that solid stone has, a bit for each Side
    std::vector<Run> runs_;                     // the last ones: of every way one for each column
    std::vector<Steps> steps_;
    std::vector<uint8_t> step_of_;              // for every tile the number of its low wall, from 1
    bool knows_steps_ = false;
    WallRidges ridges_;
    WallBeams beams_;
    bool knows_ridges_ = false, knows_beams_ = false;
};

}  // namespace beyond
