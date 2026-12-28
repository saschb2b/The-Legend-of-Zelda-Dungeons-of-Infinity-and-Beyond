#include "view/figure_page.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr int kGap = 1;       // pixels of the page between two cells
constexpr int kMargin = 3;    // empty pixels of the game around each picture, for its side and for smooth edges
constexpr int kRipples = 4;   // and more beside who wades
constexpr int kLargest = 120;  // with those. What is larger covers the picture rather than stands in it

// Whether something of it can be in the picture, or its shadow.
bool is_seen(const Graphics::Extent& extent, const TiltedCamera& camera) {
    constexpr double kAside = 24, kAbove = 40, kBelow = 60;
    const Rectangle& part = extent.part;
    return extent.whole && part.right > part.left && part.bottom > part.top && part.left < camera.last_column(kAside) &&
           part.right > camera.first_column(kAside) && part.top < camera.south() + kAbove && part.bottom > camera.north() - kBelow;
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

void FigurePage::draw(std::vector<Stand>& stands, const TiltedCamera& camera, const Colour& light) {
    for (const int canvas : canvases_) {
        if (!canvas || !graphics_.is_blank(canvas)) continue;
        graphics_.set_target(canvas);
        graphics_.clear(0);
        graphics_.reset_target();
        kept_.forget();
        shade_ = {-1, -1, -1};
    }
    graphics_.set_target(canvases_[kDrawn]);
    graphics_.set_blend_factors(5, 6, 2, 6);
    lay(stands, camera);
    graphics_.reset_target();
    graphics_.set_blending(false);
    if (canvases_[kHeights]) {
        work_out(kHeights, ShaderSet::kFigureHeight, kDrawn, changed_);
        work_out(kShapes, ShaderSet::kFigureSlope, kHeights, changed_);
    }
    const Colour shade = light * (1 / std::max({light.red, light.green, light.blue, 0.01f}));
    const bool is_same = shade.red == shade_.red && shade.green == shade_.green && shade.blue == shade_.blue;
    shade_ = shade;
    work_out(kColours, ShaderSet::kFigurePaint, kDrawn, is_same ? changed_ : corners_, shade);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
}

// Draws cells of one canvas with a shader onto another one.
void FigurePage::work_out(Canvas to, ShaderSet::Kind shader, Canvas from, const std::vector<Vertex>& corners, const Colour& shade) {
    if (corners.empty()) return;
    graphics_.set_target(canvases_[to]);
    graphics_.set_shader(shaders_[shader]);
    put(graphics_, "Canvas", {1.0f / kWidth, 1.0f / kHeight});
    put(graphics_, "Shade", shade);
    put_texture(graphics_, "Heights", canvases_[kHeights], 0);
    std::copy(corners.begin(), corners.end(), graphics_.quads(static_cast<int>(corners.size() / 4), canvases_[from]));
    graphics_.reset_target();
}

// Its corners tell the shaders how fine a cell is and whether something in it may be metal. The gaps around it belong to it, too, because
// another picture may have been there.
void FigurePage::add_corners(const Stand& stand, std::vector<Vertex>& to) const {
    const Area& cell = stand.figure.cell;
    const uint32_t how = 0xff000000 | static_cast<uint32_t>(stand.figure.fine) | (stand.has_metal() ? 0xff00u : 0u);
    const float left = static_cast<float>(std::max(cell.x - kGap, 0)), top = static_cast<float>(std::max(cell.y - kGap, 0));
    const float right = static_cast<float>(cell.x + cell.width + kGap), bottom = static_cast<float>(cell.y + cell.height + kGap);
    const Rectangle part{left / kWidth, top / kHeight, right / kWidth, bottom / kHeight};
    to.insert(to.end(), {{left, top, how, part.left, part.top}, {right, top, how, part.right, part.top},
                                     {right, bottom, how, part.right, part.bottom}, {left, bottom, how, part.left, part.bottom}});
}

void FigurePage::lay(std::vector<Stand>& stands, const TiltedCamera& camera) {
    x_ = y_ = high_ = 0;
    for (Bearer& bearer : bearers_) bearer.count = 0;
    corners_.clear();
    changed_.clear();
    kept_.begin();
    const int game_shader = graphics_.find_shader("shd_PixelRender"), cover = graphics_.find_uniform(game_shader, "Alpha");
    for (Stand& stand : stands) {
        stand.figure = {};
        if (stand.form || stand.type->kind != ThingType::kStanding) continue;
        const Graphics::Extent extent = graphics_.extent_of(stand.drawing, game_shader, cover);
        stand.figure.left = extent.grid_x;
        stand.figure.top = extent.grid_y;
        // Who has not faded in yet does not darken the floor either. The hero only blinks, and somebody of whom the game draws nothing but the shadow is there.
        if (!stand.type->hero && !stand.type->held && stand.drawing.count > 0) stand.figure.seen = extent.seen * stand.there;
        // What shines is drawn as the game does it. But in a chest only a part of it is seen.
        const bool is_drawn_whole = stand.type->shines() && stand.rises < 0;
        if (is_drawn_whole || !is_seen(extent, camera) || !find_cell(stand, extent)) continue;
        if (use_cell(stand, picture_of(stand, stand))) draw_on_page(stand.drawing);
        if (!stand.type->hero && !stand.type->held) continue;
        const size_t hero = static_cast<size_t>(std::max<int>(stand.hero, 0));
        if (bearers_.size() <= hero) bearers_.resize(hero + 1);
        Bearer& his = bearers_[hero];
        if (his.count == 0 || stand.type->hero) his.stand = stand;
        his.borne = his.count++ == 0 ? extent : together(his.borne, extent);
    }
    for (size_t hero = 0; hero < bearers_.size(); hero++) lay_bearer(static_cast<int>(hero), stands);
}

void FigurePage::lay_bearer(int hero, const std::vector<Stand>& stands) {
    Bearer& his = bearers_[static_cast<size_t>(hero)];
    Stand& bearer = his.stand;
    bearer.figure = {};
    if (his.count < 2 || !find_cell(bearer, his.borne)) return;
    const auto is_part = [&](const Stand& stand) {
        return stand.figure.cell.width > 0 && (stand.type->hero || stand.type->held) && std::max<int>(stand.hero, 0) == hero;
    };
    uint64_t all = 1;
    for (const Stand& stand : stands) {
        const uint64_t one = is_part(stand) ? picture_of(stand, bearer) : 1;
        all = all == 0 || one == 0 ? 0 : std::max<uint64_t>(all * 0x9E3779B97F4A7C15u + one, 1);
    }
    if (!use_cell(bearer, all)) return;
    for (const Stand& stand : stands) {
        if (is_part(stand)) draw_on_page(stand.drawing);
    }
}

const Stand* FigurePage::bearer(int hero) const {
    const size_t number = static_cast<size_t>(std::max(hero, 0));
    return number < bearers_.size() && bearers_[number].stand.figure.cell.width > 0 ? &bearers_[number].stand : nullptr;
}

void FigurePage::follow(const std::vector<Stand>& stands) {
    for (size_t hero = 0; hero < bearers_.size(); hero++) {
        const Stand* const now = bearer(static_cast<int>(hero)) ? find_hero(stands, static_cast<int>(hero)) : nullptr;
        if (now) bearers_[hero].stand.spot = now->spot;
    }
}

// A number for the picture of a figure as it looks in a cell, and for what the shaders get to know of it there.
uint64_t FigurePage::picture_of(const Stand& stand, const Stand& whose) const {
    const uint64_t picture = graphics_.picture_of(stand.drawing, whose.figure.left, whose.figure.top);
    return picture ? std::max<uint64_t>(picture ^ (whose.has_metal() ? 1u : 0u) ^ static_cast<uint64_t>(whose.figure.fine) << 1, 1) : 0;
}

bool FigurePage::use_cell(const Stand& stand, uint64_t picture) {
    add_corners(stand, corners_);
    if (kept_.keep(stand.figure.cell, picture)) return false;
    add_corners(stand, changed_);
    empty_cell(graphics_, stand.figure.cell, kGap);
    constexpr float kAside = 1.0f / 64;  // so that no edge of a picture runs through the middle of a pixel
    const Rectangle place = place_of(stand);
    graphics_.set_view(place.left + kAside, place.top + kAside, place.right - place.left, place.bottom - place.top, stand.figure.cell);
    return true;
}

void FigurePage::draw_on_page(const Graphics::Recording& drawing) {
    graphics_.draw_recording(drawing, {-1, shaders_[ShaderSet::kPagedFigure], Graphics::Retouch::kNewAlpha, false});
}

// The cells lie in rows. Their pixels are those of the largest picture that somebody draws, and finer if another one lies between them or is
// turned.
bool FigurePage::find_cell(Stand& stand, const Graphics::Extent& extent) {
    constexpr int kFine = 4;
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
