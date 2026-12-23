#include "view/mirror.h"

#include <algorithm>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr int kWidth = static_cast<int>(TiltedCamera::kWidth), kHeight = static_cast<int>(TiltedCamera::kHeight);
}

void Mirror::open(int scale) {
    density_ = (scale + 1) / 2;
    canvas_ = graphics_.add_surface(2 * kWidth * density_, kHeight * density_);
}

void Mirror::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void Mirror::look(const TiltedCamera& camera, const Matrix& view) {
    graphics_.set_matrix(Graphics::kView, view);
    graphics_.set_matrix(Graphics::kProjection, camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
}

void Mirror::draw(const Sources& from) {
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    for (const bool upper : {false, true}) {
        const int width = kWidth * density_;
        graphics_.set_view(0, 0, static_cast<float>(kWidth), static_cast<float>(kHeight), {upper ? width : 0, 0, width, kHeight * density_});
        each_from_the_back(from.stands, upper ? kLevelUpper : kLevelLower, [&](double first, double last) { draw_scenery(from, upper, first, last); },
                           [&](const Stand& stand) {
                               if (stand.raised || stand.is_cut() || stand.type->kind != ThingType::kStanding) return;
                               look(from.camera, from.camera.mirrored(stand.spot, stand.below));
                               graphics_.draw_recording(stand.drawing, {});
                           });
    }
    graphics_.reset_target();
}

void Mirror::draw_scenery(const Sources& from, bool upper, double first, double last) {
    const TiltedCamera& camera = from.camera;
    const Props::Group group = upper ? Props::kOnUpper : Props::kOnLower;
    first = std::max(first, camera.y - 64);
    last = std::min(last, camera.y + kHeight);
    if (first >= last || !rooms_.has_props(group, first, last)) return;
    look(camera, camera.ground());
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_shader(shaders_[ShaderSet::kMirrored]);
    from.scenery.use(graphics_, from.atlas);
    const Area flat = from.atlas.area(Atlas::kScenery);
    put(graphics_, "Flat", {static_cast<float>(flat.x), static_cast<float>(flat.y), static_cast<float>(flat.width), static_cast<float>(flat.height)});
    put(graphics_, "Canvas", {1 / static_cast<float>(from.atlas.width()), 1 / static_cast<float>(from.atlas.height()), 1});
    put(graphics_, "Lean", {0, static_cast<float>(TiltedCamera::kCosine * camera.upright()), static_cast<float>(-TiltedCamera::kSine * camera.upright())});
    put(graphics_, "Floor", upper ? 0 : kLowerFloor);
    rooms_.draw_props(group, first, last, from.flat);
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blend_mode(0);
}

}  // namespace beyond
