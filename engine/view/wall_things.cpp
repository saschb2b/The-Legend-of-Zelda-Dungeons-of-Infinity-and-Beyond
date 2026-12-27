#include "view/wall_things.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/flame_drawing.h"
#include "view/shader_tools.h"
#include "view/shadows.h"
#include "view/stage.h"

namespace beyond {

void WallThings::close() {
    meshes_.close();
    for (const Curtain& curtain : curtains_) {
        if (curtain.mesh) graphics_.remove_block(curtain.mesh);
    }
    curtains_.clear();
}

void WallThings::lay(const std::vector<Stand>& stands, const Atlas& atlas, Structure& structure) {
    hung_.clear();
    for (Curtain& curtain : curtains_) curtain.is_seen = false;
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
        if (hung.picture->is_curtain()) follow(hung);
    }
    const auto gone = std::stable_partition(curtains_.begin(), curtains_.end(), [](const Curtain& curtain) { return curtain.is_seen; });
    std::for_each(gone, curtains_.end(), [&](const Curtain& curtain) {
        if (curtain.mesh) graphics_.remove_block(curtain.mesh);
    });
    curtains_.erase(gone, curtains_.end());
    std::stable_sort(hung_.begin(), hung_.end(), [](const Hung& a, const Hung& b) { return a.frame.top() < b.frame.top(); });
}

// Whether a curtain was whole in the last picture. The blade goes around the hero from his right to his left, and only where he looks to the east from
// his left to his right.
void WallThings::follow(const Hung& hung) {
    const double left = hung.frame.left(), top = hung.frame.top();
    const bool is_cut = hung.picture->kind != WallPicture::kCurtain;
    auto found = std::find_if(curtains_.begin(), curtains_.end(), [&](const Curtain& curtain) { return curtain.left == left && curtain.top == top; });
    if (found == curtains_.end()) found = curtains_.insert(curtains_.end(), {left, top, is_cut, true, {}, 0, -1, 0});
    Curtain& curtain = *found;
    curtain.is_seen = true;
    if (is_cut && !curtain.is_cut) curtain.fall = {0, hung.frame.side() == WallFrame::kEast};
    else curtain.fall.step = std::min(curtain.fall.step + passed_, RootFall::kSteps);
    curtain.is_cut = is_cut;
}

bool WallThings::draw_falling(const Frame& frame, const Hung& hung, int shape, bool fine) {
    const double left = hung.frame.left(), top = hung.frame.top();
    const auto found = std::find_if(curtains_.begin(), curtains_.end(), [&](const Curtain& one) { return one.left == left && one.top == top; });
    if (found == curtains_.end() || !found->is_cut) return false;
    Curtain& curtain = *found;
    const int step = curtain.fall.step;
    if (curtain.mesh && curtain.shown != step) graphics_.remove_block(std::exchange(curtain.mesh, 0));
    if (step >= RootFall::kSteps) return false;
    if (!curtain.mesh) {
        std::vector<Corner> corners;
        hung.picture->add_faces(hung.frame.moved(-left, -top), shape, fine, corners, curtain.fall);
        curtain.faces = static_cast<uint32_t>(corners.size() / 4);
        if (curtain.faces == 0) return true;
        // A quad's corners go around it.
        for (size_t i = 0; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);
        curtain.mesh = graphics_.add_mesh(corners.data(), curtain.faces);
        curtain.shown = step;
    }
    graphics_.draw_mesh(curtain.mesh, 0, curtain.faces, frame.flat);
    return true;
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
        frame.shadows.put_there(frame, *hung.room, true, Shadows::kFromBodies);  // They hang on the walls of the upper floor (RoomModels::find_hung).
        meshes_.put_place(hung.frame, frame.atlas);
        // When a moment of the game puts its fire out, nothing shines in its bowls.
        const WallFrame::Place middle = hung.frame.at(16, 16, 0);
        const WallPicture* const picture = frame.stage.fire_at(middle.x, middle.y) < 0.3f ? &hung.picture->put_out() : hung.picture;
        const int shape = picture->shape_of(hung.frame, hung.room->relief.wall_kind);
        if (picture->is_curtain() && draw_falling(frame, hung, shape, fine)) continue;
        const auto add = [&](const WallFrame& own, std::vector<Corner>& to) { picture->add_faces(own, shape, fine, to); };
        const WallMeshes::Mesh& mesh = meshes_.model(picture, shape * 2 + fine, hung.frame, add);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    look.put_scenery();
}

std::vector<Vector> WallThings::flames() const {
    std::vector<Vector> places;
    for (const Hung& hung : hung_) {
        if (hung.picture->kind != WallPicture::kLit) continue;
        for (int i = 0; i < WallPicture::kFlames; i++) {
            if (WallPicture::has_flame(hung.frame, i)) places.push_back(WallPicture::flame(hung.frame, i));
        }
    }
    return places;
}

void WallThings::draw_flames(const Frame& frame, bool on_top) const {
    FlameDrawing flames(graphics_, shaders_);
    bool begun = false;
    for (const Hung& hung : hung_) {
        if (hung.picture->kind != WallPicture::kLit || hung.frame.is_near() != on_top) continue;
        if (!begun) flames.begin(frame);
        begun = true;
        for (int i = 0; i < WallPicture::kFlames; i++) {
            if (!WallPicture::has_flame(hung.frame, i)) continue;
            const Vector at = WallPicture::flame(hung.frame, i);
            FlameDrawing::One one;
            one.strong = frame.stage.fire_at(at.x, at.y);
            if (one.strong < 0.02f) continue;
            one.kind = Burning::kWallLamp;
            one.own = frame.lighting.own_of_flame(at.x, at.y, i);
            one.x = at.x;
            one.y = at.y;
            one.z = at.z;
            one.now = frame.lighting.burning().at(one.kind, one.own, frame.time);
            one.tall = static_cast<float>(WallPicture::flame_height(hung.frame)) * 0.92f;
            one.there = hung.room->present;
            one.bed = {3.5f, 3.5f, 0, 0.3f};
            flames.draw(frame, one);
        }
    }
    if (begun) flames.end();
}

}  // namespace beyond
