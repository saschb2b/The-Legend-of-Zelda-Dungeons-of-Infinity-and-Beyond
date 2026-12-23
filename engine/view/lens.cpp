#include "view/lens.h"

#include <algorithm>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr double kFirstSharp = 0.27, kLastSharp = 0.80;  // whatever the player does
}

void Lens::open() {
    for (int i = 0; i < kCanvases; i++) canvases_[i] = graphics_.add_surface(i <= kSoft ? 256 : 128, i <= kSoft ? 224 : 112);
    first_ = kFirstSharp;
    last_ = kLastSharp;
}

void Lens::close() {
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

void Lens::focus(double row, double part) {
    first_ += (std::min(std::clamp(row - 0.14, 0.0, 1.0), kFirstSharp) - first_) * part;
    last_ += (std::max(std::clamp(row + 0.10, 0.0, 1.0), kLastSharp) - last_) * part;
}

void Lens::draw(const Sources& from, const Rectangle& to) {
    const Graphics::Settings before = graphics_.settings();
    const Mood& mood = from.lighting.mood();
    const bool is_lit = shaders_[ShaderSet::kFigure] >= 0;
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    graphics_.set_matrix(Graphics::kWorld, {});
    int source = from.scene;
    for (int i = 0; i < kCanvases; i++) {
        const float width = static_cast<float>(graphics_.width(canvases_[i])), height = static_cast<float>(graphics_.height(canvases_[i]));
        const bool across = i == kSoftAcross || i == kWideAcross;
        const float step = is_lit && i >= kWideAcross ? 2 : 1.2f;
        graphics_.set_target(canvases_[i]);
        graphics_.set_shader(shaders_[static_cast<ShaderSet::Kind>(ShaderSet::kSoftAcross + i)]);
        put(graphics_, "Step", {across ? step / width : 0, across ? 0 : step / height});
        if (is_lit && i == kWide) use_air(from);
        put_picture(graphics_, source, {0, 0, width, height});
        graphics_.reset_target();
        source = canvases_[i];
    }
    graphics_.set_shader(shaders_[ShaderSet::kLens]);
    put(graphics_, "Focus", {static_cast<float>(first_), static_cast<float>(last_), 0.30f, static_cast<float>(from.blur * 1.15)});
    put(graphics_, "Look", {mood.glow, mood.corners, mood.saturation, 0});
    put(graphics_, "Darker", mood.darker);
    put(graphics_, "Brighter", mood.brighter + mood.darker * -1);
    put(graphics_, "Haze", {mood.haze.red, mood.haze.green, mood.haze.blue, mood.haze_strength});
    put_texture(graphics_, "Soft", canvases_[kSoft], Graphics::kFiltered);
    put_texture(graphics_, is_lit ? "Air" : "Wide", canvases_[kWide], Graphics::kFiltered);
    if (is_lit) put_texture(graphics_, "Noise", shaders_.noise(), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, from.scene, to, 16);
    graphics_.set_settings(before);
}

void Lens::use_air(const Sources& from) {
    constexpr float kAcross = 1.0f / static_cast<float>(TiltedCamera::kWidth), kDown = 1.0f / static_cast<float>(TiltedCamera::kHeight);
    const Mood& mood = from.lighting.mood();
    float halos[4 * Lamps::kMost], colours[4 * Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = from.lighting.lamps().at(i);
        const TiltedCamera::Point at = from.camera.project(lamp.x, lamp.y, lamp.z - Lamp::kAbove);
        const float halo[4] = {static_cast<float>(at.x) * kAcross, static_cast<float>(at.y) * kDown,
                               1 / (lamp.reach * 0.75f * static_cast<float>(at.size) * kDown), lamp.halo * mood.halo};
        const float colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum()};
        std::copy_n(halo, 4, halos + 4 * i);
        std::copy_n(colour, 4, colours + 4 * i);
    }
    put(graphics_, "HaloAt", halos);
    put(graphics_, "LampColour", colours);
    put(graphics_, "Beams", {mood.beams.red, mood.beams.green, mood.beams.blue, mood.beam_strength});
    put(graphics_, "Mist", {mood.haze.red, mood.haze.green, mood.haze.blue, mood.mist});
    put_texture(graphics_, "Soft", canvases_[kSoft], Graphics::kFiltered);
    put_texture(graphics_, "Noise", shaders_.noise(), Graphics::kFiltered | Graphics::kRepeated);
    put(graphics_, "Drift", {static_cast<float>(from.camera.x) * kAcross, static_cast<float>(from.camera.y) * kDown, static_cast<float>(from.time % 100000), mood.glow});
}

}  // namespace beyond
