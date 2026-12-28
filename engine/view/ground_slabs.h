// The stones and boards of a floor as bodies: the game's drawing says where each one lies, or a rule for floors that are laid in rows, and here
// it gets an outline of its own, a tilt and a tone.
//
// Stones that are laid close together share the space between them: the edge of each runs halfway to its neighbours. Others keep the outline
// of their drawing. All are the same body in the end: what lies inside of a few straight sides, with round corners.
#pragma once

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "view/ground.h"
#include "view/ground_boards.h"
#include "view/soft_noise.h"

namespace beyond {

struct Slab {
    static constexpr int kMost = 14;
    struct Side {
        float across, down, from;    // inside of it across * x + down * y + from is above 0, and says how far
        float at(float at_x, float at_y) const { return across * at_x + down * at_y + from; }
    };
    uint8_t ground = GroundStyle::kNothing;
    int count = 0;
    Side sides[kMost];
    float x = 0, y = 0;              // its middle, in pixels of the room
    float left = 0, top = 0, right = 0, bottom = 0;
    float wide = 1, tall = 1;        // half of it, about
    float broad = 1;                 // from 0 to 1: below that a stone is too small for a worn edge
    float falls_across = 1, falls_down = 1;  // how much of a dome is gone one pixel away from its middle, and four times that two pixels away
    float per_wide = 1, per_tall = 1;        // which part of a half one pixel is
    float round = 1;                 // the radius of its corners
    float lift = 0, tilt_across = 0, tilt_down = 0;  // how it lies,
    float sunk = 0;                  // and how much of that it has sunk since. Its neighbours cast their shade on it
    Paint colour, strip;             // its own, and that of the lighter ones of its kind in its light
    float worn = 0;                  // how much is left of what was carved into it, from 0 to 1
    int grit_x = 0, grit_y = 0;      // where its own uneven numbers begin
    Side ridge{0, 0, 0};             // a line from which it falls off to both sides
    bool is_dark = false;            // whether it is one of the darker ones of its kind
    bool is_cracked = false;         // whether a hairline runs in from its edge. It lies on `ridge`,
    float halves = 0;                // and so do both halves of one that has broken in two: so much lower than its ends it is there
    int piece = 0;                   // slabs with the same number are one stone
    Board board;                     // what one of wood has of its own
};

// Lays all of a floor, some at a time.
class SlabLayer {
public:
    explicit SlabLayer(const GroundPlan& ground);  // It has to stay.
    bool step(int most);                           // about so many of them. False if nothing was left to do
    std::vector<Slab> take() { return std::move(slabs_); }

private:
    using Stone = GroundPlan::Stone;
    void add(Stone stone);
    void lay_courses(uint8_t kind);
    void lay_scales(uint8_t kind);
    bool shows(uint8_t kind, float left, float top, float right, float bottom) const;
    // The number of a place on the whole floor (GroundPlan::left), if every pixel has so many of them
    int column_of(float x, int parts) const { return static_cast<int>(std::floor(x * static_cast<float>(parts))) + ground_.left * parts; }
    int row_of(float y, int parts) const { return static_cast<int>(std::floor(y * static_cast<float>(parts))) + ground_.top * parts; }
    std::vector<int>& cell(float x, float y);
    uint32_t drawn_at(const Stone& stone) const;
    float open_at(float x, float y) const;
    int delivery_at(float x, float y, float wide) const;
    float wave_at(float x, float y) const;
    Slab make(Stone stone);
    bool is_dark(const Stone& stone) const;
    void share(const Stone& stone, const GroundStyle::Laying& laying, float gap);
    void keep(const Stone& stone, float gap);

    const GroundPlan& ground_;
    std::vector<Stone> stones_;                    // where each one lies,
    std::vector<std::vector<int>> cells_;          // and those in each part of the floor
    int columns_ = 0;                              // of these parts
    uint32_t lightest_[GroundStyle::kKinds] = {};  // of every kind: how its lighter ones are drawn
    NoiseField patches_;                           // where more of them are missing than elsewhere,
    NoiseField waves_;                             // and how high the earth below them is
    std::vector<Slab::Side> sides_;                // of the stone in hand
    std::vector<Slab> slabs_;
};

std::vector<Slab> lay_slabs(const GroundPlan& ground);  // all at once

}  // namespace beyond
