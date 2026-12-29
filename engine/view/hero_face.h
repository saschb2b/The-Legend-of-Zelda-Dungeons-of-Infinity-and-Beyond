#pragma once

#include <cstdint>

#include "view/hero_motion.h"

namespace beyond {

// What a hero does with his face. His file has several kinds of each eye with its brow, and of the mouth, and one of each is drawn, so a face costs the same whatever it does. Which it
// is follows from what he does. Two eyes that do not agree say more than two that do: he aims with one, winks, and is giddy after a spin. Besides that he blinks, looks where he goes
// and at what matters near him, and has his thoughts when he has stood for a while: first the eyes, then the head. The game knows nothing of it.
class HeroFace {
public:
    enum Eye : int8_t { kOpen, kLeft, kRight, kHalf, kShut, kGlad, kWide, kTiny, kFirm, kHurt, kWorried, kSquint, kRaised, kEyes };
    enum Mouth : int8_t { kSmile, kGrin, kOh, kTeeth, kShout, kPressed, kSmall, kPain, kSmirk, kTongue, kFright, kMouths };
    enum Side : int8_t { kHisRight, kHisLeft, kSides };
    struct Look {
        Eye right = kOpen, left = kOpen;
        Mouth mouth = kSmile;
    };

    void begin();
    // So many steps after the last one. `aside`: how far his face is turned to us from where he looks, in degrees, above 0 to his right
    // `motion`: what his body does meanwhile. It may have a face of its own.
    void step(const HeroMoment& moment, double aside, int passed, const HeroMotion* motion = nullptr);

    Eye eye(Side side) const { return seen_[side]; }
    Mouth mouth() const { return look_.mouth; }
    bool is_shut(Side side) const { return is_shut(seen_[side]); }
    double turned() const { return turned_; }  // so far his head goes after his eyes, in degrees, above 0 to his left,
    double tilted() const { return tilted_; }  // and so far it leans to that side.
    // As the parts of his file are named
    static const char* name_of(Eye eye);
    static const char* name_of(Mouth mouth);

private:
    // What goes through his head while nothing happens
    enum Mood : int8_t { kCalm, kGlances, kSmiles, kWinks, kDoubts, kYawns };
    static bool is_shut(Eye eye) { return eye == kShut || eye == kGlad || eye == kHurt; }
    static bool blinks(Eye eye) { return !is_shut(eye) && eye != kFirm && eye != kWide && eye != kTiny; }
    static Look both(Eye eye, Mouth mouth) { return {eye, eye, mouth}; }
    Look mixed(Eye one, Eye other, Mouth mouth) const { return side_ > 0 ? Look{one, other, mouth} : Look{other, one, mouth}; }
    void feel(const HeroMoment& moment, double aside, int passed, const HeroMotion* motion);
    void die(const HeroMoment& moment, int passed);
    void go_round();
    void look_at(const HeroMoment& moment, double way, int passed);
    void think(int passed);
    Look thought() const;
    void blink(int passed);
    int between(int least, int most);  // by chance

    HeroMoment last_;
    Look look_;                         // as he feels,
    Eye seen_[kSides] = {kOpen, kOpen}; // and with the blinking
    int since_ = 0;                     // steps since he began what he does,
    double from_x_ = 0, from_y_ = 0;    // where that was,
    double speed_ = 0;                  // and how far he goes in one
    int after_ = 0;                     // So long he still shows what he felt,
    Look then_;                         // and then this,
    int lasts_ = 0;                     // for so long.
    bool is_giddy_ = false;
    int waits_ = 0, blinks_ = -1;       // until he blinks, and how long he has done so
    bool again_ = false;                // twice, one after the other
    Mood mood_ = kCalm;
    int side_ = 1;                      // the eye that begins, or does it alone: his left above 0
    int thinks_ = 0, holds_ = 0;        // since when, and for how long still
    Eye at_ = kOpen;                    // to what matters near him,
    int stays_ = 0;                     // and so long at least he looks there.
    int halfway_[kSides] = {0, 0};      // Lids go down and up by a picture of their own.
    double wants_turn_ = 0, wants_tilt_ = 0, turned_ = 0, tilted_ = 0;
    uint32_t chance_ = 1;
    bool has_begun_ = false;
};

}  // namespace beyond
