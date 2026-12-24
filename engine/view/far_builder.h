// Towers, walls, roofs and bridges that stand far away behind the title's place (endless_castle.h), made of the parts of one picture
// (far_parts.h). One always looks to the north there, so nothing has a northern side.
//
// The light is worked out here once and for all: how much of the moon and of the sky falls on every corner. The shader only has to give
// these their colours (heights_shaders.h). There is no depth buffer: whoever builds says how far south a piece stands, and those in the
// north are drawn first.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/far_parts.h"
#include "view/vector.h"

namespace beyond {

class FarBuilder {
public:
    // What a corner is. The shader finds it before the point of its first texture coordinate.
    enum Kind { kSolid, kWindow };

    struct Style {
        int seed = 0;          // no two walls with other numbers look alike
        double grain = 1;      // how large its stones are. Those of what is very far away are larger
        double windows = 0.4;  // how much of a wall has some
        double lit = 0.3;      // and how many of these are lit
        double ground = 0;     // where it stands. It is darker there
        bool grand = false;    // with a floor of high windows, and one with arcades
        double hidden = 0;     // so much of a wall stands behind something at both of its ends. No light shines there
    };

    // What is built from now on stands so far south.
    void begin(double south);

    // Walls. They are seen from the south, or from the side to which one looks when `from` is at the left.
    void wall(const Vector& from, const Vector& to, double low, double high, const Style& style);
    void shaft(double x, double y, double radius, double low, double high, const Style& style);

    // What is on top of them
    void crown(double x, double y, double radius, double high, const Style& style);
    void cone(double x, double y, double radius, double low, double high, const Style& style);
    void battlements(double x0, double x1, double y, double high, const Style& style, bool inside = false);
    void hip(double x0, double x1, double south, double north, double low, double high, const Style& style);

    // Whole ones
    void tower(double x, double y, double radius, double low, double high, double roof, bool gallery, const Style& style);
    void keep(double x0, double x1, double south, double north, double low, double high, double roof, const Style& style);
    void hall(double x0, double x1, double south, double north, double low, double high, double roof, const Style& style);
    void bridge(double x0, double x1, double y, double high, const Style& style);

    // The ground
    void level(double x0, double x1, double north, double south, double z, const Area& part, double grain);

    // Any quad: upper left, upper right, lower right, lower left, with what it shows there of the picture, in pixels of the game.
    struct Patch {
        Vector at[4], normal[4];
        double open[4] = {1, 1, 1, 1};  // how much light gets there
        Rectangle shows;
    };
    void add(const Patch& patch);
    void put(const Vector& at, uint32_t colour, double u, double v, Kind kind);
    static uint32_t light_at(const Vector& normal, double open);

    // All of it in order. Ranges are asked for by where they begin and end in the south.
    struct Piece {
        double south;
        uint32_t first, count;
    };
    struct Model {
        std::vector<Corner> corners;
        std::vector<Piece> pieces;
    };
    Model finish();

private:
    struct Place {
        double x, y, nx, ny;
    };
    template <class Way>
    void clad(const Way& way, double length, double step, double low, double high, const Style& style);
    template <class Way>
    void rim(const Way& way, double length, double step, double low, double high, const Area& part, double grain, double open);
    void pane(const Place& at, double z, double grain, const Area& lit, double phase);
    void face(const Vector (&at)[4], const Vector& normal, const Rectangle& shows, double open_top, double open_bottom);

    std::vector<Corner> corners_;
    std::vector<Piece> pieces_;
};

}  // namespace beyond
