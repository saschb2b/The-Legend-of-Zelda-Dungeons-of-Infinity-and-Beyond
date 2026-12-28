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
#include "view/wood_grain.h"

namespace beyond {

// The small room of a model. All its measures are pixels of the drawing: x to the right, y down the drawing, and z out of it. For furniture
// that is up from the floor, and for what hangs on a wall out of that.
struct ModelSpace {
    Vector corner, right, down, out;  // where the drawing's upper left corner is in the room, and the ways of one pixel from there
    double u = 0, v = 0;              // the same corner in the flat picture,
    double right_u = 1, right_v = 0, down_u = 0, down_v = 1;  // and the ways there
    double light = 1, light_down = 0, light_out = 0, least = 0;  // from above: at the corner, more of it for each pixel, and never less
    double aside = 0;                 // and so much of it does not get to what looks down
    double moves = 0;                 // what of it moves by itself (Modeller::moving)
    bool grounded = false;            // Close the bottom of the foot where it meets the floor.
    bool mounted = false;             // The back lies against another solid surface.
    bool whole = false;               // Not even what looks away from us is left out, for an eye that goes around it (AllAround).

    // Map room normals into the light of a relief as it was drawn. Children inherit the same map.
    Vector for_light[3]{};
    bool relit = false;

    Vector place(const Vector& at) const { return corner + right * at.x + down * at.y + out * at.z; }
    Vector way(const Vector& normal) const;  // that a surface faces in the room
    Vector lit_way(const Vector& n) const { return unit(for_light[0] * n.x + for_light[1] * n.y + for_light[2] * n.z); }
    // Another one in it that begins there, with its own ways down and out. Its pixels are the same.
    ModelSpace laid(const Vector& from, const Vector& way_down, const Vector& way_out) const;
    // The same as seen from the front: down goes down from this place, and out goes to the south. For what stands upright on the floor.
    ModelSpace upright(const Vector& from) const { return laid(from, {0, 0, -1}, {0, 1, 0}); }
    // And the same for what leans back from there, like a slab or a roof: by nothing it is upright, and by half of pi it lies.
    ModelSpace leaning(const Vector& from, double back) const;
    // And in any position: from there, with these three ways of its own, each 1 long.
    ModelSpace set(const Vector& from, const Vector& way_right, const Vector& way_down, const Vector& way_out) const;
    // And in another size, where only this place stays.
    ModelSpace sized(const Vector& around, double times) const {
        ModelSpace other = *this;
        other.right = right * times;
        other.down = down * times;
        other.out = out * times;
        other.corner = place(around) - (other.right * around.x + other.down * around.y + other.out * around.z);
        return other;
    }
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
    // How wood has grown (wood_grain.h): along the longest side of a shape, along the first or the second number for the places of a surface, or it is
    // the end of a log.
    // With its bark on (kBark) it is a rod or something turned. A face that an axe has cut (kHewn) lies in its tree as it lies in the room.
    enum Fibres : uint8_t { kByItself, kAlongFirst, kAlongSecond, kCutEnd, kBark, kHewn };
    struct Paint {
        double column = 0, row = 0;              // the pixel of the drawing that has its colour
        Matter::Kind matter = Matter::kStone;
        double light = 1, foot = 0.75;           // of that from above: all of it, and the part that is left where the shape begins
        uint8_t flags = 0;                       // BodyFlag
        Fibres fibres = kByItself;
        double young = 1;                        // and so much finer is its bark than that of an old trunk
    };
    // A part of the drawing. It lies on what is turned towards the viewer.
    struct Picture {
        double left = 0, top = 0, right = 0, bottom = 0;
    };
    static constexpr Vector kViewer{0, 0.559, 0.829};  // where the eye of the game is, from everywhere in a room
    static constexpr double kPlain = 65536;      // is added to the row of what has only one colour (body_shaders.h)

    // `fine` is false for the lighter qualities: the same shapes from fewer faces.
    Modeller(const ModelSpace& space, bool fine, std::vector<Corner>& to)
        : space_(space), ways_{cross(space.down, space.out), cross(space.out, space.right), cross(space.right, space.down)}, fine_(fine), to_(to) {}

    // From one corner to the opposite one. Its edges are round, and its top may bulge like a cushion.
    void block(const Vector& from, const Vector& to, double round, const Paint& paint, double bulge = 0);
    // A block under a cap that covers its whole flat top, up to the worn edge.
    void capped_block(const Vector& from, const Vector& to, double round, const Paint& paint);
    // The same with a foot and a top of different sizes.
    struct Level {
        double left, top, right, bottom, z;
    };
    void tapered(const Level& foot, const Level& top, double round, const Paint& paint, double bulge = 0, bool capped = false);
    // Gives the last top a part of the drawing.
    void show(const Picture& picture) { picture_ = picture; has_picture_ = true; is_moved_ = false; }
    // A plate has the places of the drawing, so it shows what is drawn there. With this it shows that part of it, laid over `where`.
    void show(const Picture& picture, const Picture& where) { show(picture); where_ = where; is_moved_ = true; }

    // Turned around an upright line: rings from its foot to its top, and on to the bottom of a hollow. `flat` makes it narrower from north
    // to south.
    struct Ring {
        double radius, z;
    };
    void turned(double x, double y, std::initializer_list<Ring> rings, const Paint& paint, double flat = 1);
    // A stud is set into a flat face up to its equator.
    enum Ball : uint8_t { kWhole, kStud };
    void ball(const Vector& middle, const Vector& size, const Paint& paint, Ball part = kWhole);

    // Round and bent, from its first point to its last. What is closer to the viewer has to come later.
    struct Knot {
        Vector at;
        double thick;  // half of it
    };
    void rod(std::initializer_list<Knot> knots, const Paint& paint);
    void rod(const std::vector<Knot>& knots, const Paint& paint);
    void cord(const Outline& outline, double z, double thick, const Paint& paint, bool joined = false);  // all along an outline

    // Its outline goes around as the hands of a clock do, and all of it can be seen from the middle.
    void plate(const Outline& outline, const Dot& middle, double from, double to, double round, const Paint& paint, double bulge = 0);
    // The same with flat faces that meet in sharp edges, up to the one place that stands out furthest.
    void rock(const Outline& outline, const Vector& peak, double from, double to, const Paint& paint);

    // Any surface. `place(across, below)` gives its places for numbers from 0 to 1.
    template <typename Place>
    void surface(int columns, int rows, const Paint& paint, Place&& place) {
        begin_grid(columns, rows);
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) grid(column, row).at = place(static_cast<double>(column) / columns, static_cast<double>(row) / rows);
        }
        bend_grid();
        grow_grid(paint);
        put_grid(paint);
    }

    // The same with how much light gets to each place, for what is one shell with grooves in it. `closed`: without the faces on its far side.
    struct Lit {
        Vector at;
        double light;
    };
    template <typename Place>
    void lit_surface(int columns, int rows, const Paint& paint, bool closed, Place&& place) {
        begin_grid(columns, rows);
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) {
                const Lit here = place(column, row);
                grid(column, row).at = here.at;
                grid(column, row).light = here.light;
            }
        }
        bend_grid();
        put_grid(paint, closed);
    }

    // The same for what is closed and round: without the faces on its far side.
    template <typename Place>
    void shell(int columns, int rows, const Paint& paint, Place&& place) {
        begin_grid(columns, rows);
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) grid(column, row).at = place(static_cast<double>(column) / columns, static_cast<double>(row) / rows);
        }
        bend_grid();
        grow_grid(paint);
        put_grid(paint, true);
    }

    // Whether the eye of the game sees more of a face than its edge: at least so many pixels of its width, if it is steep. It stands in a room, and its corners go
    // around it as the hands of a clock do.
    static bool shows(const Vector (&around)[4], double least);
    // One face of a skin that somebody else has worked out (root_net.h), with its corners in the same order. It is left out if it does not show.
    struct Skin {
        Vector at, facing;
        double light = 1;
        WoodPlace wood;
    };
    void face(const Skin (&around)[4], const Paint& paint, double least = 0);
    // Its faces between one line of places and the next one below it, which has as many. Both go from the left to the right as seen from outside. Those that face the
    // viewer most come last.
    void row(const std::vector<Skin>& above, const std::vector<Skin>& below, const Paint& paint, double least = 0);
    Vector to_viewer() const { return {dot(space_.right, kViewer), dot(space_.down, kViewer), dot(space_.out, kViewer)}; }  // the way to the eye in here

    // What goes around something, from its left side over its front to its right one, and in rows from its foot to its top. Where its faces
    // meet in an edge, that stays sharp. `place(across, above)` gives its places for numbers from 0 to 1.
    template <typename Place>
    void mantle(int columns, int rows, const Paint& paint, Place&& place) {
        begin_grid(columns, rows);
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) grid(column, row).at = place(static_cast<double>(column) / columns, static_cast<double>(row) / rows);
        }
        put_mantle(paint);
    }
    // A pillar that stands before a wall, which lies at `y`. Its plan is a line from its left end over its front to its right one, as wide as
    // 1 to both sides and as deep. Each slice says how high it is, and how wide and how deep the plan is there.
    struct Slice {
        double z, wide, deep;
    };
    void pillar(double x, double y, const Outline& plan, std::initializer_list<Slice> slices, const Paint& paint) { pillar(x, y, plan, std::vector<Slice>(slices), paint); }
    void pillar(double x, double y, const Outline& plan, const std::vector<Slice>& slices, const Paint& paint);

    // Light that lies on what was added before, in one colour and as strong as the paint is light: brightest around `middle`, and nothing where these two
    // ways from there end. `soft` 0 makes it the same all over, like a window that one sees in glass.
    void gleam(const Vector& middle, const Vector& right, const Vector& down, const Paint& paint, double soft = 1);
    // The same on any surface, with paint for soft light (gleams.h). `far(across, below)` says how far a place is from where it is brightest, to its right and down, with 1 where it ends, and
    // how much of it is left there.
    template <typename Place, typename Far>
    void glow(int columns, int rows, const Paint& paint, Place&& place, Far&& far) {
        begin_grid(columns, rows);
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) {
                const double across = static_cast<double>(column) / columns, below = static_cast<double>(row) / rows;
                const Vector way = far(across, below);
                Edge& edge = grid(column, row);
                edge.at = place(across, below);
                edge.facing = {way.x, way.y, 1};
                edge.light = way.z;
            }
        }
        put_grid(paint);
    }

    // The same model in another space (ModelSpace).
    Modeller upright(const Vector& from) const { return {space_.upright(from), fine_, to_}; }
    Modeller laid(const Vector& from, const Vector& down, const Vector& out) const { return {space_.laid(from, down, out), fine_, to_}; }
    Modeller leaning(const Vector& from, double back) const { return {space_.leaning(from, back), fine_, to_}; }
    Modeller set(const Vector& from, const Vector& right, const Vector& down, const Vector& out) const { return {space_.set(from, right, down, out), fine_, to_}; }
    Modeller sized(const Vector& around, double times) const { return {space_.sized(around, times), fine_, to_}; }
    // The same model, but what it makes from now on is a part of a weathercock that turns (Weathercock::Part), or of something in the arcade that rocks or
    // rises (Motion::Part). Its shapes have only one colour.
    Modeller moving(int part) const {
        ModelSpace space = space_;
        space.moves = part * kPlain;
        return {space, fine_, to_};
    }
    // A freestanding body has a closed foot. Only the lowest course needs its underside.
    Modeller grounded() const;
    // Keep an upright carving in the light of its old pose, in the main view only.
    Modeller lit_as(const Modeller& pose) const;
    Modeller inlaid() const;   // As mounted for the closed model. Keep the main view's tessellation.
    Modeller mounted() const;  // A plate, block or level cord let into another surface.
    bool is_fine() const { return fine_; }
    // For whoever brings faces of his own (sculptures.h)
    const ModelSpace& space() const { return space_; }
    std::vector<Corner>& corners() const { return to_; }

private:
    // A corner of a face: its place, the way it faces, how much light it gets, and the pixel that it shows.
    struct Edge {
        Vector at, facing;
        double light = 1;
        double column = 0, row = 0;
        bool shows = false;
        WoodPlace wood;      // where it is on its piece of that, or on its cut end
        bool cut = false;
    };
    struct Face {
        Edge edges[4];  // around it
    };
    struct Turned {
        double much;     // to the viewer
        uint32_t face;
        bool operator<(const Turned& other) const { return much != other.much ? much < other.much : face < other.face; }
    };

    int rounds_of(double round) const { return !fine_ || round < 0.8 ? 1 : round < 2.5 ? 2 : 3; }  // faces of a quarter of a circle
    Edge& grid(int column, int row) { return grid_[static_cast<size_t>(row * (columns_ + 1) + column)]; }
    void begin_grid(int columns, int rows);
    void bend_grid();                    // finds out which way it faces everywhere
    void put_grid(const Paint& paint, bool closed = false);  // row by row
    void put_mantle(const Paint& paint);
    void put(const Edge (&around)[4], const Paint& paint, bool alone = true);  // or one of the many that a surface is laid of (find_small_light in solids.h)
    bool runs_across(const Edge (&around)[4]) const;
    void keep(const Edge (&around)[4], bool from_all_sides = false);  // of a body without a hollow. They are put together, those that face the viewer last
    void keep(const Skin (&around)[4], const Paint& paint, double least);
    void put_kept(const Paint& paint, bool sorted = true, bool alone = true);
    // For an eye that goes around it (all_around.h): what stands upright or leans has its underside as its back. The places go around it as the hands of a clock do.
    void put_back(const std::vector<Vector>& around, const Vector& middle, const Paint& paint);
    void bend_rod(const std::vector<Knot>& knots, const Paint& paint, bool joined = false, bool in_surface = false);
    void light_from(double foot_z, double top_z, const Paint& paint);
    double light_of(const Edge& edge, const Paint& paint) const;
    // Only the better qualities show how wood has grown.
    bool grows(const Paint& paint) const { return fine_ && has_fibres(paint.matter); }
    void cut_timber(const Vector& from, const Vector& till, const Paint& paint);
    void grow_grid(const Paint& paint);

    Vector facing_of(const Vector& normal) const { return unit(ways_[0] * normal.x + ways_[1] * normal.y + ways_[2] * normal.z); }  // as ModelSpace::way

    const ModelSpace space_;
    const Vector ways_[3];
    const bool fine_;
    std::vector<Corner>& to_;
    std::vector<Edge> grid_;
    int columns_ = 0, rows_ = 0;
    std::vector<Face> kept_;
    std::vector<Turned> order_;          // in which they are put together
    double low_ = 0, high_ = 1;          // where the shape begins and ends, for its light
    Timber timber_;                      // what it is cut from if it is wood,
    bool is_timber_ = false;             // and whether it is. Otherwise its corners know where on it they are
    Picture picture_, where_;
    bool has_picture_ = false, is_moved_ = false;
};

}  // namespace beyond
