// The game draws every machine in the back of the pub twice, each over itself, and some goods on tables as well. Light and shade of both pictures lie on the floor there and
// belong to how it looks. But a second body at the same place shows nothing new, and in that room all of them cost a small graphics chip as much as half of the bar.
#pragma once

#include <vector>

#include "view/things.h"

namespace beyond {

// The same body of the same thing at the same place. The box and the lid of a chest are two.
inline bool is_same_body(const Stand& one, const Stand& other) {
    return one.form && other.form && one.instance == other.instance && one.form->shape == other.form->shape && one.shows == other.shows && one.left == other.left && one.top == other.top;
}

// Whether the body of `stand` is drawn already. It is one of `stands`, which are in the order in which they are drawn.
inline bool is_drawn_again(const std::vector<Stand>& stands, const Stand& stand) {
    for (const Stand& other : stands) {
        if (&other == &stand) return false;
        if (is_same_body(other, stand)) return true;
    }
    return false;
}

}  // namespace beyond
