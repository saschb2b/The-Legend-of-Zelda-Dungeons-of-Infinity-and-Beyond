#include "data/page_maker.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace beyond {
namespace {

// Where a pixel stands in Pixels::rgba.
size_t place_of(const Pixels& in, int x, int y) { return 4 * (static_cast<size_t>(y) * static_cast<size_t>(in.width) + static_cast<size_t>(x)); }

// Counts the empty columns and rows at the edges of a picture on its page. If there is nothing to see at all, the first pixel counts
// as seen, as in the original.
void measure(const Pixels& page, Game::TextureItem& item) {
    int left = item.source_width, right = -1, top = item.source_height, bottom = -1;
    for (int y = 0; y < item.source_height; ++y) {
        const uint8_t* const row = page.rgba.data() + place_of(page, item.source_x, item.source_y + y);
        const auto seen = [row](int x) { return row[4 * x + 3] != 0; };
        int first = 0, last = item.source_width - 1;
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
    item.empty_right = item.source_width - 1 - right;
    item.empty_bottom = item.source_height - 1 - bottom;
}

}  // namespace

int add_sheet(Game& game, Pixels sheet) {
    Game::Texture page;
    page.width = sheet.width;
    page.height = sheet.height;
    page.patches.push_back({0, 0, std::move(sheet)});
    page.apart = true;
    game.textures.push_back(std::move(page));
    return static_cast<int>(game.textures.size()) - 1;
}

int add_part(Game& game, int page, int x, int y, int width, int height) {
    Game::TextureItem item;
    item.source_x = x;
    item.source_y = y;
    item.source_width = item.target_width = item.bound_width = width;
    item.source_height = item.target_height = item.bound_height = height;
    item.page = page;
    measure(game.textures[static_cast<size_t>(page)].patches[0].pixels, item);
    game.texture_items.push_back(item);
    return static_cast<int>(game.texture_items.size()) - 1;
}

int add_picture(Game& game, const Pixels& sheet, int x, int y, int width, int height) {
    const int page = add_sheet(game, with_border(sheet, x, y, width, height, 0, 0));
    game.textures.back().apart = false;
    return add_part(game, page, 0, 0, width, height);
}

int add_frame(Game& game, const Pixels& sheet, const Game::TextureItem& item) {
    const int width = item.bound_width, height = item.bound_height;
    const auto fits = [](int at, int length, int side) { return at >= 0 && length > 0 && at <= side - length; };
    if (item.source_width != item.target_width || item.source_height != item.target_height ||
        !fits(item.source_x, item.source_width, sheet.width) || !fits(item.source_y, item.source_height, sheet.height) ||
        !fits(item.target_x, item.target_width, width) || !fits(item.target_y, item.target_height, height)) return -1;
    Pixels frame{width, height, {}};
    frame.rgba.resize(place_of(frame, 0, height));
    for (int y = 0; y < item.source_height; ++y) {
        memcpy(frame.rgba.data() + place_of(frame, item.target_x, item.target_y + y),
               sheet.rgba.data() + place_of(sheet, item.source_x, item.source_y + y), 4 * static_cast<size_t>(item.source_width));
    }
    const int page = add_sheet(game, std::move(frame));
    game.textures.back().apart = false;
    return add_part(game, page, 0, 0, width, height);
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
