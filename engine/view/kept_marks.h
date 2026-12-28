// What lies on one floor of a room because something has happened there: how much there is of each mark, how frost melts, how pieces slide, and what has to go
// when there is too much. And which parts of the picture of that floor show something else by now. remembered.h has one of these for every floor of a room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <functional>
#include <vector>

#include "view/ground_marks.h"
#include "view/quality.h"

namespace beyond {

class KeptMarks {
public:
    // So many of a kind can lie there. After that the oldest one goes: who fights long in a hall sees that there was a fight, and it is still that hall.
    static int most_of(GroundMark::Kind kind, Quality quality);

    // `now` counts the steps of the game, and places count from the corner of the room.
    void add(const GroundMark& mark, Quality quality, int now);
    void burn(const GroundMark& mark, float much, Quality quality, int now);  // The longer it burns the blacker is its place.
    void blow(float x, float y, float much);  // Pieces fly away from a blast,
    void push(float x, float y);              // and feet move aside what lies in their way.

    // One step of what melts, slides or goes. `is_free` says where a piece can lie. While nobody knows that they wait.
    using IsFree = std::function<bool(float x, float y)>;
    void step(int now, const IsFree& is_free);
    void look_over();                         // After some of them: what looks clearly different than in the picture has to be painted once more.

    bool is_empty() const { return kept_.empty(); }
    int count() const { return static_cast<int>(kept_.size()); }
    bool is_busy() const { return is_busy_; }  // Something melts, slides, goes or is new. Otherwise no step costs anything.

    // The parts of the picture that are to be painted once more, and the marks that belong into one, in the order in which they lie there
    bool is_stale() const { return !stale_.empty(); }
    GroundArea take_stale();
    void find(const GroundArea& area, std::vector<GroundMark>& marks) const;
    void forget_stale() { stale_.clear(); }   // There is no picture,
    void lay_again();                         // or it is a new one and nothing lies in it yet.

    // The soot that lies there, and the part in which it has changed since somebody asked
    template <typename Act> void each_soot(Act act) const {
        for (const Kept& kept : kept_) {
            if (kept.laid.kind == GroundMark::kSoot && !kept.is_new) act(kept.laid);
        }
    }
    bool has_other_soot() const { return soot_.any(); }
    GroundArea take_soot();

private:
    struct Kept {
        GroundMark mark;                      // as it is,
        GroundMark laid;                      // and as it lies in the picture, or will in a moment
        float full = 1;                       // how much of it there is as long as it does not go
        float across = 0, down = 0;           // how far a piece slides in the next step
        int since = 0;                        // the step in which it came, or came once more
        float goes = 0;                       // how much of it has gone, up to 1
        bool is_new = true, leaves = false;   // One that leaves goes away slowly.
    };
    void make_place(GroundMark::Kind kind, Quality quality);
    static void slide(Kept& piece, const IsFree& is_free);
    void spoil(const GroundArea& area);

    std::vector<Kept> kept_;
    std::vector<GroundArea> stale_;
    GroundArea soot_;
    bool is_busy_ = false;
    int together_ = 1, waited_ = 0;           // So many steps in dust come into the picture at once, and so many pictures the first of them has waited.
};

}  // namespace beyond
