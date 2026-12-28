#include "view/tile_soot.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr int kFine = 4;                 // pieces of a tile side by side, and one above the other
constexpr float kPiece = static_cast<float>(kTile) / kFine;
constexpr float kTakes = 0.62f;          // of the light at most
constexpr float kFewest = 0.02f;

// What the canvas is multiplied with, so that there is so much light left (kStillOnSkinFragment)
uint32_t colour_of(float taken, bool is_small) {
    const float left = 1 - taken;
    if (!is_small) return 0x00ffffffu | static_cast<uint32_t>(std::lround(left * 255)) << 24;
    return 0xffff00ffu | static_cast<uint32_t>(std::lround(std::clamp(left * 1.5f - 0.5f, 0.0f, 1.0f) * 255)) << 8;
}

}  // namespace

// The tiles are counted from the room's corner. On a floor of ours it is painted already, and over a way, a hole or water there is nothing for it to lie on.
bool TileSoot::takes(const RoomModel& room, bool is_upper, int column, int row) {
    const Level::Room& place = room.place;
    if (column < 0 || row < 0 || column >= place.columns || row >= place.rows) return false;
    const uint16_t cell = room.cell_at(place.x + column * kTile + 1, place.y + row * kTile + 1);
    if (cell & (kCellWay | kCellRoof | kCellWater | kCellRagged | kCellWall | kCellUnder)) return false;
    const GroundModel& ground = room.ground[is_upper];
    const size_t at = static_cast<size_t>(row) * static_cast<size_t>(place.columns) + static_cast<size_t>(column);
    return cell & (is_upper ? kCellCover : kCellBed) && (!ground.texture || at >= ground.is_whole.size() || !ground.is_whole[at]);
}

bool TileSoot::is_on(const Rectangle& part, const RoomModel& room, const GroundArea& area) {
    const float left = static_cast<float>(room.left), top = static_cast<float>(room.top);
    return left + static_cast<float>(area.right) > part.left && left + static_cast<float>(area.left) < part.right && top + static_cast<float>(area.bottom) > part.top &&
        top + static_cast<float>(area.top) < part.bottom;
}

struct TileSoot::Known {
    const Spot* spot;
    SootEdge edge;
};

// Where another fire was as well it only gets as black as one alone can make it.
void TileSoot::draw(const Rectangle& part, bool is_upper, bool is_small) const {
    bool begun = false;
    std::vector<Known> known;
    for (const Spot& spot : spots_) {
        const RoomModel* const room = rooms_.find_ready(spot.room);
        const GroundArea area = spot.mark.area();
        if (!room || spot.is_upper != is_upper || !is_on(part, *room, area)) continue;
        const Known& own = known.emplace_back(Known{&spot, {}});
        known.back().edge.find(spot.mark);
        // How much of its light a place loses to this one, after what the others have taken.
        const auto taken_at = [&](float x, float y) {
            float before = 0;
            for (const Known& other : known) {
                if (&other != &own && other.spot->room == spot.room) before += other.edge.much_at(other.spot->mark, x, y) * (1 - before);
            }
            const float now = before + own.edge.much_at(spot.mark, x, y) * (1 - before);
            return 1 - (1 - kTakes * now) / (1 - kTakes * before);
        };
        for (int row = area.top / kTile; row <= area.bottom / kTile; row++) {
            for (int column = area.left / kTile; column <= area.right / kTile; column++) {
                if (!takes(*room, is_upper, column, row)) continue;
                float dark[kFine + 1][kFine + 1], most = 0;
                const float x = static_cast<float>(column * kTile), y = static_cast<float>(row * kTile);
                for (int at = 0; at < (kFine + 1) * (kFine + 1); at++) {
                    const int across = at % (kFine + 1), down = at / (kFine + 1);
                    float& taken = dark[down][across];
                    taken = taken_at(x + static_cast<float>(across) * kPiece, y + static_cast<float>(down) * kPiece);
                    most = std::max(most, taken);
                }
                if (most < kFewest) continue;
                if (!begun) {
                    graphics_.set_blending(true);
                    graphics_.set_blend_factors(9, 1, 9, 1);
                }
                begun = true;
                const Graphics::Plain plain = graphics_.plain();
                const float left = static_cast<float>(room->left) + x, top = static_cast<float>(room->top) + y;
                Vertex* to = graphics_.quads(kFine * kFine, plain.texture);
                for (int at = 0; at < kFine * kFine; at++) {
                    const int across = at % kFine, down = at / kFine;
                    const auto put = [&](int right, int below) {
                        const uint32_t colour = colour_of(dark[down + below][across + right], is_small);
                        *to++ = {left + static_cast<float>(across + right) * kPiece, top + static_cast<float>(down + below) * kPiece, colour, plain.u, plain.v};
                    };
                    put(0, 0), put(1, 0), put(1, 1), put(0, 1);
                }
            }
        }
    }
    if (!begun) return;
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.set_blending(false);
}

}  // namespace beyond
