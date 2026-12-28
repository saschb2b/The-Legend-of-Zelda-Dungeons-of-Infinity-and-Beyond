// Small lights that have to be seen where the game has no light at all: a pane with somebody behind it, a lantern before a door, a crystal that shines. They are no
// lamps of the picture, which has only a few. What stands around them has their light in its own colours, and all of that is worked out once, when it is built: each of
// its faces comes a second time as soft light (gleams.h), so one sees the boards by it and not a pale spot on them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/paint_box.h"
#include "view/vector.h"

namespace beyond {

class OwnLight {
public:
    struct Source {
        Vector at;                      // in the room
        double reach = 1, strong = 0;  // so far from there nothing of it is left, and how strong it is beside it, from 0 to 1
    };
    // In a dark room nothing else shows what stands there. In any other the light of the room does so, too.
    explicit OwnLight(bool is_dark, bool fine = true) : is_dark_(is_dark), is_fine_(fine) {}

    void add(const Source& source) { sources_.push_back(source); }
    // The corners from this one to that one belong to what lies in the joints between boards or stones. That is dark, and stays so.
    void spare(size_t from, size_t to) { joints_.push_back({from, to}); }
    bool has_any() const { return !sources_.empty(); }
    double at(const Vector& place, const Vector& facing) const;
    // Lays it on all faces since `first`, each right after itself, so that whatever stands before them hides both. Where it changes much it lies there in several
    // pieces, or a pool of light would be as wide as the boards that it falls on. Glass has none: one looks through it.
    void lay(std::vector<Corner>& to, size_t first) const;
    // The same for whoever knows it otherwise: how much of it a place has that faces some way
    using Known = std::function<double(const Vector& place, const Vector& facing)>;
    void lay(std::vector<Corner>& to, size_t first, const Known& known) const;

    // What shines itself, as much where other light is as in the dark. So strong is it in each of its corners, which follow each other like those of a line of
    // text, two above and two below.
    void shine(std::vector<Corner>& to, const Vector (&places)[4], PaintBox::Colour colour, const double (&strong)[4]) const;
    // Soft light in one colour, brightest in its middle, as far as `aside` and `up` reach from there
    void glow(std::vector<Corner>& to, const Vector& middle, const Vector& aside, const Vector& up, PaintBox::Colour colour, double strong) const;

private:
    uint32_t light_of(double strong, double across, double down, bool lies) const;
    bool is_near(const Corner* face) const;  // to one of its lights
    void lay_on(std::vector<Corner>& to, const Corner* face, const Known& known) const;

    const bool is_dark_, is_fine_;
    std::vector<Source> sources_;
    std::vector<std::pair<size_t, size_t>> joints_;
};

}  // namespace beyond
