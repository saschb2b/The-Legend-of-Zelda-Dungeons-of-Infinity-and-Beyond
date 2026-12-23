#include "data/page_maker.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace beyond {
namespace {

// Where a pixel stands in Pixels::rgba.
size_t place_of(const Pixels& in, int x, int y) { return 4 * (static_cast<size_t>(y) * static_cast<size_t>(in.width) + static_cast<size_t>(x)); }

// Counts the empty columns and rows at the edges. If there is nothing to see at all, the first pixel counts as seen, as in the
// original.
void measure(const Pixels& picture, Game::TextureItem& item) {
    int left = picture.width, right = -1, top = picture.height, bottom = -1;
    for (int y = 0; y < picture.height; ++y) {
        const uint8_t* const row = picture.rgba.data() + place_of(picture, 0, y);
        const auto seen = [row](int x) { return row[4 * x + 3] != 0; };
        int first = 0, last = picture.width - 1;
        while (first <= last && !seen(first)) ++first;
        if (first > last) continue;
        while (!seen(last)) --last;
        left = std::min(left, first);
        right = std::max(right, last);
        top = std::min(top, y);
        bottom = y;
    }
    if (bottom < 0) left = right = top = bottom = 0;
    item.empty_left = left;
    item.empty_top = top;
    item.empty_right = picture.width - 1 - right;
    item.empty_bottom = picture.height - 1 - bottom;
}

}  // namespace

int add_picture(Game& game, const Pixels& sheet, int x, int y, int width, int height) {
    Game::Texture page;
    page.width = width;
    page.height = height;
    page.patches.push_back({0, 0, with_border(sheet, x, y, width, height, 0, 0)});
    Game::TextureItem item;
    item.source_width = item.target_width = item.bound_width = width;
    item.source_height = item.target_height = item.bound_height = height;
    item.page = static_cast<int>(game.textures.size());
    measure(page.patches[0].pixels, item);
    game.textures.push_back(std::move(page));
    game.texture_items.push_back(item);
    return static_cast<int>(game.texture_items.size()) - 1;
}

Pixels with_border(const Pixels& sheet, int x, int y, int width, int height, int border_x, int border_y) {
    Pixels result{width + 2 * border_x, height + 2 * border_y, {}};
    result.rgba.resize(place_of(result, 0, result.height));
    uint8_t* to = result.rgba.data();
    const auto copy = [&to](const uint8_t* from, int pixels) {
        memcpy(to, from, 4 * static_cast<size_t>(pixels));
        to += 4 * pixels;
    };
    for (int row = -border_y; row < height + border_y; ++row) {
        const uint8_t* const from = sheet.rgba.data() + place_of(sheet, x, y + std::clamp(row, 0, height - 1));
        for (int i = 0; i < border_x; ++i) copy(from, 1);
        copy(from, width);
        for (int i = 0; i < border_x; ++i) copy(from + 4 * (width - 1), 1);
    }
    return result;
}

}  // namespace beyond
