#include "view/still_shade.h"

#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr double kBefore = 32 + Props::kDeepest, kBehind = 32;  // so far beyond the land something still throws a shadow on it
}

void StillShade::close() {
    for (Shade& one : shades_) {
        if (one.canvas) graphics_.remove_texture(one.canvas);
        one = {};
    }
}

void StillShade::paint(const Rectangle& land, int width, const Lighting& lighting, const Cast& cast) {
    if (land.top != land_.top || land.bottom != land_.bottom) close();  // Somebody has turned the screen.
    land_ = land;
    const Lighting::Sun suns[kShades] = {Lighting::moon(true), lighting.next_stroke()};
    for (int i = 0; i < kShades; i++) {
        Shade& one = shades_[i];
        const bool is_lost = one.canvas && graphics_.is_blank(one.canvas);  // with the context. Then all of it comes back at once.
        // It stays as long as anything is left of the stroke.
        if (i == kStroke && one.canvas && !is_lost && lighting.night().flash() > 0) continue;
        const int height = static_cast<int>(std::lround(land.bottom - land.top));
        const bool is_new = !one.canvas || is_lost || one.across != suns[i].fall.across || one.down != suns[i].fall.down;
        if (is_new) one = {one.canvas ? one.canvas : graphics_.add_surface(width, height), suns[i].fall.across, suns[i].fall.down, land.top - kBefore};
        if (one.next >= land.bottom + kBehind) continue;
        graphics_.set_target(one.canvas);
        if (is_new) graphics_.clear(0);
        graphics_.set_view(land.left, land.top, land.right - land.left, land.bottom - land.top, {0, 0, width, height});
        do {
            cast(suns[i], one.next, one.next + kPortion);
            one.next += kPortion;
        } while (is_lost && one.next < land.bottom + kBehind);
        graphics_.set_shader(-1);
        graphics_.reset_target();
        if (!is_lost) return;
    }
}

bool StillShade::draw(const Lighting::Sun& sun) {
    for (const Shade& one : shades_) {
        if (!one.canvas || one.across != sun.fall.across || one.down != sun.fall.down || one.next < land_.bottom + kBehind) continue;
        graphics_.set_shader(-1);
        put_picture(graphics_, one.canvas, land_);
        return true;
    }
    return false;
}

}  // namespace beyond
