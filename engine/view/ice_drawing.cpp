#include "view/ice_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/ice_game.h"
#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

IceDrawing::~IceDrawing() {
    if (mesh_) graphics_.remove_block(mesh_);
}

void IceDrawing::draw(const Frame& frame, float mark) {
    const IceGame& game = *frame.ice;
    corners_.clear();
    const auto part = [&](int kind, Vector from, Vector across, Vector down, float amount = 1) {
        const auto corner = [&](int i, const Vector& at) {
            const Vector here = game.middle + at;
            corners_.push_back({static_cast<float>(here.x), static_cast<float>(here.y), static_cast<float>(here.z), 0xffffffff, static_cast<float>(kind * 4 + i), amount});
        };
        corner(0, from);
        corner(1, from + across);
        corner(2, from + across + down);
        corner(3, from + down);
    };
    const auto flat = [&](int kind, Vector centre, double wide, double deep, float amount = 1) {
        part(kind, centre - Vector{wide, deep, 0}, {2 * wide, 0, 0}, {0, 2 * deep, 0}, amount);
    };
    const auto line = [&](int kind, Vector a, Vector b, double radius, float amount) {
        const Vector edge = unit(cross({0, 0, 1}, b - a)) * radius;
        part(kind, a - edge, b - a, edge * 2, amount);
    };
    flat(0, {0, 0, 13.6}, 30, 15.5);
    for (const double side : {-1.0, 1.0}) {
        flat(21, {0, side * 17.75, 16.02}, 30.5, 2.25);
        flat(20, {0, side * 16.19, 16.04}, 30.5, 0.18);
        for (const double end : {-1.0, 1.0}) {
            flat(21, {end * 33, side * 10.05, 16.02}, 3, 5.45);
            flat(20, {end * 30.84, side * 10.05, 16.04}, 0.18, 5.45);
            flat(22, {end * 33.25, side * 17.75, 16.53}, 2.75, 2.25);
        }
    }
    for (const int side : {-1, 1}) {
        flat(1, {side * 32.1, 0, 13.7}, 2.1, 4.6, static_cast<float>(side));
        const int lights = side < 0 ? game.left : game.right;
        for (int i = 0; i < 5; i++) {
            const bool lit = lights < 0 ? i == -1 - lights : i < lights;
            flat(2, {side * (26 - i * 3.6), -18, 16.65}, 1.28, 1.38, static_cast<float>(side * (lit ? 2 : 1)));
        }
    }
    part(3, {-30.5, 20.05, 10.4}, {61, 0, 0}, {0, 0, -6});
    for (int i = 0; i < 12; i++) flat(4, {-27.5 + 5 * i, 20.6, 11.6}, 0.94, 1.10);
    for (const double side : {-1.0, 1.0}) {
        part(5, {side * 33.25 - 2.75, 20.1, 16.4}, {5.5, 0, 0}, {0, 0, -13.6});
        for (const double y : {-17.8, 17.8}) flat(6, {side * 33.25, y, 16.6}, 0.64, 0.68);
        for (const double x : {31.5, 35.0}) for (const double z : {5.0, 13.4}) flat(6, {side * x, 20.2, z}, 0.52, 0.62);
    }
    part(23, {-30.5, 20.05, 16}, {61, 0, 0}, {0, 0, -4});
    part(23, {-30, -15.44, 16}, {60, 0, 0}, {0, 0, -2.4});
    const size_t count = game.track.size();
    for (size_t i = shaders_.have_all() || count < 10 ? 1 : count - 8; i < count; i++) {
        const Vector a = game.track[i - 1], b = game.track[i];
        if (length(b - a) > 0.05) line(7, a, b, 1.4, static_cast<float>(i) / 30);
    }
    const auto piece = [&](Vector at, int kind, double radius) {
        if (at.z < 17) flat(8, {at.x, at.y + 0.65, 13.65}, radius * 1.25, radius * 1.25, shaders_.have_all() ? 1.0f : 0.62f);
        flat(kind, at, radius, radius + 0.8);
    };
    piece(game.disc, 9, 2.8);
    for (const auto& block : game.blocks) {
        const int colour = std::clamp(block.colour, 0, 3);
        piece(block.at, 10 + colour, 3.1);
        line(14 + colour, block.at, block.hand, 0.74, 1);
    }
    if (shaders_.quality() != Quality::kSmallest) {
        const float time = shaders_.have_all() ? frame.time * 0.012f : 0;
        flat(18, {0, 24, 1}, 42, 5, time);
        if (shaders_.have_all()) flat(19, {0, 12, 16.8}, 30, 3.5, time);
    }
    if (!mesh_) mesh_ = graphics_.add_mesh(nullptr, 0);
    graphics_.fill_mesh(mesh_, corners_.data(), corners_.size() / 4);
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    if (shaders_.has_rows()) graphics_.set_alpha_mark(mark);
    graphics_.set_shader(shaders_[ShaderSet::kIceTable]);
    const auto& slab = game.slab;
    put(graphics_, "Sheet", {slab.u1, slab.v1, slab.u2 - slab.u1, slab.v2 - slab.v1});
    put(graphics_, "Eye", {static_cast<float>(game.pupil.x), static_cast<float>(game.pupil.y), frame.stage.close.part});
    graphics_.draw_mesh(mesh_, 0, static_cast<uint32_t>(corners_.size() / 4), slab.texture);
    graphics_.set_shader(-1);
}

}  // namespace beyond
