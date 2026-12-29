// How a hero of our own moves. The game knows its hero as drawings: what he does, which way he looks and which picture of that it is. From that comes the moment
// of the movement that ours is in, and between two of them he goes from one to the other. The rules stay the game's: where its picture shows the blade, his is.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "script/names.h"
#include "script/struct.h"
#include "view/hero_body.h"

namespace beyond {

class Party;

// What he has by now, as the game counts it: 0 is the first of its kind, and -1 means that he has none.
struct HeroGear {
    int sword = 0, shield = -1, tunic = 0, gloves = -1, lamp = 0;
    bool is_lit = false;  // His lamp burns.
    int place = 0;        // Who of several he is, from 1. Then something that he wears has the colour of his place (NovaPartyLook.gml). 0: he plays alone.
};

// What the game shows of its hero in a step
struct HeroMoment {
    // Its drawings, as it names them
    enum Act : int8_t {
        kNone = -1, kStand, kWalk, kSword, kSwordSpin, kSwordPoke, kStandCharged, kWalkCharged, kPush, kCarrying, kPickUp, kThrowing, kBoomerang, kBow, kHookshot, kRod, kPowder,
        kHurt, kDead, kFalling, kShock, kStar, kHoldingItem, kHoldingItem2, kDescendingTop1, kDescendingTop2, kDescendingBottom1, kDescendingBottom2, kActs
    } act = kNone;
    enum Way : int8_t { kUp = 1, kDown, kLeft, kRight } way = kDown;  // in __Header.gml
    float picture = 0;    // image_index
    int pictures = 1;
    double x = 0, y = 0;  // in the room
    HeroGear gear;
    bool is_hidden = false;  // under the cape
    bool sits = false;       // on the cucco of the arcade, whose wing is before his legs
    bool is_weak = false;    // The game warns him that he has hardly a heart left.
    bool dies = false;       // He has none, turns round and round, and then he falls.
    bool listens = false;    // Somebody talks.
    // Where he looks if that is between two ways: 0 to the south and 90 to the east
    static constexpr double kAsWay = 1000;
    double turned = kAsWay;
    double ahead() const;    // the same, whatever says it
    // What matters most to him around here, and in which way it is
    struct Sight {
        enum Kind : int8_t { kNothing, kDanger, kFind } kind = kNothing;
        double way = 0;
    } sight;
};

// He goes down a stair or comes up, and the doorway in the wall cuts him off. So far has he gone by then in the game's flat picture of it, from the place where the game has
// him. An eye behind him only sees him sink into the floor.
struct InDoorway {
    bool is_seen = true;
    int across = 0, down = 0;
    double turned = 0;
    Area window;  // the doorway, from that place
    static bool is_one(HeroMoment::Act act) { return act >= HeroMoment::kDescendingTop1 && act <= HeroMoment::kDescendingBottom2; }
    static InDoorway of(const HeroMoment& moment, bool from_behind);
};

// Which of the game's sprites shows what. The game makes them of a sheet while it runs, so they have no names of their own.
class HeroSprites {
public:
    explicit HeroSprites(Names& names);
    // False if this is none of them. Then `moment` stays as it is.
    bool find(Struct& globals, int sprite, HeroMoment& moment);
    HeroGear gear(Struct& globals, const Party& party) const;

private:
    struct One {
        Name name;
        HeroMoment::Act act;
        HeroMoment::Way way;
        bool has_way;
        int sprite;
    };
    const One* one_of(int sprite) const;
    std::vector<One> all_;
    Name inventory_, items_, index_, amount_;
};

class HeroMotion {
public:
    void begin(const HeroBody& body);
    // So many steps after the last one. 0: the same picture once more
    void step(const HeroBody& body, const HeroMoment& moment, int passed);
    const HeroPose& pose() const { return shown_; }
    static bool has_way(HeroMoment::Act act);  // or the game has one drawing of him for all of them, and that looks at us
    static const char* name_of(HeroMoment::Act act);  // of the movement that it needs in a hero's file
    double turned() const { return turned_; }  // where he looks, in degrees: 0 to the south and 90 to the east
    double looks() const { return looks_; }    // how far he may turn his face to who plays now
    double holds() const { return holds_; }    // 1 while his hands are at his hat
    double going() const { return going_; }    // 1 while he goes somewhere, 0 when he stands
    double leads() const { return leads_; }    // So far his head is ahead of the rest of him when he turns, in degrees, above 0 to his left.
    const HeroBody::Movement* now() const { return now_; }
    const HeroBody::Movement::Shown* shows() const { return now_ ? now_->face(static_cast<float>(part_)) : nullptr; }  // on his face, if what he does says so
    bool gasps() const;                        // He is out of breath, and his mouth is open for it.

private:
    const HeroBody::Movement* next_of(const HeroBody& body, const HeroMoment& moment, int passed);
    const HeroBody::Movement* habit_of(const HeroMoment& moment, bool rests, int passed);
    void lean(double x, double y, bool can, int passed);
    void breathe(const HeroMoment& moment, bool begins, int passed);
    int by_chance(int least, int most);
    double step_like(const HeroBody& body, const HeroBody::Movement& walk);
    void leave(double quick, double loose, bool holds_blade);
    void settle(int passed);
    void sway();
    void wear(const HeroBody& body, const HeroMoment& moment, int passed);

    const HeroBody::Movement* now_ = nullptr;
    const HeroBody::Movement* once_ = nullptr;  // This comes between two that the game knows, as long as nothing else happens.
    bool has_blade_ = false;             // in his hand
    HeroMoment last_;
    HeroPose pose_, here_, shown_;       // as he moves, as the movement has him, and as he is with what he wears
    // Between two movements nothing of him jumps: what is between where a bone was and where it has to be dies away, with the speed that the bone had. What hangs on others takes longer, swings on and settles.
    struct Apart {
        float turn[3], speed[3], at[3], size;  // the turn as its axis times its angle
        double steps;                          // that it takes
        bool swings;
    };
    struct Trails {
        float late = 0, swings = 0;  // how much longer than the body, and how far it may swing on
    };
    HeroPose before_;                    // as he was a picture earlier,
    double gap_ = 1;                     // so many steps
    std::vector<Apart> apart_;
    std::vector<Trails> trails_;
    double since_ = 0, longest_ = 0;     // the last change, and when all of it is over
    // Whatever hangs on him stays behind when he turns round: how far, in degrees, and how fast that changes
    struct Behind {
        double far = 0, speed = 0, each_ = 0;
        void go(double turned, double stiff, double damped, int passed);
    };
    struct Hangs {
        int bone;
        float axis[3];  // for each degree
        bool is_arm, is_light;
    };
    std::vector<Hangs> hangs_;
    Behind near_, light_;
    double free_ = 0;                    // his arm has nothing to do
    double part_ = 0, turned_ = 0, looks_ = 0, holds_ = 0, going_ = 0;
    // The arm that carries his shield, from its shoulder to the shield. While he has none it moves like the rest of him.
    static constexpr int kArm = 9;
    int arm_[kArm] = {-1, -1, -1, -1, -1, -1, -1, -1, -1}, knife_ = -1, flame_ = -1;
    static constexpr int kBladeArm = 8;  // and the one that strikes
    int blade_arm_[kBladeArm] = {-1, -1, -1, -1, -1, -1, -1, -1};
    HeroPose guard_;                     // how it is held,
    double guards_ = 0, strikes_ = 0;    // and how far he is in that, and with his blade in his hand
    double time_ = 0;                    // in steps
    // What he does when nobody gives him anything to do, one now and then (habit_… in his file)
    std::vector<const HeroBody::Movement*> habits_;
    int habit_ = -1, rests_ = 0, waits_ = 0;  // the last one, how long he has had time, and how long he waits for the next one
    int fears_ = 0;                      // So long he still minds a danger that was near him.
    uint32_t chance_ = 1;
    // He leans to where he gets faster, so into a curve, and back when he stops: how he goes now, what his body is used to, and how far he leans, all of it to the east and south
    struct Flat {
        double x = 0, y = 0;
    } goes_, used_, leans_, swings_;
    double can_lean_ = 0, leads_ = 0;
    double tired_ = 0, breath_ = 0, pants_ = 0;  // from 0 to 1, where in a breath he is, and how much of it one sees
    int root_ = -1, chest_ = -1, head_ = -1, collars_[2] = {-1, -1};
    bool has_begun_ = false;
};

}  // namespace beyond
