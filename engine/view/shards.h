// The pieces of something hard that breaks. Each is a closed body with some weight: it flies, falls, bounces once or twice, rocks on its bend and lies still
// where it is. Nothing here comes from the game, and the game knows nothing of it.
//
// Plain data in and out, so it can be tested by itself. Lengths are pixels of the game, times are its steps.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "view/turn.h"
#include "view/vector.h"

namespace beyond {

struct Shard {
    static constexpr int kOwn = -1;
    struct Face {
        std::array<uint16_t, 4> points{};       // the numbers of its corners, around it as seen from outside
        int16_t matter = kOwn;                  // Of what it is (matter.h) with its flags, if that is something else than the piece
        bool is_inner = false;                  // on the inside of something hollow
        bool is_narrow = false;                 // Something polished shows a small light there (find_small_light in solids.h).
        // Of each corner: the way that it faces, how much light comes there from above, how much did as long as nothing was broken, which is hardly any on
        // that inside, and what it shows of a picture
        std::array<float, 4> x{}, y{}, z{}, light{}, whole{}, u{}, v{};
        Vector out, middle;                     // the way out of it, twice as long as it is large, and where its middle is
    };
    std::vector<Vector> points;      // from its middle, which is that of its weight
    std::vector<Vector> breaks;      // So far each of them goes back where the edge of a crack breaks off. Nothing: none does
    std::vector<Face> faces;
    Vector middle;                   // where that lay in the whole thing
    double weight = 0, far = 0;      // Its size in pixels, and how far away its furthest point is
    double eases[6] = {};            // how easily it turns, for the weight of 1: the numbers xx, yy, zz, xy, xz and yz
    bool is_large = false, is_chip = false;
    bool is_soft = false;            // It hardly bounces, and nobody hears it.
    enum Glass : uint8_t { kNone, kPartly, kWholly } glass = kNone;  // One sees through so much of it.

    void weigh();                    // finds all of that out, when its faces are there and its points still lie as in the whole thing
    void break_edges(const Vector& hit);  // near this place, seen from its middle
};

// One of them on its way
struct FlyingShard {
    Shard body;
    int matter = 0;                  // Of what it is (matter.h),
    enum Shows : uint8_t { kClay, kBone, kPaints } shows = kClay;  // what it shows: the picture of a pot, that of a skull (bone_picture.h), or colours of the paint box,
    int picture = 0;                 // and which pot that is,
    double soot = 0;                 // and what a bomb has left on it, up to 1. For whoever draws it
    struct Place {
        Vector at;                   // of its middle
        Turn turn;
    };
    Vector at;
    Turn turn;
    Place was;                       // a step before
    Vector goes, whirls;             // in a step: how far, and around which way so many radians
    int waits = 0;                   // So many steps it still holds together with the others.
    double leans = 0;                // What is up in the air is seen further away from the eye than it is. So far it has to come back while it falls (Breakage::back).
    int old = 0, age = 0;            // steps since it broke, and since something has pushed it last
    int calm = 0;                    // so many steps it hardly moves
    int bounces = 0;
    bool rests = false, is_gone = false;  // it lies still, or it has fallen into a hole
    double floor = 0;                // how high the floor below it is,
    bool is_low = false;             // and whether that is the lower one
    bool falls = false;              // There is none.
    int under = 0;                   // So many steps it has been below the surface of water.
    double low = 0;                  // so high over it its lowest point is
    double meets = 0;                // and how fast it has just met it, for whoever wants to hear that
    double springs = 0.30;           // So much of its speed it has after that. Fired clay bounces hard, but not far.
    double rings = 1;                // So much higher than clay that sounds. 0: nobody hears it
    // So far around this place it is all the same floor, so nobody has to be asked before the piece leaves that.
    double known_x = 0, known_y = 0, known = 0;
    bool is_known() const { return known > 0 && std::max(std::fabs(at.x - known_x), std::fabs(at.y - known_y)) < known; }
    // It lies on something whose foot is in this row, or before it, so nobody sees it before that is drawn: its middle, and what is on both sides of it
    double order = kAnywhere, beside[2] = {kAnywhere, kAnywhere};
    static constexpr double kAnywhere = -1e9;
    enum Side : uint8_t { kBefore = 1, kBehind = 2 };
    uint8_t at_wall[2] = {};         // and on which of them there is a wall, seen from west to east and from north to south: others do not push it into that
    Vector passes;                   // The way along a wall that it has taken to leave something free, until it has. Nothing: none
    bool is_in_wall = false;         // It is on its way out of one,
    bool is_leaving = false;         // or out of that or away from something that has to lie free, and the others make room for it.

    Place seen(double early) const { return early <= 0 ? Place{at, turn} : Place{at + (was.at - at) * early, mix(turn, was.turn, early)}; }  // so many steps ago, less than 1
};

// All pieces of one thing
class Breakage {
public:
    // What one of them finds at a place
    struct Spot {
        enum Kind : uint8_t { kFree, kWall, kGone } kind = kFree;  // It can go there, bounces off something, or falls into a hole or into water.
        bool is_wet = false;         // That is water.
        double floor = 0;            // how high it is there,
        bool is_low = false;         // and whether that is the lower one
        double order = FlyingShard::kAnywhere;  // (FlyingShard::order)
        double push_x = 0, push_y = 0;  // Nothing comes to rest there, but goes on that way, at least so fast: on a stair, on a switch, in a door.
        double around = 0;           // So far from there everything is like this.
        bool gives_in = false;       // It may stay there all the same if it does not get away in time.
        bool pushes() const { return push_x != 0 || push_y != 0; }
    };
    using Ground = std::function<Spot(const FlyingShard& piece, double x, double y)>;

    static constexpr double kFalls = 0.11;  // in a step, faster than in the one before. A pot is a foot high.
    static constexpr int kLongest = 90;     // After so many steps all of them lie still,
    static constexpr int kPatient = 12;     // and so many later also what others have pushed into a wall.

    std::vector<FlyingShard> pieces;
    double slants = 1.2;             // so far one has to come back for each pixel of height (FlyingShard::leans),
    Vector back{0, 1, 0};            // and which way that is
    double order = FlyingShard::kAnywhere;  // the row by which all of them are drawn while they still hold together,
    static constexpr int kTogether = 3;     // for so many steps
    // The place where it broke, and for whoever breaks it the instance that the game shows there
    Vector from;
    int maker = 0;
    // Something lies there that one can pick up: what was in it, or in others that broke near it. Nothing comes to rest so near to that.
    std::vector<Vector> treasures;
    static constexpr double kFree = 7, kHalf = 0.68;  // and half as wide as it is far to its furthest point is a piece, or a little more
    static double reach_of(const FlyingShard& piece) { return kFree + piece.body.far * kHalf; }  // So far away from that is its middle.

    void step(const Ground& ground);
    // One of them moves aside for something that is there and does not move. True if it was on it.
    static bool give_way(FlyingShard& piece, double x, double y, double wide);
    // After that: what lay still already does not get into a wall or onto a stair so, and falls where its floor ends.
    void stay_out(const Ground& ground);
    bool rests() const;              // all of them
    int age() const { return age_; }

private:
    void fly(FlyingShard& piece, double part) const;
    static void meet_floor(FlyingShard& piece, bool is_last);  // of the parts of a step
    static bool meet_ground(FlyingShard& piece, const Ground& ground);  // false where nothing may come to rest
    void part();                     // Those on the floor move out of each other's way.
    static bool leave_free(FlyingShard& piece, const Vector& treasure);  // True if it was too near to that.
    static void leave_both(FlyingShard& piece, const Vector& one, const Vector& other);
    static void calm_down(FlyingShard& piece, bool may_rest, int longest);

    int age_ = 0;
};

}  // namespace beyond
