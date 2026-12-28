// The pool of the fairies (view/fairy_pool_picture.h): that a room is known by its two basins, that the water lies where the game draws it with a rim of the same
// width around it, and that its picture holds what the shader reads there.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/fairy_pool_picture.h"
#include "view/props.h"

using namespace beyond;

namespace {

using Picture = FairyPoolPicture;

// --- Where it is -----------------------------------------------------------------------------------------------------

constexpr int kWide = 32, kHigh = 28, kBasin = 28;  // tiles, and the first one of a basin in the sheet

struct Room {
    Props props;

    Room() {
        props.width = kWide, props.height = kHigh, props.x = 256, props.y = 448;
        props.cells.resize(static_cast<size_t>(kWide * kHigh * Props::kPlanes));
    }
    void put_basin(int left, int top, int plane = Props::kUpper) {
        for (int i = 0; i < 16; i++) {
            PropCell& cell = props.cells[static_cast<size_t>(plane * kWide * kHigh + (top + i / 4) * kWide + left + i % 4)];
            cell.prop.shape = Prop::kStand;
            cell.tile = static_cast<uint16_t>(i / 4 * 156 + kBasin + i % 4);
        }
    }
};

void test_place() {
    FairyPoolPlace pool;
    check(!find_fairy_pool(Props(), pool), "a room that is not there has none");
    Room room;
    check(!find_fairy_pool(room.props, pool), "nor has an empty one");
    room.put_basin(8, 13);
    check(!find_fairy_pool(room.props, pool), "one basin is no pool");
    room.put_basin(20, 13);
    check(find_fairy_pool(room.props, pool) && pool.x == 256 + 128 && pool.y == 448 + 96 && pool.upper, "it lies between two of them, a little behind");
    Room lower;
    lower.put_basin(8, 14, Props::kLower);
    lower.put_basin(20, 14, Props::kLower);
    check(find_fairy_pool(lower.props, pool) && pool.y == 448 + 104 && !pool.upper, "and between those of the lower floor on that one");
    Room other;
    other.put_basin(4, 13);
    other.put_basin(20, 13);
    check(!find_fairy_pool(other.props, pool), "two that stand somewhere else have none between them");
}

// --- Its outline -------------------------------------------------------------------------------------------------------

// The fields of the game's drawing from its middle, and with the two bands around them
bool is_drawn(float x, float y, float more) {
    constexpr struct { float half, top, bottom; } kFields[] = {{40, -24, -8}, {56, -8, 8}, {24, 8, 24}};
    for (const auto& field : kFields) {
        if (std::fabs(x) < field.half + more && y > field.top - more && y < field.bottom + more) return true;
    }
    return false;
}

void test_outline() {
    int water = 0, wrong = 0, rim = 0, bare = 0;
    bool is_even = true, is_near = true;
    for (float y = Picture::kTop + 0.5f; y < Picture::kTop + Picture::kHeight; y++) {
        for (float x = Picture::kLeft + 0.5f; x < Picture::kLeft + Picture::kWidth; x++) {
            const float inside = Picture::inside(x, y);
            is_even = is_even && std::fabs(inside - Picture::inside(-x, y)) < 0.05f;
            if (is_drawn(x, y, 0)) water++, wrong += inside < 0;
            else wrong += inside > 0, is_near = is_near && (inside < 0 || is_drawn(x, y, 3));
            // Its corners are round, also those of the bands.
            if (is_drawn(x, y, 7) && !is_drawn(x, y, 0)) rim++, bare += inside < -Picture::kRim;
        }
    }
    check(is_even, "both of its halves are the same");
    check(is_near && wrong * 25 < water, "the water lies where the game draws it, up to its round corners (" + std::to_string(wrong) + " of " + std::to_string(water) + " pixels are not)");
    check(bare * 12 < rim, "and the stones around it cover the two bands, up to their corners (" + std::to_string(bare) + " of " + std::to_string(rim) + " pixels do not)");
}

// --- Its picture -------------------------------------------------------------------------------------------------------

Pixels paint(int fine) {
    Picture picture(fine);
    while (picture.step()) {}
    return picture.take();
}

void test_picture() {
    constexpr int kFine = 2;
    const Pixels pixels = paint(kFine);
    check(pixels.width == Picture::kWidth * kFine && pixels.height == Picture::kHeight * kFine, "it has as many texels as were asked for");
    check(pixels.rgba == paint(kFine).rgba, "and is always the same");
    const auto texel = [&](float x, float y, int channel) {
        const int column = static_cast<int>((x - Picture::kLeft) * kFine), row = static_cast<int>((y - Picture::kTop) * kFine);
        return static_cast<int>(pixels.rgba[static_cast<size_t>((row * pixels.width + column) * 4 + channel)]);
    };
    float furthest = 0;
    bool is_empty = true;
    int stones = 0, joints = 0;
    for (float y = Picture::kTop + 0.25f; y < Picture::kTop + Picture::kHeight; y += 0.5f) {
        for (float x = Picture::kLeft + 0.25f; x < Picture::kLeft + Picture::kWidth; x += 0.5f) {
            const float inside = std::clamp(Picture::inside(x, y), -Picture::kRim, Picture::kRim), read = (static_cast<float>(texel(x, y, 0)) / 255 - 0.5f) * 2 * Picture::kRim;
            if (std::fabs(x) < 20 || y < 4) furthest = std::max(furthest, std::fabs(read - inside));  // Beside that are the feet of the basins, and what runs out of them.
            if (inside > -Picture::kRim) stones++, joints += texel(x, y, 3) < 90;
            else if (y < -28 && std::fabs(x) > 60) is_empty = is_empty && texel(x, y, 0) == 0 && texel(x, y, 3) < 8;
        }
    }
    check(furthest < 0.1f, "it says how far each place is from the edge of the water");
    check(is_empty, "beside it one sees nothing but the floor");
    check(joints * 100 > stones * 3 && joints * 4 < stones, "there are joints between its stones, and more stone than joints (" + std::to_string(joints * 100 / stones) + " of a hundred)");
}

}  // namespace

int main() {
    test_place();
    test_outline();
    test_picture();
    return result();
}
