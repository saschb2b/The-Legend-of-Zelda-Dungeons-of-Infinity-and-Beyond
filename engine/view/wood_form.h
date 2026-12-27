// The form of old wood: strands that wind, swell and fold, and that grow into each other like roots into a trunk.
//
// A strand is a line through space with a thickness at every place, and wood that is not round but has ridges along it. How far a point is from the skin
// of all of them says everything else: where that skin is, which way it faces, which strand it belongs to and how much light gets there. Two strands that
// meet flow into each other there.
//
// Plain data, so it can be tested by itself. All in pixels of the game, x to the east, y to the south, and the ground is at 0.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/vector.h"

namespace beyond {

class WoodForm {
public:
    // A place on the line of a strand.
    struct Bead {
        Vector at, up;               // `up` is what lies up there, across the strand.
        double thick = 1, way = 0;   // from the line to its skin, and how far along the strand it is
        double broad = 0, turned = 0;           // It is so much thicker up and down than on both sides, and diagonally.
        double ridged = 0, twisted = 0;         // and has three ridges that are so high
    };
    // Where it bends, the bark folds: a dent across it, mostly on one side.
    struct Fold {
        double way = 0, deep = 0;
        double up = 1, beside = 0;                  // on which side
        double slant_up = 0, slant_beside = 0;      // so much further along the wood it lies there, measured by its thickness
    };
    struct Strand {
        std::vector<Bead> beads;
        std::vector<Fold> folds;
        double soft = 1;  // how broadly it flows into the others
    };
    void add(Strand strand);

    size_t count() const { return strands_.size(); }
    const std::vector<Bead>& beads(size_t strand) const { return strands_[strand].like.beads; }

    // How far a point is from the skin of all of them, below 0 inside of the wood. `nearest` gets the number of the strand that is there.
    double far(const Vector& at, size_t* nearest = nullptr) const;
    // The same of one of them, without the places where it flows into others
    double far_from(size_t strand, const Vector& at) const { return far_from(strand, at, 1e9, 0); }
    Vector normal(const Vector& at) const;
    // How much light from everywhere gets to a place on the skin, from 0 to 1. The ground takes some as well.
    double open(const Vector& at, const Vector& normal) const;

    // Where on a strand a point of its skin lies
    struct Place {
        double line = 0;            // along its line. Over its round ends that goes on.
        double way = 0;             // along its skin on that side, which is longer than the line where it goes around the outside of a bend
        double turn = 0, out = 1;   // around it from its upper side, in radians, and how far from its line
        double up = 1, beside = 0;  // the same as a way
        double thick = 1, wide = 1; // the strand there, and what is left of that over its round ends
        Vector along;
    };
    Place place_on(size_t strand, const Vector& at) const;
    // The next fold there, or -1, how far that is, before it or behind it, and how deep on that side
    int next_fold(size_t strand, const Place& place) const;
    double fold_from(size_t strand, int fold, const Place& place) const;
    double fold_deep(size_t strand, int fold, const Place& place) const { return deep_of(strands_[strand].like.folds[static_cast<size_t>(fold)], place.up, place.beside); }

private:
    struct Ball {            // around something,
        Vector middle;
        double reach = 0;    // with this radius
    };
    struct Span {            // from one bead to the next
        Vector from, way, along;       // the last one is as long as 1,
        double each = 0;               // and this is 1 through the square of its length.
        double thick = 0, grows = 0;
        double longer_up = 0, longer_beside = 0;  // how much longer than its line the skin is up to there, on its upper side and beside it
    };
    struct Kept {
        Strand like;
        std::vector<Span> spans;
        std::vector<Ball> pieces;  // of kPiece spans, so that most of them are passed over
    };
    static constexpr size_t kPiece = 4;
    static Ball around(const Bead* beads, size_t count);
    struct Near {  // the place on the line of a strand that is next to a point
        size_t bead = 0;
        double part = 0, far = 1e9;
    };
    static bool find_near(const Kept& strand, const Vector& at, double most, Near& near, size_t first = 0);  // It looks at this piece first.
    double far_from(size_t strand, const Vector& at, double most, size_t first) const;
    static double deep_of(const Fold& fold, double up, double beside) { return fold.deep * (0.20 + 0.80 * std::max(up * fold.up + beside * fold.beside, 0.0)); }
    double uneven(const Vector& at) const;

    // Which strands can be of any weight in a small block of space, and which one is next to its middle. Whoever asks first about a block finds that out.
    static constexpr size_t kMost = 32;
    struct Block {
        uint32_t strands = 0;           // one bit for each
        uint8_t nearest = 0, piece = 0;
    };
    Block weigh(const Vector& at) const;
    mutable std::vector<Block> blocks_;

    std::vector<Kept> strands_;  // up to kMost
};

}  // namespace beyond
