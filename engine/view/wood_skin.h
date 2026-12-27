// Finds the skin of a form (wood_form.h) as a net of small quads of about the same size, all around it and without a gap: a grid of cells lies over it,
// each cell that the skin goes through has one spot on it, and whatever edge of the grid it crosses gets a quad between the four cells around that.
// It goes from cell to cell along the skin, in small steps, and never looks where there is none.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/vector.h"
#include "view/wood_form.h"

namespace beyond {

class WoodSkin {
public:
    struct Box {
        Vector low, high;
    };
    // `eye` is the way to the camera. What faces away from it by more than `behind` is left out, as nobody sees it.
    WoodSkin(const WoodForm& form, const Box& box, double cell, const Vector& eye, double behind);

    // Finds a few more spots. False when all are there.
    bool step();

    struct Spot {
        Vector at, normal;
        size_t strand = 0;      // which one it is of
        bool is_seen = false;   // Of others only the place is right.
    };
    struct Quad {
        uint32_t spots[4] = {};
    };
    const std::vector<Spot>& spots() const { return spots_; }
    double cell() const { return cell_; }  // how wide a cell is, and so about each quad
    std::vector<Quad> quads() const;

private:
    struct Cell {
        int x = 0, y = 0, z = 0;
    };
    size_t number(int x, int y, int z) const { return static_cast<size_t>((z * down_ + y) * across_ + x); }
    float value(int x, int y, int z);
    void begin(const Vector& at);
    void visit(const Cell& cell);

    const WoodForm& form_;
    const Vector low_, eye_;
    const double cell_, behind_;
    int across_ = 0, down_ = 0, up_ = 0;  // the corners of the grid
    std::vector<float> values_;           // how far each of them is from the skin
    std::vector<int32_t> found_;          // the spot of each cell, or one of these:
    static constexpr int32_t kUnknown = -1, kWaits = -2, kNone = -3;
    std::vector<Cell> waiting_, cells_;   // the second one says where each spot is
    std::vector<Spot> spots_;
    size_t strand_ = 0;
};

}  // namespace beyond
