#include "draw/sheets.h"

#include <algorithm>
#include <cstring>

namespace beyond {

Sheets::Place Sheets::add(const Pixels& picture) {
    const int width = picture.width + 2, height = picture.height + 2;
    const auto has_room = [&](const Row& one) { return one.used + width <= side_ && height <= one.height; };
    auto row = std::find_if(rows_.begin(), rows_.end(), has_room);
    if (row == rows_.end()) {
        int y = rows_.empty() ? side_ : rows_.back().y + rows_.back().height;
        if (y + height > side_) {
            y = 0;
            sheets_.push_back({side_, side_, std::vector<uint8_t>(static_cast<size_t>(side_) * static_cast<size_t>(side_) * 4)});
        }
        rows_.push_back({static_cast<int>(sheets_.size()) - 1, y, height, 0});
        row = rows_.end() - 1;
    }
    const Place place{row->sheet, row->used + 1, row->y + 1};
    row->used += width;

    // The outermost pixels are repeated around it. So a filter finds there what it would find beyond the edge of a texture.
    constexpr size_t kPixel = 4;
    const size_t size = static_cast<size_t>(picture.width) * kPixel;
    uint8_t* sheet = sheets_[static_cast<size_t>(place.sheet)].rgba.data();
    for (int line = -1; line <= picture.height; line++) {
        const uint8_t* from = picture.rgba.data() + static_cast<size_t>(std::clamp(line, 0, picture.height - 1)) * size;
        uint8_t* to = sheet + static_cast<size_t>((place.y + line) * side_ + place.x) * kPixel;
        std::memcpy(to - kPixel, from, kPixel);
        std::memcpy(to, from, size);
        std::memcpy(to + size, from + size - kPixel, kPixel);
    }
    return place;
}

}  // namespace beyond
