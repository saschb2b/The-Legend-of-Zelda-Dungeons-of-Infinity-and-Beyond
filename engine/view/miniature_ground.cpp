#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>

#include "view/rooms.h"

namespace beyond {

namespace {

uint32_t mix_colour(int red, int green, int blue) {
    return 0xff000000u | static_cast<uint32_t>(std::clamp(red, 0, 255) | (std::clamp(green, 0, 255) << 8) | (std::clamp(blue, 0, 255) << 16));
}

// Coarse cells of the ground, with the position of each crease fixed in the world even as the lens moves.
int grain(int x, int y) {
    uint32_t n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return static_cast<int>(n >> 26);
}

// A bilinear sample of four corners at a time. The wet patches stay in place as the camera moves.
int puddle(int x, int y) {
    const int u = x & 15, v = y & 7;
    const auto at = [&](int row) { return grain(x >> 4, row) * (16 - u) + grain((x >> 4) + 1, row) * u; };
    return (at(y >> 3) * (8 - v) + at((y >> 3) + 1) * v) >> 7;
}

uint32_t weather(uint32_t ink, int x, int y, bool snow, bool crown) {
    if (!(ink >> 24)) return ink;
    const int r = static_cast<int>(ink & 255), g = static_cast<int>((ink >> 8) & 255), b = static_cast<int>((ink >> 16) & 255);
    const int grit = grain(x, y), rock = grain((x + (grit >> 5)) / 3, y / 2), bump = puddle(x + y / 3, y);
    const int sparkle = grit == 62 ? 19 : 0;
    const int relief = (grit + rock + bump - 96) / 4;
    if (snow) {
        if (r <= b || g < 30) return ink;
        const int ice = (r + g) / 6 + 107 + relief / 2 + sparkle;
        return mix_colour(ice - 22, ice, ice + 49);
    }
    if (crown || (g > r && g > b)) {
        const int tip = (y + (x & 3) + rock / 12) % 8;
        const int leaf = (g + b) / 4 + relief * 2 + (tip == 1 ? 36 : tip > 4 ? -15 : 0);
        return mix_colour(leaf / 2 - 9, leaf + 29, leaf * 3 / 5 + 13);
    }
    if (r < 12 || b > r + 20) return ink;
    const int earth = (r + g) / 3 + relief;
    // In the hollows the sky shows. A narrow bright line catches the downpour at the edge.
    const int water = 4 * bump + rock / 4 + grit / 8;
    if (water > 176) {
        const int shine = water < 183 ? 41 : sparkle;
        return mix_colour(earth + 24 + shine, earth + 53 + shine, earth + 65 + shine);
    }
    return mix_colour(earth + 25, earth + 5, earth - 6);
}

// The courses run around the room. A long back wall of the castle has cloth between its windows.
uint32_t stone(int u, int v, bool along, bool castle, int span, int middle, int x) {
    const int inset = std::abs(middle);
    if (castle && along && span > 137 && inset < 26 && v > 7) {
        const int fringe = inset > 23 || v == 9 || std::abs(inset + std::abs(v - 27) - 13) <= 1 ? 71 : 0;
        return mix_colour(84 + fringe + (x & 7), 27 + fringe, 34 + fringe / 3);
    }
    const int seam = (u + (v / 7 % 2) * 11) % 22;
    int block = 99 + grain(u / 22, v / 7) / 4 + grain(u, v) / 6;
    if (v % 7 == 0 || seam == 0) block -= 34;
    if (v % 7 == 6 || seam == 1) block += 17;
    if (v < 6) block = v < 2 ? 69 : v < 4 ? 142 : 115;
    if (u % 42 < 7) block += u % 42 < 3 ? 34 : -32;
    if (!along) block = block * 3 / 4;
    return castle ? mix_colour(block, block - 8, block / 2) : mix_colour(block - 35, block - 27, block + 4);
}

}  // namespace

// A row keeps its colour as the lens passes over it. Only a new row has to cross the surface.
bool Miniature::wet(int slot, int y, bool crown) {
    constexpr int width = MiniatureLight::kWidth;
    const int target = graphics_.target();
    graphics_.read_sent(target, {0, slot, width, kCell}, reinterpret_cast<uint8_t*>(strip_));
    bool opaque = true;
    for (int row = 0; row < kCell; ++row) {
        for (int x = 0; x < width; ++x) {
            auto& at = strip_[row][x];
            opaque = opaque && (at >> 24) == 255;
            at = weather(at, static_cast<int>(left_) + x, y + row * kTile / kCell, false, crown);
        }
    }
    graphics_.fill_texture(target, slot, kCell, strip_);
    return opaque;
}

// Paint only when the corresponding floor or canopy changes, before its moving figures and their light.
bool Miniature::season(int map) {
    const bool ceiling = map == RoomTiles::kCeiling && room_->relief.walls;
    const bool day = openings_ && (map == RoomTiles::kFloor || map == RoomTiles::kFloorLower);
    if (!room_->snows && !ceiling && !day) return false;
    bool solid = true;
    std::vector<UpperStorey::Run> runs;
    if (ceiling) runs = find_upper_runs(*room_->relief.walls);
    const int target = graphics_.target();
    graphics_.submit();
    for (int first = 0; first < MiniatureLight::kHeight; first += kRows) {
        graphics_.read_sent(target, {0, first, MiniatureLight::kWidth, kRows}, reinterpret_cast<uint8_t*>(strip_));
        for (int row = 0; row < kRows; ++row) {
            if (solid && std::any_of(std::begin(strip_[row]), std::end(strip_[row]), [](uint32_t pixel) { return (pixel >> 24) != 255; })) solid = false;
            if (day) sun(first + row, strip_[row]);
            if (ceiling) {
                for (const auto& run : runs) {
                    const bool along = run.side == WallFrame::kNorth;
                    const float before = along ? left_ : top_, across = along ? top_ : left_;
                    const int low = static_cast<int>(run.from - before), high = static_cast<int>(run.to - before);
                    const int here = static_cast<int>(run.at - across);
                    const int depth = static_cast<int>(down(static_cast<float>(along ? here : low), kWallHeight)) - first - row;
                    if ((along && depth < 0) || (!along && (depth > 0 || static_cast<float>(first + row) >= down(static_cast<float>(high))))) continue;
                    const int left = along ? low - 4 : run.side == WallFrame::kWest ? 0 : here;
                    const int right = along ? high + 4 : run.side == WallFrame::kWest ? here : MiniatureLight::kWidth;
                    for (int x = std::max(0, left); x < std::min(MiniatureLight::kWidth, right); ++x) {
                        const int u = along ? x - low + 4 : -depth + std::abs(x - here) * 2;
                        const int v = along ? depth : std::abs(x - here) * 2;
                        strip_[row][x] = stone(u, v, along, floor_ == 1, high - low, x - (low + high) / 2, x);
                    }
                }
            }
            if (!room_->snows) continue;
            const float size = light_.width_at(static_cast<float>(first + row));
            const int y = static_cast<int>(top_ + 112 + (static_cast<float>(first + row) - 112) / size);
            for (int x = 0; x < MiniatureLight::kWidth; ++x) {
                auto& at = strip_[row][x];
                at = weather(at, static_cast<int>(left_) + x, y, true, false);
            }
        }
        graphics_.fill_texture(target, first, kRows, strip_);
    }
    return solid;
}

}  // namespace beyond
#endif
