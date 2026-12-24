// Makes bodies with round, worn edges from a few simple shapes: blocks, plates, turned bodies, rods and cloth. The furniture of dungeons and
// what hangs on their walls is made of them (models.h).
//
// A shape has the colour of one pixel of the game's drawing, so that it gets dark with the room and changes with its palette, or it shows
// a part of the drawing. There is no depth buffer: what is added later is drawn over what came before. Within a shape the order is right.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <vector>

#include "draw/graphics.h"
#include "view/matter.h"
#include "view/vector.h"

namespace beyond {

// The small room of a model. All its measures are pixels of the drawing: x to the right, y down the drawing, and z out of it. For furniture
// that is up from the floor, and for what hangs on a wall out of that.
struct ModelSpace {
    Vector corner, right, down, out;  // where the drawing's upper left corner is in the room, and the ways of one pixel from there
    double u = 0, v = 0;              // the same corner in the flat picture,
    double right_u = 1, right_v = 0, down_u = 0, down_v = 1;  // and the ways there
    double light = 1, light_down = 0, light_out = 0, least = 0;  // from above: at the corner, more of it for each pixel, and never less

    Vector place(const Vector& at) const { return corner + right * at.x + down * at.y + out * at.z; }
    Vector way(const Vector& normal) const;  // that a surface faces in the room
    // The same as seen from the front: down goes down from this place, and out goes to the south. For what stands upright on the floor.
    ModelSpace upright(const Vector& from) const;
    // And the same for what leans back from there, like a slab or a roof: by nothing it is upright, and by half of pi it lies.
    ModelSpace leaning(const Vector& from, double back) const;
};

// A place of an outline.
struct Dot {
    double x, y;
};
using Outline = std::vector<Dot>;
Outline oval(const Dot& middle, double wide, double deep, int dots = 16);  // half its size
Outline rounded(double left, double top, double right, double bottom, double round);
Outline softened(const Outline& outline, int times = 1);  // without its corners
Outline mirrored(const Outline& left, double line);       // the left half of an outline, from the bottom up, and the same on the right

class Modeller {
public:
    struct Paint {
        double column = 0, row = 0;              // the pixel of the drawing that has its colour
        Matter::Kind matter = Matter::kStone;
        double light = 1, foot = 0.75;           // of that from above: all of it, and the part that is left where the shape begins
        uint8_t flags = 0;                       // BodyFlag
    };
    // A part of the drawing. It lies on what is turned towards the viewer.
    struct Picture {
        double left = 0, top = 0, right = 0, bottom = 0;
    };
    static constexpr double kPlain = 65536;      // is added to the row of what has only one colour (body_shaders.h)

    // `fine` is false for the lighter qualities: the same shapes from fewer faces.
    Modeller(const ModelSpace& space, bool fine, std::vector<Corner>& to) : space_(space), fine_(fine), to_(to) {}

    // From one corner to the opposite one. Its edges are round, and its top may bulge like a cushion.
    void block(const Vector& from, const Vector& to, double round, const Paint& paint, double bulge = 0);
    // The same with a foot and a top of different sizes.
    struct Level {
        double left, top, right, bottom, z;
    };
    void tapered(const Level& foot, const Level& top, double round, const Paint& paint, double bulge = 0);
    // Gives the last top a part of the drawing.
    void show(const Picture& picture) { picture_ = picture; has_picture_ = true; }

    // Turned around an upright line: rings from its foot to its top, and on to the bottom of a hollow. `flat` makes it narrower from north
    // to south.
    struct Ring {
        double radius, z;
    };
    void turned(double x, double y, std::initializer_list<Ring> rings, const Paint& paint, double flat = 1);
    void ball(const Vector& middle, const Vector& size, const Paint& paint);

    // Round and bent, from its first point to its last. What is closer to the viewer has to come later.
    struct Knot {
        Vector at;
        double thick;  // half of it
    };
    void rod(std::initializer_list<Knot> knots, const Paint& paint);
    void rod(const std::vector<Knot>& knots, const Paint& paint);
    void cord(const Outline& outline, double z, double thick, const Paint& paint);  // all along an outline

    // Its outline goes around as the hands of a clock do, and all of it can be seen from the middle.
    void plate(const Outline& outline, const Dot& middle, double from, double to, double round, const Paint& paint, double bulge = 0);

    // Any surface. `place(across, below)` gives its places for numbers from 0 to 1.
    template <typename Place>
    void surface(int columns, int rows, const Paint& paint, Place&& place) {
        begin_grid(columns, rows);
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) grid(column, row).at = place(static_cast<double>(column) / columns, static_cast<double>(row) / rows);
        }
        bend_grid();
        put_grid(paint);
    }

    // The same model as seen from the front (ModelSpace::upright).
    Modeller upright(const Vector& from) const { return {space_.upright(from), fine_, to_}; }
    Modeller leaning(const Vector& from, double back) const { return {space_.leaning(from, back), fine_, to_}; }
    bool is_fine() const { return fine_; }

private:
    // A corner of a face: its place, the way it faces, how much light it gets, and the pixel that it shows.
    struct Edge {
        Vector at, facing;
        double light = 1;
        double column = 0, row = 0;
        bool shows = false;
    };
    struct Face {
        Edge edges[4];  // around it
        double turned;  // how far to the viewer
    };

    int rounds_of(double round) const { return !fine_ || round < 0.8 ? 1 : round < 2.5 ? 2 : 3; }  // faces of a quarter of a circle
    Edge& grid(int column, int row) { return grid_[static_cast<size_t>(row * (columns_ + 1) + column)]; }
    void begin_grid(int columns, int rows);
    void bend_grid();                    // finds out which way it faces everywhere
    void put_grid(const Paint& paint);   // row by row
    void put(const Edge (&around)[4], const Paint& paint);
    void keep(const Edge (&around)[4]);  // of a body without a hollow. They are put together, those that face the viewer last
    void put_kept(const Paint& paint);
    void bend_rod(const std::vector<Knot>& knots, const Paint& paint);
    void light_from(double foot_z, double top_z, const Paint& paint);
    double light_of(const Edge& edge, const Paint& paint) const;

    const ModelSpace space_;
    const bool fine_;
    std::vector<Corner>& to_;
    std::vector<Edge> grid_;
    int columns_ = 0, rows_ = 0;
    std::vector<Face> kept_;
    double low_ = 0, high_ = 1;          // where the shape begins and ends, for its light
    Picture picture_;
    bool has_picture_ = false;
};

}  // namespace beyond
