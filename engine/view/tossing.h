// What the player lifts, carries and throws: pots, skulls, snow globes and bushes, which are bodies, and bombs and gems, which are drawn.
//
// He does it, and the thing goes with his hands. The game knows four places for one on its way up and puts it from each to the next, while his drawing has
// its hands at his knee, and then over his head. So his drawing says here where it is (Stand::Lifting). While he grips it, it only tips towards him. Then
// he has it against him, and it weighs. He heaves it up, and when his arms are up it is up: a little too high, and back into his hands. He puts it down the
// same way.
//
// While he carries it, it leans a little when he starts, turns or stops. In the air it tumbles the way it flies. All of that begins in the same step in
// which the game does something. Where a thing flies, whom it hits and when it breaks is seen where the game has it.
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
    // The place of its lowest row, as one sees it. What the game's picture shows above its place on the floor leans back as everything does that is drawn
    // (TiltedCamera::standing).
    static Vector seen_at(const Stand& stand, const TiltedCamera& camera);
    // How fast that flew, in pixels for a step, which was in the air here in the last picture. 0 if nothing was.
    Vector flight_at(double x, double y) const;

private:
    struct Body {
        int instance = 0;
        bool is_new = false, borne = false, flies = false, seen = false;
        bool whole = false;        // It may turn over. What is not only leans in the air as well.
        bool hidden = false;       // behind him, as it was when he took it
        Vector at, him;            // where the game had it in the last picture, and the player,
        double x = 0, y = 0;       // and its middle over the floor
        Vector on;                 // The place of the floor over which it was seen,
        double above = 0;          // and how far above that in the game's picture
        Vector left, speed;        // so far it still is from there, and how fast that changes
        Vector went;               // how far it was seen to go in a step
        // While he lifts it: which of his steps that is, from 1 on, and where it stood, seen from him: to the east, to the south and above the floor.
        // 0: he does not.
        double step = 0;
        Vector from;
        double lower = 0;          // the floor there
        double looks_x = 0, looks_y = 0;  // his way
        Vector tips;               // so far its top is to the east and to the south for that
        double lean_x = 0, lean_y = 0, swing_x = 0, swing_y = 0;  // so far its top leans to the east and to the south, and how fast that changes
        Vector axis{0, 1, 0};      // around which it tumbles
        double whirls = 0;         // and how far in a step
        Turn turn;
    };
    static bool lift(Body& body, Stand& stand, const Stand& hero, const TiltedCamera& camera, int passed);
    static void hold(Body& body, const Vector& him, int passed);
    static void follow(Body& body, const Vector& at, const Vector& him, const Stand& stand, bool flies, int passed);
    static void lean(Body& body, const Vector& changed, const Vector& to, int passed);
    static void tumble(Body& body, int passed);

    std::vector<Body> bodies_;     // near him, or on their way
};

}  // namespace beyond
