#include "view/wall_things.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

void WallThings::lay(const std::vector<Stand>& stands, const Atlas& atlas, Structure& structure) {
    hung_.clear();
    for (const Stand& stand : stands) {
        if (!stand.hung) continue;
        Hung hung{stand.hung, nullptr, {}};
        hung.room = rooms_.find_hung(*stand.hung, stand.left, stand.top, hung.frame);
        if (!hung.room || hung.room->present <= 0) continue;
        if (hung_.empty()) atlas.use(graphics_, Atlas::kScenery);
        // What stands before the wall has its own picture where the rest of this one would lie.
        const Rectangle part = hung.picture->coloured(hung.frame);
        const Area canvas = atlas.area(Atlas::kScenery);
        const auto on_canvas = [](float from, float at) { return static_cast<int>(std::lround(at - from)); };
        graphics_.set_clip({canvas.x + on_canvas(atlas.x, part.left), canvas.y + on_canvas(atlas.y, part.top), on_canvas(part.left, part.right), on_canvas(part.top, part.bottom)});
        graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
        graphics_.set_clip({});
        structure.leave(Atlas::kScenery, part);
        hung_.push_back(hung);
    }
    std::stable_sort(hung_.begin(), hung_.end(), [](const Hung& a, const Hung& b) { return a.frame.top() < b.frame.top(); });
}

bool WallThings::has(bool on_top) const {
    return std::any_of(hung_.begin(), hung_.end(), [on_top](const Hung& hung) { return hung.frame.is_near() == on_top; });
}

void WallThings::draw(const Frame& frame, bool on_top) {
    const Look look(graphics_, shaders_, frame);
    const bool fine = is_full(shaders_.quality());
    for (const Hung& hung : hung_) {
        if (hung.frame.is_near() != on_top) continue;
        look.put_room(frame.lighting.room(hung.room->index), hung.room->present);
        meshes_.put_place(hung.frame, frame.atlas);
        // When a moment of the game puts its fire out, nothing shines in its bowls.
        const WallFrame::Place middle = hung.frame.at(16, 16, 0);
        const WallPicture* const picture = frame.stage.fire_at(middle.x, middle.y) < 0.3f ? &hung.picture->put_out() : hung.picture;
        const int shape = picture->shape_of(hung.frame, hung.room->relief.wall_kind);
        const auto add = [&](const WallFrame& own, std::vector<Corner>& to) { picture->add_faces(own, shape, fine, to); };
        const WallMeshes::Mesh& mesh = meshes_.model(picture, shape * 2 + fine, hung.frame, add);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    look.put_scenery();
}

void WallThings::draw_flames(const Frame& frame, bool on_top) const {
    constexpr float kHalf = 5.0f / 14, kBelow = 1;  // for each pixel of its height
    bool begun = false;
    for (const Hung& hung : hung_) {
        if (hung.picture->kind != WallPicture::kLit || hung.frame.is_near() != on_top) continue;
        if (!begun) {
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_blend_factors(2, 6, 1, 2);
            graphics_.set_shader(shaders_[ShaderSet::kFlame]);
        }
        begun = true;
        const float tall = static_cast<float>(WallPicture::flame_height(hung.frame)), half = kHalf * tall;
        for (int i = 0; i < WallPicture::kFlames; i++) {
            if (!WallPicture::has_flame(hung.frame, i)) continue;
            const Vector at = WallPicture::flame(hung.frame, i);
            const float strong = frame.stage.fire_at(at.x, at.y);
            if (strong < 0.02f) continue;
            graphics_.set_matrix(Graphics::kView, frame.camera.standing({at.y, at.z, at.y}));
            put(graphics_, "How", {frame.time, static_cast<float>(std::fmod(at.x * 0.37 + at.y * 0.11, 40)), 0.94f * hung.room->present});
            const float middle = static_cast<float>(at.x), bottom = static_cast<float>(at.y) + kBelow;
            put_picture(graphics_, graphics_.plain().texture, {middle - half * (0.5f + 0.5f * strong), bottom - tall * (0.2f + 0.8f * strong),
                                                               middle + half * (0.5f + 0.5f * strong), bottom});
        }
    }
    if (begun) graphics_.set_shader(-1);
}

}  // namespace beyond
