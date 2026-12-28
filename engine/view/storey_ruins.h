// The upper storey of the ancient ruins (floor 8), or what the forest has left of it: courses of the wall's own worn stones, which break off at another height
// everywhere. They stand longest in the corners. Where a tree has grown on the wall they have given way to it (ruins_trees.cpp), and at one place of a room
// nothing is left of them down to the ledge. There the sun falls in one field on the stones (its opening has a line in openings.cpp), and the wood with it
// (ruins_green.cpp). The room has sunk into the ground of that wood (wood_floor.h).
//
// A dark room still has its roof: the courses are whole and go up into the dark. Where roots have opened a joint some light reaches the ivy above them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cmath>
#include <vector>

#include "draw/graphics.h"
#include "view/root_tree.h"
#include "view/upper_storey.h"
#include "view/windows.h"
#include "view/wood_floor.h"

namespace beyond {

struct Hall;
class Planter;
const Hall& hall_of_the_ruins();

// What one sees of that wood behind the low walls in the south (ruins_wood.cpp): the feet of a few trunks, and between them a place where some sun gets through
struct WoodPlaces {
    struct Place {
        double x = 0, y = 0;
    };
    static constexpr double kSunWide = 40, kSunDeep = 19;  // half of what that light covers
    std::vector<Place> feet;
    Place sun;
    Place fallen;  // centre of a trunk that has fallen across the bank
    double slope = 0;
    bool has_fallen = false;
    bool has_sun = false;
    double sun_at(double x, double y) const;  // how close it is to the middle of that, from 0 to 1
    static WoodPlaces of(const WoodFloor& ground, uint32_t dice);
};
// These, and further ones in the haze all around, part by part like Hall::surround: whether there is another one. `frame` lies on any wall in the north.
bool add_wood(const WoodFloor& ground, const WallFrame& frame, uint32_t dice, bool fine, int part, std::vector<Corner>& to);

struct Ruins {
    static constexpr double kLong = 13, kTall = 8, kDeep = 10;  // a stone: as long as those of the wall below, and in the middle of all courses as tall
    static constexpr double kBreach = 45, kKeepsAway = 12;      // so wide is the gap, and so far from whatever is at the wall below
    static constexpr double kNear = 30;                         // so close to a wall is what is at it, as in lay_bays

    // What is at the wall below from here to there.
    struct Taken {
        WallFrame::Side side = WallFrame::kNorth;
        double from = 0, to = 0;
        enum What : uint8_t {
            kPillar,  // whose stump is left above
            kLight,   // a torch: nothing falls down there if there is any other place
            kCrack,   // which moves nothing of all this (UpperStorey::Mark), and only what hangs down ends above it
            kFirm,    // a door, a mask: nobody may think that anything has changed there
            kTree,    // a curtain of roots, whose tree has grown on the wall above it
            kPit,     // no floor before it, on which the sun could fall,
            kWall,    // or a wall that stands there in the room
        } what = kFirm;
        double across = 0;  // where that wall is
        double middle() const { return (from + to) / 2; }
        bool is_on(const UpperStorey::Run& run) const { return side == run.side && std::fabs(across - run.at) < kNear && middle() > run.from && middle() < run.to; }
    };
    // For one curtain or for two (root_tree.h)
    struct Tree {
        WallFrame::Side side = WallFrame::kNorth;
        double at = 0, trunk = 0;  // which wall it stands on, and where
        double from = 0, to = 0;   // so far its roots run there
        WallFrame frame;           // all of that wall
        RootTree body;
        bool is_on(const UpperStorey::Run& run) const { return side == run.side && at == run.at; }
    };
    // Where nothing is left. There is none in a room without a place for one.
    struct Breach {
        WallFrame::Side side = WallFrame::kNorth;
        double at = 0, from = 0, to = 0;
        double middle() const { return (from + to) / 2; }
        bool is_there() const { return to > from; }
    };

    RoomPlan plan;
    std::vector<UpperStorey::Run> runs;
    std::vector<Taken> taken;
    std::vector<Tree> trees;
    std::vector<Taken> bare;      // curtains that no tree holds. They come out of thick green, and below a roof out of the joint under the first course
    Breach breach;
    double base = 0, crown = 34, low = 10;  // where the floor is, how high the walls below end, and the one in the south
    int kind = 7;                 // of their stones (Relief::wall_kind)
    bool has_roof = false;

    static Ruins of(const StoreySite& site);
    void find_ground(const Walls& walls);
    void find_breach();
    void plant_trees(const Walls& walls, uint32_t dice);
    void find_bare();
    Breach roof_gap() const;  // where roots have opened a joint in the roof, if any
    RoomWindow sunlight() const;  // through the breach, never through the roof
    // So far before its wall that lies on the floor, up to where the tree beside it has its crown
    struct Field {
        double from = 0, to = 0;
    };
    Field field() const;
    // What is built at once: the stones of a wall whose middle is between two places, or a tree.
    struct Piece {
        const UpperStorey::Run* run = nullptr;
        double from = 0, to = 0;
        const Tree* tree = nullptr;
    };
    std::vector<Piece> pieces() const;
    // `fine` is false for the lighter qualities.
    void build(const Piece& piece, bool fine, std::vector<Corner>& to) const;
    // Grass and ferns in the breach, ivy at the broken ends, grass on what is left of the courses, and ferns on the ground around it all.
    void grow(const WoodFloor& wood, const WoodPlaces& places, bool fine, Planter& to) const;
    // Where moss has grown over a course, because nothing lies on it any more: from here to there along its wall, and how high above the crown.
    struct Top {
        const UpperStorey::Run* run = nullptr;
        double from = 0, to = 0, high = 0, back = 0;
    };
    std::vector<Top> tops() const;

    void add_tree(const Tree& tree, bool fine, std::vector<Corner>& to) const;

    static double foot_of(double course);  // above the crown. A thin one lies between two thick ones
    // So many courses are left at a place of one of them. Below 0 there is no wall under it.
    double left_of(const UpperStorey::Run& run, double place) const;
    double pushed_back(const UpperStorey::Run& run, double place) const;  // so much further back they stand there, because roots run before them
    int side_of_crown() const;  // where the tree stands that ends the field of sun, as one sees it from the room: -1 on the left, 1 on the right
    bool is_in_breach(const UpperStorey::Run& run) const { return breach.is_there() && breach.side == run.side && breach.at == run.at; }
    bool has_crack(WallFrame::Side side, double at, double from, double to) const;  // the wall there, between these two places

private:
    double against_tree(const UpperStorey::Run& run, double place, const Taken& first, const Taken& last, double least) const;
    double way_to_low(const UpperStorey::Run& run, double place) const;
    void hold_stone(const UpperStorey::Run& run, const Taken& first, const Taken& last, Tree& tree) const;
};

}  // namespace beyond
