// Why the farmer of the village sleeps on his floor (6:21): a cucco has his bed. She sits in a nest of straw between his pillow and his sheepskin, asleep, and
// breathes. When somebody comes close she holds still and opens an eye, and when he has gone she shuts it again. That is all of it. She cannot be lifted or struck,
// and nobody has to do anything with her.
//
// The game knows nothing of her. She is one of its own pictures of a cucco, without the feet, so she looks like those that run about outside.
#pragma once

#include <vector>

#include "view/modeller.h"

namespace beyond {

class Drawing;
class PropBuilder;
class RoomModels;
class Things;
struct Game;
struct Instance;
struct Props;
struct Stand;

// How she sleeps, without anything else, so it can be tested by itself
class Doze {
public:
    static constexpr double kClose = 48, kGone = 60;  // pixels to him
    static constexpr int kToWake = 8, kToSleep = 70;  // so long he has to be there, or gone, in steps
    static constexpr int kBreath = 150, kIn = 84;     // for one of them, and as long she is full of air
    static constexpr int kWink = 170, kShut = 7;      // so often she winks, and so long

    void step(double far, int steps);
    bool is_awake() const { return is_awake_; }
    bool has_eye_open() const { return is_awake_ && winks_ >= kShut; }
    bool is_high() const { return is_awake_ || breathes_ < kIn; }  // She breathes in whole pixels, as all of them move.

private:
    bool is_awake_ = false;
    int waits_ = 0, breathes_ = 0, winks_ = 0;
};

class Hen {
public:
    explicit Hen(const Game& game);
    // After what the game has drawn, so many steps after the last picture: adds her to that, if her room is there.
    void sit(Drawing& drawing, const RoomModels& rooms, const Things& things, const Instance* link, int steps, std::vector<Stand>& to);
    // Her picture without its feet, with its upper left corner there
    static void draw(Drawing& drawing, int sprite, const Doze& doze, double left, double top);

private:
    const int object_, sprite_;
    Doze doze_;
};

// Her nest around 0, 0. What is behind her comes before her, and what is before her after her.
void add_nest_behind(Modeller& to);
void add_nest_before(Modeller& to);
// After all pieces: on that bed, and nowhere else
void lay_nest(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
