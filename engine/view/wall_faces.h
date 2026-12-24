// The faces of the walls of a room (walls.h) and of the floors between them, as quads that say where each corner is in the room, where
// its picture is in the flat one, and what the light needs to know there.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/wall_stones.h"
#include "view/walls.h"

namespace beyond {

class WallFaces {
public:
    // Added to u: tops and outer sides show the stones of walls, and u and v say where in their picture. And some go down into a pit.
    static constexpr float kRoof = 32768, kPit = 65536;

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
    // upper floor, which that hides, to `under`, and everything else to `steep`.
    WallFaces(const Walls& walls, std::vector<Corner>& under, std::vector<Corner>& level, std::vector<Corner>& steep)
        : walls_(walls), under_(under), level_(level), steep_(steep) {}

    // Adds a row of tiles, from the back to the front. `only` says for each tile of the room whether it counts.
    void add_row(int row, Part part, const std::vector<uint8_t>& only);

private:
    enum Side { kSouth, kEast, kWest };
    struct Rows { int first, last; };           // of the picture of a wall, from its foot
    // Where a face ends on one side, along the wall in tiles from the start of its own: at its foot, and which way it goes from there as far
    // as the other wall leans that it meets. A face that ends at an outer corner stays on its tile.
    struct Stop { double foot; int way = 0; bool outer = false; };
    struct Four { double at[4]; };              // a number for each corner: north west, north east, south west, south east
    // In tiles. `turned`: its stones lie along the other way.
    struct Top { double left, right, top, bottom, z; int column, row; WallStones::Spot stones; bool turned; };

    static Corner corner(double x, double y, double z, double across, double down, double open, double lit, double u, double v);
    static void add(std::vector<Corner>& to, const Corner (&quad)[4]);
    double room_x(double column) const { return walls_.x() + column * kTile; }
    double room_y(double row) const { return walls_.y() + row * kTile; }

    bool ends(int column, int row) const { return walls_.has(column, row) && walls_.kind(column, row) == Walls::kEmpty; }
    bool drops(int column, int row) const;
    bool meets_stairs(int column, int row) const;
    bool is_ledge(int column, int row) const;
    bool ends_ledge(int column, int row) const;
    bool is_over_pit(int column, int row) const;
    bool is_upright(int column, int row) const;
    bool has_face(int column, int row) const;
    bool is_level(int column, int row) const;
    bool ends_top(int column, int row, int next_column, int next_row) const;
    static double lean_of_ledge(double z);
    double leaning(int column, int row, double z) const;
    double low_rise(int column, int row) const;
    double rise_of(int column, int row) const;
    double light_on_top(double column, double row) const;
    double leans_over(int column, int row, int side) const;

    // Floors and low walls
    void add_floors(int row, Part part, const std::vector<uint8_t>& only);
    void add_floor(int from, int to, int row);
    void add_ragged(int column, int row);
    void add_low(int column, int row);
    void add_low_edge(int column, int row, int side);
    void add_low_side(int column, int row, Side way);
    // Faces
    bool is_straight(int column, int row, int across, int down, int depth) const;
    int find_picture(int column, int row, int across, int down, int& depth) const;
    void add_faces(int column, int row, Rows rows);
    void add_face(int column, int row, Side way, Rows rows, Stop from, Stop to);
    void add_end(int column, int row, Side way, int side);
    void add_sheer(int column, int row, Side way, double low, bool pit, bool hidden);
    void add_sheers(int column, int row, double low);
    void add_shaft(int column, int row, Side way);
    // Tops and outer sides
    void add_top(int column, int row);
    void add_top_piece(const Top& top, double left, double right, double upper, double lower, double across, double down, const Four& fall);
    void add_whole_edges(int column, int row, const Top& top, double lower);
    void add_side(int column, int row, Side way, double rise);

    const Walls& walls_;
    std::vector<Corner>& under_;
    std::vector<Corner>& level_;
    std::vector<Corner>& steep_;
};

}  // namespace beyond
