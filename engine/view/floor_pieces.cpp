#include "view/floor_pieces.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/ground_painter.h"
#include "view/ground_pieces.h"
#include "view/shader_tools.h"
#include "view/skin_painter.h"
#include "view/skin_texture.h"

namespace beyond {

namespace {

constexpr int kSide = GroundPieces::kSide, kCount = GroundPieces::kCount;
constexpr int kLights = 12;                          // pictures of a warp, one for each part of the way of its light
constexpr int kAcross = kCount > kLights ? kCount : kLights;

uint8_t byte_of(float number) { return static_cast<uint8_t>(std::clamp(number, 0.0f, 255.0f) + 0.5f); }

// So bright is what lies that far from the middle of a warp. The light needs three rings for its way.
float light_at(float far, float phase) {
    const float way = far / (3 * GroundPieces::kRing) - phase, behind = std::fabs(way - std::floor(way) - 0.5f) * 2;  // 1 where it is
    return 0.40f + 1.15f * soft_step(0.45f, 1.0f, behind);
}

}  // namespace

FloorPieces::FloorPieces(Graphics& graphics, const Grit& grit) : graphics_(graphics), grit_(grit) {}
FloorPieces::~FloorPieces() = default;

void FloorPieces::open(bool is_full) {
    close();
    is_full_ = is_full;
    painter_ = std::make_unique<GroundPainter>(GroundPieces::plan(), grit_, is_full ? SkinPainter::kBestFine : SkinPainter::kLightFine, !is_full);
}

bool FloorPieces::prepare() {
    if (!painter_) return false;
    if (!painter_->step()) take_pictures();
    return true;
}

void FloorPieces::take_pictures() {
    const int fine = is_full_ ? SkinPainter::kBestFine : SkinPainter::kLightFine;
    const Pixels picture = painter_->take_picture();
    GroundSkin skin = painter_->take_skin();
    painter_.reset();
    Pixels pictures{kAcross * kSide, 2 * kSide, std::vector<uint8_t>(static_cast<size_t>(kAcross * kSide * 2 * kSide * 4), 255)};
    for (int at = 0; at < pictures.width * pictures.height; at++) {
        const int x = at % pictures.width, y = at / pictures.width % kSide, light = at / pictures.width >= kSide ? x / kSide : -1;
        if (light >= kLights || (light < 0 && x >= picture.width)) continue;
        const int column = light < 0 ? x : (GroundStyle::kWarp - GroundStyle::kPieces) * kSide + x % kSide;
        const uint8_t* const from = &picture.rgba[static_cast<size_t>((y * picture.width + column) * 4)];
        float bright = 1;
        if (light >= 0) {
            bright = light_at(GroundPieces::far(static_cast<float>(x % kSide) + 0.5f, static_cast<float>(y) + 0.5f), static_cast<float>(light) / kLights);
        }
        if (!is_full_) {
            // What the skin says about each texel goes into the picture.
            uint32_t sum = 0;
            for (int i = 0; i < fine * fine; i++) sum += skin.texel(column * fine + i % fine, y * fine + i / fine) >> 24;
            bright *= static_cast<float>(sum) / static_cast<float>(128 * fine * fine);
        }
        for (int part = 0; part < 3; part++) pictures.rgba[static_cast<size_t>(at * 4 + part)] = byte_of(static_cast<float>(from[part]) * bright);
    }
    pictures_ = graphics_.add_texture(pictures);
    if (is_full_) {
        skins_ = graphics_.add_texture({skin.width, skin.height, std::move(skin.rgba)});
        return;
    }
    std::vector<uint16_t> small(kCount);
    for (int i = 0; i < kCount; i++) small[static_cast<size_t>(i)] = style_of(GroundStyle::kPieces + i).moves ? kSmallOwnColours : kSmallLevelTexel;
    skins_ = graphics_.add_small_texture(kCount, 1, small.data());
}

void FloorPieces::close() {
    for (int* const texture : {&pictures_, &skins_}) {
        if (*texture) graphics_.remove_texture(*texture);
        *texture = 0;
    }
    painter_.reset();
}

void FloorPieces::lay(const FloorPiece& piece) {
    while (prepare()) {}
    if (!pictures_) return;
    const int column = piece.kind - GroundStyle::kPieces, moves = style_of(piece.kind).moves;
    if (piece.kind == GroundStyle::kWarp) return fill(pictures_, piece.part, static_cast<int>(piece.phase * kLights) % kLights, 1, kAcross, 2, 0, false);
    // To the right and down the pattern comes from the other side.
    const float gone = is_full_ || !moves ? 0 : std::floor(moves % 2 ? piece.phase : GroundPieces::kStep - piece.phase);
    fill(pictures_, piece.part, column, 0, kAcross, 2, gone, moves > 2);
}

bool FloorPieces::draw_skin(int kind, const Rectangle& part) const {
    if (!skins_) return false;
    fill(skins_, part, kind - GroundStyle::kPieces, 0, kCount, 1, 0, false);
    return true;
}

void FloorPieces::fill(int texture, const Rectangle& part, int column, int row, int columns, int rows, float gone, bool is_across) const {
    // Where the pattern has moved each square has two pieces: one that begins further on, and the beginning of the pattern after that.
    const float cuts[] = {0, kSide - gone, kSide};
    for (float top = part.top; top < part.bottom; top += kSide) {
        for (float left = part.left; left < part.right; left += kSide) {
            for (int i = 0; i < (gone > 0 ? 2 : 1); i++) {
                const float from = cuts[i], to = gone > 0 ? cuts[i + 1] : kSide, move = i == 0 ? gone : gone - kSide;
                Rectangle place = is_across ? Rectangle{from, 0, to, kSide} : Rectangle{0, from, kSide, to};
                place.right = std::min(place.right, part.right - left), place.bottom = std::min(place.bottom, part.bottom - top);
                if (place.right <= place.left || place.bottom <= place.top) continue;
                const float u = static_cast<float>(column * kSide) + (is_across ? move : 0), v = static_cast<float>(row * kSide) + (is_across ? 0 : move);
                const float across = 1 / static_cast<float>(columns * kSide), down = 1 / static_cast<float>(rows * kSide);
                put_part(graphics_, texture, {left + place.left, top + place.top, left + place.right, top + place.bottom},
                         {(u + place.left) * across, (v + place.top) * down, (u + place.right) * across, (v + place.bottom) * down});
            }
        }
    }
}

}  // namespace beyond
