#include "view/lens.h"

#include <algorithm>
#include <cmath>

#include "view/kept_floor.h"
#include "view/shader_tools.h"
#include "view/valley.h"

namespace beyond {

namespace {
constexpr double kFirstInRoom = 0.20;  // the wall at its end has doors, windows and what hangs there
constexpr int kCells = 16;             // across and down in the game's picture

// How far above white anything is with HDR. The sparks of fireworks only add their light, and where many lie over each other there would be no end to
// it. On their evening nothing outdoors is brighter than the core of a flame, and as long as one of them opens a little less, because its heart is large.
float most_above(const Lighting& lighting) {
    constexpr float kNoEnd = 100, kFlame = 0.5f, kHeart = 0.4f, kComes = -6, kOpens = 10;
    if (!lighting.has_fireworks()) return kNoEnd;
    float opens = 0;
    for (const Fireworks::Burst& burst : lighting.fireworks().bursts()) opens = std::max(opens, part_of(burst.age, kComes, 0) * (1 - part_of(burst.age, kOpens, 2 * kOpens)));
    return mix(kFlame, kHeart, opens);
}

// Just behind the foot of the castle's wall (valley.h)
double wall_row(const TiltedCamera& camera) { return camera.project(camera.x + camera.width() / 2, KeptFloor::kEastLine, 0).y / camera.height() - 0.005; }
}

void Lens::open(int width, int height) {
    for (int i = 0; i < kLightAcross; i++) canvases_[i] = add_canvas(i <= kSoft ? width : width / 2, i <= kSoft ? height : height / 2);
    rows_ = {};
}

// One that is covered by the first thing that is drawn on it in every picture
int Lens::add_canvas(int width, int height) {
    const int canvas = graphics_.add_surface(width, height);
    graphics_.set_fleeting(canvas, true);
    return canvas;
}

void Lens::close() {
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
    for (int* const canvas : {&reduced_, &light_, &small_}) {
        if (*canvas) graphics_.remove_texture(*canvas);
        *canvas = 0;
    }
}

void Lens::focus(double player, double boss, double walls, double part) {
    const Rows usual;
    const double sharp = usual.first + (kFirstInRoom - usual.first) * walls;
    const double first = std::min({player - 0.14, boss - 0.12, sharp}), last = std::max(player + 0.10, usual.last);
    rows_.first += (std::max(first, 0.0) - rows_.first) * part;
    rows_.last += (std::min(last, 1.0) - rows_.last) * part;
}

Lens::Rows Lens::within(const TiltedCamera::Sides& around, const Rows& rows) {
    constexpr double kLonger = 0.75;
    const double high = TiltedCamera::kHeight + around.top + around.bottom, top = around.top / high, own = TiltedCamera::kHeight / high;
    return {top + rows.first * own, top + rows.last * own, rows.way * own + kLonger * std::max(top, around.bottom / high)};
}

void Lens::draw(const Sources& from, const Rectangle& to) {
    const Graphics::Settings before = graphics_.settings();
    const Mood& mood = from.lighting.mood();
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    graphics_.set_matrix(Graphics::kWorld, {});
    const bool is_staged = !from.stage.is_plain(), is_far = !is_staged && from.camera.is_low() && shaders_.has(ShaderSet::kFarLens);
    int source = reduce(from, is_far);
    for (int i = 0; i <= kWide; i++) {
        int shader = ShaderSet::kSoftAcross + i;
        if (i == kSoftAcross && source != from.scene) shader = ShaderSet::kSoftDown;
        else if (i == kSoftAcross && is_far) shader = ShaderSet::kFarSoftAcross;
        source = soften(source, static_cast<Canvas>(i), static_cast<ShaderSet::Kind>(shader), i >= kWideAcross ? 2 : 1.2f, &from);
    }
    int softer = canvases_[kSoft];
    if (is_staged && from.stage.spot.blur > 0) {
        softer = soften(soften(canvases_[kSoft], kSofterAcross, ShaderSet::kSoftDown, 1.4f), kSofter, ShaderSet::kSoftDown, 1.4f);
    }
    if (shaders_.are_bright()) {
        soften(soften(gather(from.scene, light_, ShaderSet::kBrightLight, most_above(from.lighting)), kLightAcross, ShaderSet::kSoftDown, 1.2f), kLight, ShaderSet::kSoftDown, 1.2f);
    }
    graphics_.set_shader(shaders_[is_staged ? ShaderSet::kStagedLens : is_far ? ShaderSet::kFarLens : ShaderSet::kLens]);
    if (is_staged) put_stage(from, softer);
    if (is_far) put_far(from);
    const Rows rows = within(from.camera.sides(), rows_);
    put(graphics_, "Focus", {static_cast<float>(rows.first), static_cast<float>(rows.last), static_cast<float>(rows.way), static_cast<float>(from.blur * 1.15)});
    constexpr float kFrame = 0.55f;
    put(graphics_, "Look", {mood.glow, mood.corners, mood.saturation, mood.night});
    put(graphics_, "Frame", kFrame * static_cast<float>(from.camera.low()));
    put(graphics_, "Darker", mood.darker);
    put(graphics_, "Brighter", mood.brighter + mood.darker * -1);
    // Without fog between the trees a little of it lies over all of them.
    const float fog = from.lighting.rain() && !shaders_.has(ShaderSet::kFog) ? 0.20f * mood.mist : 0, haze = mood.haze_strength + fog;
    const Colour colour = haze > 0 ? (mood.haze * mood.haze_strength + mood.ambient * fog) * (1 / haze) : mood.haze;
    put(graphics_, "Haze", {colour.red, colour.green, colour.blue, haze});
    put_texture(graphics_, "Soft", canvases_[kSoft], Graphics::kFiltered);
    put_texture(graphics_, "Air", canvases_[kWide], Graphics::kFiltered);
    if (shaders_.are_bright()) {
        constexpr float kStroke = 0.35f;  // which is nearly twice the light, for the two or three pictures that one is there
        put(graphics_, "Stroke", kStroke * from.lighting.night().flash() * from.lighting.night().flash());
        put(graphics_, "Most", most_above(from.lighting));
        put_texture(graphics_, "Light", canvases_[kLight], Graphics::kFiltered);
    }
    if (from.enlarged.across > 0) enlarge(from, to);
    else show(from, from.scene, to, kCells);
    graphics_.set_settings(before);
}

// The game's part of a picture, with the present shader, and after that all around it.
void Lens::show(const Sources& from, int picture, const Rectangle& to, int cells) {
    const Rectangle own = from.camera.own_part();
    put_picture(graphics_, picture, to, cells, own);
    if (!from.around || !from.around->is_there()) return;
    const Rectangle all = from.around->all();
    const auto across = [&](const WindowLine& line) { return own.left + (own.right - own.left) * line.there; };
    const auto down = [&](const WindowLine& line) { return own.top + (own.bottom - own.top) * line.there; };
    from.around->begin();
    each_cell_beside(from.around->placing(), kCells, [&](const WindowLine& left, const WindowLine& top, const WindowLine& right, const WindowLine& bottom) {
        put_part(graphics_, picture, {left.at * all.right, top.at * all.bottom, right.at * all.right, bottom.at * all.bottom}, {across(left), down(top), across(right), down(bottom)});
    });
    darken_beside(graphics_, from.around->placing(), all);
    from.around->end();
}

// Draws with the shader of the lens onto a canvas as small as the scene first.
void Lens::enlarge(const Sources& from, const Rectangle& to) {
    const int width = graphics_.width(from.scene), height = graphics_.height(from.scene);
    if (small_ && (graphics_.width(small_) != width || graphics_.height(small_) != height)) {
        graphics_.remove_texture(small_);
        small_ = 0;
    }
    if (!small_) small_ = add_canvas(width, height);
    graphics_.set_bright(small_, shaders_.are_bright());
    graphics_.set_target(small_);
    put_picture(graphics_, from.scene, {0, 0, static_cast<float>(width), static_cast<float>(height)}, kCells);
    graphics_.reset_target();
    graphics_.set_shader(shaders_[ShaderSet::kEnlarged]);
    put(graphics_, "Canvas", {1 / static_cast<float>(width), 1 / static_cast<float>(height), from.enlarged.across, from.enlarged.down});
    show(from, small_, to, 1);
}

// The first blur reads a few places of the scene for every pixel of its small canvas. On large screens too much would lie between them,
// and grass gets streaks that crawl when the camera moves. There all of it comes together on a small canvas first.
int Lens::reduce(const Sources& from, bool is_far) {
    constexpr int kMuch = 3;
    if (!shaders_.has(ShaderSet::kReduced) || graphics_.width(from.scene) <= kMuch * graphics_.width(canvases_[kSoft])) return from.scene;
    return gather(from.scene, reduced_, is_far ? ShaderSet::kFarReduced : ShaderSet::kReduced, 0, is_far ? &from : nullptr);
}

int Lens::gather(int scene, int& canvas, ShaderSet::Kind shader, float most, const Sources* far) {
    const int width = graphics_.width(canvases_[kSoft]), height = graphics_.height(canvases_[kSoft]);
    if (!canvas) canvas = add_canvas(width, height);
    graphics_.set_bright(canvas, shader == ShaderSet::kBrightLight);
    graphics_.set_target(canvas);
    graphics_.set_shader(shaders_[shader]);
    put(graphics_, "Step", {1 / (3 * static_cast<float>(width)), 1 / (3 * static_cast<float>(height))});
    if (most > 0) put(graphics_, "Most", most);
    if (far) put_far(*far);
    put_picture(graphics_, scene, {0, 0, static_cast<float>(width), static_cast<float>(height)});
    graphics_.reset_target();
    return canvas;
}

// Blurs a picture in one direction. Gives the canvas.
int Lens::soften(int source, Canvas canvas, ShaderSet::Kind shader, float step, const Sources* from) {
    if (!canvases_[canvas]) canvases_[canvas] = add_canvas(graphics_.width(source), graphics_.height(source));  // those for HDR
    const int target = canvases_[canvas];
    graphics_.set_bright(target, canvas == kLightAcross || canvas == kLight);
    const float width = static_cast<float>(graphics_.width(target)), height = static_cast<float>(graphics_.height(target));
    const bool across = canvas == kSoftAcross || canvas == kWideAcross || canvas == kSofterAcross || canvas == kLightAcross;
    graphics_.set_target(target);
    graphics_.set_shader(shaders_[shader]);
    put(graphics_, "Step", {across ? step / width : 0, across ? 0 : step / height});
    if (canvas == kWide && from) use_air(*from);
    if (shader == ShaderSet::kFarSoftAcross && from) put_far(*from);
    put_picture(graphics_, source, {0, 0, width, height});
    graphics_.reset_target();
    return target;
}

// The light of the air before what is far away.
void Lens::put_far(const Sources& from) {
    put(graphics_, "Rows", from.camera.rows().at);
    put(graphics_, "Before", {from.air.red, from.air.green, from.air.blue, static_cast<float>(from.camera.low())});
    const double first = Valley::first_row(from.camera) - 0.025;
    const Edge edge = edge_before(from.camera);
    put(graphics_, "Clear", {static_cast<float>(Valley::clear_to(from.camera)), static_cast<float>(1 / Valley::kHazy), static_cast<float>(first),
                             static_cast<float>(1 / std::max(wall_row(from.camera) - first, 0.01))});
    put(graphics_, "Edge", {static_cast<float>(edge.row), static_cast<float>(edge.part)});
}

// What stands before the castle's wall is nearer than that, and what lies behind the land is further away.
Lens::Edge Lens::edge_before(const TiltedCamera& camera) {
    const double row = Valley::row_behind(camera) + 0.005;
    return {row, 1 / std::max(wall_row(camera) - row, 0.01)};
}

// What a moment does to the finished picture (stage.h).
void Lens::put_stage(const Sources& from, int softer) {
    const Stage& stage = from.stage;
    const Spotlight& spot = stage.spot;
    const TiltedCamera::Point at = from.camera.project(spot.at.x, spot.at.y, spot.at.z);
    const float broad = static_cast<float>(from.camera.width()), high = static_cast<float>(from.camera.height());
    const float reach = std::max(spot.reach * static_cast<float>(at.size), 1.0f), veil = static_cast<float>(at.size) / reach;
    put(graphics_, "Spot", {static_cast<float>(at.x) / broad, static_cast<float>(at.y) / high, broad / reach, high / (reach * spot.high)});
    put(graphics_, "Outside", {spot.outside.red, spot.outside.green, spot.outside.blue, spot.edge});
    put(graphics_, "Beside", {spot.blur, spot.grey, spot.warm});
    put(graphics_, "Veil", {stage.veil.colour.red, stage.veil.colour.green, stage.veil.colour.blue, stage.veil.much});
    put(graphics_, "VeilEdge", {stage.veil.from * veil, stage.veil.to * veil, spot.inside});
    // The larger they are, the more one sees of their edges, and the less of what lies in them.
    constexpr float kDeep = 0.30f;
    const Stage::Squares& squares = stage.squares;
    const Stage::Squares::Count count = squares.in(broad, high);
    put(graphics_, "Squares", {count.across, count.down, count.halfway, squares.much});
    put(graphics_, "Shown", {broad, high});
    put(graphics_, "Gone", {squares.gone, kDeep * part_of(squares.wide, 1.2f, 4), part_of(squares.wide, 1.6f, 6)});
    put_texture(graphics_, "Softer", softer, Graphics::kFiltered);
}

void Lens::use_air(const Sources& from) {
    const float per_width = 1 / static_cast<float>(from.camera.width()), per_height = 1 / static_cast<float>(from.camera.height());
    const Mood& mood = from.lighting.mood();
    float halos[4 * Lamps::kMost], colours[4 * Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = from.lighting.lamps().at(i);
        const TiltedCamera::Point at = from.camera.project(lamp.x, lamp.y, lamp.z);
        // From far away one sees how it lights the mist around it, and close by not so much.
        const float low = lamp.flame ? static_cast<float>(from.camera.low()) * (1 - 0.7f * part_of(static_cast<float>(at.size), 0.5f, 1.5f)) : 0, size = 0.75f + 0.75f * low;
        const float halo[4] = {static_cast<float>(at.x) * per_width, static_cast<float>(at.y) * per_height, 1 / (lamp.reach * size * static_cast<float>(at.size) * per_height),
                               lamp.halo * mood.halo * (1 + 0.5f * low) * (lamp.y < from.behind ? from.glow : 1)};
        const float colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum()};
        std::copy_n(halo, 4, halos + 4 * i);
        std::copy_n(colour, 4, colours + 4 * i);
    }
    put(graphics_, "Aspect", per_height / per_width);
    put(graphics_, "HaloAt", halos);
    put(graphics_, "LampColour", colours);
    // Between walls they come from the windows (sunbeams.h).
    put(graphics_, "Beams", {mood.beams.red, mood.beams.green, mood.beams.blue, mood.beam_strength * (1 - from.lighting.between_walls())});
    put(graphics_, "Mist", from.lighting.rain() ? 0 : mood.mist);  // there it lies between the trees (fog.h)
    put_texture(graphics_, "Soft", canvases_[kSoft], Graphics::kFiltered);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put(graphics_, "Drift", {static_cast<float>(from.camera.x) * per_width, static_cast<float>(from.camera.y) * per_height, static_cast<float>(from.time % 100000) - from.early, mood.glow});
}

}  // namespace beyond
