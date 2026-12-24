// Upright walls, round towers, pointed roofs and battlements, for a castle that is no room of the game (castle.cpp). All of them show
// parts of a picture and are scenery for PropBuilder.
//
// There is no depth buffer: what is built first is drawn first. So one begins at the back.
#pragma once

#include "draw/graphics.h"
#include "view/matter.h"
#include "view/prop_builder.h"

namespace beyond {

class Masonry {
public:
    // A part of the picture. Whoever shows more of it than there is begins again at its left edge.
    struct Stuff {
        Area part;
        Matter::Kind matter = Matter::kStone;
        int from = 0;          // the first column that is shown,
        int row = 0;           // and the row at the upper edge
        double dark = 0;       // how much of the light from above is missing
        bool shines = false;   // whether what is drawn as a flame does
        bool faces_away = false;  // turned to the north, like the inner side of battlements in the south
        int kinds = 1;         // so many pictures lie side by side in it, and every stone of the battlements has another one
        int again = 0;         // after so many pixels it begins anew, for cone()
    };

    // Everything lies in a row of a group, like the pieces of the game's scenery.
    Masonry(PropBuilder& builder, int group, int row) : builder_(builder), group_(group), row_(row) {}

    // Faces the south from one column to another.
    void wall(double x0, double x1, double y, double low, double high, const Stuff& stuff);
    // Faces the west or the east.
    void side(double x, double y0, double y1, double low, double high, bool west, const Stuff& stuff);
    void level(double x0, double x1, double y0, double y1, double z, const Stuff& stuff);
    // The southern half of a tower. The part goes around it once from the west to the east.
    void tower(double x, double y, double radius, double low, double high, const Stuff& stuff);
    void cone(double x, double y, double radius, double low, double high, const Stuff& stuff);
    void disc(double x, double y, double inner, double outer, double z, const Stuff& stuff);
    // What stands on the edge of a wall and around a tower.
    void battlements(double x0, double x1, double y, double z, const Stuff& front, const Stuff& top);
    void crown(double x, double y, double radius, double z, bool behind, const Stuff& front, const Stuff& top);
    // Any face: upper left, upper right, lower left, lower right.
    struct Point {
        double x, y, z;
    };
    void face(const Point (&at)[4], double across, double down, const Stuff& stuff);

private:
    struct Edge {
        Point at;
        double across, down, light;  // the way it faces
        double u, v;
    };
    void add(const Edge& a, const Edge& b, const Edge& c, const Edge& d, const Stuff& stuff);
    static double light_at(double z, double low, double high) { return 0.62 + 0.38 * (z - low) / (high - low); }

    PropBuilder& builder_;
    const int group_, row_;
    int count_ = 0;
};

}  // namespace beyond
