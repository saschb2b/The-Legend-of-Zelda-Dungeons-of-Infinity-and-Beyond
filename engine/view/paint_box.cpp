#include "view/paint_box.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "view/atlas.h"
#include "view/props.h"
#include "view/shader_tools.h"
#include "view/snow.h"
#include "view/wall_stones.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

constexpr uint32_t kColoursThere[] = {
    0xC4EEC2, 0xB2E8B0, 0x7ABA8A, 0x528068, 0x283028,
    0xB8B088, 0xB89868, 0x987850, 0x705840, 0x605030, 0xA89060, 0x887040,
    0x406888, 0x284860, 0x905050, 0x683838, 0x489848, 0x307030,
    0xD8B868, 0xB89060, 0x906848, 0x808090, 0x605870, 0x405050,
    0x3C3CFF, 0x66CC99, 0x99FFCC, 0xCC9966, 0x996666, 0xCC9999, 0x663333, 0x333333,
    0xF0D0AE, 0xE0B070, 0x51402F, 0x996633,
    0xF1F1F1, 0xC0C0C0, 0x73A5C6, 0x31739C, 0xCEB5AD, 0xBD9C94,
    0x807880, 0xC0B0B0, 0x2449B4, 0x6989E3, 0x102150,
    0x784048, 0xC0B8A8, 0x986840, 0xB82020, 0xD89800, 0x58B000, 0x307820,
    0xA5A5A5, 0xE7E7E7, 0x5A5A5A, 0x2A2424, 0xAD9C6B, 0xEFD6A5, 0x847329, 0xC87848, 0xD8B028, 0x9C524A,
    0xE8406C, 0xD03830, 0xA884F3, 0xEAADED, 0xF79617, 0x0EAF9B, 0x1EBC73, 0xC7DCD0, 0x4D9BE6, 0x3E3546, 0x7F708A, 0x694F62, 0xCDDF6C,
    0x988A74, 0x645A4C, 0xC8A860,
    0x4A0C0A, 0x7C1C08, 0x94460E, 0xA87420, 0x8A8078,
    0x161110, 0x2C2420, 0x3F5532,
    0xFF78DC, 0x70FCF0,
    0xD0C8A0, 0xA87438,
    0x989030, 0x888040, 0xB8AC50, 0x6C8054, 0xB0BC84,
    0xC81E2C, 0xFF6270, 0xFF9CA8,
    0xA0E0C6, 0x7CC4A0, 0x7A3A2A, 0xB87A4A, 0x5C587A, 0x7C809C,
    kSnowColour, kIceColour,
};
static_assert(std::size(kColoursThere) == PaintBox::kTops);
constexpr int kWidth = PaintBox::kColours * PaintBox::kField, kHeight = PaintBox::kField;
// No light but that of lamps gets to the tops of walls, and what a room's relief shows there is darker than its colour (relief_shaders.h).
constexpr double kOfTops = 0.48;
// The tone of a wall's top, with some of what grows on it or lies there (wall_styles.h)
uint32_t top_of(int kind) {
    const WallGrowth growth = wall_growth(kind);
    const uint32_t bare = WallStones::colour_of_tops(kind);
    const double much = growth.low ? 0 : static_cast<double>(growth.much) * 0.3;
    uint32_t colour = 0;
    for (const auto& [shift, grown] : {std::pair{16, growth.red}, {8, growth.green}, {0, growth.blue}}) {
        colour |= static_cast<uint32_t>(std::clamp((bare >> shift & 255) * (1 + (static_cast<double>(grown) - 1) * much) * kOfTops, 0.0, 255.0)) << shift;
    }
    return colour;
}
static_assert(kWidth <= Atlas::kCanvasWidth && kHeight <= Atlas::kPaintsHeight);

}  // namespace

Pixels PaintBox::picture() {
    Pixels picture;
    picture.width = kWidth;
    picture.height = kHeight;
    for (int at = 0; at < kWidth * kHeight; at++) {
        const int which = at % kWidth / kField;
        const int tone = which - kWalls;
        const uint32_t colour = tone >= 0 ? wall_colour(tone / kTones, tone % kTones) : which >= kTops ? top_of(which - kTops) : kColoursThere[which];
        for (const int shift : {16, 8, 0}) picture.rgba.push_back(static_cast<uint8_t>(colour >> shift & 255));
        picture.rgba.push_back(255);
    }
    return picture;
}

void PaintBox::open() { texture_ = graphics_.add_texture(picture()); }

void PaintBox::close() {
    if (texture_) graphics_.remove_texture(texture_);
    texture_ = 0;
}

void PaintBox::lay() const {
    graphics_.set_view(0, 0, kWidth, kHeight, {0, Atlas::kPaints, kWidth, kHeight});
    put_picture(graphics_, texture_, {0, 0, kWidth, kHeight});
}

Modeller::Paint painted(PaintBox::Colour colour, Matter::Kind matter, double light, double foot, uint8_t flags) {
    constexpr double kMiddle = PaintBox::kField / 2 + 0.5;
    return {static_cast<double>(Props::kOnCanvas) + colour * PaintBox::kField + kMiddle, Atlas::kPaints + kMiddle, matter, light, foot, flags};
}

Modeller::Paint wall_paint(int kind, int tone, double light) {
    constexpr double kSmooth = 0.25;
    Modeller::Paint paint = painted(PaintBox::of_wall(kind, tone), Matter::kStone, light);
    if (wall_roughness(kind) < 1) paint.row -= kSmooth;
    return paint;
}

}  // namespace beyond
