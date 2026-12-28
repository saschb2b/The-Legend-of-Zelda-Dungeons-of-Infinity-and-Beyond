// Rooms filled with tiles of the sheet, as the game's level has them, and what one sees of the scenery that is built from them (view_houses.cpp,
// view_mines.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "draw/tiles.h"
#include "view/atlas.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/sheet.h"
#include "view/wood_grain.h"

namespace beyond {

constexpr int kColumns = 32, kRows = 32;     // of the room, in tiles
constexpr double kLeft = 512, kTop = 256;    // of the room

inline bool is_near(double a, double b, double far = 0.02) { return std::fabs(a - b) < far; }

// A room of the village that is filled with tiles of the sheet, as the game's level has them.
class Room {
public:
    explicit Room(bool upper = false) : cells_(static_cast<size_t>(Props::kPlanes * kColumns * kRows)) {
        for (PropCell& cell : cells_) cell.cover = upper;
    }
    PropCell& at(int plane, int column, int row) { return cells_[static_cast<size_t>((plane * kRows + row) * kColumns + column)]; }
    void put(int plane, int column, int row, int from_column, int from_row, bool mirrored = false) {
        const uint32_t tile = static_cast<uint32_t>(from_row * Sheet::kColumns + from_column);
        PropCell& cell = at(plane, column, row);
        cell.prop = sheet_.prop(tile | (mirrored ? kTileMirrored : 0), plane == Props::kOver ? Sheet::kOverhead : Sheet::kWall);
        cell.tile = static_cast<uint16_t>(tile);
        cell.matter = sheet_.matter(tile);
    }
    void put_all(int plane, int column, int row, int width, int height, int from_column, int from_row) {
        for (int i = 0; i < width * height; i++) put(plane, column + i % width, row + i / width, from_column + i % width, from_row + i / width);
    }
    // One with a red roof, a wall of plaster, a door in its middle and a window on both sides.
    // That of the jeweller
    void shop(int column, int row, int width, int height) {
        for (int i = 0; i < width * height; i++) put(Props::kOver, column + i % width, row + i / width, std::min(i % width, 6), 84 + std::min(i / width, 5));
        for (int i = 0; i < width * 2; i++) put(Props::kLower, column + i % width, row + height + i / width, std::min(i % width, 6), 90 + i / width);
        at(Props::kLower, column + width / 2 - 2, row + height).decor = 86 * Sheet::kColumns + 14;
        for (const int across : {1, width - 4}) at(Props::kLower, column + across, row + height).decor = 90 * Sheet::kColumns + 8;
    }
    // The one of reed, as the level has it
    void hut(int column, int row) {
        const auto mat = [&](int plane, int across, int down, int from_column, int from_row) { put(plane, column + across, row + down, from_column, from_row); };
        for (int i = 0; i < 40; i++) mat(Props::kOver, i % 10, i / 10, i % 10 == 0 ? 18 : i % 10 == 9 ? 20 : 19, i < 10 ? 89 : 90);
        for (int i = 0; i < 12; i++) mat(Props::kOver, 3 + i % 4, 4 + i / 4, 19, i < 8 ? 90 : 91);
        for (const int across : {0, 1, 8, 9}) mat(Props::kLower, across, 4, across == 0 ? 18 : across == 9 ? 20 : 19, 91);
        mat(Props::kLower, 2, 4, 17, 90);
        mat(Props::kLower, 7, 4, 17, 89);
        for (const int across : {2, 7}) {
            mat(Props::kLower, across, 5, across == 2 ? 18 : 20, 90);
            mat(Props::kLower, across, 6, across == 2 ? 18 : 20, 91);
        }
        for (int i = 0; i < 6; i++) {
            for (const int across : {0, 8}) mat(Props::kLower, across + i % 2, 5 + i / 2, 15 + i % 2, 89 + i / 2);
            for (const int across : {2, 6}) mat(Props::kLower, across + i % 2, 7 + i / 2, 15 + i % 2, 89 + i / 2);
        }
        for (const int across : {4, 5}) mat(Props::kLower, across, 7, 11 + across, 86), mat(Props::kLower, across, 8, 17, 91);
    }
    void house(int column, int row, int width, int height, int plane = Props::kLower) {
        for (int i = 0; i < width * height; i++) put(Props::kOver, column + i % width, row + i / width, 7 + std::min(i % width, 6), 76 + std::min(i / width, 5));
        for (int i = 0; i < width * 2; i++) put(plane, column + i % width, row + height + i / width, std::min(i % width, 6), 82 + i / width);
        const auto decor = [&](int across, int from_column, int from_row) { at(plane, column + across, row + height).decor = static_cast<uint16_t>(from_row * Sheet::kColumns + from_column); };
        decor(width / 2 - 2, 14, 78);
        decor(1, 8, 82);
        decor(width - 4, 8, 82);
    }
    Props build(bool fine = true) const { return build_props(cells_, kColumns, kRows, kLeft, kTop, fine); }
    // Only the cells, as whoever looks for houses gets them
    Props look() const {
        Props props;
        props.width = kColumns;
        props.height = kRows;
        props.x = kLeft;
        props.y = kTop;
        props.cells = cells_;
        return props;
    }

private:
    const Sheet sheet_;
    std::vector<PropCell> cells_;
};

inline std::vector<Corner> bodies(const Props& props, Props::Group group, double from = -1e6, double to = 1e6) {
    const Props::Range range = props.between(group, kTop + from, kTop + to);
    std::vector<Corner> found(props.corners.begin() + range.first * 4, props.corners.begin() + (range.first + range.count) * 4);
    std::transform(found.begin(), found.end(), found.begin(), WoodGrain::without);  // Here nobody asks how wood has grown.
    return found;
}

inline bool is_shade(const Corner& corner) { return (corner.colour >> 24 & 31) == Matter::kShade; }
// Whether it shows one of the colours of the paint box.
inline bool is_painted(const Corner& told) {
    const Corner corner = WoodGrain::without(told);
    const double u = corner.u - Props::kOnCanvas, v = corner.v < Modeller::kPlain ? -1 : std::fmod(corner.v, Modeller::kPlain);  // more of that says what turns
    return u > 0 && u < (v < Atlas::kPaints + PaintBox::kField ? PaintBox::kPerRow : PaintBox::kColours - PaintBox::kPerRow) * PaintBox::kField && v > Atlas::kPaints && v < Atlas::kPaints + PaintBox::kRows * PaintBox::kField;
}

struct Extent {
    double left = 1e6, right = -1e6, back = 1e6, front = -1e6, low = 1e6, high = -1e6;
};
inline Extent extent_of(const std::vector<Corner>& corners) {
    Extent all;
    for (const Corner& corner : corners) {
        if (is_shade(corner)) continue;
        all.left = std::min<double>(all.left, corner.x);
        all.right = std::max<double>(all.right, corner.x);
        all.back = std::min<double>(all.back, corner.y);
        all.front = std::max<double>(all.front, corner.y);
        all.low = std::min<double>(all.low, corner.z);
        all.high = std::max<double>(all.high, corner.z);
    }
    return all;
}
// Where something is, for the one who has to find out what is wrong
inline std::string told(const Extent& size) {
    std::string text = ":";
    for (const double number : {size.left, size.right, size.back, size.front, size.low, size.high}) text += " " + std::to_string(number);
    return text;
}

}  // namespace beyond
