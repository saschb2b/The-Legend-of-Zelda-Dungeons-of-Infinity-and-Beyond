#include "view/structure.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/shader_tools.h"

namespace beyond {

void Structure::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

// What lies over the player is only there in some rooms.
bool Structure::is_needed(const Atlas& atlas, Atlas::Place place) const {
    const double top = atlas.above.top, bottom = atlas.above.bottom;
    if (place == Atlas::kHigher) return rooms_.has_part(Relief::kHigher, top, bottom);
    if (place != Atlas::kScenery && place != Atlas::kOverhead) return true;
    bool found = false;
    rooms_.each([&](const RoomModel& room) { found = found || (!room.props.starts.empty() && room.props.starts.back() > 0); });
    return found;
}

void Structure::draw(const Frame& frame, const Roofs& roofs) {
    constexpr float kAcross = 1.0f / Atlas::kCanvasWidth, kDown = 1.0f / Atlas::kCanvasHeight;
    graphics_.set_target(canvas_);
    graphics_.clear(0x00008080);
    graphics_.set_blending(false);
    const auto draw_area = [&](const Area& area, ShaderSet::Kind shader) {
        const Rectangle to{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.x + area.width),
                           static_cast<float>(area.y + area.height)};
        const Rectangle from{to.left * kAcross, to.top * kDown, to.right * kAcross, to.bottom * kDown};
        graphics_.set_shader(shaders_[shader]);
        put(graphics_, "Canvas", {kAcross, kDown});
        put(graphics_, "Part", {from.left + 0.5f * kAcross, from.top + 0.5f * kDown, from.right - 0.5f * kAcross, from.bottom - 0.5f * kDown});
        put_part(graphics_, frame.flat, to, from);
    };
    for (const Atlas::Place place : {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kScenery, Atlas::kOverhead}) {
        const bool stands = place == Atlas::kScenery || place == Atlas::kOverhead;
        if (is_needed(frame.atlas, place)) draw_area(Atlas::area(place), stands ? ShaderSet::kBodyStructure : ShaderSet::kStructure);
    }
    if (roofs.count() > 0) draw_area({0, Atlas::kRoofsTop, roofs.count() * WallStones::kWidth, WallStones::kHeight}, ShaderSet::kStructure);
    if (roofs.has_rampart()) draw_area({Atlas::kRampart, Atlas::kRoofsTop, RampartStones::kWidth, RampartStones::kHeight}, ShaderSet::kStructure);
    const int cells = frame.bodies.height();
    if (cells > 0) draw_area({0, Atlas::kCells, Atlas::kCanvasWidth, cells}, ShaderSet::kBodyStructure);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void Structure::press(const Atlas& atlas, const Prints& prints) {
    if (prints.count() == 0) return;
    constexpr double kAcross = 4, kAlong = 6;  // half of what a print needs
    graphics_.set_target(canvas_);
    atlas.use(graphics_, Atlas::kUpper);
    graphics_.set_shader(shaders_[ShaderSet::kPrint]);
    graphics_.set_blend_factors(9, 3, 1, 6);  // what is one half changes nothing
    Vertex* corner = graphics_.quads(prints.count(), graphics_.plain().texture);
    const auto byte_of = [](double part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * 255)); };
    for (int i = 0; i < prints.count(); i++) {
        const Prints::Print print = prints.at(i);
        const uint32_t colour = byte_of(print.deep) | byte_of(print.water) << 8 | byte_of(print.across * 0.5 + 0.5) << 16 | byte_of(print.down * 0.5 + 0.5) << 24;
        for (const auto& [side, end] : {std::pair(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) {
            const double u = side * kAcross, v = end * kAlong;
            *corner++ = {static_cast<float>(print.x - print.down * u + print.across * v), static_cast<float>(print.y + print.across * u + print.down * v),
                         colour, static_cast<float>(u), static_cast<float>(v)};
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.reset_target();
}

}  // namespace beyond
