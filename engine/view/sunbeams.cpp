#include "view/sunbeams.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kHigh = 104;  // pixels. There nothing is left of a shaft, far above the walls
constexpr int kPieces = 4;    // one above the other, because what is higher is nearer to the camera

// Bars part the light into strands: how many there are about, and how dark it is between them.
struct Strands {
    float many, deep;
};
Strands strands_of(Opening::Kind kind) {
    switch (kind) {
        case Opening::kBars: return {3, 0.75f};
        case Opening::kLeaves: return {5.5f, 0.85f};
        case Opening::kGlass: return {4, 0.45f};
        case Opening::kGrate: return {4, 0.55f};
        default: return {2, 0.50f};
    }
}

uint32_t packed(const Colour& colour, float much) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(much) << 24;
}

}  // namespace

void Sunbeams::draw(const Frame& frame) const {
    if (!shaders_.has(ShaderSet::kSunbeam)) return;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        const float strength = light.mood.beam_strength * room.present;
        const auto first = std::find_if(light.openings.begin(), light.openings.end(), [](const Opening& one) { return one.kind != Opening::kPool; });
        if (strength <= 0 || first == light.openings.end()) return;
        graphics_.set_matrix(Graphics::kWorld, {});
        graphics_.set_view(0, 0, static_cast<float>(frame.camera.width()), static_cast<float>(frame.camera.height()), graphics_.port());
        graphics_.set_blend_factors(2, 4, 1, 2);
        graphics_.set_shader(shaders_[ShaderSet::kSunbeam]);
        const Strands strands = strands_of(first->kind);
        put(graphics_, "Strands", {strands.many, strands.deep});
        const uint32_t colour = packed(light.mood.beams * 0.8f, strength);  // the canvas holds four fifths
        for (const Opening& one : light.openings) {
            if (one.kind != Opening::kPool) add(frame, one, room.relief.tall ? kLowerFloor : 0, colour);
        }
        graphics_.set_shader(-1);
    });
}

void Sunbeams::add(const Frame& frame, const Opening& opening, float floor, uint32_t colour) const {
    const int sheets = shaders_.have_all() ? 3 : 1;
    const Lighting::Sun& sun = frame.lighting.sun();
    const int texture = graphics_.plain().texture;
    for (int i = 0; i < sheets; i++) {
        const float along = (static_cast<float>(i) + 0.5f) / static_cast<float>(sheets) * 0.8f * opening.length;
        const auto place = [&](float side, float up) -> Vertex {
            const float high = up * kHigh, x = opening.x + side * opening.half + opening.slant * along - sun.across * high, y = opening.y + along - sun.down * high;
            const TiltedCamera::Point at = frame.camera.project(x, y, floor + high);
            return {static_cast<float>(at.x), static_cast<float>(at.y), colour, side, up + static_cast<float>(i)};
        };
        Vertex* const corner = graphics_.quads(kPieces, texture);
        for (int piece = 0; piece < kPieces; piece++) {
            const float from = static_cast<float>(piece) / kPieces, to = static_cast<float>(piece + 1) / kPieces;
            Vertex* const four = corner + 4 * piece;
            four[0] = place(-1, to);
            four[1] = place(1, to);
            four[2] = place(1, from);
            four[3] = place(-1, from);
        }
    }
}

}  // namespace beyond
