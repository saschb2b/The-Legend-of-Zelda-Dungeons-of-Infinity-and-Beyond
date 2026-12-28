// Which stone every texel of a floor belongs to, or is nearest to, and how far inside of its edge it lies. ground_painter.h asks for some rows at a
// time.
#pragma once

#include <cstddef>
#include <vector>

#include "view/grit.h"
#include "view/ground.h"
#include "view/ground_slabs.h"

namespace beyond {

class GroundEdges {
public:
    static constexpr int kBand = 8;  // rows of pixels

    GroundEdges(const GroundPlan& ground, const Grit& grit, int fine, std::vector<Slab> slabs);  // The first two have to stay.
    // For rows of texels that lie in one band of so many rows of pixels. Those before are forgotten.
    void find(int top, int bottom);
    float edge(int x, int y) const { return edges_[place_of(x, y)]; }   // below 0 outside
    // The same for one place and one stone alone, in pixels, without the unevenness of its edge and with it.
    static float inside_of(const Slab& slab, float x, float y);
    static float edge_of(const Slab& slab, const Grit& grit, int fine, float x, float y);
    const Slab* slab(int x, int y) const {                              // none: nullptr
        const int owner = owners_[place_of(x, y)];
        return owner < 0 ? nullptr : &slabs_[static_cast<size_t>(owner)];
    }

private:
    void find(int number, int top, int bottom);
    size_t place_of(int x, int y) const { return static_cast<size_t>((y - first_) * texels_ + x); }

    const GroundPlan& ground_;
    const Grit& grit_;
    const int fine_, texels_;                    // so many texels lie side by side in a pixel, and in a row
    const std::vector<Slab> slabs_;
    std::vector<std::vector<int>> near_rows_;    // of every band: which slabs lie there or right beside it
    int first_ = 0;                              // of the rows in hand
    std::vector<float> edges_, seconds_;         // how far inside of a stone each texel is, and of the next one,
    std::vector<int> owners_;                    // and of which
};

}  // namespace beyond
