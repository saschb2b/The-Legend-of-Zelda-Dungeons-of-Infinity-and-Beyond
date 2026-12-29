#include "view/wall_things.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/flame_drawing.h"
#include "view/forms.h"
#include "view/shader_tools.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/thing_shapes.h"

namespace beyond {

namespace {

// What the game has behind a waterfall nobody sees from the front (falls.h). For an eye that goes around the player a lamp there would burn in the water.
bool is_behind_one(const Stand& stand, const std::vector<Rectangle>& falls) {
    constexpr float kMiddle = 2 * kTile;
    const float x = static_cast<float>(stand.left) + kMiddle, y = static_cast<float>(stand.top) + kMiddle;
    return std::any_of(falls.begin(), falls.end(), [&](const Rectangle& fall) { return x > fall.left && x < fall.right && y > fall.top && y < fall.bottom; });
}

}  // namespace

HungThings::Curtain WallThings::body_of(const Hung& hung, const WallPicture& picture) const {
    int gate = 0;
    // Whole curtains must look alike whether or not a door is hidden behind them. Only after the cut
    // are the stumps hung on the exposed lintel.
    if (AllAround::is_on() && picture.kind == WallPicture::kCutOverDoor) {
        for (const Doorway& doorway : hung.room->doorways) {
            const Door& door = doorway.door;
            if (door.gate && doorway.frame.side() == hung.frame.side() &&
                std::abs(door.x - hung.frame.left()) <= kTile && std::abs(door.y - hung.frame.top()) <= kTile) {
                gate = door.gate;
                break;
            }
        }
    }
    return {&picture, hung.frame, picture.shape_of(hung.frame, hung.room->relief.wall_kind) + 2 * hung.fires.number(), is_full(shaders_.quality()), gate};
}

void WallThings::close() {
    meshes_.close();
    for (const Curtain& curtain : curtains_) {
        if (curtain.mesh) graphics_.remove_block(curtain.mesh);
    }
    curtains_.clear();
}

void WallThings::lay(const std::vector<Stand>& stands, const Atlas& atlas, Structure& structure) {
    hung_.clear();
    swinging_.begin_curtains();
    for (Curtain& curtain : curtains_) curtain.is_seen = false;
    const std::vector<Rectangle> falls = AllAround::is_on() ? rooms_.level().curtains() : std::vector<Rectangle>{};
    std::vector<WallFrame::Place> flames;
    for (const Stand& stand : stands) {
        if (stand.form && stand.form->shape == ThingShape::kTorch) {
            const auto mark = torch_flame();
            flames.push_back({stand.middle + mark.x, stand.spot.y + mark.y, stand.spot.z + mark.z});
        }
    }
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
        if (is_behind_one(stand, falls)) continue;
        if (hung.picture->is_curtain()) hung.fires = RootFires::before(hung.frame, flames);
        hung_.push_back(hung);
        if (!hung.picture->is_curtain()) continue;
        swinging_.add_curtain(body_of(hung, *hung.picture));
        follow(hung);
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

bool WallThings::draw_falling(const Frame& frame, const Hung& hung, const HungThings::Curtain& body) {
    const double left = hung.frame.left(), top = hung.frame.top();
    const auto found = std::find_if(curtains_.begin(), curtains_.end(), [&](const Curtain& one) { return one.left == left && one.top == top; });
    if (found == curtains_.end() || !found->is_cut) return false;
    Curtain& curtain = *found;
    const int step = curtain.fall.step;
    if (curtain.mesh && curtain.shown != step) graphics_.remove_block(std::exchange(curtain.mesh, 0));
    if (step >= RootFall::kSteps) return false;
    if (!curtain.mesh) {
        std::vector<Corner> corners;
        hung.picture->add_faces(hung.frame.moved(-left, -top), body.shape, body.fine, corners, curtain.fall, body.gate);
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

void WallThings::draw_one(const Frame& frame, const Look& look, const Hung& hung) {
    look.put_room(frame.lighting.room(hung.room->index), hung.room->present);
    frame.shadows.put_there(frame, *hung.room, true, Shadows::kFromBodies);  // They hang on the walls of the upper floor (RoomModels::find_hung).
    meshes_.put_place(hung.frame, frame.atlas);
    // When a moment of the game puts its fire out, nothing shines in its bowls.
    const WallFrame::Place middle = hung.frame.at(16, 16, 0);
    const WallPicture* const picture = frame.stage.fire_at(middle.x, middle.y) < 0.3f ? &hung.picture->put_out() : hung.picture;
    const HungThings::Curtain body = body_of(hung, *picture);
    if (picture->is_curtain() && draw_falling(frame, hung, body)) return;
    // Air that comes out behind it moves a curtain, and so does what has gone by before it.
    const bool stirs = hung.picture->kind == WallPicture::kCurtain && frame.stage.draught.is_behind(hung.frame);
    if (stirs) graphics_.set_matrix(Graphics::kWorld, frame.stage.draught.stir(hung.frame, frame.time));
    if (!picture->is_curtain() || !swinging_.draw(body, frame.flat)) {
        const auto add = [&](const WallFrame& own, std::vector<Corner>& to) { picture->add_faces(own, body.shape, body.fine, to, {}, body.gate); };
        const WallMeshes::Mesh& mesh = meshes_.model(picture, body.shape * 2 + body.fine, hung.frame, add, body.gate);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    if (stirs) graphics_.set_matrix(Graphics::kWorld, {});
}

void WallThings::draw(const Frame& frame, bool on_top, const Thinning* thinning) {
    const Look look(graphics_, shaders_, frame);
    for (const Hung& hung : hung_) {
        if (hung.frame.is_near() == on_top && (!thinning || thinning->of(thing_of(hung)) <= 0)) draw_one(frame, look, hung);
    }
    look.put_scenery();
}

void WallThings::draw_only(const Frame& frame, int number) {
    const Look look(graphics_, shaders_, frame);
    for (const Hung& hung : hung_) {
        if (thing_of(hung).number == number) draw_one(frame, look, hung);
    }
    look.put_scenery();
}

Thinning::Thing WallThings::thing_of(const Hung& hung) {
    constexpr double kOut = 7;
    const WallFrame& frame = hung.frame;
    const WallFrame::Place first = frame.at(0, frame.tall(), 0), last = frame.at(frame.wide(), 0, kOut);
    return {Thinning::kOnWall, Thinning::number_of(frame.left(), frame.top()),
            {std::min(first.x, last.x), std::min(first.y, last.y), std::max(first.x, last.x), std::max(first.y, last.y), std::min(first.z, last.z), std::max(first.z, last.z)}};
}

void WallThings::gather(std::vector<Thinning::Thing>& to) const {
    for (const Hung& hung : hung_) to.push_back(thing_of(hung));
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

void WallThings::draw_flames(const Frame& frame, bool on_top, const Thinning* thinning) const {
    FlameDrawing flames(graphics_, shaders_);
    bool begun = false;
    for (const Hung& hung : hung_) {
        if (hung.picture->kind != WallPicture::kLit || hung.frame.is_near() != on_top) continue;
        if (!begun) flames.begin(frame);
        begun = true;
        const float left = thinning ? 1 - thinning->of(thing_of(hung)) : 1;
        if (left <= 0) continue;
        const WallFrame::Place wall = hung.frame.at(0, 0, 0), before = hung.frame.at(0, 0, 1);
        for (int i = 0; i < WallPicture::kFlames; i++) {
            if (!WallPicture::has_flame(hung.frame, i)) continue;
            const Vector at = WallPicture::flame(hung.frame, i);
            FlameDrawing::One one;
            one.strong = frame.stage.fire_at(at.x, at.y);
            one.glows = frame.stage.glow_at(at.x, at.y);
            if (std::max(one.strong, one.glows) < 0.02f) continue;
            one.kind = Burning::kWallLamp;
            one.by_wall = hung.frame.extra_reach() > 0;
            one.own = frame.lighting.own_of_flame(at.x, at.y, i);
            one.x = at.x;
            one.y = at.y;
            one.z = at.z;
            one.now = frame.lighting.burning().at(one.kind, one.own, frame.time);
            one.tall = static_cast<float>(WallPicture::flame_height(hung.frame)) * 0.92f;
            one.there = hung.room->present;
            one.gone = 1 - left;
            one.out_x = before.x - wall.x, one.out_y = before.y - wall.y;
            one.out = (at.x - wall.x) * one.out_x + (at.y - wall.y) * one.out_y;
            one.bed = {3.5f, 3.5f, 0, 0.3f};
            flames.draw(frame, one);
        }
    }
    if (begun) flames.end();
}

}  // namespace beyond
