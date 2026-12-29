// The game at the pool table of the pub (6:19) as its scripts have it (NovaPool.gml), for whoever shows that from near: where the balls lie and how far each has rolled, where the cue points,
// and who holds one. The scripts say nothing of a ball that turns, so here each of them rolls as far as it goes.
//
// As long as somebody plays the table has another body, without the rack, the ball and the cue that the author has put there (arcade_pub.h). All of this is only to be looked at.
#pragma once

#include <vector>

#include "view/forms.h"
#include "view/turn.h"
#include "view/vector.h"

namespace beyond {

class World;
struct Game;
struct Instance;
struct Stand;

class PoolGame {
public:
    static constexpr double kHalf = 1.05, kWide = 19, kLong = 29;         // of a ball, and the cloth between the cushions, in pixels of the game as in the scripts
    static constexpr double kAcross = 4.5, kDown = 8.3, kCloth = 9.6, kRail = 11;  // where that begins, from the corner of the flat picture, and how high it and the wood around it are
    static constexpr double kCue = 30;                                     // how long one is

    // What becomes of a ball, in the scripts' numbers. One that has come out again lies on the wood before whoever has sunk it.
    enum Is : int { kRests, kDrops, kFalls, kOnRail, kCarried, kHeld, kGone };
    struct Ball {
        Is is = kGone;
        int looks = 0;               // 0 is the white one, 1 the golden one, and from 2 on those of the four places
        bool is_wanted = false;      // whoever has the cue should hit it
        Vector at;                   // its middle, from the corner of the cloth and over that
        Turn turn;
        double size = 1;             // it grows out of the wood
    };
    struct Player {
        int hero = 0;                // the game's number of him
        int place = 0, looks = 0;    // which one he is, and the colours of his balls
        double aims = 0;             // 0: he holds his cue upright beside him, 1: it lies at the ball
        double lifts = 0;            // so high over the floor, when he knocks with it
        double there = 1;            // how much one sees of it, when he comes and when he goes
    };
    // All that changes from step to step, on the cloth as well
    struct Moment {
        std::vector<Ball> balls;
        std::vector<Player> players;
        double ball_x = 0, ball_y = 0;  // the middle of what the cue points at,
        double way_x = 0, way_y = -1;   // which way it does,
        double tip = 2;                 // and how far before that it ends
        double line_x = 0, line_y = 0;  // up to there the white one rolls freely
        double marks = 0;               // how much one sees of that, and of the light below what he should hit
        double rack = -1;               // how far the balls are in their rack, from 0 to 1. Below 0: it is gone
        int looks = 2;                  // the colours of whoever has the cue
        int winner = 0;                 // the game's number of him, who holds the golden one up
        double cheers = 0;              // steps since he has won
        double lies = 0;                // 1: the rack, the white ball and a cue lie as the author has put them there, 0: they are in use
        bool is_over = false;           // the last one goes
        double strokes = 0, best = 0;   // of whoever plays alone, and those of the best round. The last one of them is being written
    };

    explicit PoolGame(const Game& game);

    // After what the game has drawn, so many steps after the last picture. While somebody plays, the table among these gets its other body.
    void follow(World& world, int steps, std::vector<Stand>& stands);
    void look_back(float early);     // for a picture so much of a step before this one, and with 0 for this one again
    bool is_there() const { return is_there_; }
    int table() const { return table_; }             // the game's number of it. 0: it is in another room
    const Moment& moment() const { return shown_; }
    Vector corner() const { return corner_; }        // of the cloth, in the room
    // Where the cue lies when it points at the ball, from its tip to its end: low over the cushion, and steeper if the ball lies close to that
    struct Line {
        Vector from, to;
    };
    static Line cue(const Moment& moment);
    static Turn first_turn(int ball);                // so that one sees at once whose it is

private:
    Moment read(Instance& pool, double xmas) const;
    static void roll(const Moment& from, Moment& to);

    const int pool_, table_object_;
    Form played_;
    bool is_there_ = false;
    int table_ = 0;
    Vector corner_;
    double marks_ = 0, strokes_ = 0, best_ = 0, lies_ = 0;
    Moment now_, before_, shown_;
};

}  // namespace beyond
