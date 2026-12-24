#include "app/page_layout.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

int whole(float number) { return static_cast<int>(std::lround(number)); }
float between(float from, float to, float part) { return from + (to - from) * part; }

}  // namespace

PageLayout lay_out_page(Size window, const Area& safe, Size scene, Size title) {
    const float width = static_cast<float>(window.width), height = static_cast<float>(window.height);
    const float left = static_cast<float>(safe.x), top = static_cast<float>(safe.y);
    const float wide = static_cast<float>(safe.width), high = static_cast<float>(safe.height);
    const float form = static_cast<float>(title.height) / static_cast<float>(title.width);

    PageLayout layout;
    layout.unit = std::min(wide / 400, high / 300);
    const float upright = std::clamp((high / wide - 0.8f) / 0.8f, 0.0f, 1.0f);  // from 0 for 5:4 to 1 for 5:8
    layout.line_scale = std::max(1, whole(between(1.1f, 1.45f, upright) * layout.unit));
    layout.detail_scale = std::max(1, whole(between(0.95f, 1.1f, upright) * layout.unit));
    layout.gap = std::max(2, whole(3 * layout.unit));

    // The picture covers everything. In its middle is the way from the hero to the castle.
    layout.scene_scale = std::max(width / static_cast<float>(scene.width), height / static_cast<float>(scene.height));
    layout.scene_x = (width - static_cast<float>(scene.width) * layout.scene_scale) / 2;
    layout.scene_y = (height - static_cast<float>(scene.height) * layout.scene_scale) / 2;

    // The name is as large as on the game's title, and at the same place (NovaTitle_LogoPlace).
    const float name = std::min(high * 0.66f, wide * 0.90f);
    layout.middle = whole(left + wide / 2);
    layout.title = {whole(left + wide / 2 - name / 2), whole(top + high * between(0.016f, 0.085f, upright)), whole(name), whole(name * form)};
    layout.column = whole(wide * 0.94f);
    const int half = whole(std::min(name, wide * between(0.46f, 0.60f, upright)) / 2);
    layout.bar = {layout.middle - half, whole(top + high * between(0.915f, 0.935f, upright)), 2 * half, std::max(4, whole(4.4f * layout.unit))};
    layout.bottom = whole(top + high * 0.985f);
    return layout;
}

}  // namespace beyond
