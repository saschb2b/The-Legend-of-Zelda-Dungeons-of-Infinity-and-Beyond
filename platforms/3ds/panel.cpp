#include "panel.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace beyond::ctr {

namespace {

constexpr uint32_t kDark = 0x07121dff, kWell = 0x0b2433ff, kGold = 0xf2bc64ff, kBright = 0xfff0caff, kLine = 0x466176ff;
constexpr int kCentre = 276;

void bar(Panel& screen, int x, int y, int width, int height, uint32_t colour) {
    for (int row = y; row < y + height; ++row) std::fill_n(screen.data() + kBottom * row + x, width, colour);
}

void diamond(Panel& screen, int x, int y, int size, uint32_t colour) {
    for (int i = -size; i <= size; ++i) {
        const int half = size - std::abs(i);
        bar(screen, x - half, y + i, 2 * half + 1, 1, colour);
    }
}

void number(Panel& screen, int y, int amount) {
    if (amount < 0 || amount > 999999) return;
    // Three columns and five rows. All the numbers share the same centre as their marks.
    constexpr int digits[] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717};
    char text[8];
    const int length = std::snprintf(text, sizeof text, "%d", amount);
    constexpr int scale = 3;
    int x = kCentre - (4 * length - 1) * scale / 2;
    for (int digit = 0; digit < length; ++digit, x += 4 * scale) {
        const int value = digits[text[digit] - '0'];
        for (int i = 0; i < 15; ++i) {
            if (value & (1 << (14 - i))) bar(screen, x + (i % 3) * scale, y + (i / 3) * scale, scale, scale, kBright);
        }
    }
}

void marker(Panel& panel, const Explored& map, Status status) {
    // Never mark an unexplored pixel, even as the level changes.
    if (status.x >= 0 && status.x < kMap && status.y >= 0 && status.y < kMap &&
        map[static_cast<size_t>(4 * (status.y * kMap + status.x) + 3)]) {
        const int x = kInset + status.x * kSide / kMap, y = kInset + status.y * kSide / kMap;
        diamond(panel, x, y, 5, kDark);
        mark(panel, Symbol::Position, x, y, kDark);
    }
}

}  // namespace

void mark(Panel& panel, Symbol symbol, int x, int y, uint32_t background) {
    constexpr uint32_t kBlue = 0x72c8eaff, kGreen = 0x55db98ff;
    switch (symbol) {
        case Symbol::Position:
            diamond(panel, x, y, 4, kGold);
            diamond(panel, x, y, 2, kBright);
            break;
        case Symbol::Rooms:
            bar(panel, x - 7, y - 8, 15, 3, kBlue);
            bar(panel, x + 6, y - 8, 3, 17, kBlue);
            for (int i = 0; i < 3; ++i) {
                const int u = x + (i == 0 ? -7 : 7), v = y + (i == 2 ? 7 : -7);
                bar(panel, u - 5, v - 5, 11, 11, kBlue);
                bar(panel, u - 2, v - 2, 5, 5, background);
            }
            break;
        case Symbol::Keys:
            diamond(panel, x - 7, y, 8, kGold);
            diamond(panel, x - 7, y, 3, background);
            bar(panel, x, y - 2, 14, 5, kGold);
            bar(panel, x + 4, y + 2, 3, 5, kGold);
            bar(panel, x + 11, y + 2, 3, 5, kGold);
            break;
        case Symbol::Rupees:
            diamond(panel, x, y - 4, 8, kGreen);
            diamond(panel, x, y + 4, 8, kGreen);
            bar(panel, x - 8, y - 4, 17, 9, kGreen);
            bar(panel, x - 3, y - 5, 3, 11, 0xbaffd1ff);
            break;
    }
}

void draw_panel(Panel& panel, const Explored& map, Status status) {
    panel.fill(kDark);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const uint8_t* pixel = map.data() + 4 * ((y * kMap / kSide) * kMap + x * kMap / kSide);
            if (!pixel[3]) continue;
            const uint32_t colour = (uint32_t(pixel[0]) << 24) | (uint32_t(pixel[1]) << 16) | (uint32_t(pixel[2]) << 8) | 255;
            // Lift only MapColor_WallsUpper on the small LCD. Keep the floor and unexplored areas dark.
            panel[static_cast<size_t>((y + kInset) * kBottom + x + kInset)] = colour == 0x005582ff ? 0x197eacff : colour;
        }
    }
    for (int edge : {5, 234}) {
        bar(panel, 5, edge, 230, 1, kLine);
        bar(panel, edge, 5, 1, 230, kLine);
        for (int other : {5, 234}) diamond(panel, edge, other, 2, kGold);
    }
    marker(panel, map, status);

    bar(panel, 240, 5, 73, 230, kWell);
    for (int y : {81, 158}) bar(panel, 250, y, 53, 1, kLine);
    mark(panel, Symbol::Rooms, kCentre, 28, kWell);
    number(panel, 49, status.rooms);
    mark(panel, Symbol::Keys, kCentre, 105, kWell);
    number(panel, 126, status.keys);
    mark(panel, Symbol::Rupees, kCentre, 182, kWell);
    number(panel, 203, status.rupees);
}

bool PanelPicture::update(Panel& panel, const Explored& map, Status status) {
    const auto patch = [&](Status at, bool save) {
        if (at.x < 0 || at.x >= kMap || at.y < 0 || at.y >= kMap) return;
        const int x = kInset + at.x * kSide / kMap, y = kInset + at.y * kSide / kMap;
        for (int i = 0; i < 11; ++i) {
            uint32_t* row = panel.data() + (y + i - 5) * kBottom + x - 5;
            if (save) std::copy_n(row, 11, behind_[i]);
            else std::copy_n(behind_[i], 11, row);
        }
    };
    if (status.texture && status.texture == previous_.texture && status.rooms == previous_.rooms &&
        status.keys == previous_.keys && status.rupees == previous_.rupees) {
        if (status.x == previous_.x && status.y == previous_.y) return false;
        patch(previous_, false);
    } else {
        Status background = status;
        background.x = -1;
        draw_panel(panel, map, background);
    }
    patch(status, true);
    marker(panel, map, status);
    previous_ = status;
    return true;
}

}  // namespace beyond::ctr
