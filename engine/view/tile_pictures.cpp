#include "view/tile_pictures.h"

#include <algorithm>

#include "view/matter.h"

namespace beyond {

namespace {
constexpr int kAcross = 128, kPixels = kTile * kTile;  // pictures side by side, and pixels of one
constexpr uint32_t kHides = 128;                       // from here on a pixel hides what is below it

// Where in its picture a pixel of a tile is. Turned clockwise after mirroring: the lower left corner comes to the top left.
struct Lying {
    explicit Lying(uint32_t tile) : mirrored(tile & kTileMirrored ? kTile - 1 : 0), flipped(tile & kTileFlipped ? kTile - 1 : 0), turned(tile & kTileTurned) {}
    int at(int x, int y) const { return ((turned ? kTile - 1 - x : y) ^ flipped) * kTile + ((turned ? y : x) ^ mirrored); }
    int mirrored, flipped;
    bool turned;
};
}  // namespace

void TilePictures::read(Graphics& graphics, const TileSet& set) {
    const size_t frames = static_cast<size_t>(set.frames), tiles = set.order->size() / frames;
    order_.clear();
    uint32_t most = 0;
    for (size_t tile = 0; tile < tiles; tile++) {
        order_.push_back((*set.order)[tile * frames]);
        most = std::max(most, order_.back());
    }
    moving_ = set.moving;
#if defined(__3DS__)
    if (set.left == 0 && set.top == 0 && set.right_by == set.width && set.down_by == set.height) {
        graphics_ = &graphics;
        texture_ = set.texture;
        columns_ = set.columns;
        cached_.assign(256, UINT32_MAX);
        pixels_.resize(cached_.size() * kPixels);
        return;
    }
    graphics_ = nullptr;
#endif
    const int count = static_cast<int>(most) + 1, rows = (count + kAcross - 1) / kAcross;
    const Graphics::Settings before = graphics.settings();
    const int canvas = graphics.add_surface(kAcross * kTile, rows * kTile);
    graphics.set_target(canvas);
    graphics.set_shader(-1);
    graphics.set_filter(false);
    graphics.set_blending(false);
    graphics.set_colour_writes(true, true, true, true);
    for (int first = 0; first < count; first += Graphics::kMostQuads) {
        const int many = std::min(count - first, Graphics::kMostQuads);
        Vertex* corner = graphics.quads(many, set.texture);
        for (int picture = first; picture < first + many; picture++) {
            const float x = static_cast<float>(picture % kAcross * kTile), y = static_cast<float>(picture / kAcross * kTile), side = static_cast<float>(kTile);
            const float u = set.left + static_cast<float>(picture % set.columns) * set.right_by, v = set.top + static_cast<float>(picture / set.columns) * set.down_by;
            *corner++ = {x, y, 0xffffffff, u, v};
            *corner++ = {x + side, y, 0xffffffff, u + set.width, v};
            *corner++ = {x + side, y + side, 0xffffffff, u + set.width, v + set.height};
            *corner++ = {x, y + side, 0xffffffff, u, v + set.height};
        }
    }
    graphics.reset_target();
    std::vector<uint8_t> all(static_cast<size_t>(kAcross * kTile * rows * kTile * 4));
    graphics.read(canvas, {0, 0, kAcross * kTile, rows * kTile}, all.data());
    graphics.remove_texture(canvas);
    graphics.set_settings(before);
    pixels_.resize(static_cast<size_t>(count) * kPixels);
    for (int at = 0; at < count * kPixels; at++) {
        const int picture = at / kPixels, x = picture % kAcross * kTile + at % kTile, y = picture / kAcross * kTile + at % kPixels / kTile;
        const uint8_t* const from = &all[static_cast<size_t>((y * kAcross * kTile + x) * 4)];
        pixels_[static_cast<size_t>(at)] = from[3] == 0 ? 0 : static_cast<uint32_t>(from[0] | from[1] << 8 | from[2] << 16 | from[3] << 24);
    }
}

void TilePictures::read(const Pixels& sheet, int columns) {
#if defined(__3DS__)
    graphics_ = nullptr;
#endif
    const int count = columns * (sheet.height / kTile);
    moving_.assign(static_cast<size_t>(count), false);
    order_.clear();
    pixels_.clear();
    for (int tile = 0; tile < count; tile++) {
        order_.push_back(static_cast<uint32_t>(tile));
        for (int at = 0; at < kPixels; at++) {
            const int x = tile % columns * kTile + at % kTile, y = tile / columns * kTile + at / kTile;
            const uint8_t* const from = &sheet.rgba[static_cast<size_t>((y * sheet.width + x) * 4)];
            pixels_.push_back(from[3] == 0 ? 0 : static_cast<uint32_t>(from[0] | from[1] << 8 | from[2] << 16 | from[3] << 24));
        }
    }
}

const uint32_t* TilePictures::picture_of(uint32_t number) const {
    const auto picture = order_[number];
#if defined(__3DS__)
    if (graphics_) {
        const size_t slot = picture % cached_.size();
        auto* const pixels = &pixels_[slot * kPixels];
        if (cached_[slot] != picture) {
            cached_[slot] = picture;
            const int id = static_cast<int>(picture);
            graphics_->read_tile(texture_, {id % columns_ * kTile, id / columns_ * kTile, kTile, kTile}, pixels);
            for (int i = 0; i < kPixels; ++i) if (!(pixels[i] >> 24)) pixels[i] = 0;
        }
        return pixels;
    }
#endif
    return &pixels_[static_cast<size_t>(picture) * kPixels];
}

uint32_t TilePictures::pixel(uint32_t tile, int x, int y) const {
    const uint32_t number = tile & kTileNumber;
    return number == 0 || number >= order_.size() ? 0 : picture_of(number)[Lying(tile).at(x, y)];
}

bool TilePictures::has(uint32_t tile, int x, int y) const { return pixel(tile, x, y) >> 24 >= kHides; }

void TilePictures::lay(uint32_t tile, uint8_t hand, uint8_t map, uint32_t* to, uint8_t* hands, uint8_t* maps, size_t stride) const {
    const uint32_t number = tile & kTileNumber;
    if (number == 0 || number >= order_.size()) return;
    const uint32_t* const from = picture_of(number);
    const Lying lying(tile);
    for (int y = 0; y < kTile; y++) {
        for (int x = 0; x < kTile; x++) {
            const uint32_t pixel = from[lying.at(x, y)];
            if (pixel >> 24 < kHides) continue;
            const size_t place = static_cast<size_t>(y) * stride + static_cast<size_t>(x);
            to[place] = pixel;
            maps[place] = map;
            if (hand != Matter::kNone) hands[place] = hand;
        }
    }
}

}  // namespace beyond
