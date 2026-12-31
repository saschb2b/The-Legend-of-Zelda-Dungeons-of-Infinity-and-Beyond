#include "view/window_picture.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

void WindowPicture::fit(const Placing& placing, const Size& finished, bool is_seen, bool is_bright) {
    placing_ = placing;
    const auto pixels = [](int window, int own, int shown) { return std::max(static_cast<int>(std::lround(static_cast<double>(window) * own / std::max(shown, 1))), 1); };
    const Size size{pixels(placing.window.width, finished.width, placing.shown.width), pixels(placing.window.height, finished.height, placing.shown.height)};
    if (surface_ && (!is_seen || size != size_)) close();
    size_ = size;
    if (is_seen && !surface_) {
        surface_ = graphics_.add_surface(size.width, size.height);
        graphics_.set_fleeting(surface_, true);
    }
    if (surface_) graphics_.set_bright(surface_, is_bright);
}

void WindowPicture::close() {
    if (surface_) graphics_.remove_texture(surface_);
    surface_ = 0;
}

Rectangle WindowPicture::game_part() const {
    if (!surface_) return {0, 0, 1, 1};
    const auto part = [](int at, int all) { return static_cast<float>(at) / static_cast<float>(std::max(all, 1)); };
    const Size &window = placing_.window, &shown = placing_.shown;
    return {part(placing_.left, window.width), part(placing_.top, window.height), part(placing_.left + shown.width, window.width), part(placing_.top + shown.height, window.height)};
}

void WindowPicture::cover(uint32_t colour) const {
    if (!surface_ || colour >> 24 == 0) return;
    const Graphics::Settings before = graphics_.settings();
    begin();
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.set_blend_mode(0);
    graphics_.set_colour_writes(true, true, true, colour >> 24 == 255);  // It stays opaque. A new one is empty, until something covers all of it.
    const Graphics::Plain plain = graphics_.plain();
    each_piece([&](const Rectangle& to, const Rectangle&) { put_part(graphics_, plain.texture, to, {plain.u, plain.v, plain.u, plain.v}, colour); });
    end();
    graphics_.set_settings(before);
}

void WindowPicture::show(const Rectangle& window, const Placing& now) const {
    if (!surface_) return;
    if (now == placing_) return put_picture(graphics_, surface_, window);
    const Graphics::Plain plain = graphics_.plain();
    put_part(graphics_, plain.texture, window, {plain.u, plain.v, plain.u, plain.v}, 0xff000000);
    // Where a pixel of the window for which it was drawn is now
    const auto place = [](int at, int before, int own, int after, int its, int all) { return static_cast<float>((after + static_cast<double>(at - before) * its / std::max(own, 1)) / std::max(all, 1)); };
    const auto across = [&](int at) { return window.left + (window.right - window.left) * place(at, placing_.left, placing_.shown.width, now.left, now.shown.width, now.window.width); };
    const auto down = [&](int at) { return window.top + (window.bottom - window.top) * place(at, placing_.top, placing_.shown.height, now.top, now.shown.height, now.window.height); };
    put_picture(graphics_, surface_, {across(0), down(0), across(placing_.window.width), down(placing_.window.height)});
}

std::vector<WindowLine> lines_of(int window, int first, int shown, int cells) {
    // On one side they go on for so many times the game's picture. The camera sees no further there, and it is dark long before. A window that is a pixel high
    // for a moment, while somebody pulls it, has a picture of one pixel, and would have a hundred thousand cells
    constexpr int kFurthest = 3;
    std::vector<WindowLine> lines;
    shown = std::max(shown, 1);
    const double each = static_cast<double>(shown) / cells;
    const auto beside = [&](int bar) { return static_cast<int>(std::min(std::ceil(bar / each), static_cast<double>(kFurthest * cells))); };
    const int ahead = beside(first), behind = beside(window - first - shown);
    for (int i = -ahead; i <= cells + behind; i++) {
        const double at = i == -ahead ? 0 : i == cells + behind ? window : first + i * each;  // the outermost ones are the edges of the window
        lines.push_back({static_cast<float>(at / window), i >= 0 && i <= cells ? static_cast<float>(i) / static_cast<float>(cells) : static_cast<float>((at - first) / shown)});
    }
    return lines;
}

void darken_beside(Graphics& graphics, const Placing& placing, const TiltedCamera::Sides& sides, const Rectangle& window, float much, bool full) {
    constexpr int kCells = 16;
    constexpr float kDark = 0.82f, kDarkest = 170;  // so many pixels of the game beside its picture. A screen of 32:9 ends after 213
    constexpr double kRounded = 1;
    constexpr float kWidth = static_cast<float>(TiltedCamera::kWidth), kHeight = static_cast<float>(TiltedCamera::kHeight);
    const auto pixels = [](int bar, int own, double game) { return bar * game / std::max(own, 1); };
    const Size &all = placing.window, &shown = placing.shown;
    const TiltedCamera::Sides needed{pixels(placing.left, shown.width, TiltedCamera::kWidth), pixels(placing.top, shown.height, TiltedCamera::kHeight),
                                     pixels(all.width - placing.left - shown.width, shown.width, TiltedCamera::kWidth), pixels(all.height - placing.top - shown.height, shown.height, TiltedCamera::kHeight)};
    if (full && needed.left <= sides.left + kRounded && needed.right <= sides.right + kRounded && needed.top <= sides.top + kRounded && needed.bottom <= sides.bottom + kRounded) return;
    const Graphics::Settings before = graphics.settings();
    graphics.set_shader(-1);
    graphics.set_blending(true);
    graphics.set_blend_mode(0);
    graphics.set_colour_writes(true, true, true, false);  // it stays opaque
    const Graphics::Plain plain = graphics.plain();
    const auto beside = [](const WindowLine& line, float whole) { return std::max({-line.there, line.there - 1, 0.0f}) * whole; };
    // Where the camera shows no more the rest of the light goes out as well: there is an end to that (fitting.h), and for some pictures after somebody has pulled at
    // the window it is still where that was. Over fewer pixels where little is missing, or the edges would flicker.
    const auto end = [](float away, double needs, double there) {
        constexpr double kLast = 40, kSoft = 4;
        const double missing = needs - there;
        return away > 0 && missing > kRounded ? softly(part_of(away, static_cast<float>(there - std::min(missing * kSoft, kLast)), static_cast<float>(there))) : 0;
    };
    const auto dark = [&](const WindowLine& column, const WindowLine& row) {
        const float across = beside(column, kWidth), down = beside(row, kHeight);
        const float last = std::max(column.there < 0 ? end(across, needed.left, sides.left) : end(across, needed.right, sides.right), row.there < 0 ? end(down, needed.top, sides.top) : end(down, needed.bottom, sides.bottom));
        const float most = full ? 0 : much * kDark * softly(part_of(std::hypot(across, down), 0, kDarkest)), there = most + (much - most) * last;
        return Vertex{window.left + (window.right - window.left) * column.at, window.top + (window.bottom - window.top) * row.at, static_cast<uint32_t>(std::lround(there * 255)) << 24, plain.u, plain.v};
    };
    each_cell_beside(placing, kCells, [&](const WindowLine& left, const WindowLine& top, const WindowLine& right, const WindowLine& bottom) {
        Vertex* const corner = graphics.quads(1, plain.texture);
        corner[0] = dark(left, top);
        corner[1] = dark(right, top);
        corner[2] = dark(right, bottom);
        corner[3] = dark(left, bottom);
    });
    graphics.set_settings(before);
}

}  // namespace beyond
