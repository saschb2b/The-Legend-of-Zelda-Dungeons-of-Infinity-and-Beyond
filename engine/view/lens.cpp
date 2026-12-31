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

void Lens::open(int width, int height, int wide) {
    wide_ = wide;
    fit(width, height);
    rows_ = {};
}

void Lens::fit(int width, int height) {
    close();
    for (int i = 0; i < kLightAcross; i++) {
        const int smaller = i <= kSoft ? 1 : i <= kWide ? wide_ : 2;
        canvases_[i] = add_canvas(width / smaller, height / smaller);
    }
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
    for (int* const canvas : {&reduced_, &light_, &small_, &shining_}) {
        if (*canvas) graphics_.remove_texture(*canvas);
        *canvas = 0;
    }
}

void Lens::focus(double first_hero, double last_hero, double boss, double walls, double part) {
    const Rows usual;
    const double sharp = usual.first + (kFirstInRoom - usual.first) * walls;
    const double first = std::min({first_hero - 0.14, boss - 0.12, sharp}), last = std::max(last_hero + 0.10, usual.last);
    rows_.first += (std::max(first, 0.0) - rows_.first) * part;
    rows_.last += (std::min(last, 1.0) - rows_.last) * part;
}

Lens::Rows Lens::within(const TiltedCamera::Sides& around, const Rows& rows, bool full) {
    constexpr double kLonger = 0.75;
    const double high = TiltedCamera::kHeight + around.top + around.bottom, top = around.top / high, own = TiltedCamera::kHeight / high;
    if (full) {
        // Move each soft end out with the window. Even one extra row must not suddenly sharpen the whole room.
        const auto soft = [own](double edge, double extra) { return edge * own * std::max(0.0, 1 - extra / (TiltedCamera::kHeight / 3)); };
        return {soft(rows.first, around.top), 1 - soft(1 - rows.last, around.bottom), rows.way * own};
    }
    return {top + rows.first * own, top + rows.last * own, rows.way * own + kLonger * std::max(top, around.bottom / high)};
}

void Lens::draw(const Sources& from, const Rectangle& to) {
    const Graphics::Settings before = graphics_.settings();
    const Mood& mood = from.lighting.mood();
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    graphics_.set_matrix(Graphics::kWorld, {});
    const bool is_staged = !from.stage.is_plain(), is_around = from.depths && shaders_.has(ShaderSet::kAroundLens);
    const bool is_far = !is_staged && !is_around && from.camera.is_low() && shaders_.has(ShaderSet::kFarLens);
    // Behind the player the lighter qualities show everything sharp. Then only what shines is gathered, at once on a canvas that is small enough for its glow.
    const bool is_sharp = from.depths && from.blur <= 0 && !is_around && !is_staged && shaders_.has(ShaderSet::kReduced);
    int source = is_sharp ? gather(from.scene, shining_, ShaderSet::kReduced, 0, nullptr, kWideAcross) : reduce(from, is_far);
    soft_ = is_sharp ? shining_ : canvases_[kSoft];
    for (int i = is_sharp ? kWideAcross : 0; i <= kWide; i++) {
        int shader = ShaderSet::kSoftAcross + i;
        if (i == kSoftAcross && source != from.scene) shader = ShaderSet::kSoftDown;
        else if (i == kSoftAcross && is_far) shader = ShaderSet::kFarSoftAcross;
        else if (i == kWide && from.depths) shader = ShaderSet::kAroundAir;
        source = soften(source, static_cast<Canvas>(i), static_cast<ShaderSet::Kind>(shader), i >= kWideAcross ? 4 / static_cast<float>(wide_) : 1.2f, &from);
    }
    int softer = canvases_[kSoft];
    if (is_staged && from.stage.spot.blur > 0.5f) {
        softer = soften(soften(canvases_[kSoft], kSofterAcross, ShaderSet::kSoftDown, 1.4f), kSofter, ShaderSet::kSoftDown, 1.4f);
    }
    if (shaders_.are_bright()) {
        soften(soften(gather(from.scene, light_, ShaderSet::kBrightLight, most_above(from.lighting)), kLightAcross, ShaderSet::kSoftDown, 1.2f), kLight, ShaderSet::kSoftDown, 1.2f);
    }
    const ShaderSet::Kind behind_him = is_staged ? ShaderSet::kAroundStaged : ShaderSet::kAroundLens;
    graphics_.set_shader(shaders_[is_around ? behind_him : is_staged ? ShaderSet::kStagedLens : is_far ? ShaderSet::kFarLens : ShaderSet::kLens]);
    if (is_around) put_depths(from), put_strikes(from);
    if (is_staged) put_stage(from, softer);
    if (is_far) put_far(from);
    const Rows rows = within(from.camera.sides(), rows_, from.full_view);
    const double softer_far = !from.camera.is_around() ? 1 : from.far.most > 0 ? 0.34 : 0.6;  // where one sees far, that has to stay something to look at
    put(graphics_, "Focus", {static_cast<float>(rows.first), static_cast<float>(rows.last), static_cast<float>(rows.way), static_cast<float>(from.blur * 1.15 * softer_far)});
    constexpr float kFrame = 0.55f;
    put(graphics_, "Look", {mood.glow, mood.corners, mood.saturation, mood.night});
    put(graphics_, "Lift", from.lighting.lift());
    put(graphics_, "Frame", kFrame * static_cast<float>(from.camera.low()));
    put(graphics_, "Darker", mood.darker * from.light);
    put(graphics_, "Brighter", (mood.brighter + mood.darker * -1) * from.light);
    // Without fog between the trees a little of it lies over all of them. The game's own camera sees what lies on the ground instead (ground_fog.h), and the crowns are clear.
    const float fog = shaders_.has(ShaderSet::kFog) ? 0 : from.lighting.rain() ? 0.20f * mood.mist * static_cast<float>(from.camera.low()) : 0.10f * from.lighting.mist(), haze = mood.haze_strength + fog;
    const Colour colour = haze > 0 ? (mood.haze * mood.haze_strength + mood.ambient * fog) * (1 / haze) : mood.haze;
    put(graphics_, "Haze", {colour.red, colour.green, colour.blue, haze});
    if (is_around && from.far.most > 0) put(graphics_, "Haze", {from.air.red, from.air.green, from.air.blue, from.far.most});
    put_texture(graphics_, "Soft", soft_, Graphics::kFiltered);
    put_texture(graphics_, "Air", canvases_[kWide], Graphics::kFiltered);
    if (shaders_.are_bright()) {
        constexpr float kStroke = 0.35f;  // which is nearly twice the light, for the two or three pictures that one is there
        put(graphics_, "Stroke", kStroke * from.lighting.night().flash() * from.lighting.night().flash());
        put(graphics_, "Most", most_above(from.lighting));
        put_texture(graphics_, "Light", canvases_[kLight], Graphics::kFiltered);
    }
    if (from.enlarged.across > 0) enlarge(from, to);
    else show(from, from.scene, to, kCells);
    if (from.depths && !is_around) draw_strikes(from, to);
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
    // It goes on for one pixel below the game's picture. Where these pixels are not those of the window, the edge lies within one that would stay empty.
    const Placing& placing = from.around->placing();
    const float wide = 1 / all.right, high = 1 / all.bottom;
    const float across_there = wide * static_cast<float>(placing.window.width) / static_cast<float>(placing.shown.width);
    const float down_there = high * static_cast<float>(placing.window.height) / static_cast<float>(placing.shown.height);
    from.around->begin();
    each_cell_beside(placing, kCells, [&](WindowLine left, WindowLine top, WindowLine right, WindowLine bottom) {
        if (left.there == 1) left = {left.at - wide, 1 - across_there};
        if (top.there == 1) top = {top.at - high, 1 - down_there};
        if (right.there == 0) right = {right.at + wide, across_there};
        if (bottom.there == 0) bottom = {bottom.at + high, down_there};
        put_part(graphics_, picture, {left.at * all.right, top.at * all.bottom, right.at * all.right, bottom.at * all.bottom}, {across(left), down(top), across(right), down(bottom)});
    });
    const TiltedCamera::Sides& more = from.camera.sides();  // in pixels of that camera, and the one at the stair has other ones than the game
    const double pixel_wide = TiltedCamera::kWidth / from.camera.own_width(), pixel_high = TiltedCamera::kHeight / from.camera.own_height();
    darken_beside(graphics_, placing, {more.left * pixel_wide, more.top * pixel_high, more.right * pixel_wide, more.bottom * pixel_high}, all, 1, from.full_view);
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

int Lens::gather(int scene, int& canvas, ShaderSet::Kind shader, float most, const Sources* far, Canvas as_large_as) {
    const int width = graphics_.width(canvases_[as_large_as]), height = graphics_.height(canvases_[as_large_as]);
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

// What is near is sharp, and so is he. From there on everything gets softer, and the air before it thicker.
void Lens::put_depths(const Sources& from) {
    const TiltedCamera::Depths by = TiltedCamera::depths();
    const float him = static_cast<float>(from.camera.away());
    const bool inside = from.lighting.between_walls() > 0.5;
    put_texture(graphics_, "Depths", from.depths, 0);
    put(graphics_, "ByDepth", {by.at[0], by.at[1]});
    const bool is_open = from.far.most > 0;
    put(graphics_, "Range", {him * (is_open ? 2.4f : 1.5f), 1 / (inside ? 260.0f : 900.0f), is_open ? from.far.begins : him * 1.2f, is_open ? from.far.thicker : 1 / (inside ? 420.0f : 1100.0f)});
}

void Lens::put_strikes(const Sources& from) {
    Strikes::Edge edges[Strikes::kMost];
    const bool is_struck = from.strikes && from.strikes->edges(edges);
    put(graphics_, "Struck", is_struck ? static_cast<float>(from.camera.width() / from.camera.height()) : 0);
    if (!is_struck) return;
    float places[4 * Strikes::kMost];
    for (size_t i = 0; i < Strikes::kMost; i++) {
        const float place[4] = {edges[i].x, edges[i].y, edges[i].shade, edges[i].light};
        std::copy_n(place, 4, places + 4 * i);
    }
    put(graphics_, "Strikes", places);
}

// The lighter qualities have no other lens for that eye. There it lies over the finished picture, and costs nothing as long as nobody strikes.
void Lens::draw_strikes(const Sources& from, const Rectangle& to) {
    constexpr int kAcross = 24, kDown = 14;
    constexpr float kLeast = 0.5f / 255;
    Strikes::Edge edges[Strikes::kMost];
    if (!from.strikes || !from.strikes->edges(edges)) return;
    struct Node {
        uint32_t times, plus;
        bool is_darker, is_lighter;
    } nodes[kDown + 1][kAcross + 1];
    const auto packed = [](const float (&colour)[3]) {
        uint32_t all = 0xff000000u;
        for (int i = 0; i < 3; i++) all |= static_cast<uint32_t>(std::lround(std::clamp(colour[i], 0.0f, 1.0f) * 255)) << (8 * i);
        return all;
    };
    const float wider = static_cast<float>(from.camera.width() / from.camera.height());
    for (int row = 0; row <= kDown; row++) {
        for (int column = 0; column <= kAcross; column++) {
            const Strikes::Cast here = Strikes::cast(edges, static_cast<float>(column) / kAcross, static_cast<float>(row) / kDown, wider);
            nodes[row][column] = {packed(here.times), packed(here.plus), here.times[0] < 1 - kLeast, here.plus[0] > kLeast};
        }
    }
    const Graphics::Plain plain = graphics_.plain();
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    for (const bool is_light : {false, true}) {
        // The colour that is there times this one, or both together
        graphics_.set_blend_factors(is_light ? 2 : 9, is_light ? 2 : 1, 1, 2);
        for (int cell = 0; cell < kDown * kAcross; cell++) {
            const int row = cell / kAcross, column = cell % kAcross;
            const Node* const corners[4] = {&nodes[row][column], &nodes[row][column + 1], &nodes[row + 1][column + 1], &nodes[row + 1][column]};
            if (std::none_of(std::begin(corners), std::end(corners), [&](const Node* node) { return is_light ? node->is_lighter : node->is_darker; })) continue;
            Vertex* const quad = graphics_.quads(1, plain.texture);
            for (int i = 0; i < 4; i++) {
                const float across = static_cast<float>(column + (i == 1 || i == 2)) / kAcross, down = static_cast<float>(row + i / 2) / kDown;
                quad[i] = {to.left + (to.right - to.left) * across, to.top + (to.bottom - to.top) * down, is_light ? corners[i]->plus : corners[i]->times, plain.u, plain.v};
            }
        }
    }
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

// Their edges are straight lines in the picture: where they cross its first row and its last one.
void Lens::put_pillars(const Sources& from) {
    float edges[8] = {2, 2, 2, 2, 2, 2, 2, 2};  // beside the picture
    for (size_t i = 0; i < from.pillars.size(); i++) {
        const UpperStorey::Pillar& pillar = from.pillars[i];
        if (pillar.high <= pillar.low) continue;
        for (const size_t side : {size_t{0}, size_t{1}}) {
            const double x = side == 0 ? pillar.left : pillar.right;
            const TiltedCamera::Point foot = from.camera.project(x, pillar.y, pillar.low), top = from.camera.project(x, pillar.y, pillar.high);
            const double leans = (top.x - foot.x) / std::min(top.y - foot.y, -1.0), first = foot.x - leans * foot.y;
            edges[i * 4 + side] = static_cast<float>(first / from.camera.width());
            edges[i * 4 + side + 2] = static_cast<float>((first + leans * from.camera.height()) / from.camera.width());
        }
    }
    put(graphics_, "Pillars", edges);
}

void Lens::use_air(const Sources& from) {
    const float per_width = 1 / static_cast<float>(from.camera.width()), per_height = 1 / static_cast<float>(from.camera.height());
    const Mood& mood = from.lighting.mood();
    float halos[4 * Lamps::kMost] = {}, colours[4 * Lamps::kMost] = {};
    int count = 0;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = from.lighting.lamps().at(i);
        const float sum = lamp.sum();
        if (sum <= 0) continue;
        const TiltedCamera::Point at = from.camera.project(lamp.x, lamp.y, lamp.z);
        // From far away one sees how it lights the mist around it, and close by not so much.
        const float low = lamp.flame ? static_cast<float>(from.camera.low()) * (1 - 0.7f * part_of(static_cast<float>(at.size), 0.5f, 1.5f)) : 0, size = 0.75f + 0.75f * low;
        const float strength = lamp.halo * mood.halo * (1 + 0.5f * low) * (lamp.y < from.behind ? from.glow : 1) * from.camera.before(lamp.x, lamp.y, lamp.z);
        if (strength <= 0) continue;
        // For an eye that goes around the player the shader finds out whether something hides it. It hangs in something that does not. Those that are behind
        // that eye it leaves out.
        constexpr double kBefore = 9;
        const float depth = !from.depths ? sum : static_cast<float>(TiltedCamera::depth_at(from.camera.far_of(lamp.x, lamp.y, lamp.z) - kBefore));
        if (depth <= 0) continue;
        const float halo[4] = {static_cast<float>(at.x) * per_width, static_cast<float>(at.y) * per_height, 1 / (lamp.reach * size * static_cast<float>(at.size) * per_height), strength};
        const float colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, depth};
        std::copy_n(halo, 4, halos + 4 * count);
        std::copy_n(colour, 4, colours + 4 * count);
        count++;
    }
    bool any_pillar = false;
    for (const UpperStorey::Pillar& pillar : from.pillars) any_pillar = any_pillar || pillar.high > pillar.low;
    put(graphics_, "Aspect", per_height / per_width);
    put_pillars(from);
    put(graphics_, "HasPillars", any_pillar && count > 0 ? 1.0f : 0.0f);
    put(graphics_, "HaloAt", halos);
    put(graphics_, "LampColour", colours);
    // Between walls they come from the windows (sunbeams.h).
    put(graphics_, "Beams", {mood.beams.red, mood.beams.green, mood.beams.blue, mood.beam_strength * (1 - from.lighting.between_walls())});
    put(graphics_, "Mist", from.lighting.rain() ? 0 : mood.mist);  // there it lies between the trees (fog.h)
    put_texture(graphics_, "Soft", soft_, Graphics::kFiltered);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    if (from.depths) {
        // The picture is a part of all that lies around him.
        const double wide = 2 * std::atan(from.camera.width() / 2 / from.camera.focal()) * 180 / 3.14159265358979323846;
        put_texture(graphics_, "Depths", from.depths, 0);
        put(graphics_, "Drift", {static_cast<float>(from.camera.turn() / wide), 0, static_cast<float>(from.time % 100000) - from.early, mood.glow});
        return;
    }
    put(graphics_, "Drift", {static_cast<float>(from.camera.x) * per_width, static_cast<float>(from.camera.y) * per_height, static_cast<float>(from.time % 100000) - from.early, mood.glow});
}

}  // namespace beyond
