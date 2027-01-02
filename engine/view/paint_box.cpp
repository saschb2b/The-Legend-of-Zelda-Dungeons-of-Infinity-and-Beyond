#include "view/paint_box.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/atlas.h"
#include "view/corner_light.h"
#include "view/model_files.h"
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
    0xE4781C, 0xC8501A, 0xECA038, 0x6E2C12, 0xF6CE7C, 0x6C7A38, 0xD89A2A,
    0xC27A30, 0xFCB624,
};
static_assert(std::size(kColoursThere) == PaintBox::kTops);
constexpr uint32_t kSecondRow[] = {0x302E20, 0x445C34, 0x564C62, 0x928A38, 0x17271A, 0x0C160E, 0xCFFFFB, 0xA5C9CC,
                                      0xDCA42A, 0x2F1C1E, 0xBB8450, 0x84393A, 0x4C302C};
static_assert(std::size(kSecondRow) == PaintBox::kPlates - PaintBox::kOfWood);
constexpr int kWidth = PaintBox::kPerRow * PaintBox::kField, kHeight = PaintBox::kRows * PaintBox::kField;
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
// So far does each tint go in the two ways in which stones differ.
constexpr float kInOneWay[PaintBox::kTints] = {-0.85f, 0.80f, -0.35f, 0.40f}, kInTheOther[PaintBox::kTints] = {0.45f, 0.35f, -0.85f, -0.60f};
uint32_t tint_of(int kind, int tint) {
    const StoneVariety variety = stone_variety(kind);
    const uint32_t own = wall_colour(kind, own_tone(kind, kTones / 2));
    uint32_t colour = 0;
    for (int i = 0; i < 3; i++) {
        const int shift = 16 - 8 * i;
        const float part = 1 + variety.one[i] * kInOneWay[tint] + variety.other[i] * kInTheOther[tint];
        colour |= static_cast<uint32_t>(std::clamp(static_cast<float>(own >> shift & 255) * part + 0.5f, 0.0f, 255.0f)) << shift;
    }
    return colour;
}
uint32_t of_house(int house, int which) { return which < kTones ? wall_colour(kHouseWalls + house, which) : tint_of(kHouseWalls + house, which - kTones); }
// The plate below a pot is of grey stone, as light in every room, and has a third of the hue of the walls around it. So it belongs there, and yet it is not a piece of the floor.
// Beside gold a blue stone looks lighter than any other, so between blue walls it has less light, so much that one sees a tenth less of it.
uint32_t plate_of(int kind, bool edge) {
    constexpr double kStone = 0x90, kEdge = 0xAA, kMuch = 0.35, kMost = 0.16, kOfBlue = 0.24, kLess = 0.12;
    if (kind >= kAllWalls) kind = -1;
    const uint32_t wall = kind < 0 ? 0x808080 : wall_colour(kind, own_tone(kind, kTones / 2));
    const auto part_of = [&](int shift) { return static_cast<double>(wall >> shift & 255); };
    const double grey = std::max(0.30 * part_of(16) + 0.59 * part_of(8) + 0.11 * part_of(0), 1.0);
    const double light = (edge ? kEdge : kStone) * (1 - std::clamp(kOfBlue * (part_of(0) / grey - 1), 0.0, kLess));
    uint32_t colour = 0;
    for (const int shift : {16, 8, 0}) {
        const double hue = std::clamp(kMuch * (part_of(shift) / grey - 1), -kMost, kMost);
        colour |= static_cast<uint32_t>(light * (1 + hue) + 0.5) << shift;
    }
    return colour;
}
static_assert(kWidth <= Atlas::kCanvasWidth && kHeight <= Atlas::kPaintsHeight);

}  // namespace

Pixels PaintBox::picture() {
    uint32_t colours[kTops];
    for (int i = 0; i < kTops; i++) colours[i] = ModelFiles::swatch(i, kColoursThere[i]);
    Pixels picture;
    picture.width = kWidth;
    picture.height = kHeight;
    for (int at = 0; at < kWidth * kHeight; at++) {
        const int which = at % kWidth / kField + at / kWidth / kField * kPerRow;
        const int tone = which - kWalls, tint = which - kOfOneStone, house = which - kOfHouses;
        const uint32_t colour = which >= kColours ? 0 : which >= kPlates ? plate_of((which - kPlates) / 2, (which - kPlates) % 2) : which >= kOfWood ? kSecondRow[which - kOfWood] : house >= 0 ? of_house(house / (kTones + kTints), house % (kTones + kTints)) : tint >= 0 ? tint_of(tint / kTints, tint % kTints) : tone >= 0 ? wall_colour(tone / kTones, tone % kTones) : which >= kTops ? top_of(which - kTops) : colours[which];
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
    return {static_cast<double>(Props::kOnCanvas) + (colour % PaintBox::kPerRow) * PaintBox::kField + kMiddle,
            Atlas::kPaints + (colour / PaintBox::kPerRow) * PaintBox::kField + kMiddle, matter, light, foot, flags};
}

int first_haze() { return Atlas::kPaints + PaintBox::kField; }

ShadePaint haze_of(PaintBox::Colour colour) {
    const Modeller::Paint paint = painted(colour, Matter::kShade);
    return {static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)};
}

Modeller::Paint of_window(Modeller::Paint paint, double sleeps, bool only_at_night) {
    paint.column += std::clamp(sleeps, 0.0, 1.0) - 1;
    paint.row -= only_at_night ? 2 : 1;
    return paint;
}

Modeller::Paint wall_paint(int kind, int tone, double light) {
    constexpr double kSmooth = 0.25;
    Modeller::Paint paint = painted(PaintBox::of_wall(kind, tone), Matter::kStone, light);
    if (wall_roughness(kind) < 1) paint.row -= kSmooth;
    return paint;
}

constexpr double kLitFromAbove = 0.25, kInTheOpen = 0.75;
Modeller::Paint toned_paint(int kind, int tone, double light, bool lies) {
    Modeller::Paint paint = wall_paint(kind, tone, light);
    if (!lies) paint.column -= kLitFromAbove;
    return paint;
}

Modeller::Paint own_paint(int kind, double light, bool lies) {
    constexpr int kMiddle = 2;
    return toned_paint(kind, own_tone(kind, kMiddle), light, lies);
}

Modeller::Paint tinted(int kind, const Modeller::Paint& own, double dice) {
    const int which = static_cast<int>(dice * (PaintBox::kTints + 1)) - 1, colour = PaintBox::of_wall(kind, own_tone(kind, kTones / 2));
    const bool is_own = static_cast<int>(own.column - static_cast<double>(Props::kOnCanvas)) / PaintBox::kField == colour;
    if (which < 0 || !is_own || stone_variety(kind).is_even()) return own;
    Modeller::Paint paint = own;
    paint.column += (PaintBox::of_one_stone(kind, std::min(which, PaintBox::kTints - 1)) - colour) * PaintBox::kField;
    return paint;
}

Modeller::Paint open_paint(int kind, double light) {
    Modeller::Paint paint = own_paint(kind, light, true);
    paint.column -= kInTheOpen;
    return paint;
}

bool is_lit_from_above(double column) { return column - std::floor(column) == kLitFromAbove; }
double column_by_light(double column, double much) {
    constexpr double kNone = 2.6, kAll = 3.4;  // of the pixels of its field, one of which all others show in the middle
    return std::floor(column / PaintBox::kField) * PaintBox::kField + kNone + (kAll - kNone) * much;
}

}  // namespace beyond
