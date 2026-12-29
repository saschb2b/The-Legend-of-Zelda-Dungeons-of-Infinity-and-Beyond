#include "view/figures.h"

#include <algorithm>
#include <cmath>

#include "view/figure_light.h"
#include "view/figure_matter.h"
#include "view/figure_page.h"
#include "view/fire_shadows.h"
#include "view/in_depth.h"
#include "view/kinds.h"
#include "view/lamp_shade.h"
#include "view/rampart_stones.h"
#include "view/returned_light.h"
#include "view/shade_maps.h"
#include "view/shader_tools.h"
#include "view/stage.h"
#include "view/water.h"

namespace beyond {

namespace {

bool lies(const Stand& stand) {
    const ThingType::Kind kind = stand.type->kind;
    return kind == ThingType::kSky || kind == ThingType::kFloor || (kind == ThingType::kPainted && !stand.raised);
}

// Then what stands beside it keeps light from it.
// What comes out of a chest is over all else also while it is still behind the lid.
bool is_above(const Stand& stand) { return stand.level >= kLevelAboveUpper || stand.rises >= 0; }
bool is_on_floor(const Stand& stand) { return !stand.gate && !stand.is_up() && !lies(stand) && !is_above(stand); }

// What of the lamps' light does not arrive beside him. His own shadow does not count.
ShadeOfLamps shade_of_lamps(const Frame& frame, const Stand& stand, double x) {
    ShadeOfLamps all = frame.fires.at(x, stand.spot.y, stand.low);
    const ShadeOfLamps moving = frame.moving.at(x, stand.spot.y, stand.low, stand.instance);
    for (int i = 0; i < Lamps::kMost; i++) all.until[i] = std::max(all.until[i], moving.until[i]);
    return all;
}

bool is_held_up(const Frame& frame, const Stand& stand) { return stand.instance && stand.instance == frame.stage.found; }

// What covers the picture, and what is held up, keep their colours. So does the sky, and so does a ghost: no light falls on him.
bool keeps_its_colours(const Frame& frame, const Stand& stand) {
    const ThingType& type = *stand.type;
    return is_held_up(frame, stand) || type.spirit > 0 || type.kind == ThingType::kCover || type.kind == ThingType::kSky;
}

// How much brighter than the game draws it something is that keeps its colours. Where a room is dark one would see its light, but not what it is.
float brightness_of(const Frame& frame, const Stand& stand) {
    constexpr float kDarkest = 0.22f;
    if (frame.stage.brought_out <= 0 || stand.instance != frame.stage.found) return 1;
    return 1 + frame.stage.brought_out * (1 / std::max(frame.lighting.shown_at(stand.middle, stand.spot.y), kDarkest) - 1);
}

// Nobody gets lost in the haze at the far end.
float clearness(const Frame& frame, const Stand& stand) {
    const double row = frame.camera.own_row(frame.camera.project(stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z));
    const float far = std::clamp(1 - static_cast<float>(row) / 0.45f, 0.0f, 1.0f);
    return 1 + frame.lighting.room_at(stand.middle, stand.spot.y).mood.haze_strength * far * far * (3 - 2 * far);
}

// Only one patch of coloured light can reach a figure at once. Follow its slant from his chest to the nearest window.
void put_glass(Graphics& graphics, const Frame& frame, const Stand& stand, bool takes) {
    const Lighting::Room& room = frame.lighting.room_at(stand.middle, stand.spot.y);
    const Sunlight& light = room.below.sunlight.has_sun() ? room.below.sunlight : room.sunlight;
    const Sunlight::Pane* nearest = nullptr;
    if (takes && light.style == RoomWindow::kStained) {
        const double high = stand.spot.z + 8, x = stand.middle + stand.spot.aside + high * light.across, y = stand.spot.y + high * light.down;
        double best = 64;
        for (int i = 0; i < light.count; i++) {
            const Sunlight::Pane& pane = light.panes[i];
            const double away = std::hypot(x - pane.x - (pane.window.side == WallFrame::kEast ? 2 * high * light.across : 0), y - pane.y);
            if (away < best) nearest = &pane, best = away;
        }
    }
    if (!nearest || nearest->daylight <= 0) return put(graphics, "GlassAt", {0, 0, 0, 0});
    const RoomWindow::Shape& shape = shape_of(light.style);
    put(graphics, "GlassAt", {nearest->x, nearest->y, nearest->z, nearest->daylight * room.open});
    put(graphics, "GlassTurn", nearest->turn);
    put(graphics, "GlassFall", {nearest->window.side == WallFrame::kEast ? -light.across : light.across, light.down, shape.half, shape.tall});
    put(graphics, "Stir", frame.time * 0.021f);
}

void look_at(Graphics& graphics, const TiltedCamera& camera, const Matrix& view) {
    graphics.set_matrix(Graphics::kView, view);
    graphics.set_matrix(Graphics::kProjection, camera.projection());
    graphics.set_matrix(Graphics::kWorld, {});
}

}  // namespace

TiltedCamera::Moved Figures::moved(const Frame& frame, const Stand& stand) const {
    const std::optional<TiltedCamera::Moved>& hero = heroes_[static_cast<size_t>(std::max<int>(stand.hero, 0))];
    return stand.borne && hero ? *hero : frame.camera.moved(stand.spot, stand.middle);
}

void Figures::begin(const Frame& frame) {
    heroes_ = {};
    for (const Stand& stand : frame.stands) {
        if (stand.type->hero && frame.is_coarse()) heroes_[static_cast<size_t>(std::max<int>(stand.hero, 0))] = frame.camera.moved(stand.spot, stand.middle);
    }
    if (!is_full()) return;
    // These stay the same for all cards of a picture.
    graphics_.set_shader(shaders_[ShaderSet::kCard]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_night();
    const float back = thrown_back(frame.lighting, frame.camera);
    if (back > 0) put(graphics_, "KeyBack", back / static_cast<float>(frame.camera.sine()));
    graphics_.set_shader(-1);
}

void Figures::draw(const Frame& frame, const Stand& stand, float mark, float seen) {
    if (stand.type->hero || stand.type->held || stand.borne) seen *= stand.there;
    if (stand.figure.cell.width > 0) draw_card(frame, stand, mark, seen);
    else draw_itself(frame, stand, mark, seen);
}

// How much of the main light it lacks. On its way through a wall it is dark. A card knows further below what keeps light from it (put_light).
float Figures::shade_at(const Frame& frame, const Stand& stand) const {
    if (stand.gate) return 1;
    if (stand.is_up() || lies(stand) || is_above(stand) || stand.type->shines()) return 0;
    constexpr float kInShade = 0.7f;  // so much of what he lacks one sees: one must not have to look for him
    const double x = stand.middle, y = stand.spot.y - 1;
    const bool knows = stand.figure.cell.width > 0, storms = frame.lighting.rain();
    return frame.lighting.shade_of_figure(x, y, stand.low, storms ? frame.lighting.shade_at(x, y, stand.low) : knows ? 0 : kInShade * frame.shades.kept_from(x + stand.spot.aside, y, stand.low),
                                          frame.shades.comes_in(x, y, stand.low, Lighting::kChest));
}

// For what is drawn in the coordinates of the flat picture. The hole in the castle's wall is only painted on that: who goes into it stays before it.
Matrix Figures::upright(const Frame& frame, const Stand& stand) const {
    if (stand.type->seal && frame.camera.is_around()) {
        // The beam and the seal stand between the two solid posts. Each column has its own depth.
        Matrix gate = frame.camera.ground(stand.spot.z);
        for (int i = 0; i < 3; i++) {
            gate.at[12 + i] += static_cast<float>(stand.spot.aside * gate.at[i] + stand.spot.y * gate.at[4 + i] + stand.spot.foot * gate.at[8 + i]);
            gate.at[4 + i] = -gate.at[8 + i];
        }
        // The beam is recorded before the two posts, the small gold crest after
        // them. Widen only the crest about its centre and lift it clear of the glare.
        const Rectangle ink = graphics_.extent_of(stand.drawing).part;
        if (ink.right > ink.left && ink.right - ink.left < 48) {
            const double x = (ink.left + ink.right) * 0.5, y = (ink.top + ink.bottom) * 0.5;
            constexpr float kWider = 1.65f;
            for (int i = 0; i < 3; ++i) {
                gate.at[12 + i] += static_cast<float>((1 - kWider) * (x * gate.at[i] + y * gate.at[4 + i]) - 5 * gate.at[4 + i]);
                gate.at[i] *= kWider;
                gate.at[4 + i] *= kWider;
            }
        }
        return gate;
    }
    const double before = before_of(stand) + (stand.gate && stand.gate->hole ? stand.inside : 0) + (stand.behind_him ? 0 : kOverHim * stand.in_hands);
    return frame.is_coarse() ? frame.camera.in_pixels(moved(frame, stand), stand.figure.left, stand.figure.top) : frame.camera.standing(stand.spot, stand.middle, before);
}

void Figures::draw_card(const Frame& frame, const Stand& stand, float mark, float seen) {
    // The back of a card lies further from the eye than its front, so that one sees its side on the way to the middle of the picture, and
    // since it leans back, below it: less of that for an eye that is as low as he is.
    constexpr double kPull = 1.2;
    const double kThick = 1.5 * (1 + (frame.camera.cosine() / TiltedCamera::kCosine - 1) * frame.camera.around());
    const Stand::Figure& figure = stand.figure;
    const TiltedCamera::Point foot = frame.camera.project(stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z);
    const double fine = figure.fine, half = frame.camera.own_width() / 2, aside = std::clamp((half + frame.camera.sides().left - foot.x) / half, -1.0, 1.0) * kPull;
    const float size = static_cast<float>((frame.is_coarse() ? 1 : foot.size) / fine);
    const Density dense{size * frame.density.across, size * frame.density.down};
    const float shade = shade_at(frame, stand);
    const FigureGhost ghost = ghost_of(stand, is_held_up(frame, stand));
    seen *= ghost.denser;
    look_at(graphics_, frame.camera, upright(frame, stand));
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    if (shaders_.has_rows()) graphics_.set_alpha_mark(mark);
    graphics_.set_shader(shaders_[ShaderSet::kCard]);
    put(graphics_, "Canvas", {1.0f / static_cast<float>(frame.figures.width()), 1.0f / static_cast<float>(frame.figures.height()), dense.across, dense.down});
    const double thick = figure.own ? 0 : fine * static_cast<double>(stand.type->thick);
    put(graphics_, "Side", {static_cast<float>(aside * thick), static_cast<float>(kThick * thick), 0.42f});
    const Area& cell = figure.cell;
    put(graphics_, "Cell", {static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.x + cell.width), static_cast<float>(cell.y + cell.height)});
    put_place(frame, stand, shade, seen, true);
    const Rectangle place = FigurePage::place_of(stand);
    put(graphics_, "Spirit", {ghost.shines.red, ghost.shines.green, ghost.shines.blue, ghost.fades});
    put(graphics_, "From", {static_cast<float>(figure.cell.x) + (static_cast<float>(stand.middle) - place.left) * static_cast<float>(fine),
                            static_cast<float>(figure.cell.y) + (static_cast<float>(stand.spot.foot) - place.top) * static_cast<float>(fine),
                            static_cast<float>(fine)});
    if (is_full()) Look(graphics_, shaders_, frame).put_patterns();
    put_wading(frame, stand);
    put_texture(graphics_, "Shapes", frame.figures.shapes(), Graphics::kFiltered);
    put_light(frame, stand, shade);
    const Rectangle part = frame.figures.part_of(stand);
    // So far to each side of its middle, as far as it is there
    const auto put_rows = [&](float top, float bottom, double far) {
        const float left = std::max(place.left, static_cast<float>(stand.middle - far)), right = std::min(place.right, static_cast<float>(stand.middle + far));
        if (right <= left || bottom <= top) return;
        const float across = (part.right - part.left) / (place.right - place.left), down = (part.bottom - part.top) / (place.bottom - place.top);
        put_part(graphics_, frame.figures.colours(), {left, top, right, bottom},
                 {part.left + (left - place.left) * across, part.top + (top - place.top) * down, part.left + (right - place.left) * across, part.top + (bottom - place.top) * down});
    };
    const float ends = std::max(static_cast<float>(stand.ends), place.top);
    if (stand.room.below > 0) {
        put_rows(place.top, std::min(ends, place.bottom), stand.room.above);
        put_rows(ends, place.bottom, stand.room.below);
    } else if (ends < place.bottom) {
        put_rows(place.top, ends, static_cast<double>(place.right - place.left));
    } else {
        put_part(graphics_, frame.figures.colours(), place, part);
    }
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

void Figures::draw_itself(const Frame& frame, const Stand& stand, float mark, float seen) {
    const bool covers = stand.type->kind == ThingType::kCover, flat = lies(stand);
    look_at(graphics_, frame.camera, covers ? frame.camera.flat() : flat ? frame.camera.ground(stand.spot.z) : upright(frame, stand));
    const InDepth how(graphics_, flat ? kLyingOn : graphics_.depth());
    const float shade = shade_at(frame, stand);
    for (const ShaderSet::Kind shader : {ShaderSet::kFigure, ShaderSet::kGameFigure}) {
        graphics_.set_shader(shaders_[shader]);
        put_place(frame, stand, shade, seen, !flat && !covers);
        put_light(frame, stand, shade);
    }
    graphics_.set_shader(-1);
    if (shaders_.has_rows()) graphics_.set_alpha_mark(mark);
    Graphics::Retouch how_drawn{shaders_[ShaderSet::kFigure], shaders_[ShaderSet::kGameFigure], Graphics::Retouch::kNewAlpha, frame.kinds != nullptr};
    const bool is_cut = frame.camera.is_around() && !flat && !covers;
    if (is_cut) draw_below(frame, stand, how_drawn);
    if (!(graphics_.depth() & Graphics::kHiding)) {
        graphics_.draw_recording(stand.drawing, how_drawn);
        if (is_cut) graphics_.set_clip({});
        return;
    }
    // All of it lies in one plane, where the last thing is before the others, as the game has it. So it hides what is behind it only when it is there. Light does not.
    const uint32_t hides = graphics_.depth();
    graphics_.set_depth(hides & ~Graphics::kHiding);
    graphics_.draw_recording(stand.drawing, how_drawn);
    graphics_.set_depth(hides);
    graphics_.set_colour_writes(false, false, false, false);
    how_drawn.only_covering = true;
    graphics_.draw_recording(stand.drawing, how_drawn);
    graphics_.set_colour_writes(true, true, true, true);
    if (is_cut) graphics_.set_clip({});
}

// The light of a blast reaches further down in its picture than its foot. Upright, the floor would cut it off there for an eye behind the player, so that part lies
// on the floor. After this only the rest is drawn.
void Figures::draw_below(const Frame& frame, const Stand& stand, const Graphics::Retouch& how_drawn) {
    const int wide = static_cast<int>(std::lround(frame.camera.width() * frame.density.across)), high = static_cast<int>(std::lround(frame.camera.height() * frame.density.down));
    const double foot = frame.camera.project(stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z).y;
    const int row = static_cast<int>(std::lround(std::clamp(foot * static_cast<double>(frame.density.down), 1.0, high - 1.0)));
    const Matrix upright = graphics_.matrix(Graphics::kProjection);
    graphics_.set_matrix(Graphics::kProjection, frame.camera.on_floor(stand.spot.z));
    graphics_.set_clip({0, row, wide, high - row});
    {
        const InDepth lies_there(graphics_, kLyingOn);
        graphics_.draw_recording(stand.drawing, how_drawn);
    }
    graphics_.set_matrix(Graphics::kProjection, upright);
    graphics_.set_clip({0, 0, wide, row});
}

void Figures::put_place(const Frame& frame, const Stand& stand, float shade, float seen, bool upright) {
    // It gets darker the further one goes in. Who has the eye behind him stays in the picture, but not in that hole: there he gets lost slowly.
    constexpr double kLost = 38;
    const bool is_around = frame.camera.is_around(), is_hole = stand.gate && stand.gate->hole;
    const double most = is_hole ? 1 : is_around ? 0.30 : 0.85, whole = is_hole ? kLost : Stand::kGone - 4;
    const double lost = is_hole && !is_around ? Door::dark_in_hole(stand.inside) : most * std::clamp((stand.inside - 2) / whole, 0.0, 1.0);
    float dark = stand.gate ? static_cast<float>(lost) : 0;
    // In the shadow of what swims far above it is darker by half as much as the floor, less beside a lamp.
    constexpr float kPassing = 0.15f;
    const double x = stand.middle + stand.spot.aside, y = stand.spot.y;
    if (const float below = frame.lighting.passing_shade.at(x, y); below > 0) dark += (1 - dark) * kPassing * below * light_on(frame.lighting, frame.camera, x, y, stand.spot.z, shade).no_lamp;
    const TiltedCamera::Way lean = frame.camera.lean(), eye = frame.camera.eye();
    put(graphics_, "Spot", {static_cast<float>(stand.spot.aside), static_cast<float>(stand.spot.y), static_cast<float>(stand.spot.z),
                            static_cast<float>(stand.spot.foot)});
    put(graphics_, "Upright", upright ? 1.0f : 0.0f);
    const bool fixed = stand.type->seal && frame.camera.is_around();
    if (fixed) put(graphics_, "Lean", {0, 0, 1});
    else put(graphics_, "Lean", {lean.x, lean.y, lean.z});
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
    if (frame.camera.is_around() && !fixed) {
        constexpr float kRises = 1.65f;  // as much as in the game's view (figure_shaders.h)
        const TiltedCamera::Way ahead = frame.camera.ahead();
        const float rises = static_cast<float>(1 / std::max(frame.camera.sine(), 0.3)) - kRises;
        put(graphics_, "Turned", {-ahead.y - 1, ahead.x, static_cast<float>(stand.middle + stand.spot.aside), rises});
    } else {
        put(graphics_, "Turned", {0, 0, 0, 0});
    }
    put(graphics_, "Shaded", {shade, dark});
    put(graphics_, "Seen", seen);
    const bool knows = is_on_floor(stand);
    put(graphics_, "Floor", !knows ? 1000 : stand.low ? kLowerFloor : 0);
    if (knows) {
        frame.shades.put_at(stand.middle, stand.spot.y - 1, stand.low);
        frame.returned.put(stand.middle + stand.spot.aside, stand.spot.y);
    } else {
        frame.shades.put_none();
        frame.returned.put_none();
    }
    put_kept(frame, stand, knows);
    if (frame.kinds) frame.kinds->put(stand);
    if (frame.camera.is_around()) put(graphics_, "Gate", {0, 0, 0, 0});  // the wall itself hides him
    else put_gate(stand);
}

// That at his left end and at his right one.
void Figures::put_kept(const Frame& frame, const Stand& stand, bool knows) {
    if (!is_full()) return;
    const double x = stand.middle + stand.spot.aside, half = std::clamp(stand.touch.half * 0.8, 3.0, 12.0);
    float first[8] = {}, second[8] = {};
    for (int side = 0; side < (knows ? 2 : 0); side++) {
        const double at = x + (side ? half : -half);
        const ShadeOfLamps all = shade_of_lamps(frame, stand, at);
        for (int i = 0; i < Lamps::kMost; i++) (i < 4 ? first : second)[4 * side + i % 4] = FireShade::coded(all.until[i] * FireShade::kHighest);
    }
    put(graphics_, "UntilFirst", first);
    put(graphics_, "UntilSecond", second);
    put(graphics_, "Across", {static_cast<float>(x - half), static_cast<float>(0.5 / half)});
}

// What is in the way through a wall can be seen through its opening only.
void Figures::put_gate(const Stand& stand) {
    // One without a frame is a hole in the wall, as wide as the opening of a door and as high.
    constexpr double kBeside = 6, kOver = 8, kHalf = Door::kWide / 2;
    const Door* const door = stand.gate;
    if (door && door->hole) {
        // What a bomb has torn into the castle's wall (rampart.h). Its front stands a little behind its foot.
        constexpr float kHigh = static_cast<float>(RampartStones::kHoleHigh * kSolidRise), kBack = 2;
        const float middle = static_cast<float>(door->x + kHalf);
        put(graphics_, "Gate", {static_cast<float>(door->y + Door::kDeep), middle - RampartStones::kHoleHalf, middle + RampartStones::kHoleHalf, kHigh});
        put(graphics_, "GateWay", {0, -1, kBack / kHigh, 0});
        return;
    }
    WallFrame frame;
    if (!door || door->down > 0 || !rooms_.find_frame(*door, frame)) {
        put(graphics_, "Gate", {0, 0, 0, 0});
        return;
    }
    const WallFrame::Place foot = frame.at(kHalf, Door::kDeep, 0), top = frame.at(kHalf, kOver, 0);
    const double out = door->across + door->down, high = top.z - foot.z, from = (door->across ? door->y : door->x) + kBeside;
    const double leans = (door->across ? top.x - foot.x : top.y - foot.y) * out / high;
    // Into a wall that is only an illusion somebody goes as into fog: what is behind its face is gone.
    const double until = door->secret ? from - 1 : from + Door::kWide - 2 * kBeside;
    put(graphics_, "Gate", {static_cast<float>(door->across ? foot.x : foot.y), static_cast<float>(from), static_cast<float>(until), static_cast<float>(high)});
    put(graphics_, "GateWay", {static_cast<float>(door->across), static_cast<float>(door->down), static_cast<float>(leans), static_cast<float>(foot.z)});
}

// The block is a little larger than what it holds.
void Figures::put_ice(const Frame& frame, const Stand& stand, bool there) {
    if (!there) {
        put(graphics_, "Ice", {0, 0, 0, 0});
        return;
    }
    const Rectangle place = FigurePage::place_of(stand);
    constexpr float kAside = 0.8f, kAbove = 0.3f, kBelow = 1.4f;
    const float left = place.left + kAside, right = place.right - kAside, top = place.top + kAbove, bottom = place.bottom - kBelow;
    const float middle = static_cast<float>(stand.middle), foot = static_cast<float>(stand.spot.foot);
    put(graphics_, "Ice", {(left + right) / 2 - middle, (top + bottom) / 2 - foot, (right - left) / 2, (bottom - top) / 2});
    put(graphics_, "Shown", frame.lighting.shown_at(stand.middle, stand.spot.y));
}

void Figures::put_wading(const Frame& frame, const Stand& stand) {
    const Stand::Wading& wading = stand.wading;
    put(graphics_, "Wading", {static_cast<float>(wading.x + stand.spot.aside), static_cast<float>(wading.deep), static_cast<float>(wading.half), frame.time});
    if (wading.deep <= 0) return;
    const float shown = frame.lighting.shown_at(stand.middle, stand.spot.y);
    if (wading.liquid == Liquid::kNone) {
        put(graphics_, "Shallows", {0.86f * shown, 0.74f * shown, 0.48f * shown, 0});
        put(graphics_, "Shining", 0.0f);
        return;
    }
    constexpr float kSeen = 0.80f, kShines = 1.7f;
    const RoomModel* const room = rooms_.room_at(stand.middle, stand.spot.foot);
    const LiquidLook& liquid = look_of(wading.liquid, room ? room->floor : 0, room && room->place.is_outdoors);
    float light[3];
    for (int i = 0; i < 3; i++) light[i] = (0.10f + 0.90f * liquid.web[i]) * std::max(shown, liquid.deep[3]);
    put(graphics_, "Shallows", {light[0], light[1], light[2], kSeen});
    put(graphics_, "Shining", liquid.deep[3] * kShines);
}

void Figures::put_light(const Frame& frame, const Stand& stand, float shade) {
    const FigureMatter matter = matter_of(stand);
    const bool shines = stand.type->shines(), card = stand.figure.cell.width > 0, plain = matter.shines || (shines && card) || keeps_its_colours(frame, stand);
    const float clear = clearness(frame, stand), own = plain ? brightness_of(frame, stand) * ghost_of(stand, is_held_up(frame, stand)).darker : 1;
    if (card) {
        constexpr float kEdge = 0.62f;
        put(graphics_, "Grey", {plain ? 0 : matter.grey, plain ? 0 : matter.whitens});
        put_ice(frame, stand, matter.in_ice);
        put_glass(graphics_, frame, stand, !plain && !shines && is_on_floor(stand));
        const double x = stand.middle + stand.spot.aside;
        put(graphics_, "Edge", plain || shines ? Colour{} : (frame.lighting.screens.on(x, stand.spot.y) + frame.lighting.spots.on(x, stand.spot.y)) * kEdge + frame.lighting.behind_figure(x, stand.spot.y, stand.spot.z, frame.shades.comes_in(x, stand.spot.y, stand.low, Lighting::kShoulders)));
    }
    // The flame at the player's belt burns as his light does. Turned down it only has its own colours.
    const float burns = stand.type->lantern ? frame.lighting.player_burns(stand.hero) : 1;
    if (!card && shaders_.are_bright()) put(graphics_, "Shines", shines && !plain && burns > 0 ? 1.0f : 0.0f);
    if (card && is_full()) {
        constexpr float kPlain = -3;
        const Lighting::Room& room = frame.lighting.room_at(stand.middle, stand.spot.y);
        const float gleams = matter.gloss * frame.lighting.shown_at(stand.middle, stand.spot.y);  // as dark as the game draws him there
        Look(graphics_, shaders_, frame).put_room(room, 1);
        if (room.walls) put(graphics_, "Pool", {0, 1});  // `shade` has it already
        put(graphics_, "Strength", {room.mood.exposure * clear, 0.35f + room.mood.gloss, 0.08f + 0.92f * room.open, room.dusk});
        put(graphics_, "Matter", {plain ? own : gleams, matter.sharp, plain ? kPlain : matter.metal, stand.type->round});
        put(graphics_, "Own", stand.figure.own ? 1.0f : 0.0f);
        if (stand.figure.own) {
            put(graphics_, "Matter", {0.22f * frame.lighting.shown_at(stand.middle, stand.spot.y), 0.35f, 0.0f, 1.0f});
            put(graphics_, "Grey", {0, 0});
        }
        put(graphics_, "Clear", matter.clear);
        put(graphics_, "Weave", matter.grain);
        put(graphics_, "Facing", {static_cast<float>(frame.camera.cosine()), static_cast<float>(frame.camera.sine())});
        put(graphics_, "Least", 0.05f + matter.glow + 0.20f * room.mood.night);
        put(graphics_, "Limit", clear * light_on(frame.lighting, frame.camera, stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z, shade).limit);
        return;
    }
    ShadeOfLamps kept;
    if (is_on_floor(stand)) kept = shade_of_lamps(frame, stand, stand.middle + stand.spot.aside);
    FigureLight light;
    if (plain) light.around = {own, own, own};
    else if (shines) light.around = Colour{1.05f, 1.05f, 1.05f} * (burns > 0 ? burns : 1);
    else if (stand.type->falls) light.around = frame.lighting.away_from_lamps(stand.middle, stand.spot.y) * clear;
    else light = light_on(frame.lighting, frame.camera, stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z, shade, &kept);
    if (!plain) light.around = light.around + Colour{matter.glow, matter.glow, matter.glow};
    if (card) {
        // Whoever walks into the shade gets darker from his feet up. A lamp beside him makes up for that.
        constexpr float kTakes = 0.25f;
        const auto left = [&](float high) {
            if (plain || shines || !is_on_floor(stand)) return 1.0f;
            const double x = stand.middle + stand.spot.aside, y = stand.spot.y - 1;
            return 1 - kTakes * light.no_lamp * (1 - (frame.shades.light_at(x - 4, y, stand.low, high) + frame.shades.light_at(x + 4, y, stand.low, high)) / 2);
        };
        put(graphics_, "Under", {left(3), left(34)});
    }
    const FigureLight::Way key = key_on_card(frame.lighting, frame.camera), &lamp = light.lamp_way;
    // Without a shape there is one light for all of it. With one some of it gets lost in its folds.
    constexpr float kFolds = 1.15f;
    const bool has_shape = card && shaders_.has(ShaderSet::kFigureSlope);
    if (!has_shape && !plain && !shines) light.around = light.around + light.key * 0.8f + light.lamp * 0.62f;
    else if (!plain && !shines) light.around = light.around + light.key * (kFolds * thrown_back(frame.lighting, frame.camera));
    put(graphics_, "FigureLight", {light.around.red, light.around.green, light.around.blue, plain || shines ? own : 0.0f});
    put(graphics_, "FigureKey", light.key * clear);
    put(graphics_, "FigureLamp", light.lamp * clear);
    const float round = stand.type->round;
    put(graphics_, "KeyWay", {key.across * round, key.down * round, key.ahead});
    put(graphics_, "LampWay", {lamp.across * round, lamp.down * round, lamp.ahead});
}

}  // namespace beyond
