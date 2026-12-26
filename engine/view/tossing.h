// What the player lifts, carries and throws, as far as it is a body: pots, skulls, snow globes and bushes.
//
// The game knows four places for one on its way up and puts it from each to the next. Here it goes there as something does that weighs: it starts slowly,
// comes up against him and settles above his head. While he carries it, it leans a little when he starts, turns or stops. In the air it tumbles the way it
// flies.
//
// All of that begins in the same step in which the game does something, and is over after a fifth of a second. Where a thing flies, whom it hits and when
// it breaks is seen where the game has it.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/things.h"
#include "view/turn.h"
#include "view/vector.h"

namespace beyond {

class Tossing {
public:
    void clear() { bodies_.clear(); }
    // Puts all that he has in his hands or has thrown to where it is seen, so many steps after the last picture. 0: the game waits.
    void move(std::vector<Stand>& stands, const TiltedCamera& camera, int passed);
    // How fast that flew, in pixels for a step, which was in the air here in the last picture. 0 if nothing was.
    Vector flight_at(double x, double y) const;

private:
    struct Body {
        int instance = 0;
        bool borne = false, flies = false, seen = false;
        bool whole = false;        // It may turn over. What is not only leans in the air as well.
        bool hidden = false;       // behind him, as it was when he took it
        Vector at, him;            // where the game had it in the last picture, and the player,
        double x = 0, y = 0;       // and its middle over the floor
        Vector left, speed;        // so far it still is from there, and how fast that changes
        Vector went;               // how far it was seen to go in a step
        double lean_x = 0, lean_y = 0, swing_x = 0, swing_y = 0;  // so far its top leans to the east and to the south, and how fast that changes
        Vector axis{0, 1, 0};      // around which it tumbles
        double whirls = 0;         // and how far in a step
        Turn turn;
    };
    static void follow(Body& body, const Vector& at, const Vector& him, bool borne, bool flies, int passed);
    static void lean(Body& body, const Vector& changed, int passed);
    static void tumble(Body& body, int passed);

    std::vector<Body> bodies_;     // near him, or on their way
};

}  // namespace beyond
