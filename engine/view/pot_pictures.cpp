#include "view/pot_pictures.h"

#include <algorithm>
#include <vector>

#include "view/shader_tools.h"
#include "view/skin_texture.h"

namespace beyond {

void PotPictures::close() {
    for (int* const texture : {&colours_, &skins_}) {
        if (*texture) graphics_.remove_texture(*texture);
        *texture = 0;
    }
    painted_ = 0;
}

void PotPictures::enter(int floor) {
    if (floor != floor_) close();
    floor_ = floor;
}

void PotPictures::need(int number) {
    if (!(painted_ >> number & 1)) paint(number);
}

void PotPictures::paint_next() {
    if (has_all()) return;
    int number = 0;
    while (painted_ >> number & 1) number++;
    paint(number);
}

void PotPictures::paint(int number) {
    const PotPaint pots(floor_, full_);
    const int wide = pots.wide(), tall = pots.tall();
    if (!colours_) {
        colours_ = graphics_.add_empty_texture(wide * PotPaint::kColumns, tall * PotPaint::kRows, false);
        skins_ = graphics_.add_empty_texture(wide * PotPaint::kColumns, tall * PotPaint::kRows, !full_);
    }
    std::vector<uint32_t> colours(static_cast<size_t>(wide * tall)), skin(colours.size());
    pots.paint(number, colours.data(), skin.data(), wide);
    const Area part{number % PotPaint::kColumns * wide, number / PotPaint::kColumns * tall, wide, tall};
    graphics_.fill_texture(colours_, part, colours.data());
    if (full_) {
        graphics_.fill_texture(skins_, part, skin.data());
    } else {
        std::vector<uint16_t> small(skin.size());
        std::transform(skin.begin(), skin.end(), small.begin(), small_texel);
        graphics_.fill_texture(skins_, part, small.data());
    }
    painted_ |= 1u << number;
}

int PotPictures::put(const Density& density) const {
    constexpr float kAcross = static_cast<float>(PotPaint::kUnit) / (PotPaint::kWide * PotPaint::kColumns), kDown = static_cast<float>(PotPaint::kUnit) / (PotPaint::kTall * PotPaint::kRows);
    beyond::put(graphics_, "Canvas", {kAcross, kDown, density.across, density.down});
    beyond::put(graphics_, "OnSkin", {0, 0, kAcross, kDown});
    put_texture(graphics_, "Structure", skins_, Graphics::kFiltered);
    return colours_;
}

}  // namespace beyond
