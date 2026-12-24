#include "draw/sheets.h"

#include <algorithm>

namespace beyond {

Sheets::Place Sheets::add(int width, int height) {
    width += 2;
    height += 2;
    const auto has_room = [&](const Row& one) { return one.used + width <= side_ && height <= one.height; };
    auto row = std::find_if(rows_.begin(), rows_.end(), has_room);
    if (row == rows_.end()) {
        int y = rows_.empty() ? side_ : rows_.back().y + rows_.back().height;
        if (y + height > side_) {
            y = 0;
            count_++;
        }
        rows_.push_back({count_ - 1, y, height, 0});
        row = rows_.end() - 1;
    }
    const Place place{row->sheet, row->used + 1, row->y + 1};
    row->used += width;
    return place;
}

}  // namespace beyond
