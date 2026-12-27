#include "view/standing.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/falls.h"
#include "view/figure_page.h"
#include "view/kinds.h"
#include "view/lamp_shade.h"
#include "view/rows.h"
#include "view/shade_maps.h"
#include "view/shader_tools.h"
#include "view/tossing.h"
#include "view/weathercock.h"

namespace beyond {

namespace {
constexpr int kPiece = 32;     // rows of scenery that are blurred alike
constexpr int kFarPiece = 64;  // and of the forest around the title's rooms, where nobody looks for a row (ShaderSet::has_rows)

// A statue that shoots has to be seen before its floor is. Light that comes back from that would make both alike, so it gets little of it.
constexpr float kOfReturned = 0.1f;
bool shoots(ThingShape shape) {
    return shape == ThingShape::kMedusa || shape == ThingShape::kCannon || shape == ThingShape::kBeamos || shape == ThingShape::kBeamosEye;
}

}  // namespace

void Standing::begin(const Frame& frame, const Canvases& canvases) {
    canvases_ = canvases;
    using_ = known_[0] = known_[1] = known_[2] = known_[3] = kNothing;
    figures_.begin(frame);
    marks_.begin(frame, rooms_);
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
    const Falls* const falls = level == kLevelLower ? frame.falls : nullptr;
    double landed = -kInfinity, landing = falls ? falls->next(which, landed) : kInfinity;
    each_from_the_back(frame.stands, level, which, [&](double from, double to) {
        // What flies is in front of all whose foot is not further south, as things are.
        for (;;) {
            const double air = air_.next() + kBefore, fog = is_outside ? fog_.next() : kInfinity, burning = is_floor ? fires_.next() : kInfinity;
            const double next = std::min({air, fog, fire, burning, landing});
            if (next >= to) break;
            const double until = std::max(from, next);
            draw_scenery(frame, which, groups, from, until);
            use(frame, kNothing);
            if (next == fire) {
                torches.draw(graphics_, shaders_, frame.camera, frame.time);
                fire = kInfinity;
            } else if (next == landing) {
                look_at(frame, frame.camera.ground());
                graphics_.set_filter(true);
                graphics_.set_blend_factors(2, 6, 1, 2);
                falls->draw_next(frame, which, landed);
                graphics_.set_filter(false);
                landed = landing;
                landing = falls->next(which, landed);
            } else if (next == burning) {
                fires_.draw(frame);
            } else if (next == fog) {
                fog_.draw(frame);
            } else {
                air_.draw(frame, std::min({to, fog, fire, burning, landing}) - kBefore);
            }
            from = until;
        }
        draw_scenery(frame, which, groups, from, to);
        // Blades before somebody's feet hang over them.
        draw_meadow(frame, which, to - Meadow::kInFront);
    }, [&](const Stand& stand) { draw_thing(frame, stand); });
    use(frame, kNothing);
}

// The scenery on top of walls, and what stands on the land around the village, which is as high.
void Standing::draw_on_walls(const Frame& frame) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const Groups groups{Props::kOnWalls, Props::kOnWalls};
    begin_meadow(groups);
    draw_leaves(frame, Props::kOnWalls);
    draw_scenery(frame, RoomModels::kEvery, groups, -kInfinity, kInfinity);
    draw_meadow(frame, RoomModels::kEvery, kInfinity);
    const Groups beyond{Props::kBeyond, Props::kBeyond};
    begin_meadow(beyond);
    draw_scenery(frame, RoomModels::kEvery, beyond, -kInfinity, kInfinity);
    draw_hung(frame, true);
}

// No other wall is before it, and nobody throws a shadow as high up as that. On the way to another hall what rises goes out and dissolves, and the solid stone around the
// room goes out with it: the next room would cut that off along a line. Only the pale ledge that goes down the ends of the walls stays, as the edge of the room does.
void Standing::draw_storeys(const Frame& frame, bool masses) {
    const double eye = static_cast<double>(frame.camera.eye().x);
    rooms_.each([&](const RoomModel& room) {
        const UpperStorey& storey = room.storey;
        const int first = masses ? 0 : storey.mass, last = masses ? storey.mass : storey.quads;
        if (!storey.mesh || first >= last) return;
        use(frame, shaders_.has(ShaderSet::kStorey) ? kStoreys : kScenery);
        const Look look(graphics_, shaders_, frame);
        const auto put_light = [&](float light, float there) {
            look.put_room(frame.lighting.room(room.index), room.present * light);
            put(graphics_, "Gone", 1 - there);
        };
        put_light(masses ? room.around : 1, 1);
        const StoreyMoment& moment = frame.lighting.moment();
        const bool goes = !masses && (room.above < 1 || room.rises < 1), rises = room.rises > 0;
        const bool goes_by = !masses && rises && moment.where() == room.index, has_body = goes_by && storey.moving > storey.quads;
        const bool has_light = goes_by && !moment.enters();  // which is not among those of the room
        if (has_light) look.put_lamps(Lamps::kBoth, &moment.lamp());
        put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, true).numbers);
        put(graphics_, "Floor", 0);
        put(graphics_, "Fall", {1, 1});
        frame.shades.put(room, true);
        put_kept(0);
        marks_.put_on_scenery(graphics_, room.top, room.top, false);
        put_veil(room.top);
        const auto draw = [&](int from, int to) {
            storey.each_seen(from, to, eye, room.passes, [&](int begin, int end) { graphics_.draw_mesh(storey.mesh, static_cast<uint32_t>(begin), static_cast<uint32_t>(end - begin), frame.flat); });
        };
        if (goes) {
            put_light(room.above, room.rises);
            if (rises) draw(first, storey.walls);
            put_light(1, 1);
            draw(storey.walls, storey.rear);
            put_light(room.above, room.rises);
        } else {
            draw(first, has_body ? storey.rear : last);
        }
        if (has_body) {
            put(graphics_, "Stands", {moment.lamp().x, moment.lamp().y, moment.lamp().z});
            draw(storey.quads, storey.moving);
            put(graphics_, "Stands", {0, 0, 0});
        }
        if (rises && (goes || has_body)) draw(storey.rear, last);
        if (goes) put(graphics_, "Gone", 0);
        if (has_light) look.put_lamps();
    });
    use(frame, kNothing);
}

// What closes the doors, before their frames.
void Standing::draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which) {
    if (!doors_.has_leaves(group)) return;
    use(frame, kScenery);
    doors_.draw_leaves(frame, group, which);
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
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const Props::Group group = upper ? Props::kHungUpper : Props::kHungLower;
    draw_leaves(frame, group);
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
    graphics_.set_shader(shaders_[plants ? ShaderSet::kPlant : what == kMeadow ? ShaderSet::kMeadow : what == kStoreys ? ShaderSet::kStorey : ShaderSet::kBody]);
    if (!plants && what != kStoreys) {  // which have nothing but colours
        Look(graphics_, shaders_, frame).put_patterns();
        if (canvases_.structure && what == kBodies) canvases_.structure->put_things();
        else if (canvases_.structure) canvases_.structure->put(frame.atlas, Atlas::kScenery);
        put_texture(graphics_, "Shadow", canvases_.shadows->canvas(), Graphics::kFiltered);
    } else if (plants) {
        put_texture(graphics_, "Bark", shaders_.pattern(ShaderSet::kBark), Graphics::kFiltered | Graphics::kRepeated);
    }
    put_texture(graphics_, "Light", canvases_.light, Graphics::kFiltered);
    Using& known = known_[plants ? 1 : what == kMeadow ? 2 : what == kStoreys ? 3 : 0];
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
    if (what == kScenery) put_weathercock(frame);
    if (frame.kinds && what == kScenery) frame.kinds->put_scenery(frame.camera, rooms_);
    put(graphics_, "Rain", frame.lighting.rain() ? 1.0f : 0.0f);
    // Nobody gets lost in the dark.
    constexpr float kLeast = 0.05f;
    put(graphics_, "Least", things ? kLeast : kLeast * frame.lighting.open());
    put(graphics_, "Veil", {0, 0, 0, 0});
    put(graphics_, "There", 1.0f);
}

// How far the wind has turned the bird on the square of the village, and its wheel.
void Standing::put_weathercock(const Frame& frame) {
    const Props::Pole* pole = nullptr;
    rooms_.each([&](const RoomModel& room) { if (room.props.pole.there) pole = &room.props.pole; });
    if (!pole) return;
    const float x = static_cast<float>(pole->x), y = static_cast<float>(pole->y);
    const Weathercock::Turn turn = Weathercock::turn(x, y, frame.time);
    put(graphics_, "Vane", {x, y, turn.bird, turn.wheel});
}

// The air before a row of the title's place.
void Standing::put_veil(double row) {
    if (!canvases_.grove) return;
    const Grove::Air air = canvases_.grove->air(row);
    put(graphics_, "Veil", {air.light.red, air.light.green, air.light.blue, air.much});
}

// So much of what the lamps lack on a floor they lack on what stands there.
void Standing::put_kept(float part) const { canvases_.shadows->put_kept(part); }

// --- Scenery ---------------------------------------------------------------------------------------------------------

// Those whose feet lie between two rows, in pieces that are blurred alike.
void Standing::draw_scenery(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to) {
    const double first = frame.camera.north() - kPiece;
    from = std::max(from, first - Props::kDeepest);
    to = std::min(to, frame.camera.south() + 96);
    const bool among_trees = canvases_.grove && which == RoomModels::kPlain && groups.last == Props::kOnUpper;
    each_row(from, to, shaders_.has_rows() ? kPiece : among_trees ? kFarPiece : 0, first, [&](double row_from, double row_to) {
        if (among_trees) draw_among_trees(frame, which, groups, row_from, row_to);
        else draw_groups(frame, which, groups, row_from, row_to);
    });
}

// Row by row, as they stand behind each other. What follows on its own kind goes together with it.
void Standing::draw_among_trees(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to) {
    Grove& grove = *canvases_.grove;
    const float mark = row_of(frame, frame.camera.x + frame.camera.width() / 2, (from + to) / 2, 0);
    enum What { kNone, kOthers, kTrees, kNearTrees };
    struct Run {
        What what = kNone;
        double from = 0, to = 0;
    } run;
    const auto draw_run = [&] {
        if (run.what == kNone) return;
        // Blades that stand further back come before them.
        draw_meadow(frame, which, run.from - Meadow::kInFront);
        if (run.what == kOthers) draw_groups(frame, which, groups, run.from, run.to);
        if (run.what == kNearTrees) draw_near_trees(frame, which, run.from, run.to, mark);
        if (run.what != kTrees) return;
        use(frame, kNothing);
        grove.draw(frame, run.from, run.to, mark);
    };
    const auto go_on = [&](What what, double row_from, double row_to) {
        // Models of trees come one row after the other as well.
        const bool has_models = what == kOthers && rooms_.has_props(Props::kReachingUp, which, row_from, row_to, Props::kPlants);
        if (what != run.what || has_models) {
            draw_run();
            run = {what, row_from, row_to};
        }
        run.to = row_to;
    };
    const auto has_others = [&](double row_from, double row_to) {
        for (int group = groups.first; group <= groups.last; group++) {
            for (const Props::Kind kind : {Props::kPlants, Props::kBodies}) {
                if (rooms_.has_props(static_cast<Props::Group>(group), which, row_from, row_to, kind)) return true;
            }
        }
        return false;
    };
    each_row(from, to, kTile, [&](double row_from, double row_to) {
        if (has_others(row_from, row_to)) go_on(kOthers, row_from, row_to);
        if (grove.has(row_from, row_to)) go_on(kTrees, row_from, row_to);
        if (grove.near_trees() > 0 && rooms_.has_props(Props::kNearTrees, which, row_from, row_to, Props::kPlants)) go_on(kNearTrees, row_from, row_to);
    });
    draw_run();
}

// The game's own, which take the place of others (grove.h).
void Standing::draw_near_trees(const Frame& frame, RoomModels::Which which, double from, double to, float mark) {
    use(frame, kPlants);
    graphics_.set_alpha_mark(mark);
    put(graphics_, "There", canvases_.grove->near_trees());
    draw_kind(frame, which, Props::kNearTrees, Props::kPlants, from, to);
    put(graphics_, "There", 1.0f);
    graphics_.set_blend_factors(2, 6, 1, 2);
}

void Standing::draw_groups(const Frame& frame, RoomModels::Which which, Groups groups, double from, double to) {
    for (int group = groups.first; group <= groups.last; group++) draw_group(frame, which, static_cast<Props::Group>(group), from, to);
    if (groups.last == Props::kOnUpper && rooms_.has_hole()) draw_group(frame, which, Props::kBreach, from, to);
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
        use(frame, run.what);  // it forgets the mark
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
    each_row(from, to, grows || (plants && bodies) ? kTile : 0, [&](double row_from, double row_to) {
        const bool has_plants = plants && rooms_.has_props(group, which, row_from, row_to, Props::kPlants), has_bodies = bodies && rooms_.has_props(group, which, row_from, row_to);
        if (grows && (has_plants || has_bodies) && has_meadow(frame, which, row_from - Meadow::kInFront)) go_on(kMeadow, row_from, row_from - Meadow::kInFront);
        const bool bodies_first = Props::begins_with_bodies(row_from);
        if (has_bodies && bodies_first) go_on(kScenery, row_from, row_to);
        if (has_plants) go_on(kPlants, row_from, row_to);
        if (has_bodies && !bodies_first) go_on(kScenery, row_from, row_to);
    });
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
        put_kept(1);
        put(graphics_, "Level", layer_ == Meadow::kOnWalls ? 0.0f : 1.0f);
        put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, layer_ != Meadow::kOnLower).numbers);
        put(graphics_, "Floor", layer_ != Meadow::kOnLower ? 0 : kLowerFloor);
        frame.shades.put(room, layer_ != Meadow::kOnLower);
        put_veil((std::max(from, to - kFarPiece) + to) / 2);
        graphics_.draw_mesh(room.meadow_mesh, range.first, range.count, frame.flat);
    });
}

void Standing::draw_kind(const Frame& frame, RoomModels::Which which, Props::Group group, Props::Kind kind, double from, double to) {
    rooms_.each_props(group, which, from, to, [&](const RoomModel& room, const Props::Range& range) {
        const float light = group == Props::kBeyond ? room.ways[Relief::kAround] : 1;
        if (light <= 0) return;
        use(frame, kind == Props::kPlants ? kPlants : kScenery);
        const Look look(graphics_, shaders_, frame);
        look.put_room(frame.lighting.room(room.index), room.present * light);
        const bool is_lower = group == Props::kOnLower || group == Props::kReachingUp || group == Props::kHungLower;
        canvases_.shadows->put_there(frame, room, !is_lower, kind == Props::kPlants ? Shadows::kFromPlants : Shadows::kFromBodies);
        marks_.put_on_scenery(graphics_, from, to, is_lower);
        if (kind == Props::kPlants) put(graphics_, "Level", group == Props::kOnWalls || group == Props::kBeyond ? 0.0f : 1.0f);
        put_veil((from + to) / 2);
        const auto draw = [&](const Props::Range& part, float there) {
            if (there < 1) put(graphics_, "There", there);
            graphics_.draw_mesh(room.props_mesh, part.first, part.count, look.picture(kind));
            if (there < 1) put(graphics_, "There", 1.0f);
        };
        if (kind != Props::kPlants) return draw(range, 1);
        room.props.each_grown(group, from, to, [&](const Props::Range& piece) {
            if (canvases_.grove) canvases_.grove->each_seen(piece, draw);
            else draw(piece, 1);
        });
    }, kind);
}

// --- Things ----------------------------------------------------------------------------------------------------------

// Whoever moves far away or close by is much sharper than the floor there: one has to tell who it is.
float Standing::mark_of(const Frame& frame, const Stand& stand) const {
    if (stand.type->kind == ThingType::kSky) return 0.5f;
    if (stand.instance && stand.instance == frame.stage.found && !frame.stage.is_plain()) return 1;  // the lens knows by that what is held up
    const float row = row_of(frame, stand.middle + stand.spot.aside, stand.spot.y, stand.spot.z);
    return 0.25f * row + 0.75f * std::clamp(row, 0.27f, 0.80f);
}

void Standing::draw_thing(const Frame& frame, const Stand& stand) {
    if (stand.blinks) return;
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
    if (!stand.type->built && stand.there > 0) figures_.draw(frame, stand, mark_of(frame, stand), stand.there);
    glows_.draw_at(frame, stand, Glows::kOver);
}

void Standing::draw_body(const Frame& frame, const Stand& stand) {
    const bool grows = frame.bodies.grows(stand);
    use(frame, grows ? kGrownThings : kBodies);
    const bool in_frame = stand.form && stand.form->shape == ThingShape::kHouseDoor;  // it has the light of the wall around it
    const bool in_shade = !in_frame && !stand.is_up() && !stand.twin && stand.level < kLevelAboveUpper;
    const double x = stand.middle, y = stand.spot.y - 1;
    // In the best qualities its pixels know what keeps light from them.
    const float shade = !in_shade ? 0 : frame.lighting.rain() ? frame.lighting.shade_at(x, y, stand.low) : shaders_.have_all() ? 0 : frame.shades.kept_from(x, y, stand.low);
    const Look look(graphics_, shaders_, frame);
    const Lighting::Room& room = frame.lighting.room_at(stand.middle, stand.spot.y);
    look.put_room(room, rooms_.shown_at(stand.middle, stand.spot.y).light);
    if (stand.form && shoots(stand.form->shape)) look.put_returned(room.index, kOfReturned);
    put(graphics_, "Shaded", {shade, look.hidden(stand)});
    put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, !stand.low).numbers);
    put(graphics_, "Floor", stand.low ? kLowerFloor : 0);
    put(graphics_, "Fall", {1, 1});
    if (in_shade) {
        frame.shades.put_at(stand.middle, stand.spot.y - 1, stand.low);
    } else {
        frame.shades.put_none();
    }
    put_kept(in_shade ? Shadows::kFromBodies : 0);
    marks_.put_on(graphics_, frame, stand);
    put(graphics_, "Own", stand.type->own);
    frame.lighting.screens.put(graphics_, stand);
    put_veil(stand.spot.y);
    if (frame.kinds) frame.kinds->put(stand);
    if (shaders_.has_rows()) graphics_.set_alpha_mark(mark_of(frame, stand));
    const int flat = look.picture(grows ? Props::kPlants : Props::kBodies);
    frame.bodies.draw(stand, frame.camera, flat, SolidThings::kSeen);
    if (frame.kinds) return;
    if (stand.form->shape == ThingShape::kPot) draw_glaze(frame, stand);
    if (stand.instance && stand.instance == frame.stage.comes.thing) draw_light_on(frame, stand, flat);
}

// What shines near a pot, on that.
void Standing::draw_glaze(const Frame& frame, const Stand& stand) {
    const Vector corner = frame.bodies.corner_of(stand, frame.camera), middle = corner + turned(Glaze::kMiddle, stand.turn);
    const float kept = frame.lighting.rain() ? frame.lighting.shade_at(middle.x, middle.y, stand.low) : frame.shades.kept_from(middle.x, middle.y, stand.low);
    const std::vector<Glaze::Light> lights = Glaze::lights_on(frame, middle, stand.low, kept);
    if (lights.empty()) return;
    use(frame, kNothing);
    look_at(frame, frame.camera.ground());
    graphics_.set_blend_factors(2, 6, 1, 2);
    glaze_.draw(frame, stand, corner, lights);
}

// Light over all of a body that is still below a line (Stage::comes). That sinks from over its top to below its foot.
void Standing::draw_light_on(const Frame& frame, const Stand& stand, int flat) {
    constexpr float kOver = 6, kBelow = 3;
    use(frame, kNothing);
    look_at(frame, frame.camera.ground());
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kBodyOfLight]);
    put(graphics_, "Covers", mix(frame.bodies.hull(stand).tall + kOver, -kBelow, frame.stage.comes.part));
    frame.bodies.draw(stand, frame.camera, flat, SolidThings::kSeen);
    graphics_.set_shader(-1);
}

// Drawn over itself a figure looks the same, and over what hides it only faint. Whom the flat picture hides as well stays hidden. In a dark room what hides
// somebody is dark, too, and takes more of him away. So one sees more of him there.
void Standing::draw_hidden(const Frame& frame) {
    constexpr float kFaint = 0.6f, kInDark = 0.8f;
    const Area below = below_load(frame);
    constexpr double kChest = 12, kDeep = 32;  // so far behind an edge the camera sees no floor
    const auto is_behind_edge = [&](const Stand& stand) {
        bool found = false;
        for (double down = 0; down <= kDeep; down += kTile) found = found || rooms_.is_covered(stand.middle, stand.spot.foot + down, true);
        return found && stand.low && !stand.tall;
    };
    const Stand* const bearer = frame.figures.bearer();
    bool is_done = false;
    for (const Stand& stand : frame.stands) {
        if (stand.type->kind != ThingType::kStanding || stand.form || stand.gate || stand.level > kLevelUpper || stand.blinks) continue;
        const bool is_player = frame.has_link && ((stand.x == frame.link_x && stand.y == frame.link_y) || stand.type->held);
        if (!is_player && !is_behind_edge(stand)) continue;
        const bool is_borne = bearer && !bearer->blinks && stand.figure.cell.width > 0 && (stand.type->hero || stand.type->held);
        if ((is_borne && is_done) || rooms_.is_covered(stand.middle, stand.spot.foot - kChest, stand.low)) continue;
        graphics_.set_clip(is_player ? below : Area{});
        const float open = frame.lighting.room_at(stand.middle, stand.spot.y).open;
        figures_.draw(frame, is_borne ? *bearer : stand, mark_of(frame, stand), (kInDark + (kFaint - kInDark) * open) * stand.there);
        is_done = is_done || is_borne;
    }
    graphics_.set_clip({});
}

// What he carries covers his head in the game, too, and nothing of him is seen through that: the part of the picture below its foot. Empty if he
// carries nothing.
Area Standing::below_load(const Frame& frame) const {
    const auto hero = std::find_if(frame.stands.begin(), frame.stands.end(), [](const Stand& stand) { return stand.type->hero; });
    if (hero == frame.stands.end()) return {};
    for (const Stand& stand : frame.stands) {
        if (!stand.borne || stand.type->weighs <= 0 || stand.spot.order < hero->spot.order) continue;
        const Vector foot = Tossing::seen_at(stand, frame.camera);
        const int wide = static_cast<int>(std::lround(frame.camera.width() * frame.density.across)), high = static_cast<int>(std::lround(frame.camera.height() * frame.density.down));
        const int down = std::clamp(static_cast<int>(std::lround(row_of(frame, stand.middle, foot.y, foot.z) * static_cast<float>(high))), 0, high - 1);
        return {0, down, wide, high - down};
    }
    return {};
}

// --- Fire and magic --------------------------------------------------------------------------------------------------

// Its foot is in the middle of the bowl (add_torch in thing_shapes.cpp), whose inside is full of coals.
void Standing::draw_flame(const Frame& frame, const Stand& stand) {
    FlameDrawing::One one;
    one.strong = frame.stage.fire_at(stand.middle, stand.spot.foot) * rooms_.shown_at(stand.middle, stand.spot.y).light;
    if (one.strong < 0.02f) return;
    use(frame, kNothing);
    one.kind = Burning::kBowl;
    one.own = frame.lighting.own_of_flame(stand.middle, stand.spot.y);
    one.x = stand.middle;
    one.y = stand.spot.y - 6;
    one.z = stand.spot.z + 8;
    one.now = frame.lighting.burning().at(one.kind, one.own, frame.time);
    one.tall = 16.5f;
    one.bed = {6.1f, 4.8f, 0.8f, 1.2f};
    flames_.begin(frame);
    flames_.draw(frame, one);
    flames_.end();
}

}  // namespace beyond
