#include "view/openings.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/cells.h"

namespace beyond {

namespace {

struct Measures {
    float half, length;  // of a patch
    float apart;         // from the middle of one to that of the next, about
};
Measures measures_of(Opening::Kind kind) {
    switch (kind) {
        case Opening::kArch: return {15, 86, 74};
        case Opening::kBars: return {10, 58, 80};
        case Opening::kGrate: return {17, 34, 112};
        case Opening::kLeaves: return {40, 84, 128};
        case Opening::kGlass: return {17, 74, 80};
        case Opening::kPointed: return {10, 92, 62};
        case Opening::kSquare: return {14, 34, 64};
        case Opening::kPool: break;
    }
    return {0, 0, 1000};
}

float smooth(float from, float to, float at) {
    const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

constexpr Opening::Kind kOnFloors[] = {
    Opening::kPool, Opening::kArch, Opening::kGrate, Opening::kBars,  Opening::kPool, Opening::kGrate,   Opening::kSquare,
    Opening::kPool, Opening::kLeaves, Opening::kGlass, Opening::kPool, Opening::kArch, Opening::kPointed, Opening::kPool,
};

}  // namespace

Opening::Kind openings_on(int floor) { return floor >= 0 && floor < static_cast<int>(std::size(kOnFloors)) ? kOnFloors[floor] : Opening::kPool; }

std::vector<Opening> openings_of(const Rectangle& room, Opening::Kind kind, float across, float down, float pool, float panes) {
    constexpr float kWalls = 5 * kTile, kFirst = 56, kRow = 176;  // from the edge of the room to its floor, and to where the first patches begin
    const float width = room.right - room.left, height = room.bottom - room.top, middle = (room.left + room.right) / 2;
    std::vector<Opening> all;
    if (pool > 0) all.push_back({Opening::kPool, middle, (room.top + room.bottom) / 2 + 6, width * 0.56f, height * 0.56f, 0, pool});
    const Measures size = measures_of(kind);
    if (kind == Opening::kPool || panes <= 0) return all;
    const float slant = across / down, inner = width - 2 * kWalls, reach = slant * size.length;
    const int count = std::max(static_cast<int>((inner - reach) / size.apart + 0.35f), 1);
    for (float top = room.top + kFirst; top + size.length * 0.7f < room.bottom - kWalls; top += kRow) {
        for (int i = 0; i < count; i++) {
            // The middle of all of them is that of the room, half of the way down.
            const float x = middle - reach / 2 + (static_cast<float>(i) - static_cast<float>(count - 1) / 2) * size.apart;
            all.push_back({kind, x, top, size.half, size.length, slant, panes});
        }
    }
    return all;
}

float light_through(const std::vector<Opening>& openings, float x, float y) {
    float missing = 1;
    for (const Opening& one : openings) {
        const float along = (y - one.y) / one.length, side = (x - one.x - (y - one.y) * one.slant) / one.half;
        float much = 0;
        if (one.kind == Opening::kPool) {
            const float near = std::max(1 - along * along - side * side, 0.0f);
            much = near * near * (3 - 2 * near);
        } else {
            much = (1 - smooth(0.7f, 1.1f, std::fabs(side))) * smooth(-0.03f, 0.06f, along) * (1 - smooth(0.85f, 1.03f, along)) * (1 - 0.45f * std::clamp(along, 0.0f, 1.0f));
        }
        missing *= 1 - std::min(much * one.strength, 1.0f);
    }
    return 1 - missing;
}

}  // namespace beyond
