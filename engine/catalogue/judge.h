// What a machine can tell of a body without knowing what it is. The small tests ask it of all of them (tests/catalogue_bodies.cpp), and the page shows it.
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include "catalogue/bodies.h"
#include "catalogue/portraits.h"

namespace beyond {

// The box around all that one sees of it
struct Extent {
    Vector least{1e6, 1e6, 1e6}, most{-1e6, -1e6, -1e6};
    void add(const Vector& at);
    Vector size() const { return most - least; }
    Vector middle() const { return (most + least) * 0.5; }
};
Extent extent_of(const Built& built);

// The sides from which it is looked at: around it as from the game's camera, but lower, then what the game itself shows, and what one sees from above, or
// from below if it hangs on a wall. Nobody gets behind what hangs or leans there, so one goes from one end of the wall to the other.
constexpr int kAround = 8, kSights = kAround + 2;
// And two that nobody judges: from beside, at the height of the floor, where one sees whether it stands upright, and past the player from behind him.
constexpr int kBeside = kSights, kBehindHim = kSights + 1;
Sight sight_of(int number, const Body& body, const Built& built);
double side_of_front(const Body& body, const Built& built);  // the one from which one sees its front (Sight::around)

struct Judgement {
    double shows = 0;    // of what the game shows of it, so much in a hundred is the inner side of a face, which nobody should see
    double open = 0;     // the same from the side from which one sees most of that, with the back that it has for an eye that goes around it
    double hovers = 0;   // pixels between it and what it stands or hangs on
    double beside = 0;   // pixels that one sees it reach out over the sides and the lower edge of its drawing
    double smeared = 0;  // of its surface with a pattern on it, on so much in a hundred that is drawn out to long stripes
    double crowded = 0;  // faces for each square pixel that the game's camera sees of it
};
// `whole` comes from build_whole(). What the game shows, where that lies on its drawing and how many faces it takes is judged by `plain`, the form that its camera gets.
// It has nothing that is only seen from behind, and it may be higher.
Judgement judge(const Body& body, const Built& whole, const Built& plain);

// Which of these numbers is too much, and what is wrong then
struct Rule {
    double Judgement::*number;
    double most;
    const char* wrong;
};
constexpr int kRules = 6;
extern const Rule kRuleTable[kRules];
// Not all compilers agree on the last digits of a number, and one pixel more or less counts in small pictures. So what is as close as this to a limit, as a
// part of it, is neither right nor wrong.
constexpr double kClose = 0.15;

}  // namespace beyond
