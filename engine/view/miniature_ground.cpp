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

uint32_t weather(uint32_t ink, int x, int y, bool snow, bool crown) {
    if (!(ink >> 24)) return ink;
    const int r = static_cast<int>(ink & 255), g = static_cast<int>((ink >> 8) & 255), b = static_cast<int>((ink >> 16) & 255);
    const int grit = grain(x, y), rock = grain(x / 4, y / 3), bump = grain((x + y / 2) / 9, y / 5);
    const int relief = (grit + rock + bump - 96) / 4;
    if (snow) {
        if (r <= b || g < 30) return ink;
        const int ice = (r + g) / 4 + 66 + relief;
        return mix_colour(ice - 22, ice, ice + 49);
    }
    if (crown || (g > r && g > b)) {
        const int tip = (y + (x & 3) + ((x / 4) & 3)) % 6;
        const int leaf = (g + b) / 4 + relief + (tip == 1 ? 36 : tip > 3 ? -18 : 0);
        return mix_colour(leaf * 2 / 3 - 10, leaf + 22, leaf * 2 / 3 + 15);
    }
    if (r < 12 || b > r + 20) return ink;
    const int earth = (r + g) / 3 + relief;
    // In the hollows the sky shows. A narrow bright line catches the downpour at the edge.
    const int water = 3 * bump + rock + grit / 4;
    if (water > 167) {
        const int shine = water < 175 ? 43 : 0;
        return mix_colour(earth + shine, earth + 43 + shine, earth + 86 + shine);
    }
    return mix_colour(earth + 22, earth + 11, earth - 13);
}

}  // namespace

// Paint only when the corresponding floor or canopy changes, before its moving figures and their light.
void Miniature::season(int map) {
    const bool ceiling = map == RoomTiles::kCeiling && room_->relief.walls;
    const bool day = openings_ && (map == RoomTiles::kFloor || map == RoomTiles::kFloorLower);
    if (!rain_ && !room_->snows && !ceiling && !day) return;
    std::vector<UpperStorey::Run> runs;
    if (ceiling) runs = find_upper_runs(*room_->relief.walls);
    const int target = graphics_.target();
    graphics_.submit();
    for (int first = 0; first < MiniatureLight::kHeight; first += kRows) {
        graphics_.read_sent(target, {0, first, MiniatureLight::kWidth, kRows}, reinterpret_cast<uint8_t*>(strip_));
        for (int row = 0; row < kRows; ++row) {
            if (day) sun(first + row, strip_[row]);
            if (ceiling) {
                for (const auto& run : runs) {
                    const bool along = run.side == WallFrame::kNorth;
                    const float before = along ? left_ : top_, across = along ? top_ : left_;
                    const int low = static_cast<int>(run.from - before), high = static_cast<int>(run.to - before);
                    const int here = static_cast<int>(run.at - across);
                    const int depth = static_cast<int>(down(static_cast<float>(along ? here : low), kWallHeight)) - first - row;
                    if ((along && depth < 0) || (!along && (depth > 0 || static_cast<float>(first + row) >= down(static_cast<float>(high))))) continue;
                    const int left = along ? low : run.side == WallFrame::kWest ? 0 : here;
                    const int right = along ? high : run.side == WallFrame::kWest ? here : MiniatureLight::kWidth;
                    for (int x = std::max(0, left); x < std::min(MiniatureLight::kWidth, right); ++x) {
                        const int u = along ? x - low : -depth + std::abs(x - here) * 2;
                        const int v = along ? depth : std::abs(x - here) * 2;
                        const int seam = (u + (v / 7 % 2) * 11) % 22;
                        int block = 99 + grain(u / 22, v / 7) / 4 + grain(u, v) / 6;
                        if (v % 7 == 0 || seam == 0) block -= 34;
                        if (v % 7 == 6 || seam == 1) block += 17;
                        if (v < 6) block = v < 2 ? 69 : v < 4 ? 170 : 128;
                        if (u % 42 < 7) block += (u % 42) < 3 ? 34 : -32;
                        if (!along) block = block * 3 / 4;
                        if (floor_ == 1) {
                            const bool cloth = along && std::abs(x - 128) < 31 && v > 7;
                            strip_[row][x] = cloth ? mix_colour(block, block / 3, block / 3) : mix_colour(block, block - 8, block / 2);
                        } else strip_[row][x] = mix_colour(block - 35, block - 27, block + 4);
                    }
                }
            }
            if (!rain_ && !room_->snows) continue;
            const float size = light_.width_at(static_cast<float>(first + row));
            const int y = static_cast<int>(top_ + 112 + (static_cast<float>(first + row) - 112) / size);
            for (int x = 0; x < MiniatureLight::kWidth; ++x) {
                auto& at = strip_[row][x];
                at = weather(at, static_cast<int>(left_) + x, y, room_->snows, map == RoomTiles::kHighest);
            }
        }
        graphics_.fill_texture(target, first, kRows, strip_);
    }
}

}  // namespace beyond
#endif
