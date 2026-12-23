#include "view/wall_things.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

void WallThings::lay(const std::vector<Stand>& stands, const Atlas& atlas) {
    hung_.clear();
    for (const Stand& stand : stands) {
        if (!stand.hung) continue;
        Hung hung{stand.hung, nullptr, {}};
        hung.room = rooms_.find_hung(*stand.hung, stand.left, stand.top, hung.frame);
        if (!hung.room || hung.room->present <= 0) continue;
        if (hung_.empty()) atlas.use(graphics_, Atlas::kScenery);
        graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
        hung_.push_back(hung);
    }
    std::stable_sort(hung_.begin(), hung_.end(), [](const Hung& a, const Hung& b) { return a.frame.top() < b.frame.top(); });
}

void WallThings::draw(const Frame& frame) {
    const Look look(graphics_, shaders_, frame);
    for (const Hung& hung : hung_) {
        look.put_room(frame.lighting.room(hung.room->index), hung.room->present);
        meshes_.put_place(hung.frame, frame.atlas);
        const int shape = hung.picture->shape_of(hung.frame);
        const auto add = [&](const WallFrame& own, std::vector<Corner>& to) { hung.picture->add_faces(own, shape, to); };
        const WallMeshes::Mesh& mesh = meshes_.model(hung.picture, shape, hung.frame, add);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    look.put_scenery();
}

void WallThings::draw_flames(const Frame& frame) const {
    constexpr float kHalf = 5, kTall = 14, kBelow = 1;
    bool begun = false;
    for (const Hung& hung : hung_) {
        if (hung.picture->kind != WallPicture::kLit) continue;
        if (!begun) {
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_blend_factors(2, 6, 1, 2);
            graphics_.set_shader(shaders_[ShaderSet::kFlame]);
            put(graphics_, "Grid", {2 * kHalf, kTall});
        }
        begun = true;
        for (int i = 0; i < WallPicture::kFlames; i++) {
            if (!WallPicture::has_flame(hung.frame, i)) continue;
            const WallFrame::Place at = WallPicture::flame(hung.frame, i);
            graphics_.set_matrix(Graphics::kView, frame.camera.standing({at.y, at.z, at.y}));
            put(graphics_, "How", {frame.time, static_cast<float>(std::fmod(at.x * 0.37 + at.y * 0.11, 40)), 0.94f * hung.room->present});
            const float middle = static_cast<float>(at.x), bottom = static_cast<float>(at.y) + kBelow;
            put_picture(graphics_, graphics_.plain().texture, {middle - kHalf, bottom - kTall, middle + kHalf, bottom});
        }
    }
    if (begun) graphics_.set_shader(-1);
}

}  // namespace beyond
