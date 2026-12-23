// Ground that slopes, of rooms without a ceiling. The distance to the nearest open floor becomes height, so walls lean out from the floor
// to their top, and those in the south stay low.
#pragma once

#include <vector>

#include "view/cells.h"
#include "view/relief.h"

namespace beyond {

class Slopes {
public:
    Slopes(Relief& relief, const CellGrid& grid) : relief_(relief), grid_(grid), stride_(static_cast<size_t>(grid.width) + 1),
        shown_(grid.cells.size()) {}
    // The lower floor comes first. `only` says which tiles of it may be seen. Meadows have it too, but no slopes above.
    void add_lower(const std::vector<uint8_t>& only);
    void add_upper();

private:
    using Heights = std::vector<float>;
    // What the light needs to know at a point.
    struct Look {
        float x = 0, y = 0;                  // of the normal
        uint8_t open = 255;                  // how much of the sky it sees
        bool plain() const { return open == 255 && x == 0 && y == 0; }
    };
    using Looks = std::vector<Look>;

    size_t point(int column, int row) const { return static_cast<size_t>(row) * stride_ + static_cast<size_t>(column); }
    size_t points() const { return point(0, grid_.height + 1); }
    void set_corners(Heights& heights, int column, int row, float height) const;
    Heights raise(uint16_t solid) const;
    bool hides_something(int column, int row) const;
    void cut_away();
    Heights sink() const;

    float open_sky(const Heights& heights, int column, int row) const;
    Looks look(const Heights& heights) const;
    bool is_rail(int column, int row) const;
    float light_on_side(const Heights& heights, int column, int row) const;
    bool is_plain(const Heights& heights, const Looks& looks, int column, int row) const;
    void add_quad(const Heights& heights, const Looks& looks, int left, int right, int row);
    void add_pass(Relief::Pass pass, const Heights& heights, const Looks& looks);
    template <typename Test>
    void show(Test&& test) {
        for (int row = 0; row < grid_.height; row++) {
            for (int column = 0; column < grid_.width; column++) shown_[grid_.at(column, row)] = test(grid_.cell(column, row), column, row);
        }
    }

    Relief& relief_;
    const CellGrid& grid_;
    const size_t stride_;                    // points in a row
    std::vector<uint8_t> shown_;             // which tiles belong to the present pass
};

}  // namespace beyond
