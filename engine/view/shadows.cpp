#include "view/shadows.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/shade_maps.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kRagged = 1.35f;  // the edges of a hole in a roof reach so far beyond its size

uint32_t channel_of(int channel, float strength) {
    return static_cast<uint32_t>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255)) << (8 * channel);
}

}  // namespace

void Shadows::open(Quality quality, const Size& size) {
    quality_ = quality;
    size_ = size;
    below_ = !is_full(quality) ? 0 : size.height > Atlas::kHeight ? kNoPrints : kKept + kThrown + kPrints;
    canvas_ = graphics_.add_surface(size.width, size.height + below_);
    storm_.open(quality, size);
    lamps_.open(quality);
    thrown_.open(quality);
}

void Shadows::close() {
    maps_.close();
    storm_.close();
    lamps_.close();
    thrown_.close();
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

void Shadows::draw(const Frame& frame, const Structure& structure, const Prints& prints, double print_size) {
    has_walls_ = false;
    rooms_.each([&](const RoomModel& room) { has_walls_ = has_walls_ || room.relief.walls; });
    const bool all_in_one = is_full(quality_), storms = frame.lighting.rain();
    if (all_in_one) draw_between_walls(frame);  // it is a part of that canvas
    if (storms) storm_.prepare(frame);
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_filter(true);
    if (storms) storm_.draw(frame);
    else FloorPair::each(frame.atlas, [&](bool upper) {
        FloorPair::use(graphics_, frame.atlas, upper);
        if (!all_in_one) draw_still(frame, structure, upper), draw_sunlight(frame, upper);
        moving_.draw(frame, upper, all_in_one);
    });
    if (all_in_one) {
        if (below_ > kNoPrints) add_walls(frame);
        press(frame, prints, print_size);
    }
    graphics_.reset_target();
    if (!all_in_one) draw_between_walls(frame);  // it reads that canvas
    graphics_.set_filter(false);
}

void Shadows::draw_between_walls(const Frame& frame) {
    if (!has_walls_) return;
    maps_.update();
    lamps_.draw(frame);
    thrown_.draw(frame, maps_, lamps_, canvas_);
}

FloorPair::Mapping Shadows::mapping(const Atlas& atlas, bool upper) const {
    FloorPair::Mapping on = FloorPair::mapping(atlas, upper);
    const float part = static_cast<float>(size_.height) / static_cast<float>(size_.height + below_);
    on.numbers[1] *= part;
    on.numbers[3] *= part;
    return on;
}

void Shadows::put_prints() const {
    const float all = static_cast<float>(size_.height + below_);
    if (below_ > kNoPrints) put(graphics_, "OnPrints", {static_cast<float>(size_.height + below_ - kPrints) / all, static_cast<float>(kPrints) / all});
    else put(graphics_, "OnPrints", {static_cast<float>(size_.height + below_ / 2) / all, 0});
}

// What stands still. The best qualities ask for it at every pixel, and the smallest one has it in the skins of the rooms as soon as there are any (structure.h).
void Shadows::draw_still(const Frame& frame, const Structure& structure, bool upper) {
    graphics_.set_shader(shaders_[ShaderSet::kStillOnFloor]);
    graphics_.set_blending(false);
    rooms_.each([&](const RoomModel& room) {
        if (!structure.keeps_shade(room)) frame.shades.show(room, upper);
    });
    graphics_.set_blending(true);
    graphics_.set_shader(-1);
}

// What falls in through windows, with their pattern. The better qualities find out for every pixel by themselves.
void Shadows::draw_sunlight(const Frame& frame, bool upper) {
    const float floor = upper ? 0 : kLowerFloor;
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Sunlight& light = frame.lighting.room(room.index).sunlight;
        if (!light.has_sun()) return;
        if (!begun) {
            graphics_.set_shader(shaders_[ShaderSet::kSunPatch]);
            graphics_.set_blend_factors(2, 2, 2, 2);
        }
        begun = true;
        Look(graphics_, shaders_, frame).put_sunlight(frame.lighting.room(room.index));
        for (int i = 0; i < light.count; i++) {
            const RoomWindow& window = light.panes[i].window;
            const RoomWindow::Shape& shape = shape_of(window.style);
            const float soft = std::max(0.25f + 0.013f * (static_cast<float>(window.middle.z) - floor), 0.6f), half = shape.half * kRagged + soft, tall = shape.tall * kRagged + soft;
            const uint32_t colour = channel_of(3, soft / 64);
            Vertex* corner = graphics_.quads(1, graphics_.plain().texture);
            const auto add = [&](float x, float y) {
                const RoomWindow::Way at = window.at(x, y, 0);
                const float fallen = static_cast<float>(at.z) - floor;
                *corner++ = {static_cast<float>(at.x) + light.across * fallen, static_cast<float>(at.y) + light.down * fallen, colour, x, y};
            };
            add(-half, -tall);
            add(half, -tall);
            add(half, tall);
            add(-half, tall);
        }
    });
    if (begun) graphics_.set_shader(-1);
}

// Below the shadows: four pictures of what walls keep from the lamps, side by side, and two of what the floors throw back.
void Shadows::add_walls(const Frame& frame) {
    constexpr float kWidth = Atlas::kWidth, kTop = Atlas::kHeight, kMiddle = kTop + kKept, kBottom = kMiddle + kThrown;
    graphics_.set_view(0, 0, static_cast<float>(size_.width), static_cast<float>(size_.height + below_), {0, 0, size_.width, size_.height + below_});
    graphics_.set_blending(false);
    if (!has_walls_) {
        Vertex* const corner = graphics_.quads(1, graphics_.plain().texture);
        const float u = graphics_.plain().u, v = graphics_.plain().v;
        constexpr uint32_t kNothing = 0xff000000;
        corner[0] = {0, kMiddle, kNothing, u, v};
        corner[1] = {kWidth / 2, kMiddle, kNothing, u, v};
        corner[2] = {kWidth / 2, kBottom, kNothing, u, v};
        corner[3] = {0, kBottom, kNothing, u, v};
    }
    for (int i = 0; i < (has_walls_ ? 4 : 0); i++) {
        const float left = static_cast<float>(i) * kWidth / 2;
        lamps_.show(i % 2 != 0, i > 1, frame.atlas.above, {left, kTop, left + kWidth / 2, kMiddle});
    }
    for (int i = 0; i < (has_walls_ ? 2 : 0); i++) {
        const float left = static_cast<float>(i) * kWidth / 4;
        thrown_.show(i == 1, frame.atlas.above, {left, kMiddle, left + kWidth / 4, kBottom});
    }
    graphics_.set_blending(true);
}

// At the bottom, for the upper floor: the prints of feet, each so much of what it is in mud. Without any the ground there is level, if somebody asks.
void Shadows::press(const Frame& frame, const Prints& prints, double size) {
    constexpr double kSide = 4, kAhead = 6;  // half of what a print needs
    bool is_soft = frame.lighting.rain();
    rooms_.each([&](const RoomModel& room) { is_soft = is_soft || room.keeps() > 0; });
    if (!is_soft) return;
    const int rows = std::min(below_, kPrints);
    graphics_.set_view(frame.atlas.x, frame.atlas.y, Atlas::kWidth, Atlas::kHeight, {0, size_.height + below_ - rows, size_.width, rows});
    graphics_.clear(0xff008080);
    if (prints.count() == 0 || rows < kPrints) return;
    graphics_.set_shader(shaders_[ShaderSet::kPrint]);
    graphics_.set_blend_factors(9, 3, 1, 6);  // what is one half changes nothing
    Vertex* corner = graphics_.quads(prints.count(), graphics_.plain().texture);
    const auto byte_of = [](double part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * 255)); };
    for (int i = 0; i < prints.count(); i++) {
        const Prints::Print print = prints.at(i);
        const uint32_t colour = byte_of(print.deep) | byte_of(print.water) << 8 | byte_of(print.across * 0.5 + 0.5) << 16 | byte_of(print.down * 0.5 + 0.5) << 24;
        for (const auto& [side, end] : {std::pair(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) {
            const double u_there = side * kSide, v_there = end * kAhead;
            *corner++ = {static_cast<float>(print.x + (print.across * v_there - print.down * u_there) * size), static_cast<float>(print.y + (print.across * u_there + print.down * v_there) * size),
                         colour, static_cast<float>(u_there), static_cast<float>(v_there)};
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(5, 6, 2, 6);
}

}  // namespace beyond
