#include "view/standing.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/figure_page.h"
#include "view/kinds.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr double kPiece = 32;  // rows of scenery that are blurred alike
}  // namespace

void Standing::begin(const Frame& frame, const Canvases& canvases) {
    canvases_ = canvases;
    using_ = known_[0] = known_[1] = known_[2] = kNothing;
    figures_.begin(frame);
}

void Standing::look_at(const Frame& frame, const Matrix& view) {
    graphics_.set_matrix(Graphics::kView, view);
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
}

// Where a point of the room is in the picture, from 0 at the top to 1.
float Standing::row_of(const Frame& frame, double x, double y, double z) const {
    return static_cast<float>(frame.camera.project(x, y, z).y / frame.camera.height());
}

void Standing::draw(const Frame& frame, int level, RoomModels::Which which, Groups groups) {
    begin_meadow(groups);
    air_.draw_floor(frame, level, which);
    air_.start(level, which);
    constexpr double kBefore = 5, kInfinity = std::numeric_limits<double>::infinity();
    const bool is_outside = level == kLevelUpper;
    const Torches& torches = frame.lighting.torches();
    double fire = is_outside ? torches.row() : kInfinity;
    if (is_outside) fog_.begin(frame);
    const bool is_floor = is_outside || level == kLevelLower;
    if (is_floor) fires_.begin(frame, !is_outside, which);
    each_from_the_back(frame.stands, level, which, [&](double from, double to) {
        // What flies is in front of all whose foot is not further south, as things are.
        for (;;) {
            const double air = air_.next() + kBefore, fog = is_outside ? fog_.next() : kInfinity, burning = is_floor ? fires_.next() : kInfinity;
            const double next = std::min({air, fog, fire, burning});
            if (next >= to) break;
            const double until = std::max(from, next);
            draw_scenery(frame, which, groups, from, until);
            use(frame, kNothing);
            if (next == fire) {
                torches.draw(graphics_, shaders_, frame.camera, frame.time);
                fire = kInfinity;
            } else if (next == burning) {
                fires_.draw(frame);
            } else if (next == fog) {
                fog_.draw(frame);
            } else {
                air_.draw(frame, std::min({to, fog, fire, burning}) - kBefore);
            }
            from = until;
        }
        draw_scenery(frame, which, groups, from, to);
        // Blades before somebody's feet hang over them.
        draw_meadow(frame, which, to - Meadow::kInFront);
    }, [&](const Stand& stand) { draw_thing(frame, stand); });
    use(frame, kNothing);
}

// The scenery on top of walls.
void Standing::draw_on_walls(const Frame& frame) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const Groups groups{Props::kOnWalls, Props::kOnWalls};
    begin_meadow(groups);
    draw_scenery(frame, RoomModels::kEvery, groups, -kInfinity, kInfinity);
    draw_meadow(frame, RoomModels::kEvery, kInfinity);
    draw_hung(frame, true);
}

// `on_top`: what stands on a wall that is cut below the place where the game has it.
void Standing::draw_hung(const Frame& frame, bool on_top) {
    if (hung_.has(on_top)) {
        use(frame, kScenery);
        hung_.draw(frame, on_top);
    }
    use(frame, kNothing);
    hung_.draw_flames(frame, on_top);
}

// The doors in the walls of a floor and what hangs there.
void Standing::draw_on_faces(const Frame& frame, bool upper) {
    doors_.draw_ways(frame, upper);
    if (doors_.has_leaves(upper)) {
        use(frame, kScenery);
        doors_.draw_leaves(frame, upper);
    }
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const Props::Group group = upper ? Props::kHungUpper : Props::kHungLower;
    draw_scenery(frame, RoomModels::kEvery, {group, group}, -kInfinity, kInfinity);
    if (upper) draw_hung(frame, false);
    else use(frame, kNothing);
}

// Makes the shader of bodies ready for scenery or for things, or that of what grows, or puts it away.
void Standing::use(const Frame& frame, Using what) {
    if (what == using_) return;
    using_ = what;
    if (what == kNothing) {
        graphics_.set_shader(-1);
        graphics_.set_filter(false);
        return;
    }
    look_at(frame, frame.camera.ground());
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    const bool plants = what == kPlants || what == kGrownThings;
    graphics_.set_shader(shaders_[plants ? ShaderSet::kPlant : what == kMeadow ? ShaderSet::kMeadow : ShaderSet::kBody]);
    if (!plants) {
        Look(graphics_, shaders_, frame).put_patterns();
        if (canvases_.structure) canvases_.structure->put(frame.atlas, what == kBodies);
        put_texture(graphics_, "Shadow", canvases_.shadows->canvas(), Graphics::kFiltered);
    }
    put_texture(graphics_, "Light", canvases_.light, Graphics::kFiltered);
    Using& known = known_[plants ? 1 : what == kMeadow ? 2 : 0];
    if (known == what) return;
    known = what;
    prepare(frame, what);
}

// What stays the same for a whole picture.
void Standing::prepare(const Frame& frame, Using what) {
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_matter();
    look.put_plants();
    look.put_wind();
    look.put_steps();
    const bool things = what == kBodies || what == kGrownThings;
    look.put_lean();
    look.put_scenery();
    if (frame.kinds && what == kScenery) frame.kinds->put_scenery(frame.camera, rooms_);
    put(graphics_, "Rain", frame.lighting.rain() ? 1.0f : 0.0f);
    // Nobody gets lost in the dark.
    constexpr float kLeast = 0.05f;
    put(graphics_, "Least", things ? kLeast : kLeast * frame.lighting.open());
}

// --- Scenery ---------------------------------------------------------------------------------------------------------

// Those whose feet lie between two rows, in pieces that are blurred alike.
void Standing::draw_scenery(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to) {
    const double first = frame.camera.north() - kPiece;
    from = std::max(from, first - Props::kDeepest);
    to = std::min(to, frame.camera.south() + 96);
    while (from < to) {
        const double until = shaders_.has_rows() ? std::min((std::floor(std::max(from, first) / kPiece) + 1) * kPiece, to) : to;
        for (int group = groups.first; group <= groups.last; group++) draw_group(frame, which, static_cast<Props::Group>(group), from, until);
        from = until;
    }
}

void Standing::draw_group(const Frame& frame, RoomModels::Which which, Props::Group group, double from, double to) {
    const bool plants = rooms_.has_props(group, which, from, to, Props::kPlants), bodies = rooms_.has_props(group, which, from, to);
    if (!plants && !bodies) return;
    use(frame, plants ? kPlants : kScenery);
    const double middle = frame.camera.x + frame.camera.width() / 2;
    // At the far end what stands is as sharp as its foot. Close by every row of it is as sharp as the floor beside it.
    const float row = row_of(frame, middle, (std::max(from, frame.camera.north() - kPiece) + to) / 2, 0);
    const bool marks = shaders_.has_rows() && (row < 0.5f || frame.camera.is_low());
    if (marks) graphics_.set_alpha_mark(row);
    // Row by row, as they stand behind each other. What follows on its own kind goes together with it.
    struct Run {
        Using what = kNothing;
        double from = 0, to = 0;
    } run;
    const auto draw_run = [&] {
        if (run.what == kMeadow) draw_meadow(frame, which, run.to);
        if (run.what != kPlants && run.what != kScenery) return;
        if (marks) graphics_.set_alpha_mark(row);
        draw_kind(frame, which, group, run.what == kPlants ? Props::kPlants : Props::kBodies, run.from, run.to);
    };
    const auto go_on = [&](Using what, double row_from, double row_to) {
        if (what != run.what) {
            draw_run();
            run = {what, row_from, row_to};
        }
        run.to = row_to;
    };
    const bool grows = (group == Props::kOnLower || group >= Props::kOnUpper) && has_meadow(frame, which, to - Meadow::kInFront);
    const double step = grows || (plants && bodies) ? kTile : to - from;
    for (double row_from = from, row_to = from; row_from < to; row_from = row_to) {
        row_to = std::min((std::floor(row_from / step) + 1) * step, to);
        const bool has_plants = plants && rooms_.has_props(group, which, row_from, row_to, Props::kPlants), has_bodies = bodies && rooms_.has_props(group, which, row_from, row_to);
        if (grows && (has_plants || has_bodies) && has_meadow(frame, which, row_from - Meadow::kInFront)) go_on(kMeadow, row_from, row_from - Meadow::kInFront);
        // Every second row begins with the other kind, so that half as many pieces are enough.
        const bool bodies_first = std::fmod(std::floor(row_from / step), 2) > 0;
        if (has_bodies && bodies_first) go_on(kScenery, row_from, row_to);
        if (has_plants) go_on(kPlants, row_from, row_to);
        if (has_bodies && !bodies_first) go_on(kScenery, row_from, row_to);
    }
    draw_run();
    if (!marks || !bodies) return;
    use(frame, kScenery);
    // The walls of a house are as sharp as its front, though they are drawn with what stands at its back.
    graphics_.set_colour_writes(false, false, false, true);
    rooms_.each([&](const RoomModel& room) {
        if (!RoomModels::counts(room, group, which)) return;
        for (const Props::Wall& wall : room.props.walls) {
            if (wall.group != group || wall.order < from || wall.order >= to) continue;
            graphics_.set_alpha_mark(row_of(frame, middle, wall.foot, 0));
            graphics_.draw_mesh(room.props_mesh, wall.first, wall.count, frame.flat);
        }
    });
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_blend_factors(2, 6, 1, 2);
}

// Which part of the meadow belongs to the scenery that is drawn from now on.
void Standing::begin_meadow(Groups groups) {
    const auto has = [&](int group) { return groups.first <= group && group <= groups.last; };
    layer_ = has(Props::kOnWalls) ? Meadow::kOnWalls : has(Props::kOnUpper) ? Meadow::kOnUpper : has(Props::kOnLower) ? Meadow::kOnLower : Meadow::kLayers;
    grown_ = -std::numeric_limits<double>::infinity();
}

bool Standing::has_meadow(const Frame& frame, RoomModels::Which which, double to) const {
    const double from = std::max(grown_, frame.camera.north() - kPiece);
    return layer_ != Meadow::kLayers && from < to && rooms_.has_meadow(layer_, which, from, to);
}

// Its cards up to a row, as far as they are not there already.
void Standing::draw_meadow(const Frame& frame, RoomModels::Which which, double to) {
    const double from = std::max(grown_, frame.camera.north() - kPiece);
    to = std::min(to, frame.camera.south() + kPiece);
    if (layer_ == Meadow::kLayers || to <= from) return;
    grown_ = to;
    rooms_.each_meadow(layer_, which, from, to, [&](const RoomModel& room, const Props::Range& range) {
        use(frame, kMeadow);
        graphics_.set_blend_factors(2, 6, 1, 2);  // as sharp as the floor
        const Look look(graphics_, shaders_, frame);
        look.put_room(frame.lighting.room(room.index), room.present);
        look.put_ways(room);
        put(graphics_, "Rain", frame.lighting.room(room.index).rain ? 1.0f : 0.0f);
        put(graphics_, "Level", layer_ == Meadow::kOnWalls ? 0.0f : 1.0f);
        put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, layer_ != Meadow::kOnLower).numbers);
        graphics_.draw_mesh(room.meadow_mesh, range.first, range.count, frame.flat);
    });
}

void Standing::draw_kind(const Frame& frame, RoomModels::Which which, Props::Group group, Props::Kind kind, double from, double to) {
    rooms_.each_props(group, which, from, to, [&](const RoomModel& room, const Props::Range& range) {
        use(frame, kind == Props::kPlants ? kPlants : kScenery);
        const Look look(graphics_, shaders_, frame);
        look.put_room(frame.lighting.room(room.index), room.present);
        // For what lies on that floor, and for the blades among the plants (plant_page_shaders.h)
        put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, group != Props::kOnLower).numbers);
        put(graphics_, "Floor", group != Props::kOnLower ? 0 : kLowerFloor);
        if (kind == Props::kPlants) put(graphics_, "Level", group == Props::kOnWalls ? 0.0f : 1.0f);
        graphics_.draw_mesh(room.props_mesh, range.first, range.count, look.picture(kind));
    }, kind);
}

// --- Things ----------------------------------------------------------------------------------------------------------

// Whoever moves far away or close by is much sharper than the floor there: one has to tell who it is.
float Standing::mark_of(const Frame& frame, const Stand& stand) const {
    if (stand.type->kind == ThingType::kSky) return 0.5f;
    const float row = row_of(frame, stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z);
    return 0.25f * row + 0.75f * std::clamp(row, 0.27f, 0.80f);
}

void Standing::draw_thing(const Frame& frame, const Stand& stand) {
    if (Glows::has(frame, stand, Glows::kBehind)) {
        use(frame, kNothing);
        glows_.draw_at(frame, stand, Glows::kBehind);
    }
    if (stand.form) {
        if (stand.cell.width <= 0) return;
        draw_body(frame, stand);
        if (stand.burns) draw_flame(frame, stand);
        if (!Glows::has(frame, stand, Glows::kOver)) return;
        use(frame, kNothing);
        glows_.draw_at(frame, stand, Glows::kOver);
        return;
    }
    if (stand.burns) {
        draw_flame(frame, stand);
        return;
    }
    use(frame, kNothing);
    figures_.draw(frame, stand, mark_of(frame, stand));
    glows_.draw_at(frame, stand, Glows::kOver);
}

void Standing::draw_body(const Frame& frame, const Stand& stand) {
    const bool grows = frame.bodies.grows(stand);
    use(frame, grows ? kGrownThings : kBodies);
    const float shade = shaders_.has(ShaderSet::kWallShade) && !stand.raised && !stand.twin && stand.level < kLevelAboveUpper
        ? frame.lighting.shade_at(stand.middle, stand.spot.y - 1, stand.low) : 0;
    const Look look(graphics_, shaders_, frame);
    look.put_room(frame.lighting.room_at(stand.middle, stand.spot.y), 1);
    put(graphics_, "Shaded", {shade, look.hidden(stand)});
    put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, !stand.low).numbers);
    put(graphics_, "Floor", stand.low ? kLowerFloor : 0);
    put(graphics_, "Own", stand.type->own);
    if (frame.kinds) frame.kinds->put(stand);
    if (shaders_.has_rows()) graphics_.set_alpha_mark(mark_of(frame, stand));
    frame.bodies.draw(stand, frame.camera, look.picture(grows ? Props::kPlants : Props::kBodies), SolidThings::kSeen);
}

// Drawn over itself a figure looks the same, and over what hides it only faint. Whom the flat picture hides as well stays hidden.
void Standing::draw_hidden(const Frame& frame) {
    constexpr float kFaint = 0.6f;
    constexpr double kChest = 12, kDeep = 32;  // so far behind an edge the camera sees no floor
    const auto is_behind_edge = [&](const Stand& stand) {
        bool found = false;
        for (double down = 0; down <= kDeep; down += kTile) found = found || rooms_.is_covered(stand.middle, stand.spot.foot + down, true);
        return found && stand.low && !stand.tall;
    };
    const Stand* const bearer = frame.figures.bearer();
    bool is_done = false;
    for (const Stand& stand : frame.stands) {
        if (stand.type->kind != ThingType::kStanding || stand.form || stand.gate || stand.level > kLevelUpper) continue;
        const bool is_player = frame.has_link && ((stand.x == frame.link_x && stand.y == frame.link_y) || stand.type->held);
        if (!is_player && !is_behind_edge(stand)) continue;
        const bool is_borne = bearer && stand.figure.cell.width > 0 && (stand.type->hero || stand.type->held);
        if ((is_borne && is_done) || rooms_.is_covered(stand.middle, stand.spot.foot - kChest, stand.low)) continue;
        figures_.draw(frame, is_borne ? *bearer : stand, mark_of(frame, stand), kFaint);
        is_done = is_done || is_borne;
    }
}

// --- Fire and magic --------------------------------------------------------------------------------------------------

void Standing::draw_flame(const Frame& frame, const Stand& stand) {
    const double strong = static_cast<double>(frame.stage.fire_at(stand.middle, stand.spot.foot));
    if (strong < 0.02) return;
    use(frame, kNothing);
    constexpr double kWide = 8, kHigh = 20, kBelow = 1;
    const double kHalf = kWide * (0.5 + 0.5 * strong), kTall = kHigh * (0.2 + 0.8 * strong);
    Spot spot = stand.spot;
    spot.y -= 6;
    spot.z += 8;
    look_at(frame, frame.camera.standing(spot));
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kFlame]);
    put(graphics_, "How", {frame.time, static_cast<float>(std::fmod(stand.middle * 0.37 + stand.spot.y * 0.11, 40)), 0.94f});
    const float bottom = static_cast<float>(spot.foot + kBelow), middle = static_cast<float>(stand.middle);
    put_picture(graphics_, graphics_.plain().texture, {middle - static_cast<float>(kHalf), bottom - static_cast<float>(kTall),
                                                       middle + static_cast<float>(kHalf), bottom});
    graphics_.set_shader(-1);
}

}  // namespace beyond
