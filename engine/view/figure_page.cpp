#include "view/figure_page.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr int kMargin = 3;    // empty pixels of the game around each picture, for its side and for smooth edges
constexpr int kRipples = 4;   // and more beside who wades
constexpr int kLargest = 120;  // with those. What is larger covers the picture rather than stands in it

// Whether something of it can be in the picture, or its shadow.
bool is_seen(const Graphics::Extent& extent, const TiltedCamera& camera) {
    constexpr double kAside = 24, kAbove = 40, kBelow = 60;
    const Rectangle& part = extent.part;
    return extent.whole && part.right > part.left && part.bottom > part.top && part.left < camera.x + camera.width() + kAside &&
           part.right > camera.x - kAside && part.top < camera.south() + kAbove && part.bottom > camera.north() - kBelow;
}

// The size of both pictures over each other.
Graphics::Extent together(const Graphics::Extent& one, const Graphics::Extent& other) {
    const auto are_apart = [](float a, float b) { return std::fabs(a - b - std::round(a - b)) > 1.0f / 32; };
    Graphics::Extent both = one;
    both.part = {std::min(one.part.left, other.part.left), std::min(one.part.top, other.part.top), std::max(one.part.right, other.part.right),
                 std::max(one.part.bottom, other.part.bottom)};
    both.even = one.even && other.even && !are_apart(one.grid_x, other.grid_x) && !are_apart(one.grid_y, other.grid_y);
    return both;
}
}  // namespace

void FigurePage::open(Quality quality) {
    for (int i = 0; i < (quality == Quality::kSmallest ? kHeights : kCanvases); i++) canvases_[i] = graphics_.add_surface(kWidth, kHeight);
}

void FigurePage::close() {
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

Rectangle FigurePage::part_of(const Stand& stand) {
    constexpr float kAcross = 1.0f / kWidth, kDown = 1.0f / kHeight;
    const Area& cell = stand.figure.cell;
    return {static_cast<float>(cell.x) * kAcross, static_cast<float>(cell.y) * kDown, static_cast<float>(cell.x + cell.width) * kAcross,
            static_cast<float>(cell.y + cell.height) * kDown};
}

Rectangle FigurePage::place_of(const Stand& stand) {
    const Stand::Figure& figure = stand.figure;
    return {figure.left, figure.top, figure.left + static_cast<float>(figure.cell.width / figure.fine),
            figure.top + static_cast<float>(figure.cell.height / figure.fine)};
}

void FigurePage::draw(std::vector<Stand>& stands, const TiltedCamera& camera) {
    graphics_.set_target(canvases_[kDrawn]);
    graphics_.clear(0);
    graphics_.set_blend_factors(5, 6, 2, 6);
    lay(stands, camera);
    graphics_.reset_target();
    graphics_.set_blending(false);
    if (canvases_[kHeights]) {
        work_out(kHeights, ShaderSet::kFigureHeight, kDrawn);
        work_out(kShapes, ShaderSet::kFigureSlope, kHeights);
    }
    work_out(kColours, ShaderSet::kFigurePaint, kDrawn);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
}

// Draws every cell of one canvas with a shader onto another one.
void FigurePage::work_out(Canvas to, ShaderSet::Kind shader, Canvas from) {
    graphics_.set_target(canvases_[to]);
    graphics_.clear(0);
    if (!corners_.empty()) {
        graphics_.set_shader(shaders_[shader]);
        put(graphics_, "Canvas", {1.0f / kWidth, 1.0f / kHeight});
        put_texture(graphics_, "Heights", canvases_[kHeights], 0);
        std::copy(corners_.begin(), corners_.end(), graphics_.quads(static_cast<int>(corners_.size() / 4), canvases_[from]));
    }
    graphics_.reset_target();
}

// Its corners tell the shaders how fine a cell is and whether something in it may be metal.
void FigurePage::add_corners(const Stand& stand) {
    const Area& cell = stand.figure.cell;
    const uint32_t how = 0xff000000 | static_cast<uint32_t>(stand.figure.fine) | (stand.type->armed ? 0xff00u : 0u);
    const float left = static_cast<float>(cell.x), top = static_cast<float>(cell.y);
    const float right = left + static_cast<float>(cell.width), bottom = top + static_cast<float>(cell.height);
    const Rectangle part = part_of(stand);
    corners_.insert(corners_.end(), {{left, top, how, part.left, part.top}, {right, top, how, part.right, part.top},
                                     {right, bottom, how, part.right, part.bottom}, {left, bottom, how, part.left, part.bottom}});
}

void FigurePage::lay(std::vector<Stand>& stands, const TiltedCamera& camera) {
    x_ = y_ = high_ = bearers_ = 0;
    corners_.clear();
    const int game_shader = graphics_.find_shader("shd_PixelRender"), cover = graphics_.find_uniform(game_shader, "Alpha");
    for (Stand& stand : stands) {
        stand.figure = {};
        if (stand.form || stand.type->kind != ThingType::kStanding || stand.type->shines()) continue;
        const Graphics::Extent extent = graphics_.extent_of(stand.drawing, game_shader, cover);
        if (!is_seen(extent, camera) || !find_cell(stand, extent)) continue;
        use_cell(stand);
        graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
        if (!stand.type->hero && !stand.type->held) continue;
        if (bearers_ == 0 || stand.type->hero) bearer_ = stand;
        borne_ = bearers_++ == 0 ? extent : together(borne_, extent);
    }
    lay_bearer(stands);
}

void FigurePage::lay_bearer(const std::vector<Stand>& stands) {
    bearer_.figure = {};
    if (bearers_ < 2 || !find_cell(bearer_, borne_)) return;
    use_cell(bearer_);
    for (const Stand& stand : stands) {
        if (stand.figure.cell.width == 0 || (!stand.type->hero && !stand.type->held)) continue;
        graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
    }
}

void FigurePage::use_cell(const Stand& stand) {
    constexpr float kAside = 1.0f / 64;  // so that no edge of a picture runs through the middle of a pixel
    const Rectangle place = place_of(stand);
    graphics_.set_view(place.left + kAside, place.top + kAside, place.right - place.left, place.bottom - place.top, stand.figure.cell);
    add_corners(stand);
}

// The cells lie in rows. Their pixels are those of the largest picture that somebody draws, and finer if another one lies between them or is
// turned.
bool FigurePage::find_cell(Stand& stand, const Graphics::Extent& extent) {
    constexpr int kGap = 1, kFine = 4;
    constexpr float kLittle = 0.05f;
    const Rectangle& part = extent.part;
    const auto count = [&](float length) { return static_cast<int>(std::ceil(length - kLittle)) + kMargin; };
    const int aside = stand.wading.deep > 0 ? kRipples : 0;
    const int before = count(extent.grid_x - part.left) + aside, above = count(extent.grid_y - part.top);
    const int wide = before + count(part.right - extent.grid_x) + aside, tall = above + count(part.bottom - extent.grid_y);
    if (wide > kLargest || tall > kLargest) return false;
    const int fine = extent.even ? 1 : kFine, width = wide * fine, height = tall * fine;
    if (x_ + width > kWidth) {
        x_ = 0;
        y_ += high_ + kGap;
        high_ = 0;
    }
    if (y_ + height > kHeight) return false;
    stand.figure = {{x_, y_, width, height}, extent.grid_x - static_cast<float>(before), extent.grid_y - static_cast<float>(above), fine, extent.seen};
    x_ += width + kGap;
    high_ = std::max(high_, height);
    return true;
}

}  // namespace beyond
