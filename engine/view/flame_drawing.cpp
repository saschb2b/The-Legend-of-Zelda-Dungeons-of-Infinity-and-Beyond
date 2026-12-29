#include "view/flame_drawing.h"

#include "view/all_around.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/flames.h"
#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

void FlameDrawing::begin(const Frame& frame) {
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);  // alpha keeps the rows of the picture
    graphics_.set_shader(shaders_[ShaderSet::kFlame]);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
}

void FlameDrawing::draw(const Frame& frame, const One& one) {
    // One that goes out gets low first, and narrow last.
    const float left = std::clamp(one.strong, 0.0f, 1.0f), tall = one.tall * (0.25f + 0.75f * left);
    const Flame flame = Flame::of(one.kind, one.own, one.now, tall, frame.time, one.leans);
    // So much higher and wider than the calm flame is what parts from it.
    constexpr float kOver = 1.75f, kBelow = 0.12f, kBeside = 0.30f;
    // Where the air bends it, its tip goes that much further.
    const float half = std::max(flame.tall * (flame.shape[0] * 1.15f + kBeside + 0.4f * std::fabs(flame.bent[2]) + std::fabs(one.now.leans)), one.bed.wide + 0.5f);
    const float top = kOver * flame.tall, bottom = std::max(kBelow * flame.tall, one.bed.deep - one.bed.over + 0.5f);
    const double before = one.out > 0 ? frame.camera.clear_of_wall(static_cast<double>(half), one.out, one.out_x, one.out_y) : 0;
    Matrix upright = frame.camera.standing({one.y, one.z, one.y}, one.x, before, one.out > 0);
    if (one.by_wall && !AllAround::is_on()) {
        // Keep the foot in the bowl, but let the flame come nearer as it rises past the sill.
        const float rise = static_cast<float>(frame.camera.cosine() * frame.camera.upright());
        upright.at[6] = rise;
        upright.at[14] -= rise * static_cast<float>(one.y);
    }
    graphics_.set_matrix(Graphics::kView, upright);
    put(graphics_, "Shape", {flame.shape[0] * std::min(1.0f, 0.4f + 0.8f * left), flame.shape[1], flame.shape[2], flame.shape[3]});
    put(graphics_, "Bent", flame.bent);
    put(graphics_, "Flow", flame.flow);
    put(graphics_, "Quad", {-half, top, 2 * half, top + bottom});
    put(graphics_, "How", {flame.tall, one.now.caught * std::max(left, one.glows), 0.94f * one.there, frame.time});
    put(graphics_, "Gone", one.gone);
    // A place on what stands here, seen as one on the level: how far that is from its middle in the room for a pixel to the right, and for one up
    const TiltedCamera::Way lean = frame.camera.lean();
    const float flat = std::hypot(lean.x, lean.y), all = flat * flat + lean.z * lean.z, up = flat > 0.05f ? all / flat : 20;
    const float north_x = flat > 0.05f ? lean.x / flat : 0, north_y = flat > 0.05f ? lean.y / flat : -1;
    put(graphics_, "Level", {-north_y, north_x, north_x * up, north_y * up});
    put(graphics_, "Bed", {one.bed.wide, one.bed.deep, one.bed.square, one.bed.over});
    // Each place has other coals, and they stay the same when nothing burns there any more.
    const int place = Burning::own_at(one.x, one.y);
    put(graphics_, "Lumps", {static_cast<float>(40 * chance(place, 1, 832)), static_cast<float>(40 * chance(place, 2, 832)), softly(part_of(left, 0.02f, 0.10f)), 0});
    const float middle = static_cast<float>(one.x), foot = static_cast<float>(one.y);
    put_picture(graphics_, graphics_.plain().texture, {middle - half, foot - top, middle + half, foot + bottom});
}

void FlameDrawing::end() { graphics_.set_shader(-1); }

}  // namespace beyond
