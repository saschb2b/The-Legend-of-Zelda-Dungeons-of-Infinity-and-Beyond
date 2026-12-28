#include "view/bone_picture.h"

#include <cmath>
#include <vector>

#include "view/shader_tools.h"
#include "view/skin_texture.h"

namespace beyond {

void BonePicture::close() {
    for (int* const texture : {&colours_, &skin_}) {
        if (*texture) graphics_.remove_texture(*texture);
        *texture = 0;
    }
}

int BonePicture::put(bool full, const Density& density) {
    constexpr int kWide = kFields * kField, kTall = kField;
    if (colours_ && full != full_) close();
    if (!colours_) {
        full_ = full;
        // Gold and dark as the game draws them (sPot), and what nobody has rubbed smooth is dull bone. None of that is as bright as a skull that one can take.
        struct Bone {
            int red, green, blue;
            bool is_smooth;
        };
        constexpr Bone kBones[kFields] = {{208, 168, 48, true}, {48, 48, 48, false}, {78, 58, 36, false}, {128, 102, 62, false}};
        constexpr double kSmooth = 0.5, kDull = 0.1, kDeep = 0.47, kDarker = 0.22 * 2.2;  // Something deep has less light there (pot_paint.cpp).
        Pixels colours{kWide, kTall, {}};
        std::vector<uint32_t> skin;
        for (int i = 0; i < kWide * kTall; i++) {
            const Bone& bone = kBones[i % kWide / kField];
            const double level = bone.is_smooth ? kSmooth : kDull, light = full && !bone.is_smooth ? 1 / (1 - kDarker * (kDeep - level)) : 1;
            for (const int part : {bone.red, bone.green, bone.blue}) colours.rgba.push_back(static_cast<uint8_t>(std::min(std::lround(part * light), 255L)));
            colours.rgba.push_back(255);
            skin.push_back(0x80000000 | static_cast<uint32_t>(std::lround(level * 255)) << 16 | 0x8080);
        }
        colours_ = graphics_.add_texture(colours);
        skin_ = add_skin(graphics_, kWide, kTall, skin, !full);
    }
    constexpr float kAcross = 1.0f / kWide, kDownwards = 1.0f / kTall;
    beyond::put(graphics_, "Canvas", {kAcross, kDownwards, density.across, density.down});
    beyond::put(graphics_, "OnSkin", {0, 0, kAcross, kDownwards});
    put_texture(graphics_, "Structure", skin_, Graphics::kFiltered);
    return colours_;
}

}  // namespace beyond
