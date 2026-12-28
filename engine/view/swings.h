// How something that hangs on a wall moves once the air has pushed it (draughts.h). A cloth is quick and comes to rest softly, roots are stiff, a web trembles, and
// iron and bones swing long and little. What hangs lower follows what is above it. Two seconds after the last push all of it hangs still again.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

namespace beyond {

class Swing {
public:
    enum Kind : uint8_t { kNone, kCloth, kRoots, kWeb, kIron, kBones, kKinds };
    explicit Swing(Kind kind = kNone) : kind_(kind) {}
    Kind kind() const { return kind_; }

    // The air before its left side, its middle and its right side, as strong as Draughts has it: along the wall to the right, and out of the wall.
    struct Air {
        float along = 0, out = 0;
        bool is_felt() const;
    };
    static constexpr int kPlaces = 3;
    void step(const Air (&air)[kPlaces]);  // one step of the game
    bool is_still() const { return still_; }

    // So far a part of it is from where it hangs at rest, in pixels of its drawing: `across` goes from 0 at its left side to 1 at its right one, and `low` from 0
    // where it is fast to 1 at its lower end. That is how it was `early` steps before the last one.
    struct Way {
        float along = 0, out = 0;
    };
    Way at(float across, float low, float early = 0) const;

private:
    struct State {
        float along = 0, out[kPlaces] = {}, ripple = 0, phase = 0;
    };
    static constexpr int kKept = 12;    // The lower end is where the upper one was a few steps ago.
    State before(float steps) const;
    void keep(float left);

    Kind kind_;
    bool still_ = true;
    int last_ = 0;                      // of `states_`
    int quiet_ = 0;                     // steps since something pushed it
    float along_ = 0, along_fast_ = 0;
    float out_[kPlaces] = {}, out_fast_[kPlaces] = {};
    float dammed_[kPlaces] = {};        // the air between it and the wall, which throws it back
    float ripple_ = 0, phase_ = 0;
    State states_[kKept] = {};
};

}  // namespace beyond
