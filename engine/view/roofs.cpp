#include "view/roofs.h"

#include <algorithm>

#include "view/flora.h"
#include "view/season_leaves.h"
#include "view/shader_tools.h"
#include "view/wall_styles.h"

namespace beyond {

void Roofs::open() {
    canvas_ = graphics_.add_surface(kCells * kSide, kSide);
    std::fill(std::begin(laid_), std::end(laid_), 0);
    std::fill(std::begin(flat_laid_), std::end(flat_laid_), 0);
    std::fill(std::begin(flat_stones_), std::end(flat_stones_), 0);
    flat_rampart_ = 0;
}

void Roofs::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void Roofs::take(TileMap& map, float x, float y, int64_t time) {
    if (graphics_.is_blank(canvas_)) std::fill(std::begin(taken_), std::end(taken_), 0);
    rooms_.each([&](const RoomModel& room) {
        const int cell = cell_of(room);
        if (room.roof_row < 0 || room.stones || taken_[cell] == room.serial) return;
        taken_[cell] = room.serial;
        graphics_.set_target(canvas_);
        for (int copy = 0; copy < 9; copy++) {
            const Area to{cell * kSide + copy % 3 * kTile, copy / 3 * kTile, kTile, kTile};
            graphics_.set_view(static_cast<float>(room.left + room.roof_column * kTile), static_cast<float>(room.top + room.roof_row * kTile), kTile, kTile, to);
            graphics_.clear(0);
            map.draw(x, y, time);
        }
        graphics_.reset_target();
    });
}

void Roofs::lay(bool flat_kept) {
    constexpr float kFrom = -WallStones::kMargin, kWidth = WallStones::kWidth, kHeight = WallStones::kHeight;
    if (!flat_kept) {
        std::fill(std::begin(flat_laid_), std::end(flat_laid_), 0);
        std::fill(std::begin(flat_stones_), std::end(flat_stones_), 0);
        flat_rampart_ = 0;
    }
    has_rampart_ = false;
    for (int& serial : laid_) {
        bool is_there = false;
        rooms_.each([&](const RoomModel& room) { is_there |= room.serial == serial; });
        if (!is_there) serial = 0;
    }
    rooms_.each([&](const RoomModel& room) {
        if (room.rampart) {
            has_rampart_ = true;
            if (flat_rampart_ != room.rampart) {
                constexpr int kAcross = RampartStones::kWidth, kDown = RampartStones::kHeight;
                const Area area{Atlas::kRampart, Atlas::kRoofsTop, kAcross, kDown};
                graphics_.set_view(0, 0, kAcross, kDown, area);
                if (flat_kept) {
                    graphics_.set_clip(area);
                    graphics_.clear(0);
                    graphics_.set_clip({});
                }
                put_picture(graphics_, room.rampart, {0, 0, kAcross, kDown});
                flat_rampart_ = room.rampart;
            }
        }
        if (room.relief.meadow) return;
        int* place = std::find(std::begin(laid_), std::end(laid_), room.serial);
        if (place == std::end(laid_)) place = std::find(std::begin(laid_), std::end(laid_), 0);
        if (place == std::end(laid_)) return;
        *place = room.serial;
        const size_t slot = static_cast<size_t>(place - laid_);
        if (flat_kept && flat_laid_[slot] == room.serial && flat_stones_[slot] == room.stones) return;
        const Area area{static_cast<int>(slot) * WallStones::kWidth, Atlas::kRoofsTop, WallStones::kWidth, WallStones::kHeight};
        graphics_.set_view(kFrom, kFrom, kWidth, kHeight, area);
        if (flat_kept) {
            graphics_.set_clip(area);
            graphics_.clear(0);
            graphics_.set_clip({});
        }
        flat_laid_[slot] = room.serial;
        flat_stones_[slot] = room.stones;
        if (room.stones) {
            put_picture(graphics_, room.stones, {kFrom, kFrom, kFrom + kWidth, kFrom + kHeight});
            return;
        }
        constexpr float kPart = 1.0f / kCells;
        const float left = static_cast<float>(cell_of(room)) * kPart;
        for (int y = -kSide; y < WallStones::kHeight; y += kSide) {
            for (int x = -kSide; x < WallStones::kWidth; x += kSide) {
                const float across = static_cast<float>(x), down = static_cast<float>(y);
                put_part(graphics_, canvas_, {across, down, across + kSide, down + kSide}, {left, 0, left + kPart, 1});
            }
        }
    });
}

Roofs::Place Roofs::place_of(const RoomModel& room) const {
    if (room.relief.meadow) {
        const float season = turf_in(room.season);
        return {is_crag(room.relief.wall_kind) ? kOnRock : kUnderTheSky, room.snows ? 2.0f : season > 0 ? season : flora_of(room.floor).wayside.still ? 1.0f : 0.0f};
    }
    const auto cell = std::find(laid_, laid_ + Atlas::kRoofs - 1, room.serial) - laid_;  // the last one if there are too many
    return {static_cast<float>(cell * WallStones::kWidth + WallStones::kMargin), static_cast<float>(Atlas::kRoofsTop + WallStones::kMargin)};
}

}  // namespace beyond
