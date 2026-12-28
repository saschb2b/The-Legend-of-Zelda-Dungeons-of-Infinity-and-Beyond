// A film between two rooms of the game, as the flight from the main menu to the first step of a new adventure. A script begins it, and from
// then on its three functions run beside the events of the game:
//
//   step()    before every step. It answers what the game does meanwhile, see Game: 0 for the first one, and so on
//   before()  before every picture, while nothing is being drawn yet
//   over()    after that, onto the window, in its pixels
//
// While the game stands still it notices nothing of that: it does not take the step, so its dice and everything that it counts wait, too.
// This changes nothing in the world except through the scripts.
#pragma once

#include "draw/drawing.h"
#include "script/scripts.h"
#include "script/value.h"

namespace beyond {

class World;

class Passage {
public:
    // Under an unseen one no drawing event runs. One that stands still is only drawn again and again if the film says so.
    enum Game { kGoesOn, kGoesOnUnseen, kStandsStill, kStandsSeen };

    Passage(World& world, Scripts& scripts, Drawing& drawing) : world_(world), scripts_(scripts), drawing_(drawing) {}

    void begin(Value step, Value before, Value over);
    void end();
    bool is_on() const { return is_on_; }

    // For the program, in every step and for every picture. All of them do nothing without a passage.
    void step();
    Game game() const { return game_; }
    bool takes_steps() const { return game_ <= kGoesOnUnseen; }
    bool is_drawn() const { return game_ == kGoesOn || game_ == kStandsSeen; }
    int stood() const { return stood_; }  // so many steps the game has stood still, in all passages together
    void before();
    void over(int width, int height);
    // Lets one script draw onto the window in the same way, whether there is a passage or not.
    void cover(const Value& script, int width, int height);
    // Lets one script answer yes or no.
    bool ask(const Value& script);

private:
    friend struct WholeState;
    Value run(const Value& script);

    World& world_;
    Scripts& scripts_;
    Drawing& drawing_;
    Value step_, before_, over_;
    bool is_on_ = false;
    Game game_ = kGoesOn;
    int stood_ = 0;
};

}  // namespace beyond
