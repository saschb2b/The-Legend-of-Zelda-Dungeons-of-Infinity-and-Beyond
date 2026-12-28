#include "view/paving.h"

#include <iterator>

namespace beyond {

namespace {

constexpr Paving kDiamonds{{0x03c0, 0x07e0, 0x0e70, 0x1c38, 0x381c, 0x700e, 0xe007, 0xc003, 0xc003, 0xe007, 0x700e, 0x381c, 0x1c38, 0x0e70, 0x07e0, 0x03c0}};
constexpr Paving kSquares{{0xffff, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0xffff}};
constexpr Paving kMixed{{0x1878, 0x1848, 0x3c4c, 0xe7ff, 0x2406, 0x3802, 0xf003, 0xf006, 0x9004, 0x9007, 0x9004, 0x980c, 0xff1f, 0x31f8, 0x1190, 0x1f90}};
// Five domes that touch. No joint is drawn, but on one side of each there is a light line and on the other one a dark line.
constexpr Paving kScaly{{0x0303, 0x8783, 0xce67, 0xf83e, 0x301c, 0x3808, 0x3e08, 0x3f18, 0x619c, 0xc0fe, 0x8073, 0xc061, 0xf8c0, 0xff81, 0x8701, 0x8301},
                        {{4, 10}, {8, 5}, {3, 1}, {11, 14}, {15, 6}}};
constexpr Paving kCarved{{0x07e0, 0x1108, 0x8931, 0x4102, 0x1fe4, 0x2010, 0x4ed8, 0x902f, 0x2011, 0x000d, 0x0001, 0xe303, 0x30c4, 0x9809, 0x4810, 0x2c24}};
constexpr Paving kLumps{{0x0003, 0x000e, 0x2010, 0xc020, 0x1158, 0x1140, 0x0e41, 0x0080, 0x0100, 0x0e44, 0x1044, 0x2038, 0x4901, 0x4e02, 0xc040, 0x8031},
                        {{4, 2}, {11, 5}, {3, 13}, {12, 10}}};
constexpr Paving kEights{{0x0810, 0x1008, 0x2004, 0x4002, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x8001, 0x4002, 0x2004, 0x1008, 0x0810, 0x07e0}};
constexpr Paving kCobbles{{0xc380, 0x8181, 0x81e3, 0xc21c, 0x3c08, 0x1808, 0x0808, 0x1e08, 0x2104, 0xc08f, 0x8073, 0x8061, 0x8040, 0xc0c0, 0xc1c0, 0xffc0}};
constexpr Paving kChevrons{{0x0180, 0x0240, 0x0420, 0x0810, 0x1818, 0x2424, 0x4242, 0x8181, 0x0180, 0x0240, 0x0420, 0x0810, 0x1818, 0x2424, 0x4242, 0x8181}};
constexpr Paving kShells{{0x8000, 0x8001, 0x4002, 0x2004, 0x3008, 0x1810, 0x0420, 0x07c0, 0x08c0, 0x1040, 0x2020, 0x4010, 0x8008, 0x0005, 0x0003, 0x8001}};
constexpr Paving kRocks{{0x9f40, 0x90c0, 0xf021, 0x101f, 0x0802, 0x0802, 0x0806, 0x09fe, 0x0786, 0x1882, 0x2082, 0x4081, 0xc082, 0x4084, 0x40d8, 0x6160}};
// Large flat stones and round ones between them, sunk into the earth. Whatever is no stone is earth.
constexpr Paving kSunken{{0xefc3, 0xe4ef, 0xe7ff, 0xffff, 0xfc1f, 0xf80e, 0x700c, 0x300e, 0x380e, 0x380e, 0x781e, 0xffff, 0xf1f3, 0xf9e1, 0xffc0, 0xffc1}};
constexpr Paving kVeined{{0xe047, 0xe00f, 0xf80c, 0x3c18, 0x1e38, 0x0ff0, 0x07e0, 0x6780, 0x0302, 0x0320, 0x0300, 0x0f00, 0x3e00, 0x7008, 0xe000, 0xc000}};

struct Laid {
    const Paving* paving;
    uint32_t colour;
};
// Of every kind of dungeon the first floor and the second one, each for the upper storey and for the lower one.
constexpr int kKinds = 12, kFloors = 4;
constexpr Laid kLaid[kKinds][kFloors] = {
    {{&kDiamonds, 0x617a82}, {&kDiamonds, 0x386169}, {&kSquares, 0x8f5c5c}, {&kSquares, 0x763737}},  // the castle
    {{&kMixed, 0x465d6c}, {&kMixed, 0x213543}, {&kMixed, 0x5a4836}, {&kMixed, 0x403123}},
    {{&kScaly, 0x615941}, {&kScaly, 0x403028}, {&kScaly, 0x325b3b}, {&kScaly, 0x103919}},
    {{&kCarved, 0x4e584e}, {&kCarved, 0x364436}, {&kCarved, 0x69613c}, {&kCarved, 0x54452a}},
    {{&kLumps, 0x304858}, {&kLumps, 0x203644}, {&kLumps, 0x4f3f2f}, {&kLumps, 0x3f3020}},
    {},
    {{nullptr, 0x796f2f}, {nullptr, 0x50491e}, {&kEights, 0x595961}, {&kEights, 0x43434b}},
    {{&kCobbles, 0x505270}, {&kCobbles, 0x393959}, {&kCobbles, 0x4d4d4d}, {&kCobbles, 0x483248}},
    {{&kChevrons, 0x354376}, {&kShells, 0x4d5fa0}, {&kShells, 0x778d77}, {&kShells, 0x425742}},
    {{&kSunken, 0x524131}, {&kRocks, 0x473426}, {&kSunken, 0x524131}, {&kRocks, 0x473426}},  // the mines
    {{&kRocks, 0x3c3d4d}, {&kRocks, 0x1c1d28}, {&kVeined, 0x6b3232}, {&kVeined, 0x491010}},
    {{&kSquares, 0x6f3434}, {&kSquares, 0x4d1212}, {&kSquares, 0x643131}, {&kSquares, 0x420f0f}},  // the fortress
};

bool is_joint(const Paving& paving, int x, int y) {
    constexpr int kLast = Paving::kSide - 1;
    return (paving.joints[y & kLast] >> (kLast - (x & kLast)) & 1) != 0;
}
// The pattern that a place lies in
int8_t pattern_of(int at) { return static_cast<int8_t>(at >= 0 ? at / Paving::kSide : (at + 1) / Paving::kSide - 1); }

}  // namespace

Stones::Stones(const Paving& paving) {
    int seeds = 0;
    while (seeds < Paving::kMostSeeds && paving.seeds[seeds].x >= 0) seeds++;
    if (seeds > 0) {
        grow(paving, paving.seeds, seeds);
    } else {
        for (int8_t y = 0; y < kSide; y++) {
            for (int8_t x = 0; x < kSide; x++) {
                const Paving::Seed here{x, y};
                if (at(x, y).stone == kJoint && !is_joint(paving, x, y)) grow(paving, &here, 1);
            }
        }
    }
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            int beside = 0;
            for (int i = 0; i < 9; i++) beside += i != 4 && is_same(x, y, i % 3 - 1, i / 3 - 1);
            pixels_[y][x].edges = static_cast<uint8_t>((is_same(x, y, -1, 0) ? 0 : kWest) | (is_same(x, y, 0, -1) ? 0 : kNorth) |
                                                       (is_same(x, y, 1, 0) ? 0 : kEast) | (is_same(x, y, 0, 1) ? 0 : kSouth) |
                                                       (beside <= 3 ? kCorner : 0));
        }
    }
}

// Spreads a new stone from each of these places, step by step, until all of them meet joints or each other.
void Stones::grow(const Paving& paving, const Paving::Seed* seeds, int count) {
    struct Spot {
        int8_t x, y;
        uint8_t stone;
    } spots[kSide * kSide];
    int last = 0;
    const auto put = [&](int x, int y, uint8_t stone) {
        Pixel& pixel = pixels_[y & (kSide - 1)][x & (kSide - 1)];
        if (pixel.stone != kJoint || is_joint(paving, x, y)) return;
        pixel = {stone, 0, pattern_of(x), pattern_of(y)};
        spots[last++] = {static_cast<int8_t>(x), static_cast<int8_t>(y), stone};
    };
    for (int i = 0; i < count; i++) put(seeds[i].x, seeds[i].y, static_cast<uint8_t>(count_ + i));
    count_ += count;
    for (int i = 0; i < last; i++) {
        const Spot spot = spots[i];
        put(spot.x + 1, spot.y, spot.stone);
        put(spot.x - 1, spot.y, spot.stone);
        put(spot.x, spot.y + 1, spot.stone);
        put(spot.x, spot.y - 1, spot.stone);
    }
}

// Whether the pixel beside this one belongs to the same stone.
bool Stones::is_same(int x, int y, int right, int down) const {
    const Pixel &here = at(x, y), &there = at(x + right, y + down);
    return here.stone == there.stone && here.right + pattern_of(x + right) == there.right && here.down + pattern_of(y + down) == there.down;
}

bool find_floor(int column, int row, FloorPattern& pattern) {
    constexpr int kLeft = 42, kTop = 4, kRows = 6, kPatternRows = 2, kDarkKerbs = 4;
    if (column < kLeft || column >= kLeft + 2 * kFloors || row < kTop || row >= kTop + kKinds * kRows) return false;
    const int kind = (row - kTop) / kRows, line = (row - kTop) % kRows;
    const bool is_kerb = line >= kPatternRows;
    const Laid& laid = kLaid[kind][is_kerb ? line >= kDarkKerbs : (column - kLeft) / 2];
    pattern = {is_kerb ? nullptr : laid.paving, laid.colour, kind, !is_kerb && line == 1, is_kerb};
    return laid.colour != 0;
}

}  // namespace beyond
