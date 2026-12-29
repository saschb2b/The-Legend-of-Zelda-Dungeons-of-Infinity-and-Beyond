#include "view/fire_drawing.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/flames.h"
#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

void FireDrawing::close() {
    if (plane_) graphics_.remove_block(plane_);
    plane_ = 0;
}

void FireDrawing::begin(const Frame& frame, bool lower, RoomModels::Which which, const Thinning* thinning) {
    constexpr double kBeside = 24;
    shown_.clear();
    rooms_.each([&](const RoomModel& room) {
        if (room.present <= 0 || !RoomModels::counts(room, lower ? Props::kOnLower : Props::kOnUpper, which)) return;
        for (const RoomFire& fire : room.fires) {
            const bool is_here = fire.y > frame.camera.north() - kBeside && fire.y < frame.camera.south() + 2 * kBeside;
            // What the game hides in the dark does not burn.
            const float burns = room.present * frame.lighting.shown_at(fire.x, fire.y) * frame.stage.fire_at(fire.x, fire.y), gone = thinning ? 1 - thinning->left_at(fire.x, fire.y) : 0;
            if (fire.lower == lower && is_here && burns > 0 && gone < 1 && fire.shape().half > 0) shown_.push_back({&fire, burns, gone});
        }
    });
    std::stable_sort(shown_.begin(), shown_.end(), [](const Shown& a, const Shown& b) { return a.fire->order > b.fire->order; });
}

double FireDrawing::next() const {
    constexpr double kAfter = 0.5;  // its piece
    return shown_.empty() ? std::numeric_limits<double>::infinity() : shown_.back().fire->order + kAfter;
}

void FireDrawing::draw(const Frame& frame) {
    if (!plane_) {
        const Corner corners[4] = {{-1, -1, 0, 0xffffffff, 0, 0}, {1, -1, 0, 0xffffffff, 0, 0}, {1, 1, 0, 0xffffffff, 0, 0}, {-1, 1, 0, 0xffffffff, 0, 0}};
        plane_ = graphics_.add_mesh(corners, 1);
    }
    const RoomFire& fire = *shown_.back().fire;
    const RoomFire::Shape& shape = fire.shape();
    const TiltedCamera::Way lean = frame.camera.lean();
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);  // alpha keeps the rows of the picture
    graphics_.set_shader(shaders_[ShaderSet::kEmber]);
    // What stands is given by its foot.
    const float up = shape.lies == RoomFire::Shape::kUpright ? shape.tall : 0;
    put(graphics_, "Middle", {static_cast<float>(fire.x) + lean.x * up, static_cast<float>(fire.y) + lean.y * up, static_cast<float>(fire.z) + lean.z * up});
    // What stands turns to the eye.
    const TiltedCamera::Way ahead = frame.camera.ahead();
    if (shape.lies == RoomFire::Shape::kUpright) put(graphics_, "Along", {-ahead.y, ahead.x, 0});
    else put(graphics_, "Along", {1, 0, 0});
    switch (shape.lies) {
        case RoomFire::Shape::kInFront: put(graphics_, "Down", {0, 0, -static_cast<float>(kSolidRise)}); break;
        case RoomFire::Shape::kLevel: put(graphics_, "Down", {0, 1, 0}); break;
        case RoomFire::Shape::kUpright: put(graphics_, "Down", {-lean.x, -lean.y, -lean.z}); break;
    }
    put(graphics_, "Reach", {shape.half, shape.tall});
    put(graphics_, "Edge", {shape.half, shape.tall});
    const Burning::Moment now = frame.lighting.burning().at(fire.burns(), fire.own(), frame.time);
    const float strength = shown_.back().strength * now.light;
    put(graphics_, "How", {frame.time, static_cast<float>(std::fmod(fire.x * 0.37 + fire.y * 0.11, 40)), 0.94f * strength, static_cast<float>(fire.kind)});
    const Flame flame = Flame::of(fire.burns(), fire.own(), now, 7, frame.time);
    put(graphics_, "Gone", shown_.back().gone);
    put(graphics_, "Shape", flame.shape);
    put(graphics_, "Bent", {flame.bent[0], flame.bent[1], flame.bent[2], now.high});
    put(graphics_, "Flow", flame.flow);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    graphics_.draw_mesh(plane_, 0, 1, graphics_.plain().texture);
    graphics_.set_shader(-1);
    if (fire.kind == RoomFire::kForge) draw_tongues(frame, shown_.back());
    shown_.pop_back();
}

// They run over the coals of a forge.
void FireDrawing::draw_tongues(const Frame& frame, const Shown& shown) {
    constexpr int kMany = 3;
    const RoomFire& fire = *shown.fire;
    flames_.begin(frame);
    for (int i = 0; i < kMany; i++) {
        const Burning::Tongue tongue = Burning::tongue(fire.own(), i, frame.time);
        if (tongue.much < 0.02f) continue;
        FlameDrawing::One one;
        one.kind = Burning::kForge;
        one.own = fire.own() * 4 + i;
        one.x = fire.x + static_cast<double>(tongue.across * (fire.shape().half - 2.5f));
        one.y = fire.y + static_cast<double>(tongue.down * (fire.shape().tall - 1.8f));
        one.z = fire.z;
        if (!frame.lighting.burning().steady()) one.now = Burning::course(one.kind, one.own, frame.time);
        one.tall = 7.5f;
        one.strong = tongue.much * shown.strength;
        one.gone = shown.gone;
        flames_.draw(frame, one);
    }
    flames_.end();
}

}  // namespace beyond
