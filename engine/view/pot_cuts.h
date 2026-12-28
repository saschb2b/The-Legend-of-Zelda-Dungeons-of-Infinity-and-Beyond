// A clay pot is cut into the pieces that it breaks into (pot_form.h). They come out of its wall, with the outside that they had in it, their raw inner side, and edges as
// thick as the wall. As long as nothing has moved they are the pot.
//
// One of them is its foot, four large ones come from its belly, five from its shoulder with a part of the lip each, and some small ones from between those. There are
// three ways to cut a pot, and each pot turns and bends them by numbers of its own.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <vector>

#include "view/pot_form.h"
#include "view/shards.h"

namespace beyond {

// Its pieces as they lie in it, from the middle of its foot. The coarse ones are fewer and have no chips among them.
std::vector<Shard> cut_pot(const PotForm& form, bool fine);
bool cut_next(const PotForm& form, bool fine, std::vector<Shard>& pieces);  // one more. False: all of them are there

// Pots that somebody might break soon are cut before that, one piece in a step. So it costs hardly anything in any step, however many break at once.
class PotCuts {
public:
    void open(bool fine);
    void clear() { cuts_.clear(); }
    void expect(const PotForm& form, double far) { expected_.push_back({&form, far}); }  // Such a one stands there in this step, so far from him.
    void go_on();
    std::vector<Shard> take(const PotForm& form);    // all of its pieces
    int ready() const { return static_cast<int>(std::count_if(cuts_.begin(), cuts_.end(), [](const Cut& cut) { return cut.is_done; })); }

    static constexpr int kMost = 12;                 // The nearest ones are kept.

private:
    struct Cut {
        PotForm form;
        bool is_done = false;
        std::vector<Shard> pieces;
    };
    struct Expected {
        const PotForm* form;
        double far;
    };
    Cut* find(const PotForm& form);

    bool fine_ = true;
    std::vector<Cut> cuts_;
    std::vector<Expected> expected_;                 // in this step
};

}  // namespace beyond
