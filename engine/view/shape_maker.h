// Puts bodies together from rings around an upright axis, from lines that are drawn out from left to right, from cloth and spikes.
#pragma once

#include <cstdint>
#include <vector>

#include "view/solids.h"

namespace beyond {

// A body with all its sides. Four corners for each face, and the faces from the back to the front.
struct ShapeFaces {
    std::vector<Corner> seen;      // by the camera
    std::vector<Corner> behind;    // the others, which only throw a shadow
    std::vector<Corner> mirrored;  // what a floor below it shows
    std::vector<Corner> flakes;    // of the snow in a globe, for each of its steps (snow_globes.h)
    std::vector<SolidFaces::Foot> feet;
};

class ShapeMaker {
public:
    struct Vector {
        double x = 0, y = 0, z = 0;
    };
    // A part of the picture, in columns and rows.
    struct Window {
        double left = 0, top = 0, right = 0, bottom = 0;
    };
    // How a body goes on at a ring or a step: around a bend, over an edge, or with a narrow round edge up to the next one.
    enum Edge : uint8_t { kSoft, kSharp, kRounded };
    struct Ring {
        double wide, deep, corner;  // half its size, and the radius of its corners. More than its size: it is round
        double z, light;            // light from above
        Matter::Kind matter;        // from here to the next
        Edge edge = kSoft;
        Window shows = {};          // what one sees of the picture at its four sides. Nothing: as the camera sees them
        bool covered = false;       // something else stands in front of its far side, which shows the same as its left and right end
    };
    static constexpr double kAll = 99;  // corners as round as can be
    // A ring with such corners.
    struct Level {
        double radius, z, light;
        Edge edge = kSoft;
        Window shows = {};
    };
    // A point of the line that one sees of a body from its side, from the back to the front.
    struct Step {
        double y, z, row, light;
        Edge edge = kSoft;
    };
    // From where to where something goes, and between which columns of the picture.
    struct Span {
        double left, right, first, last;
    };
    struct Spot {
        double column, row;
    };
    // A corner of a cloth.
    struct Pin {
        Vector at;
        Spot shows;
        double light;
    };
    struct Spike {
        Vector foot, tip;
        double radius;
        Spot from, to;              // the line in the picture that runs along it
        double end = 0;             // its radius at the tip
        const Spot* cut = nullptr;  // as a gem is: with edges between its sides, and these three colours for them from the left to the right
    };

    // `detail` is into how many pieces a quarter of a circle is cut.
    ShapeMaker(const SolidPlace& place, int detail, ShapeFaces& to) : place_(place), detail_(detail), to_(to) {}
    int detail() const { return detail_; }
    int walls() const { return place_.walls; }
    Spot on_canvas(double column, double row) const { return {column - place_.u, row - place_.v}; }  // for a face that shows a place of the canvas, wherever the picture of this body lies

    void turn(const Ring* rings, int count, double x, double y);  // where its axis stands
    template <int kCount>
    void turn(const Ring (&rings)[kCount], double x, double y) { turn(rings, kCount, x, y); }
    template <int kCount>
    void turn(const Level (&levels)[kCount], Matter::Kind matter, double x, double y, bool covered = false) {
        Ring rings[kCount];
        for (int i = 0; i < kCount; i++) {
            const Level& level = levels[i];
            rings[i] = {level.radius, level.radius, kAll, level.z, level.light, matter, level.edge, level.shows, covered};
        }
        turn(rings, x, y);
    }
    // Moves and stretches the picture on everything so far, so that it shows this part. `margins` say for each row of a picture how many
    // columns to leave out on both sides, where it is not drawn.
    void fit(const Window& window, const uint8_t* margins = nullptr);
    // `raised` over that line, with sides and a back. Every layer is drawn after the one below it. For an eye behind the player the lowest one has an
    // underside, too. The others lie on it, so nobody sees theirs.
    void draw_out(const std::vector<Step>& steps, const Span& span, Matter::Kind matter, double raised = 0, int layer = 0);
    // The left or the right end of such a body: a frame along its line, and what that holds, each of one colour.
    void close(const std::vector<Step>& steps, double x, bool right, const Spot& frame, Matter::Kind matter, const Spot& inside, Matter::Kind held);
    // Cloth between the upper left, upper right, lower left and lower right corner. In its middle it hangs so deep.
    void spread(const Pin (&pins)[4], double sag, Matter::Kind matter);
    // A hand-cut quad in winding order, with a normal at each pin. It may be on the inside of something hollow.
    void panel(const Pin (&pins)[4], const Vector (&normals)[4], Matter::Kind matter, bool inside = false);
    void add_spike(const Spike& spike, Matter::Kind matter, int layer = 0);
    // Any surface, of one colour. `place(across, up)` gives its places for numbers from 0 to 1, and how much light gets there: across, up and out of it lie
    // like thumb, forefinger and middle finger of a right hand. Where it ends in one point that is not a problem.
    struct Bent {
        Vector at;
        double light;
    };
    template <typename Place>
    void bend(int columns, int rows, Matter::Kind matter, const Spot& shows, int layer, Place&& place) {
        std::vector<Point> points;
        for (int row = 0; row <= rows; row++) {
            for (int column = 0; column <= columns; column++) points.push_back(bent(static_cast<double>(column) / columns, static_cast<double>(row) / rows, shows, place));
        }
        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < columns; column++) {
                const Point* const from = &points[static_cast<size_t>(row * (columns + 1) + column)];
                add(from[columns + 1], from[columns + 2], from[0], from[1], matter, layer);
            }
        }
    }
    // Lays everything so far on its side: what was up points to the right now, or to the front. Its lower end comes to this place.
    void lay_down(bool across, const Vector& to);
    void begin_layer() { layer_++; }  // what follows stands on everything so far: from above it is drawn after that, and from below before it
    void add_foot(double x, double y, double wide, double deep, bool round);
    void lie();  // everything is as low as kLies says
    void finish();  // everything in order, for the camera or for who looks at it from somewhere else (SolidPlace::eye)

    // A drawn mesh supplies its own four corners, just as a ring does.
    struct Point {
        Vector at, normal;
        double light = 1, column = 0, row = 0;
    };
    void add(const Point& a, const Point& b, const Point& c, const Point& d, Matter::Kind matter, int layer = 0);

private:
    struct Face {
        Point corners[4];
        Matter::Kind matter = Matter::kStone;
        int layer = 0, stands = 0;     // `stands` counts begin_layer
        double facing = 0, below = 0;  // how much it turns to the camera, and to who looks up from below
        double x = 0, y = 0, z = 0;
        bool inside = false, hidden = false;  // of something hollow, and then whether the wall before it hides it. That is drawn first
    };
    void put(const Face& face, std::vector<Corner>& to) const;
    // A point of such a surface, which faces as what is around it does.
    template <typename Place>
    static Point bent(double across, double up, const Spot& shows, Place&& place) {
        constexpr double kBeside = 0.02;
        const double row = up < kBeside ? kBeside : up > 1 - kBeside ? 1 - kBeside : up;
        const Bent here = place(across, up);
        return {here.at, facing(place(across - kBeside, row).at, place(across + kBeside, row).at, place(across, row - kBeside).at, place(across, row + kBeside).at), here.light, shows.column, shows.row};
    }
    static Vector facing(const Vector& left, const Vector& right, const Vector& below, const Vector& above);
    static Vector way(const Ring& ring, double angle);
    Vector point(const Ring& ring, int number) const;
    Point point_of(const Ring& ring, int number, const Vector& along) const;

    SolidPlace place_;
    const int detail_;
    ShapeFaces& to_;
    std::vector<Face> faces_;
    int layer_ = 0;
};

}  // namespace beyond
