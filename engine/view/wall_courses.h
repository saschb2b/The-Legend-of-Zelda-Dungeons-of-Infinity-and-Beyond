// The stones of a dungeon's walls. A wall is built of courses that step back from its foot to its top, so that one sees their ledges from
// above, also on the walls at the sides, along which one looks. Every kind of floor has its own (wall_styles.h). The game's drawing of the
// wall gives their colours, and what it has on a wall besides stays to be seen on them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/cells.h"
#include "view/crags.h"
#include "view/vector.h"
#include "view/wall_stones.h"
#include "view/wall_styles.h"

namespace beyond {

class WallCourses {
public:
    // Added to u: this has only the colour of that pixel, or it shows the stones on the tops of walls (wall_stones.h). Where on the pixel u and v
    // are tells the shader where on its stone a corner is: from its left to its right end, and from its foot over its front, which ends in the
    // middle, to the back of its ledge.
    static constexpr float kPlain = 131072, kRoof = 32768;
    // All of the light that the pale edge around the walls has. The shader knows it by that. Of the light from above it has less in the south, where
    // one sees all of it.
    static constexpr double kOnEdge = 0.46, kToUs = 0.62, kPaleEdge = 1.7, kStandsOut = 2.8;  // The last two: so many pixels wide it is, and so far it stands out of a wall.
    // Of that light the tops of high walls have so much where solid stone lies around the room (wall_mass.h). So they are nearly as light as its slabs, which
    // one sees beside them, and none of the dark tops.
    static constexpr double kInStone = 0.64;

    enum Way : uint8_t { kSouth, kEast, kWest, kNorth };  // that a wall faces
    // Where a wall ends: before something upright, in a corner of the room, or at a corner that stands out.
    struct End {
        enum Kind : uint8_t { kUpright, kInner, kOuter } kind = kUpright;
        double slant = 0;                 // what it ends before leans away so much for every pixel of height
        bool goes_on = false;             // it is another low wall, less deep or deeper than this one
        bool cut = false;                 // the room ends there, and one sees the profile of the wall
    };
    // A straight piece of a wall, or one half of it where two pictures share it.
    struct Run {
        Way way = kSouth;
        WallPart part = WallPart::kUpper;
        double line = 0;                  // where its foot is: x if it faces east or west, otherwise y
        double from = 0, to = 0;          // and from where to where it goes there
        End first, last;
        double base = 0, high = 0;        // the height of its foot, and how high all of the wall is
        double lean = 0, other = 0;       // so far it leans back, and so far do the walls that it meets
        double far = 0;                   // from its foot to the outer edge of its top. 0: it has none
        bool meets = false;               // behind that top the wall goes on to another floor (wall_ridges.cpp)
        double lower = 0, upper = 1;      // the part of its height that belongs to this half
        int deep = 0;                     // tiles from its foot to the picture of this half
        CellGrid::Storey storey = CellGrid::kUpper;
        float more = 0;                   // is added to u as well

        // How far up on the wall a part of this half is, from 0 to 1.
        double risen(double part_of_it) const { return lower + (upper - lower) * part_of_it; }
        // Where it begins and ends at a height, and at a place that lies so far behind the foot of the wall which it meets there.
        double begins(double behind, double z) const { return from + (first.kind == End::kInner ? -behind : first.kind == End::kOuter ? behind : -first.slant * z); }
        double ends(double behind, double z) const { return to + (last.kind == End::kInner ? behind : last.kind == End::kOuter ? -behind : last.slant * z); }
    };

    explicit WallCourses(const CellGrid& grid, bool in_stone = false);  // `in_stone`: there is such stone

    // Whether the walls in these pictures have stones of their own.
    bool has(CellGrid::Storey storey) const { return tones_[storey][kTones / 2].found; }
    int count(WallPart part) const { return wall_style(grid_.wall_kind, part).count; }
    bool is_rock(WallPart part) const { return count(part) > 0 && wall_style(grid_.wall_kind, part).courses[0].cut.shape == StoneCut::kCrag; }
    // Adds what lies between two places along a run: one of its courses, counted from the foot, or what the last one has on the wall's
    // top. The corners of a quad go around it.
    void add(const Run& run, int number, double from, double to, std::vector<Corner>& corners) const { build(run, number, false, from, to, corners); }
    void add_top(const Run& run, double from, double to, std::vector<Corner>& corners) const { build(run, count(run.part) - 1, true, from, to, corners); }
    // And what stands on it, over the peaks of the course below (wall_friezes.cpp)
    void add_crests(const Run& run, double from, double to, std::vector<Corner>& corners) const;

    // Or those that end in one of so many equal parts of its height, which has the number `part` from the foot.
    void add_part(const Run& run, int part, int parts, double from, double to, std::vector<Corner>& corners) const;

    // Where a wall at a side is cut, the pale edge of its top goes on down its profile, to so far above its foot.
    void add_profile(const Run& run, double low, std::vector<Corner>& corners) const;
    // And the cracks between two places, over all of its courses (wall_cracks.cpp).
    void add_cracks(const Run& run, double from, double to, std::vector<Corner>& corners) const;

private:
    // A stone is a net over its front and its ledge. From below:
    enum Row {
        kGroove,   // behind the front, where the course begins
        kFoot,     // the lower edge of the front
        kMiddle,
        kEdge,     // its upper edge
        kLedge,    // what is level begins
        kBack,     // and ends, below the next course or at the outer edge of the wall's top,
        kFar,      // behind which it falls again
        kRows
    };
    static constexpr int kColumns = 5;
    static constexpr double kInside = 0.09;  // of a stone's length: so far from its ends the shader draws no joint
    struct Node {
        double along = 0, back = 0, z = 0;  // behind the foot of the wall, and over it
        Vector normal;                      // along the wall, out of it, and up
        double open = 1;                    // the light from above that gets there
        double across = 0.5, up = 0.25;     // where on its stone that is, see kPlain
    };
    struct Stone {
        bool rows[kRows] = {}, columns[kColumns] = {};  // those that it needs
        Node nodes[kColumns][kRows];
        double lit = 1, shown = 1;          // the second: of the light from above
        struct Colour { double u, v; } front, top, below, edge;  // the last ones are that of the joint at its foot and of the outer edge of the wall
        double from = 0, to = 0;            // the ends of all of it
        bool loose = false;                 // see StoneCut
    };
    // One of them in its course
    struct Place {
        int number = 0, seed = 0;
        double from = 0, to = 0;
        bool first = false, last = false;   // at the end of the wall
        double below = 0, above = 0;        // so much its lower and its upper border rise and fall
    };
    struct Tone { bool found = false; double u = 0, v = 0; };
    // Those between the stones of a course.
    struct Joints {
        double from = 0, to = 0, length = 0;
        double shift = 0, differs = 0;
        int count = 1, seed = 0;
        double at(int number) const;
    };

    // A place on the outline of a wall, so far from its foot, and a shape that lies flat on the wall
    struct Knot { double way = 0, back = 0, z = 0; };
    struct Mark { double along, way; };
    using Patch = std::vector<Mark>;

    void find_tones(CellGrid::Storey storey);
    Stone::Colour colour_of(const Run& run, double along, int tone) const;
    bool is_plain(const Run& run, int tile) const;
    static WallMark::Side side_of(Way way);  // of the room: a wall that faces south is the northern one
    static Joints joints_of(const Run& run, const WallCourse& course, int number);
    static double border(const Run& run, double part, double uneven, double along);
    void build(const Run& run, int number, bool on_top, double from, double to, std::vector<Corner>& corners) const;
    void add_ends(const Run& run, const WallCourse& course, double from, double to, std::vector<Corner>& corners) const;
    static Stone shape(const Run& run, const WallCourse& course, const Place& place, bool on_top);
    static Stone hang(const Run& run, const WallCourse& course, const Place& place);  // wall_fringes.cpp
    static void add_shade(const Run& run, const WallCourse& course, const Place& place, const Stone::Colour& colour, double from, double to, std::vector<Corner>& corners);
    class Carver;  // wall_friezes.cpp
    struct Prow;
    void add_eyed(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const;
    void add_peaked(const Run& run, const WallCourse& course, const Place& place, double lit, std::vector<Corner>& corners) const;
    static void settle(Stone& stone);
    static void bend(Stone& stone, const Run& run, const Place& place);
    void put(const Run& run, const Stone& stone, bool split, double from, double to, bool plain, std::vector<Corner>& corners) const;
    static Stone::Colour on_top_of(WallStones::Colour which);
    static Corner corner(const Run& run, const Stone::Colour& colour, double lit, const Node& node, bool plain);
    std::vector<Knot> outline(const Run& run) const;
    static Patch cut(const Patch& patch, double Mark::*at, double limit, double side);
    void add_patch(const Run& run, const std::vector<Knot>& knots, const Patch& patch, const Stone& stone, double open, std::vector<Corner>& corners) const;
    bool is_in(const Run& run, const WallCrack& crack, double& begins) const;

    // Walls of rock (wall_crags.cpp)
    void add_crag(const Run& run, const WallCourse& course, bool on_top, double from, double to, std::vector<Corner>& corners) const;
    void add_rock(const Run& run, const Crag::Wall& wall, bool on_top, double from, double to, std::vector<Corner>& corners) const;
    void add_flanks(const Run& run, const WallCourse& course, double from, double to, std::vector<Corner>& corners) const;
    Crag::Wall crag_of(const Run& run, bool whole_wall) const;
    static Vector normal_of(const std::vector<Node>& face);
    static Node node_of(const Run& run, const Crag::Wall& wall, const Crag::Point& point);
    const std::vector<Crag::Lump>& lumps_of(const Run& run, const Crag::Wall& wall, double from, double to) const;
    void put_flat(const Run& run, const Stone& stone, std::vector<Node>& face, bool top, bool plain, double from, double to, std::vector<Corner>& corners) const;
    struct Rock {
        Crag::Wall wall;
        double from = 0, to = 0;
        std::vector<Crag::Lump> lumps;
    };
    mutable std::vector<Rock> rocks_;       // the last ones that were broken
    mutable size_t next_rock_ = 0;

    const CellGrid& grid_;
    const bool in_stone_;
    Tone tones_[CellGrid::kTops][kTones];   // one place for each, for walls that have none of their own
};

}  // namespace beyond
