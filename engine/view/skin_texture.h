// The texels of skins (skin_painter.h) for the graphics processor. The lighter qualities have them in two bytes: red and blue say from where the
// picture is read, and green how bright it is. How high it is there they don't ask, so the light on that is in the brightness already.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include "draw/graphics.h"
#include "view/skin_painter.h"

namespace beyond {

// 16, 32 and 16 change nothing (skin_shaders.h).
inline uint16_t small_texel(uint32_t texel) {
    const auto way = [](uint32_t aside) { return (aside * 30 + 351) / 254; };  // 0 to 255, with 128 in the middle, becomes 1 to 31 with 16 there
    const uint32_t tone = static_cast<uint32_t>(std::clamp((static_cast<int>(texel >> 24) * 3 + 4) / 8 - 16, 0, 63));
    return static_cast<uint16_t>(way(texel & 255) << 11 | tone << 5 | way(texel >> 8 & 255));
}
// One that becomes this one again, with nothing but its brightness.
inline uint32_t wide_texel(uint16_t small) { return (SkinPainter::kLevel & 0xffffff) | ((small >> 5 & 63u) + 16) * 8 / 3 << 24; }
constexpr uint32_t kSmallLevel = 0xff848284;  // the same in the bytes of a colour
// No skin has 0 for its red. It says that the picture keeps its colours in every area.
constexpr uint16_t kSmallLevelTexel = 16 << 11 | 32 << 5 | 16, kSmallOwnColours = 32 << 5 | 16;

inline int add_skin(Graphics& graphics, int width, int height, const std::vector<uint32_t>& texels, bool is_small) {
    if (is_small) {
        std::vector<uint16_t> small(texels.size());
        std::transform(texels.begin(), texels.end(), small.begin(), small_texel);
        return graphics.add_small_texture(width, height, small.data());
    }
    Pixels skin{width, height, std::vector<uint8_t>(texels.size() * sizeof texels[0])};
    std::memcpy(skin.rgba.data(), texels.data(), skin.rgba.size());
    return graphics.add_texture(skin);
}

}  // namespace beyond
