#include "view/paint_box.h"

#include <iterator>

#include "view/atlas.h"
#include "view/props.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr uint32_t kColoursThere[] = {
    0xD0F0D0, 0xB0E8B8, 0x78B890, 0x508070, 0x283028,
    0xB8B088, 0xB89868, 0x987850, 0x705840, 0x605030, 0xA89060, 0x887040,
    0x406888, 0x284860, 0x905050, 0x683838, 0x489848, 0x307030,
    0xD8B868, 0xB89060, 0x906848, 0x808090, 0x605870, 0x405050,
    0x4030C8, 0x66CC99, 0x99FFCC, 0xCC9966, 0x996666, 0xCC9999, 0x663333, 0x333333,
};
static_assert(std::size(kColoursThere) == PaintBox::kColours);
constexpr int kWidth = PaintBox::kColours * PaintBox::kField, kHeight = PaintBox::kField;
static_assert(kWidth <= Atlas::kCanvasWidth && kHeight <= Atlas::kPaintsHeight);

}  // namespace

Pixels PaintBox::picture() {
    Pixels picture;
    picture.width = kWidth;
    picture.height = kHeight;
    for (int at = 0; at < kWidth * kHeight; at++) {
        const uint32_t colour = kColoursThere[at % kWidth / kField];
        for (const int shift : {16, 8, 0}) picture.rgba.push_back(static_cast<uint8_t>(colour >> shift));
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
    constexpr double kMiddle = PaintBox::kField / 2;
    return {static_cast<double>(Props::kOnCanvas) + colour * PaintBox::kField + kMiddle, Atlas::kPaints + kMiddle, matter, light, foot, flags};
}

}  // namespace beyond
