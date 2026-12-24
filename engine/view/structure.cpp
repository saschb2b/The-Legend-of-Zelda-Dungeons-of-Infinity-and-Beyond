#include "view/structure.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/shader_tools.h"
#include "view/skin_texture.h"

namespace beyond {

void Structure::open(bool full) {
    is_small_ = !full;
    fine_ = full ? SkinPainter::kBestFine : SkinPainter::kLightFine;
    skins_.open(fine_, is_small_);
    bodies_.open(fine_, is_small_);
    const auto add = [&](int height) { return is_small_ ? graphics_.add_small_surface(Atlas::kCanvasWidth * fine_, height * fine_) : graphics_.add_surface(Atlas::kCanvasWidth * fine_, height * fine_); };
    canvas_ = add(kHeight);
    things_ = add(Atlas::kCellsHeight);
    if (full) prints_ = graphics_.add_surface(Atlas::kWidth, Atlas::kHeight);
    is_new_ = true;
}

void Structure::close() {
    for (int* const canvas : {&canvas_, &things_, &prints_}) {
        if (*canvas) graphics_.remove_texture(*canvas);
        *canvas = 0;
    }
    skins_.close();
    bodies_.close();
    left_.clear();
}

void Structure::begin(const Atlas& atlas) {
    left_.clear();
    skins_.update({atlas.x, atlas.y, atlas.x + Atlas::kWidth, atlas.y + Atlas::kHeight});
}

void Structure::leave(Atlas::Place place, const Rectangle& part) {
    if (part.right <= part.left || part.bottom <= part.top) return;
    left_.push_back({place, {std::floor(part.left), std::floor(part.top), std::ceil(part.right), std::ceil(part.bottom)}});
}

void Structure::draw(const Frame& frame, const Roofs& roofs) {
    const Atlas& atlas = frame.atlas;
    if (atlas.fine > 1) return draw_fine(frame);
    bodies_.draw(things_);
    Known wanted{known_.x, known_.y, skins_.version(), rooms_.version(), roofs.count() * 2 + (roofs.has_rampart() ? 1 : 0), left_};
    if (is_new_ || std::fabs(atlas.x - known_.x) > kFar || std::fabs(atlas.y - known_.y) > kFar) {
        wanted.x = atlas.x;
        wanted.y = atlas.y;
    }
    if (!is_new_ && wanted == known_) return;
    is_new_ = false;
    known_ = std::move(wanted);

    graphics_.set_target(canvas_);
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    graphics_.set_blending(false);
    const bool has_all = skins_.has_all();
    for (const Atlas::Place place : {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof, Atlas::kScenery, Atlas::kOverhead}) {
        const Area area = Atlas::area(place);
        graphics_.set_view(known_.x, known_.y, Atlas::kWidth, Atlas::kHeight, {area.x * fine_, area.y * fine_, area.width * fine_, area.height * fine_});
        if (!has_all) skins_.leave({known_.x, known_.y, known_.x + Atlas::kWidth, known_.y + Atlas::kHeight});
        skins_.draw(place);
        for (const Left& left : known_.left) {
            if (left.place == place) skins_.leave(left.part);
        }
    }
    rooms_.each([&](const RoomModel& room) {
        const auto draw_part = [&](float x, float y, int width, int height, RoomPicture::Part part) {
            graphics_.set_view(0, 0, static_cast<float>(width), static_cast<float>(height),
                               {static_cast<int>(x) * fine_, static_cast<int>(y) * fine_, width * fine_, height * fine_});
            if (!skins_.draw(room, part)) skins_.leave({0, 0, static_cast<float>(width), static_cast<float>(height)});
        };
        const Roofs::Place roof = roofs.place_of(room);
        if (roof.x >= 0) draw_part(roof.x - WallStones::kMargin, roof.y - WallStones::kMargin, WallStones::kWidth, WallStones::kHeight, RoomPicture::kStones);
        if (room.rampart) draw_part(Atlas::kRampart, Atlas::kRoofsTop, RampartStones::kWidth, RampartStones::kHeight, RoomPicture::kRampart);
    });
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void Structure::draw_fine(const Frame& frame) {
    is_new_ = true;  // for what comes after it
    known_.x = frame.atlas.x;
    known_.y = frame.atlas.y;
    graphics_.set_target(canvas_);
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    if (is_small_) {
        graphics_.reset_target();
        return;
    }
    graphics_.set_blending(false);
    graphics_.set_view(0, 0, Atlas::kCanvasWidth, kHeight, {0, 0, Atlas::kCanvasWidth * fine_, kHeight * fine_});
    graphics_.set_shader(shaders_[ShaderSet::kFineSkin]);
    constexpr float kAcross = 1.0f / Atlas::kCanvasWidth, kDown = 1.0f / Atlas::kCanvasHeight;
    for (const Atlas::Place place : {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof, Atlas::kScenery, Atlas::kOverhead}) {
        const Area area = Atlas::area(place);
        const Rectangle to{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.x + area.width), static_cast<float>(area.y + area.height)};
        const Rectangle from{to.left * kAcross, to.top * kDown, to.right * kAcross, to.bottom * kDown};
        beyond::put(graphics_, "Canvas", {kAcross, kDown});
        beyond::put(graphics_, "Part", {from.left + 0.5f * kAcross, from.top + 0.5f * kDown, from.right - 0.5f * kAcross, from.bottom - 0.5f * kDown});
        put_part(graphics_, frame.flat, to, from);
    }
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void Structure::put(const Atlas& atlas, bool things) const {
    put_texture(graphics_, "Structure", things ? things_ : canvas_, Graphics::kFiltered);
    constexpr float kAcross = 1.0f / Atlas::kCanvasWidth;
    if (things) beyond::put(graphics_, "OnSkin", {0, -Atlas::kCells, kAcross, 1.0f / Atlas::kCellsHeight});
    else beyond::put(graphics_, "OnSkin", {atlas.x - known_.x, atlas.y - known_.y, kAcross, 1.0f / kHeight});
}

void Structure::press(const Atlas& atlas, const Prints& prints) {
    constexpr double kAcross = 4, kAlong = 6;  // half of what a print needs
    if (!prints_) return;
    graphics_.set_target(prints_);
    graphics_.clear(0xff008080);
    if (prints.count() > 0) {
        graphics_.set_view(atlas.x, atlas.y, Atlas::kWidth, Atlas::kHeight, {0, 0, Atlas::kWidth, Atlas::kHeight});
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
    }
    graphics_.reset_target();
}

}  // namespace beyond
