#include "draw/tiles.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "draw/drawing.h"

namespace beyond {

bool TileSet::find(uint32_t tile, int frame, float u[4], float v[4]) const {
    if (!order || frame < 0 || frame >= frames) return false;
    const size_t place = static_cast<size_t>(tile & kTileNumber) * static_cast<size_t>(frames) + static_cast<size_t>(frame);
    if ((tile & kTileNumber) == 0 || place >= order->size()) return false;
    const int picture = static_cast<int>((*order)[place]);
    float left_u = left + static_cast<float>(picture % columns) * right_by, right_u = left_u + width;
    float top_v = top + static_cast<float>(picture / columns) * down_by, bottom_v = top_v + height;
    if (tile & kTileMirrored) std::swap(left_u, right_u);
    if (tile & kTileFlipped) std::swap(top_v, bottom_v);
    const float around_u[] = {left_u, right_u, right_u, left_u}, around_v[] = {top_v, top_v, bottom_v, bottom_v};
    const int turn = tile & kTileTurned ? 3 : 0;  // clockwise, after mirroring: the lower left corner comes to the top left
    for (int corner = 0; corner < 4; corner++) {
        u[corner] = around_u[(corner + turn) % 4];
        v[corner] = around_v[(corner + turn) % 4];
    }
    return true;
}

void Drawing::add_file_tile_sets(const Game& game) {
    for (const Game::Tileset& from : game.tilesets) {
        TileSet set;
        if (from.picture >= 0) {
            const Picture picture = make_picture(game.texture_items[static_cast<size_t>(from.picture)]);
            const float u = (picture.u2 - picture.u1) / picture.width, v = (picture.v2 - picture.v1) / picture.height;
            set.texture = picture.texture;
            set.width = static_cast<float>(from.tile_width) * u;
            set.height = static_cast<float>(from.tile_height) * v;
            set.left = picture.u1 + (static_cast<float>(from.border_x) - picture.left) * u;
            set.top = picture.v1 + (static_cast<float>(from.border_y) - picture.top) * v;
            set.right_by = static_cast<float>(from.tile_width + 2 * from.border_x) * u;
            set.down_by = static_cast<float>(from.tile_height + 2 * from.border_y) * v;
        }
        set.tile_width = static_cast<float>(from.tile_width);
        set.tile_height = static_cast<float>(from.tile_height);
        set.columns = from.columns;
        set.frames = std::max(from.frames, 1);
        set.frame_length = std::max<int64_t>(from.frame_length_us, 1);
        set.order = &from.tile_ids;
        const size_t frames = static_cast<size_t>(set.frames);
        for (size_t first = 0; first + frames <= from.tile_ids.size(); first += frames) {
            const auto begin = from.tile_ids.begin() + static_cast<ptrdiff_t>(first), end = begin + set.frames;
            set.moving.push_back(std::any_of(begin, end, [&](uint32_t picture) { return picture != *begin; }));
        }
        tile_sets_.push_back(std::move(set));
    }
}

const TileSet* Drawing::find_tile_set(int tile_set) const {
    return tile_set >= 0 && static_cast<size_t>(tile_set) < tile_sets_.size() ? &tile_sets_[static_cast<size_t>(tile_set)] : nullptr;
}

TileMap::TileMap(Graphics& graphics, const TileSet& set, int columns, int rows, std::vector<uint32_t> tiles)
    : graphics_(graphics), set_(set), columns_(std::max(columns, 0)), rows_(std::max(rows, 0)), tiles_(std::move(tiles)) {
    tiles_.resize(static_cast<size_t>(columns_) * static_cast<size_t>(rows_));
}

TileMap::~TileMap() {
    for (const Window& window : windows_) graphics_.remove_block(window.block);
}

int TileMap::get(int column, int row) const {
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return -1;
    return static_cast<int>(tiles_[static_cast<size_t>(row) * static_cast<size_t>(columns_) + static_cast<size_t>(column)]);
}

void TileMap::put(int column, int row, uint32_t tile) {
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return;
    uint32_t& old = tiles_[static_cast<size_t>(row) * static_cast<size_t>(columns_) + static_cast<size_t>(column)];
    if (old == tile) return;
    old = tile;
    changes_++;
    for (Window& window : windows_) {
        if (column >= window.left && column < window.right && row >= window.top && row < window.bottom) window.outdated = true;
    }
}

void TileMap::fill(uint32_t tile) {
    std::fill(tiles_.begin(), tiles_.end(), tile);
    changes_++;
    for (Window& window : windows_) window.outdated = true;
}

void TileMap::draw(float x, float y, int64_t time, const TileChoice& choice) {
    const Rectangle seen = graphics_.visible();
    const auto within = [](float number, int most) { return number > 0 ? static_cast<int>(std::min(number, static_cast<float>(most))) : 0; };
    const float wide = set_.tile_width, high = set_.tile_height;
    const int left = within(std::floor((seen.left - x) / wide), columns_), right = within(std::ceil((seen.right - x) / wide), columns_);
    const int top = within(std::floor((seen.top - y) / high), rows_), bottom = within(std::ceil((seen.bottom - y) / high), rows_);
    if (left >= right || top >= bottom) return;  // also where the view only touches it

    const auto holds = [&](const Window& window) {
        return window.x == x && window.y == y && window.choice == choice && window.left <= left && window.right >= right &&
               window.top <= top && window.bottom >= bottom;
    };
    auto found = std::find_if(windows_.begin(), windows_.end(), holds);
    if (found == windows_.end()) {
        // What has the same choice with another version will not be asked for again: take its place before making a new one.
        const auto older = [&](const Window& window) {
            return window.used > 0 && window.choice.self == choice.self && window.choice.choose == choice.choose && window.choice.version != choice.version;
        };
        found = std::find_if(windows_.begin(), windows_.end(), older);
        if (found == windows_.end()) {
            found = std::min_element(windows_.begin(), windows_.end(), [](const Window& a, const Window& b) { return a.used < b.used; });
            constexpr size_t kMost = 32;
            const bool all_in_use = found->used > 0 && draws_ - found->used < windows_.size();  // the oldest one has been drawn a moment ago, and will be again
            if (all_in_use && windows_.size() < kMost) found = windows_.insert(windows_.end(), Window{});
        }
        constexpr int kMargin = 8;  // tiles that the view can move on before all of this is done again
        *found = {found->block, std::max(left - kMargin, 0), std::max(top - kMargin, 0), std::min(right + kMargin, columns_),
                  std::min(bottom + kMargin, rows_), x, y, choice};
    }
    Window& window = *found;
    window.used = ++draws_;
    const int frame = set_.frame_at(time);
    if (window.outdated || (window.moving && window.frame != frame)) {
        window.frame = frame;
        build(window);
    }
    graphics_.draw_block(window.block, set_.texture);
}

void TileMap::build(Window& window) {
    window.outdated = window.moving = false;
    vertices_.clear();
    for (int row = window.top; row < window.bottom; row++) {
        for (int column = window.left; column < window.right; column++) {
            uint32_t tile = static_cast<uint32_t>(get(column, row));
            if (window.choice.choose) tile = window.choice.choose(window.choice.self, column, row, tile);
            float u[4], v[4];
            if (!set_.find(tile, window.frame, u, v)) continue;
            window.moving = window.moving || set_.moving[tile & kTileNumber];
            const float left = window.x + static_cast<float>(column) * set_.tile_width, right = left + set_.tile_width;
            const float top = window.y + static_cast<float>(row) * set_.tile_height, bottom = top + set_.tile_height;
            vertices_.push_back({left, top, 0xffffffff, u[0], v[0]});
            vertices_.push_back({right, top, 0xffffffff, u[1], v[1]});
            vertices_.push_back({right, bottom, 0xffffffff, u[2], v[2]});
            vertices_.push_back({left, bottom, 0xffffffff, u[3], v[3]});
        }
    }
    if (window.block == 0) window.block = graphics_.add_block();
    graphics_.fill_block(window.block, vertices_.data(), static_cast<int>(vertices_.size() / 4));
}

}  // namespace beyond
