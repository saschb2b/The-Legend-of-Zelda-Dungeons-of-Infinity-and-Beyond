#include "app/page_layout.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kGate = 0.78f;  // how far to the right the gate is in the picture. It has to be in sight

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
    layout.beside = wide >= 1.45f * high;
    const float upright = std::clamp((high / wide - 0.8f) / 0.8f, 0.0f, 1.0f);  // from 0 for 5:4 to 1 for 5:8
    layout.line_scale = std::max(1, whole(between(1.1f, 1.45f, upright) * layout.unit));
    layout.detail_scale = std::max(1, whole(between(0.95f, 1.1f, upright) * layout.unit));
    layout.gap = std::max(2, whole(3 * layout.unit));

    // The picture covers everything, its lower edge stays, and the gate is at the right of the text, or in the middle if there is no
    // room for both.
    layout.scene_scale = std::max(width / static_cast<float>(scene.width), height / static_cast<float>(scene.height));
    const float across = static_cast<float>(scene.width) * layout.scene_scale;
    const float gate = between(0.5f, 0.72f, std::clamp((width / height - 0.7f) / 0.5f, 0.0f, 1.0f));
    layout.scene_x = std::clamp(gate * width - kGate * across, width - across, 0.0f);
    layout.scene_y = height - static_cast<float>(scene.height) * layout.scene_scale;

    // Above the gate the name is as large as on the game's title, and at the same place.
    float name = std::min(high * 0.847f, wide * 0.90f), name_top = high * between(0.022f, 0.085f, upright);
    float middle = 0.5f, bar_wide = wide * between(0.46f, 0.60f, upright), bar_top = between(0.89f, 0.93f, upright);
    layout.column = whole(wide * 0.94f);
    if (layout.beside) {
        name = std::min(high * 0.80f, wide * 0.47f);
        middle = 0.29f;
        name_top = high * 0.40f - name * form / 2;
        bar_wide = name * 0.66f;
        bar_top = 0.735f;
        layout.column = whole(wide * 0.50f);
    }
    layout.middle = whole(left + wide * middle);
    layout.title = {whole(left + wide * middle - name / 2), whole(top + name_top), whole(name), whole(name * form)};
    const int half = whole(bar_wide / 2);
    layout.bar = {layout.middle - half, whole(top + high * bar_top), 2 * half, std::max(4, whole(4.4f * layout.unit))};
    layout.bottom = whole(top + high * 0.975f);
    return layout;
}

}  // namespace beyond
