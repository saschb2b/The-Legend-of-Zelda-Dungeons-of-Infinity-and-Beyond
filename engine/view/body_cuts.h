// The pieces of all that one lifts, throws and breaks, and that is no pot of clay (pot_cuts.h): the golden skull, the pumpkins and the globes of glass. They are cut before one
// breaks, one piece in a step, and then they are there for all of its kind.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "view/shards.h"
#include "view/shell_cuts.h"
#include "view/vector.h"

namespace beyond {

// What breaks
enum class Breaks : uint8_t { kClayPot, kSkull, kPumpkin, kGlobe };
// The place around which it turns in the air (SolidThings::corner_of), from the left end of its picture, the row of its foot and the floor
Vector turning_point(Breaks what, int which);
// The wall that it is cut out of, and how. Pumpkins have one each, and all others of a kind have the same.
Shell wall_of(Breaks what, int which);
ShellCut cut_of(Breaks what, int which, bool fine);

class BodyCuts {
public:
    static constexpr int kSkulls = 3, kPumpkins = 4, kGlobes = 4;  // ways to cut a skull, pumpkins with a face of their own, and globes (globe_of)
    static constexpr int count_of(Breaks what) { return what == Breaks::kPumpkin ? kPumpkins : what == Breaks::kGlobe ? kGlobes : kSkulls; }

    static constexpr int globe_of(bool is_tree, bool is_upright) { return (is_tree ? 1 : 0) + (is_upright ? 2 : 0); }  // What stands in it leans back for the eye from above.

    void open(bool fine);
    void clear();
    void expect(Breaks what, int which);    // One stands there in this step. Of a skull nobody knows yet how it breaks.
    bool go_on();                           // true if there was something to do
    // All pieces of it, as they lie in it from the place on the floor below its middle. The first one stays where it is.
    std::vector<Shard> take(Breaks what, int which);

private:
    struct Cut {
        std::vector<Shard> pieces;
        size_t next = 0;
        bool is_done = false, is_expected = false;
    };
    static constexpr int first_of(Breaks what) { return what == Breaks::kPumpkin ? kSkulls : what == Breaks::kGlobe ? kSkulls + kPumpkins : 0; }
    static constexpr int number_of(Breaks what, int which) { return first_of(what) + which % count_of(what); }
    void cut_next(int number);

    bool fine_ = true;
    Shell shell_;                           // of what is cut at the moment,
    int shell_of_ = -1;                     // the first one of its kind that has the same
    std::array<Cut, kSkulls + kPumpkins + kGlobes> cuts_;
};

}  // namespace beyond
