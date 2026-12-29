// What lies in the cells of a canvas. Things have their pictures drawn there one after the other, and most of them show the same as in the
// picture before, at the same place. Those stay, and only the others are drawn again.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

class KeptCells {
public:
    void forget() {  // when nothing is on the canvas any more
        cells_.clear();
        last_.clear();
    }
    // A new picture begins, whose cells never lie over each other. So a cell that is the same as before has not been drawn on.
    void begin() {
        std::swap(cells_, last_);
        cells_.clear();
    }
    // The next of its cells. Whether this picture lies there already. 0 is one of which nobody knows whether it changes (Graphics::picture_of).
    bool keep(const Area& place, uint64_t picture) {
        const size_t number = cells_.size();
        cells_.push_back({place, picture});
        const auto is_it = [&](const Cell& cell) {
            return cell.place.x == place.x && cell.place.y == place.y && cell.place.width == place.width && cell.place.height == place.height;
        };
        // Mostly they come in the same order.
        const auto last = last_.begin() + static_cast<std::ptrdiff_t>(std::min(number, last_.size()));
        const auto found = last != last_.end() && is_it(*last) ? last : std::find_if(last_.begin(), last_.end(), is_it);
        return picture != 0 && found != last_.end() && found->picture == picture;
    }
    // What picture was noted for this cell in the present frame, or 0 if unknown.
    uint64_t picture_at(const Area& place) const {
        for (const Cell& cell : cells_) {
            if (cell.place.x == place.x && cell.place.y == place.y && cell.place.width == place.width && cell.place.height == place.height) return cell.picture;
        }
        return 0;
    }

private:
    struct Cell {
        Area place;
        uint64_t picture;
    };
    std::vector<Cell> cells_, last_;
};

// Empties the place of a cell for another picture, and the gaps on all of its sides: below a shorter neighbour lies what was there before. The view is
// another one afterwards.
inline void empty_cell(Graphics& graphics, const Area& cell, int gap) {
    const int left = std::max(cell.x - gap, 0), top = std::max(cell.y - gap, 0);
    const int width = cell.x + cell.width + gap - left, height = cell.y + cell.height + gap - top;
    graphics.set_view(0, 0, static_cast<float>(width), static_cast<float>(height), {left, top, width, height});
    graphics.clear(0);
}

}  // namespace beyond
