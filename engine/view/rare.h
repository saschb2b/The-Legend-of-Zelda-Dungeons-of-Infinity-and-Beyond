// When something comes by itself, and rarely: lightning far away over the castle, or whatever else lives on a floor.
//
// Most rooms are left within ten seconds, so what came only now and then would be met by hardly anybody. On every floor it comes for the first time about three
// seconds after the player has come into a room where it shows best, and after that it takes its time. It is no clock that one could count along with, and whoever asks
// says where it must not come at all: in a room that is dark, or while somebody fights there. If it is on its way when that begins, it fades and is over.
//
// The game knows nothing of it, and its dice are others. Plain numbers, so it can be tested by itself.
#pragma once

namespace beyond {

class Rare {
public:
    struct Kind {
        int lasts;        // so many steps. From where it begins to where it comes again there are
        int apart, more;  // at least so many, and up to so many more
        int visits = 0;   // If set, only once a visit and only on this many visits on the floor.
    };
    enum Place { kNowhere, kAnywhere, kBest };  // It must not come there, it may, or that is the room it is made for.

    // Before a picture, so many steps after the last one: in which room the player is, and what that is for it.
    void update(const Kind& kind, int floor, int room, Place place, int passed = 1);
    void end() { age_ = -1, shown_ = 0; }  // for whoever knows only on the way how long it lasts
    int age() const { return age_; }      // so many steps ago it has begun, or -1 while there is none
    float shown() const { return shown_; }  // how much of it is there: 1, less while it fades, and 0 while there is none
    int since() const { return times_ > 0 ? since_ : -1; }  // the last one has begun, or -1 if there was none on this floor
    int times() const { return times_; }  // So often it has come on this floor. Whoever wants every one to be another throws the dice with it (chance.h).
    int where() const { return where_; }  // the room where he was when it began

private:
    int floor_ = -1, room_ = -1, where_ = -1;
    int here_ = 0;             // so many steps he has been in that room,
    int since_ = 0, next_ = 0;  // and so many since the last one has begun, which have to be this many until it comes again
    int age_ = -1, times_ = 0;
    float shown_ = 0;
    bool met_here_ = false;  // during this visit
    bool met_ = false;         // where it shows best
};

}  // namespace beyond
