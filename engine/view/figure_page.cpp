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
constexpr int kAbreast = 2;    // of our own heroes. Four in one row would be wider than some graphics chips can take.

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

// What he cannot help looking at: somebody who would hurt him, or else something to take. It is only what the picture shows, so his eyes never tell a secret.
HeroMoment::Sight sight_of(const Stand& hero, const std::vector<Stand>& stands) {
    constexpr double kDanger = 72, kGreat = 130, kFind = 44, kDegrees = 180 / 3.14159265358979;
    HeroMoment::Sight sight;
    double least = 2;
    for (const Stand& stand : stands) {
        const ThingType& type = *stand.type;
        const bool is_danger = (type.stays || type.boss) && type.weighs <= 0 && stand.asleep < 0.5f, is_find = stand.chest >= 0 ? stand.opened <= 0 : type.found;
        if (!is_danger && !is_find) continue;
        if (stand.low != hero.low || stand.borne || stand.blinks || stand.there < 0.5f || (stand.touch.half <= 0 && !stand.form)) continue;
        const double across = stand.middle - hero.middle, down = stand.spot.foot - hero.spot.foot;
        const double part = std::hypot(across, down) / (type.boss ? kGreat : is_danger ? kDanger : kFind), rank = is_danger ? part : 1 + part;
        if (part > 1 || rank >= least) continue;
        least = rank;
        sight = {is_danger ? HeroMoment::Sight::kDanger : HeroMoment::Sight::kFind, std::atan2(across, down) * kDegrees};
    }
    return sight;
}
}  // namespace

void FigurePage::open(Quality quality) {
    for (int i = 0; i < (quality == Quality::kSmallest ? kHeights : kCanvases); i++) canvases_[i] = graphics_.add_surface(kWidth, kHeight);
}

void FigurePage::close() {
    for (HeroFigure& figure : own_) figure.close();
    wide_ = kWidth, tall_ = kHeight, fine_ = 0;
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

Rectangle FigurePage::part_of(const Stand& stand, int width, int height) {
    const float across = 1.0f / static_cast<float>(width), down = 1.0f / static_cast<float>(height);
    const Area& cell = stand.figure.cell;
    return {static_cast<float>(cell.x) * across, static_cast<float>(cell.y) * down, static_cast<float>(cell.x + cell.width) * across,
            static_cast<float>(cell.y + cell.height) * down};
}

Rectangle FigurePage::place_of(const Stand& stand) {
    const Stand::Figure& figure = stand.figure;
    return {figure.left, figure.top, figure.left + static_cast<float>(figure.cell.width / figure.fine),
            figure.top + static_cast<float>(figure.cell.height / figure.fine)};
}

void FigurePage::draw(std::vector<Stand>& stands, const TiltedCamera& camera, const Colour& light, int passed, float dense) {
    const int count = count_own();
    fit(fine_for(stands, camera, dense), count);
    constexpr double kAlong = 0.28;  // An eye as low as this looks along the floor.
    steep_ = camera.is_around() ? static_cast<float>(std::clamp((camera.cosine() - kAlong) / (TiltedCamera::kCosine - kAlong), 0.0, 1.0)) : 1;
    for (const Stand& stand : stands) {
        HeroFigure* const figure = count ? own_of(stand) : nullptr;
        if (!figure) continue;
        HeroMoment shown = stand.shown;
        shown.sight = sight_of(stand, stands);
        if (camera.is_around() && shown.turned >= HeroMoment::kAsWay && !HeroMotion::has_way(shown.act)) shown.turned = -camera.turn();
        figure->step(shown, passed);
        figure->look(camera, {}, fine_);
    }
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
    for (const Stand& stand : stands) {
        if (HeroFigure* const figure = count ? own_of(stand) : nullptr) figure->draw(canvases_[kColours], canvases_[kShapes], stand.figure.cell);
    }
    for (Stand& stand : stands) {
        constexpr Area kAboveSaddle{-HeroFigure::kWidest, -HeroFigure::kTallest, 2 * HeroFigure::kWidest, HeroFigure::kTallest - 6};
        if (stand.figure.own && InDoorway::is_one(stand.shown.act)) cut_at_doorway(stand, camera.is_around());
        else if (stand.figure.own && stand.shown.sits) cut_to(stand, kAboveSaddle);
    }
    graphics_.set_blending(true);
}

// Two pixels of the page for one of the picture, or the lines around them would have steps. An eye behind them has them larger the nearer it is, and a page that changed
// with every step of it would be made anew each time.
int FigurePage::fine_for(const std::vector<Stand>& stands, const TiltedCamera& camera, float dense) {
    constexpr int kFinest = 24, kSteps = 4;
    constexpr double kLarger = 1.6;  // than it has to be, before it shrinks
    double size = camera.is_around() ? 0 : 1;
    for (const Stand& stand : stands) {
        if (camera.is_around() && own_of(stand)) size = std::max(size, camera.project(stand.middle, stand.spot.y, stand.spot.z).size);
    }
    const double wanted = std::max(2 * static_cast<double>(dense) * size, 1.0);
    if (!camera.is_around()) return std::min(static_cast<int>(std::lround(wanted)), kFinest);
    if (size <= 0 || (wanted <= fine_ && fine_ <= wanted * kLarger)) return std::max(fine_, 1);
    return std::min((static_cast<int>(std::ceil(wanted)) + kSteps - 1) / kSteps * kSteps, kFinest);
}

// The page grows for them, and shrinks again when they are gone.
void FigurePage::fit(int fine, int count) {
    const int wide = std::max(kWidth, (HeroFigure::kWidest * fine + kGap) * std::min(count, kAbreast)), tall = kHeight + (HeroFigure::kTallest * fine + kGap) * ((count + kAbreast - 1) / kAbreast);
    fine_ = fine;
    if (wide == wide_ && tall == tall_) return;
    wide_ = wide, tall_ = tall;
    for (const Canvas canvas : {kColours, kShapes}) {
        if (canvases_[canvas]) graphics_.resize_surface(canvases_[canvas], wide_, tall_);
    }
}

int FigurePage::count_own(size_t before) const {
    return static_cast<int>(std::count_if(own_.begin(), own_.begin() + static_cast<std::ptrdiff_t>(before), [](const HeroFigure& figure) { return figure.is_there(); }));
}

HeroFigure* FigurePage::own_of(const Stand& stand) {
    if (stand.shown.is_hidden || (!stand.type->hero && stand.shown.act == HeroMoment::kNone)) return nullptr;
    HeroFigure& figure = own_[static_cast<size_t>(std::clamp<int>(stand.hero, 0, Heroes::kMost - 1))];
    return figure.is_there() ? &figure : nullptr;
}

// So far above the foot of the picture is the middle between his feet, seen from above. That is floor and not height: the lower the eye is, the less of it there is, or he
// would hang over his shadow. What draws him in his place, like his death, has its foot elsewhere.
constexpr float kFeet = 2, kElsewhere = -1;

HeroFigure::Crown FigurePage::crown(int hero) const {
    HeroFigure::Crown at = own_[static_cast<size_t>(hero)].crown();
    if (at.down < 0) at.down -= kFeet * steep_;
    return at;
}

float FigurePage::feet_of(const Stand& stand) const {
    return static_cast<float>(stand.spot.foot) - (stand.type->hero ? kFeet : kElsewhere) * steep_;
}

void FigurePage::find_cell_of_own(Stand& stand, const HeroFigure& figure, bool from_behind) const {
    const HeroFigure::Box& box = figure.box();
    const int fine = figure.fine(), number = count_own(static_cast<size_t>(&figure - own_.data()));
    const int left = number % kAbreast * (HeroFigure::kWidest * fine + kGap), top = kHeight + kGap + number / kAbreast * (HeroFigure::kTallest * fine + kGap);
    stand.figure = {{left, top, (box.right - box.left) * fine, (box.bottom - box.top) * fine}, static_cast<float>(stand.middle) + static_cast<float>(box.left),
                    feet_of(stand) + static_cast<float>(box.top), fine, 1, true};
    if (!InDoorway::is_one(stand.shown.act)) return;
    const InDoorway stair = InDoorway::of(stand.shown, from_behind);
    stand.figure.left += static_cast<float>(stair.across);
    stand.figure.top += static_cast<float>(stair.down);
}

void FigurePage::cut_at_doorway(Stand& stand, bool from_behind) const {
    const InDoorway stair = InDoorway::of(stand.shown, from_behind);
    if (!stair.is_seen) stand.figure.cell.width = stand.figure.cell.height = 0;
    else if (stair.window.width > 0) cut_to(stand, stair.window);
}

// Only that part of him is seen, counted from the middle between his feet.
void FigurePage::cut_to(Stand& stand, const Area& window) const {
    Stand::Figure& figure = stand.figure;
    const float fine = static_cast<float>(figure.fine), west = static_cast<float>(stand.middle) + static_cast<float>(window.x), north = feet_of(stand) + static_cast<float>(window.y);
    const auto cut = [fine](int& from, int& size, float& at, float least, float most) {
        const int before = std::clamp(static_cast<int>(std::lround((least - at) * fine)), 0, size), after = std::clamp(static_cast<int>(std::lround((most - at) * fine)), before, size);
        from += before, size = after - before, at += static_cast<float>(before) / fine;
    };
    cut(figure.cell.x, figure.cell.width, figure.left, west, west + static_cast<float>(window.width));
    cut(figure.cell.y, figure.cell.height, figure.top, north, north + static_cast<float>(window.height));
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
        if (const HeroFigure* const figure = own_of(stand)) {
            find_cell_of_own(stand, *figure, camera.is_around());
            continue;
        }
        // Who has not faded in yet does not darken the floor either. The hero only blinks, and somebody of whom the game draws nothing but the shadow is there.
        if (!stand.type->hero && !stand.type->held && stand.drawing.count > 0) stand.figure.seen = extent.seen * stand.there;
        // What shines is drawn as the game does it. But in a chest only a part of it is seen.
        const bool is_drawn_whole = stand.type->shines() && stand.rises < 0;
        if (is_drawn_whole || !is_seen(extent, camera) || !find_cell(stand, extent)) continue;
        if (use_cell(stand, picture_of(stand, stand))) draw_on_page(stand.drawing);
        if (stand.in_fist >= 0 && own_[static_cast<size_t>(stand.in_fist)].is_there()) {
            const HeroFigure::Way& off = own_[static_cast<size_t>(stand.in_fist)].off();
            stand.figure.left += off.across;
            stand.figure.top += off.down + kFeet * (1 - steep_);
        }
        if (!stand.type->hero && !stand.type->held) continue;
        const size_t hero = static_cast<size_t>(std::max<int>(stand.hero, 0));
        if (bearers_.size() <= hero) bearers_.resize(hero + 1);
        Bearer& his = bearers_[hero];
        if (his.count == 0 || stand.type->hero) his.stand = stand;
        his.borne = his.count++ == 0 ? extent : together(his.borne, extent);
    }
    for (size_t hero = 0; hero < bearers_.size(); hero++) lay_bearer(static_cast<int>(hero), stands);
    // A friend's drawing already shows how high she rides or flies. Her own model starts at the floor instead.
    for (Stand& rider : stands) {
        if (rider.riding <= 0 || !rider.type->hero) continue;
        if (rider.figure.own) rider.figure.top -= rider.riding;
        const auto bearer = std::find_if(stands.begin(), stands.end(), [&](const Stand& one) { return one.type->hero && one.carries == rider.instance; });
        if (bearer == stands.end() || !bearer->figure.own) continue;
        constexpr float kHands = 18;  // NovaPartyHands
        const auto seat = crown(bearer->hero);
        const float lands = std::clamp((rider.riding - 12) / (kHands - 12), 0.0f, 1.0f);
        rider.figure.left += seat.across * lands;
        rider.figure.top += (seat.down + kHands + (rider.figure.own ? kFeet * steep_ : 0)) * lands;
    }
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
