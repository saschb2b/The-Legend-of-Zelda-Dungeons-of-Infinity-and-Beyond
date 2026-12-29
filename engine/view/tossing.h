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

#include <array>
#include <functional>
#include <vector>

#include "view/camera.h"
#include "view/heroes.h"
#include "view/pot_form.h"
#include "view/things.h"
#include "view/turn.h"
#include "view/vector.h"

namespace beyond {

class Tossing {
public:
    void clear() { bodies_.clear(), last_.clear(); }
    struct Crown {
        double across = 0, up = 0;  // from the foot of his drawing, in its pixels. No hat if up is zero.
        double heading = 0;  // degrees from south towards east
    };
    using Crowns = std::array<Crown, Heroes::kMost>;
    // Puts all that he has in his hands or has thrown to where it is seen, so many steps after the last picture. 0: the game waits.
    void move(std::vector<Stand>& stands, const TiltedCamera& camera, int passed, const Crowns& crowns);
    // The place of its lowest row, as one sees it. What the game's picture shows above its place on the floor leans back as everything does that is drawn
    // (TiltedCamera::standing).
    static Vector seen_at(const Stand& stand, const TiltedCamera& camera);
    // How fast that flew, in pixels for a step, which was in the air here in the last picture. 0 if nothing was.
    Vector flight_at(double x, double y) const;
    // How one saw something in the last picture that stands there for him to lift, that he has in his hands or has thrown. What it breaks into begins with that: a
    // point of its body, from the left end of its picture and the row of its foot (forms.h), was at corner_of(middle) + turned(point, turn).
    struct Last {
        int instance = 0;
        double x = 0, y = 0;  // where the game had it
        Vector corner;        // where that corner was if it is not turned,
        Vector nearer;        // and in his hands, for an eye that goes around him, so far from there for each pixel that its middle lies behind its foot
        // This is the place in its body around which it turns.
        Vector corner_of(const Vector& middle) const { return corner + nearer * -middle.y + middle - turned(middle, turn); }
        Vector on;            // the place of the floor below it,
        double above = 0;     // and so many rows of the game's picture it was above that (seen_at)
        Turn turn;
        Vector went;          // So far it went in the last step, as one saw it,
        Vector axis{0, 1, 0};  // and in the air it turned around this way
        double whirls = 0;    // so far, in radians. It would have gone on like that.
        bool borne = false, flies = false;  // in his hands, or in the air
        bool breaks = false;    // It breaks into itself,
        Breaks what = Breaks::kClayPot;  // and is this one of what does,
        int which = 0;
        PotForm pot;            // or this pot
        double order = 0;     // the row by which it was drawn
        bool low = false;     // over the lower floor
    };
    // The one whose place in the game was next to this, of those that `is_gone` says of that their instance is not there any more. nullptr: there was none.
    const Last* last_at(double x, double y, const std::function<bool(int)>& is_gone) const;

private:
    struct Body {
        int instance = 0, hero = 0;  // the thing, and whoever has it or is next to it
        bool is_new = false, borne = false, flies = false, seen = false;
        bool whole = false;        // It may turn over. What is not only leans in the air as well.
        bool hidden = false;       // behind him, as it was when he took it
        double took = 0, spun = 0;  // the way she faced at pickup and how far she has turned since, in degrees
        double in_hands = 0;       // Stand::in_hands
        Vector at, him;            // where the game had it in the last picture, and that hero,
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
    void remember(const std::vector<Stand>& stands, const TiltedCamera& camera);

    std::vector<Body> bodies_;     // near him, or on their way
    std::vector<Last> last_;       // all that he could lift, also far from him
};

}  // namespace beyond
