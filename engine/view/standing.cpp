#include "view/standing.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/all_around.h"
#include "view/drawn_again.h"
#include "view/falls.h"
#include "view/figure_page.h"
#include "view/hall.h"
#include "view/in_depth.h"
#include "view/ice_game.h"
#include "view/kinds.h"
#include "view/lamp_shade.h"
#include "view/thing_shapes.h"
#include "view/openings.h"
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
// In the wind a plant stands so far beside its place.
constexpr double kInWind = 16;

bool shoots(ThingShape shape) {
    return shape == ThingShape::kMedusa || shape == ThingShape::kCannon || shape == ThingShape::kBeamos || shape == ThingShape::kBeamosEye;
}

}  // namespace

void Standing::begin(const Frame& frame, const Canvases& canvases) {
    canvases_ = canvases;
    using_ = kNothing;
    std::fill(std::begin(known_), std::end(known_), kNothing);
    std::fill(std::begin(leans_), std::end(leans_), true);
    figures_.begin(frame);
    marks_.begin(frame, rooms_);
    pool_.begin(frame);
}

bool Standing::is_on_wall(Props::Group group) {
    return group == Props::kHungLower || group == Props::kHungUpper || group == Props::kOnWalls || group == Props::kBreach;
}

void Standing::put_lean(const Frame& frame, bool on_wall) {
    if (!frame.camera.is_around()) return;
    const int slot = using_ == kPlants || using_ == kGrownThings ? 1 : using_ == kMeadow ? 2 : using_ == kBodies || using_ == kScenery ? 0 : -1;
    if (slot < 0 || leans_[slot] == on_wall) return;
    leans_[slot] = on_wall;
    const Leaning& w = frame.camera.leaning();
    if (on_wall) {
        put(graphics_, "LeanLow", {static_cast<float>(w.sides[0]), static_cast<float>(w.sides[1]), static_cast<float>(w.sides[2]), static_cast<float>(w.sides[3])});
        put(graphics_, "LeanHigh", {static_cast<float>(w.above[0]), static_cast<float>(w.above[1]), static_cast<float>(w.above[2]), static_cast<float>(w.above[3])});
    } else {
        put(graphics_, "LeanLow", {0, 0, 0, 0});
        put(graphics_, "LeanHigh", {0, 0, 0, 0});
    }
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
    broken_.start(level, which);
    constexpr double kBefore = 5, kInfinity = std::numeric_limits<double>::infinity();
    const bool is_outside = level == kLevelUpper;
    const Torches& torches = frame.lighting.torches();
    double fire = is_outside ? torches.row() : kInfinity;
    const bool is_foggy = fog_.begin(frame, level);
    const bool is_floor = is_outside || level == kLevelLower;
    if (is_floor) mist_.begin(frame, level, which), fires_.begin(frame, !is_outside, which);
    const Falls* const falls = level == kLevelLower ? frame.falls : nullptr;
    double landed = -kInfinity, landing = falls ? falls->next(which, landed) : kInfinity;
    each_from_the_back(frame.stands, level, which, [&](double from, double to) {
        // What flies is in front of all whose foot is not further south, as things are.
        for (;;) {
            const double air = air_.next() + kBefore, fog = is_foggy ? fog_.next() : kInfinity, mist = is_floor ? mist_.next() : kInfinity, burning = is_floor ? fires_.next() : kInfinity;
            const double shard = broken_.next(), next = std::min({air, fog, mist, fire, burning, landing, shard});
            if (next >= to) break;
            const double until = std::max(from, next);
            draw_scenery(frame, which, groups, from, until);
            if (next == shard) {
                draw_meadow(frame, which, next - Meadow::kInFront);
                draw_broken(frame, next);
                from = until;
                continue;
            }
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
            } else if (next == mist) {
                draw_meadow(frame, which, until - Meadow::kInFront);
                use(frame, kNothing);
                mist_.draw(frame);
            } else {
                air_.draw(frame, std::min({to, fog, mist, fire, burning, landing, shard}) - kBefore);
            }
            from = until;
        }
        draw_scenery(frame, which, groups, from, to);
        // Blades before somebody's feet hang over them.
        draw_meadow(frame, which, to - Meadow::kInFront);
    }, [&](const Stand& stand) { draw_thing(frame, stand); });
    use(frame, kNothing);
}

// All of one kind in a group. Their depths say what lies before what, so they need not come row by row unless more is in the air over them than one drawing knows.
void Standing::draw_at_once(const Frame& frame, Props::Group group, Props::Kind kind) {
    const double from = frame.camera.north() - kPiece - Props::kDeepest, to = frame.camera.south() + 96;
    each_row(from, to, marks_.fit_together() ? 0 : kPiece, [&](double row_from, double row_to) { draw_kind(frame, RoomModels::kEvery, group, kind, row_from, row_to); });
}

// There is nothing behind them yet that could shine through an edge. They lie in rows from north to south. An eye that looks to the north gets them piece by
// piece from its own place on, because whatever is hidden by the next one costs as much as what one sees.
void Standing::draw_bodies(const Frame& frame) {
    constexpr double kDeep = 64, kAhead = 0.4;
    const double from = frame.camera.north() - kPiece - Props::kDeepest, to = frame.camera.south() + 96, deep = marks_.fit_together() ? kDeep : kPiece;
    const auto are_whole = [&](bool so) {
        use(frame, kScenery);
        put(graphics_, "Thin", so ? -1.0f : 0.0f);
    };
    thins_ = canvases_.thinning;
    are_whole(true);
    for (const Props::Group group : {Props::kOnLower, Props::kReachingUp, Props::kOnUpper, Props::kOnWalls}) {
        if (static_cast<double>(frame.camera.ahead().y) > -kAhead) draw_at_once(frame, group, Props::kBodies);
        else for (double row = to; row > from; row -= deep) draw_kind(frame, RoomModels::kEvery, group, Props::kBodies, std::max(row - deep, from), row);
    }
    are_whole(false);
    use(frame, kNothing);
    thins_ = nullptr;
}

void Standing::draw_solid(const Frame& frame) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    thins_ = canvases_.thinning;
    {
        const InDepth fixed(graphics_, kFixedTo);
        for (const bool upper : {false, true}) {
            {
                // Whoever goes through one stands in its picture.
                // Doorways bind their own shader. The upper wall needs its scenery shader again even if the lower one used it last.
                use(frame, kNothing);
                const InDepth open(graphics_, kLyingOn);
                doors_.draw_ways(frame, *canvases_.structure, upper);
            }
            const Props::Group group = upper ? Props::kHungUpper : Props::kHungLower;
            draw_leaves(frame, group);
            draw_scenery(frame, RoomModels::kEvery, {group, group}, -kInfinity, kInfinity);
        }
        use(frame, kScenery);
        put_lean(frame, true);
        for (const bool on_top : {false, true}) {
            if (hung_.has(on_top)) hung_.draw(frame, on_top, thins_);
        }
        use(frame, kNothing);
    }
    draw_leaves(frame, Props::kOnWalls);
    if (rooms_.has_hole()) {
        const InDepth over(graphics_, kFixedTo);  // It lies over the wall, which is built as if it were whole.
        for (const Props::Kind kind : {Props::kBodies, Props::kPlants}) draw_at_once(frame, Props::kBreach, kind);
    }
    for (const Groups& groups : {Groups{Props::kOnLower, Props::kReachingUp}, Groups{Props::kOnUpper, Props::kOnUpper}, Groups{Props::kOnWalls, Props::kOnWalls}}) {
        begin_meadow(groups);
        for (int group = groups.first; group <= groups.last; group++) draw_at_once(frame, static_cast<Props::Group>(group), Props::kPlants);
        draw_meadow(frame, RoomModels::kEvery, kInfinity);
    }
    for (const Stand& stand : frame.stands) {
        if (stand.chest >= 0 && !stand.blinks && Glows::has(frame, stand, Glows::kBehind)) {
            use(frame, kNothing);
            const InDepth seen_through(graphics_, kSeenThrough);
            glows_.draw_at(frame, stand, Glows::kBehind);
        }
        if (stand.is_painted() || stand.blinks || stand.type->kind == ThingType::kCover || (thins_ && thins_->of(stand) > 0)) continue;
        if (stand.form) {
            if (stand.cell.width > 0 && !(thins_ && thins_->is_beside(static_cast<size_t>(&stand - frame.stands.data())))) draw_body(frame, stand);
        } else if (!stand.burns && !stand.type->built) {
            use(frame, kNothing);
            figures_.draw(frame, stand, mark_of(frame, stand));
        }
    }
    broken_.start();
    draw_broken(frame, kInfinity);
    use(frame, kNothing);
    thins_ = nullptr;
}

// What stands between him and the eye, the furthest first
void Standing::draw_thin(const Frame& frame) {
    constexpr float kNothingLeft = 0.99f;
    for (const Thinning::Piece& piece : canvases_.thinning->all()) {
        if (piece.much > kNothingLeft) continue;
        if (piece.room) {
            draw_thin_piece(frame, *piece.room, piece.room->props.wholes[piece.whole], piece.much);
            continue;
        }
        if (piece.piece < 0) {
            use(frame, kScenery);
            put_lean(frame, true);
            put(graphics_, "Thin", piece.much);
            if (piece.piece != Thinning::kOnWall) put(graphics_, "BodyFlags", {1.0f, 0.0f, 0.0f});
            draw_less(frame, piece.much, true, [&](bool) { piece.piece == Thinning::kOnWall ? hung_.draw_only(frame, piece.instance) : doors_.draw_only(frame, piece.instance); });
            if (piece.piece != Thinning::kOnWall) put(graphics_, "BodyFlags", {0, 0, 0});
            continue;
        }
        for (const Stand& stand : frame.stands) {
            if (stand.instance == piece.instance && stand.piece == piece.piece && !stand.blinks && !stand.is_painted()) draw_thin_stand(frame, stand, piece.much);
        }
    }
    use(frame, kNothing);
}

template <typename Draw>
void Standing::draw_less(const Frame& frame, float much, bool is_fixed, Draw&& draw) {
    draw_as_one(graphics_, is_fixed, [&] { draw(false); });
    const InDepth lies(graphics_, kLyingOn);
    const auto say = [&](float which) {
        use(frame, kScenery);
        put(graphics_, "Soft", which);
        put(graphics_, "Thin", which > 1 ? much : 0.0f);
    };
    say(2);
    draw(true);
    say(1);
}

void Standing::draw_thin_piece(const Frame& frame, const RoomModel& room, const Props::Whole& whole, float much) {
    const Props::Group first = room.props.quads[whole.first].group;
    draw_less(frame, much, first == Props::kHungLower || first == Props::kHungUpper, [&](bool only_shades) {
        const Props::Quads* last = nullptr;
        for (uint32_t i = whole.first; i < whole.first + whole.count; i++) {
            const Props::Quads& quads = room.props.quads[i];
            if (only_shades != (quads.kind == Props::kShades)) continue;
            const Props::Kind kind = quads.kind == Props::kWood ? Props::kPlants : quads.kind;  // what a tree stands on has the shader of its leaves
            if (!last || last->group != quads.group || last->kind != quads.kind) {
                put_kind(frame, room, quads.group, kind, static_cast<double>(whole.place.top), static_cast<double>(whole.place.bottom));
                put(graphics_, "Thin", much);
            }
            last = &quads;
            if (kind != Props::kPlants) put(graphics_, "BodyFlags", {2.0f, 1.0f, 1.0f});
            swinging_.draw(room, {quads.first, quads.count}, Look(graphics_, shaders_, frame).picture(kind));
            if (kind != Props::kPlants) put(graphics_, "BodyFlags", {0, 0, 0});
        }
    });
    use(frame, kPlants);
    put(graphics_, "Thin", 0.0f);
}

void Standing::draw_thin_stand(const Frame& frame, const Stand& stand, float much) {
    if (!stand.form) {
        use(frame, kNothing);
        const auto cut = [&](float at) {
            for (const ShaderSet::Kind kind : {ShaderSet::kCard, ShaderSet::kFigure, ShaderSet::kGameFigure}) {
                graphics_.set_shader(shaders_[kind]);
                put(graphics_, "CutAt", at);
            }
            graphics_.set_shader(-1);
        };
        cut(kOfSolid * (1 - much));
        const InDepth how(graphics_, Graphics::kTested);
        figures_.draw(frame, stand, mark_of(frame, stand), much - 1);
        cut(kOfSolid);
        return;
    }
    if (stand.cell.width <= 0) return;
    const Using what = frame.bodies.grows(stand) ? kGrownThings : frame.bodies.is_pot(stand) ? kPaintedThings : kBodies;
    draw_less(frame, much, false, [&](bool only_shades) {
        if (only_shades && what != kBodies) return;
        use(frame, what);
        put(graphics_, "Thin", much);
        draw_body(frame, stand, only_shades ? SolidThings::kSoft : SolidThings::kSeen);
    });
    use(frame, what);
    put(graphics_, "Thin", 0.0f);
}

// The same bodies once more, but only what is drawn before them and has no form of its own: the shade below a roof or where something touches the floor, and
// the light of a window (ShaderSet, `Soft`).
void Standing::draw_shades(const Frame& frame) {
    const InDepth lies(graphics_, kLyingOn);
    draw_storeys(frame, kLyingThere);
    thins_ = canvases_.thinning;
    const auto say = [&](float which) {
        use(frame, kScenery);
        put(graphics_, "Soft", which);
    };
    say(2);
    const double from = frame.camera.north() - kPiece - Props::kDeepest, to = frame.camera.south() + 96;
    for (int group = 0; group < Props::kGroups; group++) draw_kind(frame, RoomModels::kEvery, static_cast<Props::Group>(group), Props::kShades, from, to);
    for (const bool on_top : {false, true}) {
        if (!hung_.has(on_top)) continue;
        use(frame, kScenery);
        put_lean(frame, true);
        hung_.draw(frame, on_top, thins_);
    }
    for (const Stand& stand : frame.stands) {
        if (stand.is_painted() || stand.blinks || stand.type->kind == ThingType::kCover || !stand.form || stand.cell.width <= 0 || frame.bodies.grows(stand)) continue;
        if (!thins_ || (thins_->of(stand) <= 0 && !thins_->is_beside(static_cast<size_t>(&stand - frame.stands.data())))) draw_body(frame, stand, SolidThings::kSoft);
    }
    if (broken_.has_glass()) broken_.start(), draw_broken(frame, std::numeric_limits<double>::infinity(), true);
    say(1);
    thins_ = nullptr;
    // The ground around a trunk stays when the tree goes.
    rooms_.each([&](const RoomModel& room) {
        const Props::Quads* last = nullptr;
        for (const Props::Quads& soil : room.props.soils) {
            if (!last || last->group != soil.group) {
                put_kind(frame, room, soil.group, Props::kPlants, from, to);
                put_lean(frame, false);
                put(graphics_, "Soft", 2.0f);
            }
            last = &soil;
            graphics_.draw_mesh(room.props_mesh, soil.first, soil.count, Look(graphics_, shaders_, frame).picture(Props::kPlants));
        }
        if (last) put(graphics_, "Soft", 1.0f);
    });
    use(frame, kNothing);
}

void Standing::draw_soft(const Frame& frame) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    use(frame, kNothing);
    const Thinning* const thinning = canvases_.thinning;
    for (const bool on_top : {false, true}) hung_.draw_flames(frame, on_top, thinning);
    if (frame.lighting.torches().row() < kInfinity) frame.lighting.torches().draw(graphics_, shaders_, frame.camera, frame.time);
    for (const bool lower : {true, false}) {
        fires_.begin(frame, lower, RoomModels::kEvery, thinning);
        while (fires_.next() < kInfinity) fires_.draw(frame);
    }
    for (const Stand& stand : frame.stands) {
        if (stand.is_painted() || stand.blinks || stand.type->kind == ThingType::kCover || (stand.form && stand.cell.width <= 0)) continue;
        const float left = thinning ? 1 - thinning->of(stand) : 1;
        if (stand.chest < 0) glows_.draw_at(frame, stand, Glows::kBehind, left);  // A chest has covered it already.
        if (stand.burns) draw_flame(frame, stand, left);
        glows_.draw_at(frame, stand, Glows::kOver, left);
    }
    for (int level = kLevelLower; level < kLevels; level++) {
        {
            const InDepth lies(graphics_, kLyingOn);
            air_.draw_floor(frame, level, RoomModels::kEvery);
        }
        air_.start(level, RoomModels::kEvery);
        while (air_.next() < kInfinity) air_.draw(frame, kInfinity);
    }
    // What covers the whole picture
    const InDepth over_all(graphics_, 0);
    for (const Stand& stand : frame.stands) {
        if (!stand.is_painted() && !stand.blinks && stand.type->kind == ThingType::kCover) figures_.draw(frame, stand, 1);
    }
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
void Standing::draw_storeys(const Frame& frame, OfStoreys what) {
    const bool masses = what == kMasses, lies = what == kLyingThere;
    const TiltedCamera::Way over = frame.camera.eye();
    const UpperStorey::Eye eye(frame.camera.leaning(), static_cast<double>(over.x), static_cast<double>(over.y), static_cast<double>(over.z));
    rooms_.each([&](const RoomModel& room) {
        const UpperStorey& storey = room.storey;
        const int first = masses ? 0 : storey.mass, last = masses ? storey.mass : storey.quads;
        if (!storey.mesh || first >= last || (lies && storey.soft.empty())) return;
        const Look look(graphics_, shaders_, frame);
        float gone = 0;
        const auto put_light = [&](float light, float there) {
            look.put_room(frame.lighting.room(room.index), room.present * light);
            put(graphics_, "Gone", gone = 1 - there);
            put(graphics_, "Runs", storey.is_wet ? there : 0);
        };
        const StoreyMoment& moment = frame.lighting.moment();
        const bool goes = !masses && (room.above < 1 || room.rises < 1), rises = room.rises > 0;
        const bool goes_by = !masses && rises && moment.where() == room.index, has_body = goes_by && storey.moving > storey.quads, has_water = !masses && rises && storey.falls;
        // Lights that are not among those of the room
        std::vector<Lamp> others;
        if (!masses && rises && storey.of_light.empty()) others = storey.lights;
        for (Lamp& light : others) light.colour = light.colour * (1 + room.hall->flash * frame.lighting.far_flash());
        const bool has_light = goes_by && !moment.enters(), is_behind = has_light && moment.is_behind();
        if (has_light) others.push_back(moment.lamp());
        // The temple's brass bowls reach out past the sill. Only the stone above them catches the tips of the flames.
        if (has_water && room.hall->windows == RoomWindow::kLake) {
            for (int i = 0; i < Lamps::kMost; i++) {
                const Lamp& lamp = frame.lighting.lamps().at(i);
                if (!lamp.pair || !lamp.smokes || lamp.sum() <= 0) continue;
                for (const UpperStorey::Run& run : storey.runs) {
                    if (run.side != WallFrame::kNorth || lamp.x < run.from || lamp.x > run.to || std::fabs(lamp.y - run.at) > 22) continue;
                    Lamp tip;
                    tip.x = lamp.x;
                    tip.y = static_cast<float>(run.at + 9);
                    tip.z = static_cast<float>(storey.crown + 4);
                    tip.colour = lamp.colour * 2.2f;
                    tip.reach = 20;
                    others.push_back(tip);
                    break;
                }
            }
        }
        const StoreyGlow::Habit& habit = room.hall->glow;
        const StoreyGlow::Beat beat = frame.lighting.glow().beat(habit);
        // The day behind openings that it builds itself flares up with the lightning far away, as in all others.
        const Opening* const opening = opening_through(room.windows);
        const float flares = opening && opening->by_storey ? frame.lighting.room(room.index).glass - 1 : 0;
        // Its faces lie one before the other for every eye in the room. So one behind him sees its shades with the rest, and as soft as from above. Only where things stand free up there do
        // these come after all else (UpperStorey::soft).
        const auto put_whole = [&](bool is_so) {
            if (frame.camera.is_around()) put(graphics_, "Soft", is_so ? 0.0f : 1.0f), put(graphics_, "CutAt", is_so ? 0.0f : kOfSolid);
        };
        const auto begin = [&](Using with) {
            begin_storey(frame, room, with);
            put_light(masses ? room.solid : 1, 1);
            if (!others.empty()) look.put_lamps(Lamps::kBoth, others);
            put_glow(&beat, habit.hue);
            put(graphics_, "Flares", flares);
            put_whole(true);
        };
        const auto leave = [&] {
            if (goes) put(graphics_, "Gone", 0);
            if (has_light || !others.empty() || !storey.of_light.empty()) look.put_lamps();
            put_glow(nullptr, {});
            put(graphics_, "Flares", 0);
            if (using_ == kScenery) put(graphics_, "BodyFlags", {0, 0, 0});
            put_whole(false);
        };
        const auto draw_all = [&](int from, int to) { graphics_.draw_mesh(storey.mesh, static_cast<uint32_t>(from), static_cast<uint32_t>(to - from), frame.flat); };
        // Where every wall has lamps of its own these come with it. What belongs to none of them has those of the room. And what hangs there makes room for an eye.
        const auto draw_lit = [&](int from, int to, auto&& draw_some) {
            if (storey.of_light.empty()) return draw_some(from, to);
            for (const UpperStorey::Part& part : storey.parts) {
                const int begins = std::max(part.first, from), ends = std::min(part.last, to);
                if (begins >= ends) continue;
                if (from < begins) look.put_lamps(), draw_some(from, begins);
                look.put_lamps(Lamps::kBoth, storey.lights_of(part.run));
                put(graphics_, "Gone", std::max(gone, static_cast<float>(eye.among(storey.runs[part.run]))));
                draw_some(begins, ends);
                put(graphics_, "Gone", gone);
                from = ends;
            }
            if (from < to) look.put_lamps(), draw_some(from, to);
        };
        const auto draw = [&](int from, int to) {
            const int worth = room.hall->windows == RoomWindow::kLake ? ModelPieces::kFaces : 64;  // quads for one more call
            const auto draw_shown = [&](int start, int end) { storey.pieces.each_shown(frame.camera, start, end, worth, draw_all); };
            storey.each_lying(from, to, lies, [&](int begins, int ends) {
                storey.each_seen(begins, ends, eye, room.passes, [&](int start, int end) { draw_lit(start, end, draw_shown); });
            });
        };
        const Using own = shaders_.has(ShaderSet::kStorey) ? kStoreys : kScenery;
        begin(own);
        const bool is_parted = has_body || has_water || is_behind;
        if (goes) {
            put_light(room.above, room.rises);
            if (rises) draw(first, storey.walls);
            put_light(1, 1);
            draw(storey.walls, storey.rear);
            put_light(room.above, room.rises);
        } else {
            draw(first, is_parted ? storey.rear : last);
        }
        const auto go_on = [&](Using with) {
            begin(with);
            if (goes) put_light(room.above, room.rises);
        };
        if (has_body) {
            // Whoever walks there with it is a picture, and the shader of storeys knows nothing but colours.
            const bool is_picture = room.hall->moment.walkers[0];
            if (is_picture && own != kScenery) leave(), go_on(kScenery);
            if (is_picture && frame.camera.is_around()) put(graphics_, "Soft", lies ? 2.0f : 1.0f), put(graphics_, "CutAt", kOfSolid);
            put(graphics_, "Stands", {moment.lamp().x, moment.lamp().y, moment.lamp().z});
            if (is_picture) put(graphics_, "Shaded", {0, 1 - moment.there()});
            draw_all(storey.quads, storey.moving);
            put(graphics_, "Stands", {0, 0, 0});
            if (is_picture) put(graphics_, "Shaded", {0, 0}), put_whole(true);
            if (is_picture && own != kScenery) leave(), go_on(own);
        }
        if (has_water) {
            room.hall->draws_water(graphics_, shaders_, frame, room);
            using_ = kNothing;  // It has shaders of its own.
            go_on(own);
        }
        if (rises && (goes || is_parted) && storey.rear < last) {
            if (is_behind) others.pop_back(), look.put_lamps(Lamps::kBoth, others);
            draw(storey.rear, goes ? storey.frame : last);
        }
        if (goes && room.above > 0) {
            // The columns in the corners stand before the room itself, and that has light for longer than they. As black shapes they would cut it off.
            put_light(room.above, room.above);
            draw(storey.frame, last);
        }
        leave();
    });
    use(frame, kNothing);
}

// What the shader has to know of a room for its storey, but for its light
void Standing::begin_storey(const Frame& frame, const RoomModel& room, Using with) {
    use(frame, with);
    put_lean(frame, true);
    if (with == kScenery) put(graphics_, "BodyFlags", {2.0f, 1.0f, 1.0f});
    put(graphics_, "OnFloor", canvases_.shadows->mapping(frame.atlas, true).numbers);
    put(graphics_, "Floor", 0);
    put(graphics_, "Fall", {1, 1});
    frame.shades.put(room, true);
    put_kept(0);
    marks_.put_on_scenery(graphics_, room.top, room.top, false);
    put_veil(room.top);
}

// They have light as long as what lies around the room, with which they make one ground, and reach into the next room, before which nothing may lie.
void Standing::draw_over_ways(const Frame& frame) {
    rooms_.each([&](const RoomModel& room) {
        if (room.storey.over == room.storey.moving || room.around <= 0) return;
        begin_storey(frame, room, shaders_.has(ShaderSet::kStorey) ? kStoreys : kScenery);
        Look(graphics_, shaders_, frame).put_room(frame.lighting.room(room.index), room.present * room.around);
        graphics_.draw_mesh(room.storey.mesh, static_cast<uint32_t>(room.storey.moving), static_cast<uint32_t>(room.storey.over - room.storey.moving), frame.flat);
        if (using_ == kScenery) put(graphics_, "BodyFlags", {0, 0, 0});
    });
    use(frame, kNothing);
}

// How bright that is which glows in a storey, and its light on the stone. The shader knows a storey by the first number, which is at least 1 there.
void Standing::put_glow(const StoreyGlow::Beat* beat, const Colour& hue) const {
    if (beat) put(graphics_, "Beat", {1 + beat->part, beat->per_row, beat->rest, beat->swell});
    else put(graphics_, "Beat", {0, 0, 0, 0});
    put(graphics_, "ScreenHue", hue);
}

// What closes the doors, before their frames.
void Standing::draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which) {
    if (!doors_.has_leaves(group)) return;
    use(frame, kScenery);
    put_lean(frame, true);
    put(graphics_, "BodyFlags", {1.0f, 0.0f, 0.0f});
    doors_.draw_leaves(frame, group, which, thins_);
    put(graphics_, "BodyFlags", {0, 0, 0});
}

// `on_top`: what stands on a wall that is cut below the place where the game has it.
void Standing::draw_hung(const Frame& frame, bool on_top) {
    if (hung_.has(on_top)) {
        use(frame, kScenery);
        put_lean(frame, true);
        hung_.draw(frame, on_top);
    }
    use(frame, kNothing);
    hung_.draw_flames(frame, on_top);
}

// The doors in the walls of a floor and what hangs there.
void Standing::draw_on_faces(const Frame& frame, const Structure& structure, bool upper) {
    doors_.draw_ways(frame, structure, upper);
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const Props::Group group = upper ? Props::kHungUpper : Props::kHungLower;
    draw_leaves(frame, group);
    draw_scenery(frame, RoomModels::kEvery, {group, group}, -kInfinity, kInfinity);
    if (upper) draw_hung(frame, false);
    else use(frame, kNothing);
}

// Where the lighter qualities do not show pictures of plants they draw every leaf and blade, with less work for each.
ShaderSet::Kind Standing::shader_for(Using what) const {
    const bool is_around = rooms_.has_leaves() && shaders_.has(ShaderSet::kAroundPlant);
    if (what == kPlants || what == kGrownThings) return is_around ? ShaderSet::kAroundPlant : ShaderSet::kPlant;
    if (what == kMeadow) return is_around ? ShaderSet::kAroundMeadow : ShaderSet::kMeadow;
    return what == kStoreys ? ShaderSet::kStorey : what == kPaintedThings ? ShaderSet::kPaintedThing : ShaderSet::kBody;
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
    graphics_.set_shader(shaders_[shader_for(what)]);
    if (!plants && what != kStoreys && what != kPaintedThings) {  // which have nothing but colours
        Look(graphics_, shaders_, frame).put_patterns();
        if (canvases_.structure && what == kBodies) canvases_.structure->put_things();
        else if (canvases_.structure) canvases_.structure->put(frame.atlas, Atlas::kScenery);
    } else if (plants) {
        put_texture(graphics_, "Bark", shaders_.pattern(ShaderSet::kBark), Graphics::kFiltered | Graphics::kRepeated);
    }
    put_texture(graphics_, "Shadow", canvases_.shadows->canvas(), Graphics::kFiltered);
    put_texture(graphics_, "Light", canvases_.light, Graphics::kFiltered);
    Using& known = known_[plants ? 1 : what == kMeadow ? 2 : what == kStoreys ? 3 : what == kPaintedThings ? 4 : 0];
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
    const bool things = what == kBodies || what == kGrownThings || what == kPaintedThings;
    look.put_lean(what == kPlants && AllAround::is_on());
    look.put_scenery();
    if (what == kScenery) put_weathercock(frame);
    else if (what == kBodies || what == kStoreys) put(graphics_, "Vane", {0, 0, 0, 0});
    if (what == kBodies || what == kScenery) put(graphics_, "BodyFlags", {0, 0, 0});
    if (frame.kinds && what == kScenery) frame.kinds->put_scenery(frame.camera, rooms_);
    put(graphics_, "Rain", frame.lighting.rain() ? 1.0f : 0.0f);
    constexpr float kLeast = 0.05f;  // Nobody gets lost in the dark.
    const OnThings more = things ? frame.lighting.on_things(what == kGrownThings) : OnThings{};
    put(graphics_, "Least", {more.above.red, more.above.green, more.above.blue, things ? kLeast + more.everywhere : kLeast * frame.lighting.open()});
    put(graphics_, "Edge", {more.lighter, more.more});
    put(graphics_, "Veil", {0, 0, 0, 0});
    put(graphics_, "There", 1.0f);
    if (what != kPaintedThings) return;
    // The outline follows the very same profile as the shards, even on a live reload.
    const auto& profile = PotLine::profile();
    const auto& ball = profile.ball;
    const auto& ring = profile.ring;
    const auto setting = [](double v) { return static_cast<float>(std::round(v * 1e6) / 1e6); };
    put(graphics_, "PotBall", {setting(ball.high), setting(ball.across), setting(ball.up > 0 ? ball.across / ball.up : 1)});
    put(graphics_, "PotRing", {setting(ring.wide), setting(ring.high), setting(ring.across * ring.across), setting(ring.up * ring.up)});
    // Half the width of the picture, and how wide the dark line around such a thing is. As wide as here it is in a picture with so many rows.
    constexpr float kLine = 1.4f, kRows = 960, kLeastLine = 1;
    const auto pixels = [](double much, float density) { return static_cast<float>(much) * density; };
    put(graphics_, "Pixels", {pixels(frame.camera.width(), frame.density.across) / 2, std::max(kLine * pixels(frame.camera.height(), frame.density.down) / kRows, kLeastLine), kLeastLine});
}

// How much of the light of each lamp the walls keep from a painted thing. All others ask their pixels, or not at all.
void Standing::put_kept_lamps(const Frame& frame, const Vector& middle, bool low) const {
    const ShadeOfLamps shade = frame.fires.at(middle.x, middle.y, low);
    float kept[Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) kept[i] = shade.kept(i, static_cast<float>(middle.z));
    put(graphics_, "Kept", kept);
}

// How far the wind has turned the bird on the square of the village, and its wheel.
void Standing::put_weathercock(const Frame& frame) {
    const Props::Pole* pole = nullptr;
    rooms_.each([&](const RoomModel& room) { if (room.props.pole.there) pole = &room.props.pole; });
    if (!pole) return put(graphics_, "Vane", {0, 0, 0, 0});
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
        // When the eye goes up again those rooms are still there for a moment that were built for the one behind him.
        if (run.what == kScenery && !canvases_.thinning) draw_kind(frame, which, group, Props::kShades, run.from, run.to);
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
    // Keep all four channels written and leave RGB untouched through blending (12m6), so the driver does not compile a second copy of the shader.
    graphics_.set_blend_factors(1, 2, 1, 2);
    rooms_.each([&](const RoomModel& room) {
        if (!RoomModels::counts(room, group, which)) return;
        for (const Props::Wall& wall : room.props.walls) {
            if (wall.group != group || wall.order < from || wall.order >= to) continue;
            graphics_.set_alpha_mark(row_of(frame, middle, wall.foot, 0));
            graphics_.draw_mesh(room.props_mesh, wall.first, wall.count, frame.flat);
        }
    });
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
    rooms_.each_meadow(layer_, which, from, to, [&](const RoomModel& room, const Props::Range& all) {
        const Props::Range range = thins_ ? thins_->seen_of(room, layer_, from, to) : all;
        if (range.count == 0) return;
        const float light = layer_ == Meadow::kOnWalls && room.hall ? room.above : 1;  // It goes out with what it grows on.
        if (light <= 0) return;
        use(frame, kMeadow);
        put_lean(frame, layer_ == Meadow::kOnWalls);
        graphics_.set_blend_factors(2, 6, 1, 2);  // as sharp as the floor
        const Look look(graphics_, shaders_, frame);
        look.put_room(frame.lighting.room(room.index), room.present * light);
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

// The shader for those of one group in a room, between two rows
void Standing::put_kind(const Frame& frame, const RoomModel& room, Props::Group group, Props::Kind kind, double from, double to, float light) {
    use(frame, kind == Props::kPlants ? kPlants : kScenery);
    put_lean(frame, is_on_wall(group));
    const Look look(graphics_, shaders_, frame);
    look.put_room(frame.lighting.room(room.index), room.present * light);
    const bool is_lower = group == Props::kOnLower || group == Props::kReachingUp || group == Props::kHungLower;
    canvases_.shadows->put_there(frame, room, !is_lower, kind == Props::kPlants ? Shadows::kFromPlants : Shadows::kFromBodies);
    marks_.put_on_scenery(graphics_, from, to, is_lower);
    if (kind == Props::kPlants) put(graphics_, "Level", group == Props::kOnWalls || group == Props::kBeyond ? 0.0f : 1.0f);
    if (kind == Props::kPlants && !shaders_.have_all()) {
        const Props::Spread& spread = room.props.spreads[group];
        look.put_lamps_near(from - static_cast<double>(spread.north) - kInWind, to + static_cast<double>(spread.south) + kInWind);
    }
    put_veil((from + to) / 2);
}

void Standing::draw_kind(const Frame& frame, RoomModels::Which which, Props::Group group, Props::Kind kind, double from, double to) {
    rooms_.each_props(group, which, from, to, [&](const RoomModel& room, const Props::Range& range) {
        const float light = group == Props::kBeyond ? room.ways[Relief::kAround] : 1;
        if (light <= 0) return;
        put_kind(frame, room, group, kind, from, to, light);
        const Look look(graphics_, shaders_, frame);
        const auto draw = [&](const Props::Range& part, float there) {
            const auto has_in = [&](const std::vector<uint32_t>& list) {
                if (list.empty()) return false;
                const auto it = std::lower_bound(list.begin(), list.end(), part.first);
                return it != list.end() && *it < part.first + part.count;
            };
            const float crystal = kind == Props::kPlants ? 0.0f : has_in(room.props.globe_quads) ? 2.0f : has_in(room.props.crystal_quads) ? 1.0f : 0.0f;
            const float window = kind != Props::kPlants && has_in(room.props.window_quads) ? 1.0f : 0.0f;
            const float pool = kind != Props::kPlants && has_in(room.props.pool_quads) ? 1.0f : 0.0f;
            const bool has_flags = crystal > 0.0f || window > 0.0f || pool > 0.0f;
            if (has_flags) put(graphics_, "BodyFlags", {crystal, window, pool});
            if (there < 1) put(graphics_, "There", there);
            if (kind == Props::kBodies) swinging_.draw(room, part, look.picture(kind));
            else graphics_.draw_mesh(room.props_mesh, part.first, part.count, look.picture(kind));
            if (there < 1) put(graphics_, "There", 1.0f);
            if (has_flags) put(graphics_, "BodyFlags", {0, 0, 0});
        };
        const auto draw_others = [&](const Props::Range& part) {  // without those that are on their way out
            if (thins_) thins_->each_other(room, part.first, part.count, [&](uint32_t first, uint32_t count) { draw({first, count}, 1); });
            else draw(part, 1);
        };
        if (kind != Props::kPlants) {
            if (thins_) return draw_others(range);
            constexpr int kWorth = 128;  // quads for one more call
            const int first = static_cast<int>(range.first), last = first + static_cast<int>(range.count);
            return room.scenery.each_shown(frame.camera, first, last, kWorth, [&](int begin, int end) { draw({static_cast<uint32_t>(begin), static_cast<uint32_t>(end - begin)}, 1); });
        }
        if (thins_) {
            // Their depths say what lies before what.
            draw_others(range);
            draw_others(room.props.between(group, from, to, Props::kWood));
            return;
        }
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

// The cloth of a table at which somebody plays comes before that, and what rolls on it after it (pool_drawing.h).
void Standing::draw_thing(const Frame& frame, const Stand& stand) {
    const auto play = [&](PoolDrawing::Side side) {
        if (!pool_.has(stand, side)) return;
        use(frame, kNothing);
        pool_.draw_at(frame, stand, side, mark_of(frame, stand));
    };
    play(PoolDrawing::kBefore);
    draw_alone(frame, stand);
    play(PoolDrawing::kAfter);
    if (frame.ice && frame.ice->table && stand.instance == frame.ice->table && !frame.kinds) {
        use(frame, kNothing);
        ice_.draw(frame, mark_of(frame, stand));
    }
}

void Standing::draw_alone(const Frame& frame, const Stand& stand) {
    if (stand.blinks) return;
    if (stand.shows != Stand::kLid && Glows::has(frame, stand, Glows::kBehind)) {
        use(frame, kNothing);
        glows_.draw_at(frame, stand, Glows::kBehind);
    }
    if (stand.form) {
        if (stand.cell.width <= 0) return;
        draw_body(frame, stand);
        if (stand.burns) draw_flame(frame, stand);
        if (stand.shows == Stand::kBox || !Glows::has(frame, stand, Glows::kOver)) return;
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

// As the eye sees the room in which a body stands. What he has in his hands is nearer there, but only for its depth.
Matrix Standing::room_of(const Frame& frame, const Stand& stand) {
    Matrix view = frame.camera.ground();
    const double by = SolidThings::nearer_in_hands(stand, frame.bodies.hull(stand), frame.camera);
    if (by <= 0) return view;
    const Vector at = frame.bodies.corner_of(stand, frame.camera);
    const double far = at.x * view.at[2] + at.y * view.at[6] + at.z * view.at[10] + view.at[14];
    view.at[15] = static_cast<float>(1 + by / std::max(far - by, 1.0));
    return view;
}

void Standing::draw_body(const Frame& frame, const Stand& stand, SolidThings::How how) {
    if (is_drawn_again(frame.stands, stand)) return;
    const bool is_painted = frame.bodies.is_pot(stand), is_lit = stand.instance && stand.instance == frame.stage.comes.thing;
    if (how == SolidThings::kSoft && !is_lit && !frame.bodies.has_soft(stand)) return;
    const bool grows = frame.bodies.grows(stand);
    use(frame, grows ? kGrownThings : is_painted ? kPaintedThings : kBodies);
    put_lean(frame, false);
    const bool in_frame = stand.form && stand.form->shape == ThingShape::kHouseDoor;  // it has the light of the wall around it
    const bool in_shade = !in_frame && !stand.is_up() && !stand.twin && stand.level < kLevelAboveUpper;
    const double x = stand.middle, y = stand.spot.y - 1;
    // In the best qualities its pixels know what keeps light from them.
    const float shade = !in_shade ? 0 : frame.lighting.rain() ? frame.lighting.shade_at(x, y, stand.low) : shaders_.have_all() && !is_painted ? 0 : std::max(frame.shades.kept_from(x, y, stand.low), frame.lighting.passing_shade.at(x, y));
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
    if (is_painted) put_kept_lamps(frame, frame.bodies.corner_of(stand, frame.camera) + turned(Vector{kPotX, kPotY, PotLine::profile().middle}, stand.turn), stand.low);
    const int flat = look.picture(grows ? Props::kPlants : Props::kBodies);
    const bool is_held = stand.in_hands > 0 && frame.camera.is_around();
    if (is_held) look_at(frame, room_of(frame, stand));
    frame.bodies.draw(stand, frame.camera, flat, how);
    if (is_held) look_at(frame, frame.camera.ground());
    // For an eye behind him this light comes with what else lies on it, and goes with the thing.
    if (frame.kinds || (canvases_.thinning && (how == SolidThings::kSeen || canvases_.thinning->of(stand) > 0))) return;
    if (stand.instance && stand.instance == frame.stage.comes.thing) draw_light_on(frame, stand, flat);
}

// Pieces of clay and bone, which are in the light of their place like scenery and show the pictures of what they were.
void Standing::draw_broken(const Frame& frame, double until, bool only_glass) {
    constexpr float kOwn = 1.2f;  // as the whole ones (thing_types.cpp)
    constexpr double kLies = 3;   // so high more or less
    while (const BrokenDrawing::Run* const run = broken_.take(until)) {
        if (only_glass && !run->has_glass) continue;
        const bool is_painted = run->shows == FlyingShard::kClay;
        use(frame, is_painted ? kPaintedThings : kBodies);
        put_lean(frame, false);
        const Look look(graphics_, shaders_, frame);
        const Lighting::Room& room = frame.lighting.room(run->room->index);
        look.put_scenery();
        look.put_room(room, run->room->present);
        canvases_.shadows->put_there(frame, *run->room, !run->is_low, Shadows::kFromBodies);
        // As for a thing. What lies there is spread over the room.
        if (!run->lies || is_painted) {
            const bool knows = shaders_.have_all() && !is_painted;
            put(graphics_, "Shaded", {room.rain ? frame.lighting.shade_at(run->x, run->y, run->is_low) : knows ? 0 : frame.shades.kept_from(run->x, run->y, run->is_low), 0});
        }
        if (is_painted) {
            put(graphics_, "Phase", {0, 0});
            put_kept_lamps(frame, {run->x, run->y, kLies}, run->is_low);
        }
        marks_.put_on_scenery(graphics_, run->y, run->y, run->is_low);
        put(graphics_, "Own", kOwn);
        put_veil(run->y);
        if (shaders_.has_rows()) graphics_.set_alpha_mark(row_of(frame, run->x, run->y, 0));
        if (!is_painted) put(graphics_, "BodyFlags", {2.0f, 1.0f, 1.0f});
        broken_.draw(*run, look.picture(Props::kBodies), shaders_.have_all(), frame.density);
        if (!is_painted) put(graphics_, "BodyFlags", {0, 0, 0});
        if (is_painted) continue;
        look.put_flat(Atlas::kScenery, frame.density);
        if (canvases_.structure) canvases_.structure->put_things();
    }
}

// Light over all of a body that is still below a line (Stage::comes). That sinks from over its top to below its foot.
void Standing::draw_light_on(const Frame& frame, const Stand& stand, int flat) {
    constexpr float kOver = 6, kBelow = 3;
    use(frame, kNothing);
    look_at(frame, room_of(frame, stand));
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
    constexpr double kChest = 12, kDeep = 32;  // so far behind an edge the camera sees no floor
    const auto is_behind_edge = [&](const Stand& stand) {
        bool found = false;
        for (double down = 0; down <= kDeep; down += kTile) found = found || rooms_.is_covered(stand.middle, stand.spot.foot + down, true);
        return found && stand.low && !stand.tall;
    };
    const auto is_where_one_walks = [&](const Stand& stand) {
        return std::any_of(frame.heroes.begin(), frame.heroes.end(), [&](const Heroes::Place& hero) { return stand.x == hero.x && stand.y == hero.y; });
    };
    uint32_t done = 0;  // a bit for each hero
    for (const Stand& stand : frame.stands) {
        if (stand.type->kind != ThingType::kStanding || stand.form || stand.gate || stand.level > kLevelUpper || stand.blinks) continue;
        const bool is_player = !frame.heroes.empty() && (stand.type->hero || stand.type->held || is_where_one_walks(stand));
        if (!is_player && !is_behind_edge(stand)) continue;
        const Stand* const bearer = stand.type->hero || stand.type->held ? frame.figures.bearer(stand.hero) : nullptr;
        const bool is_borne = bearer && !bearer->blinks && stand.figure.cell.width > 0;
        const uint32_t him = 1u << std::max<int>(stand.hero, 0);
        if ((is_borne && (done & him)) || rooms_.is_covered(stand.middle, stand.spot.foot - kChest, stand.low)) continue;
        graphics_.set_clip(is_player ? below_load(frame, std::max<int>(stand.hero, 0)) : Area{});
        const float open = frame.lighting.room_at(stand.middle, stand.spot.y).open;
        figures_.draw(frame, is_borne ? *bearer : stand, mark_of(frame, stand), (kInDark + (kFaint - kInDark) * open) * stand.there);
        if (is_borne) done |= him;
    }
    graphics_.set_clip({});
}

// What he carries covers his head in the game, too, and nothing of him is seen through that: the part of the picture below its foot. Empty if he
// carries nothing.
Area Standing::below_load(const Frame& frame, int hero) const {
    const Stand* const he = find_hero(frame.stands, hero);
    if (!he) return {};
    for (const Stand& stand : frame.stands) {
        if (!stand.borne || stand.type->weighs <= 0 || stand.hero != hero || stand.spot.order < he->spot.order) continue;
        const Vector foot = Tossing::seen_at(stand, frame.camera);
        const int wide = static_cast<int>(std::lround(frame.camera.width() * frame.density.across)), high = static_cast<int>(std::lround(frame.camera.height() * frame.density.down));
        const int down = std::clamp(static_cast<int>(std::lround(row_of(frame, stand.middle, foot.y, foot.z) * static_cast<float>(high))), 0, high - 1);
        return {0, down, wide, high - down};
    }
    return {};
}

// --- Fire and magic --------------------------------------------------------------------------------------------------

// Its foot is in the middle of the bowl (add_torch in thing_shapes.cpp), whose inside is full of coals.
void Standing::draw_flame(const Frame& frame, const Stand& stand, float left) {
    FlameDrawing::One one;
    const float shown = rooms_.shown_at(stand.middle, stand.spot.y).light;
    one.strong = frame.stage.fire_at(stand.middle, stand.spot.foot) * shown;
    one.glows = frame.stage.glow_at(stand.middle, stand.spot.foot) * shown;
    if (std::max(one.strong, one.glows) < 0.02f || left <= 0) return;
    use(frame, kNothing);
    one.kind = Burning::kBowl;
    one.own = frame.lighting.own_of_flame(stand.middle, stand.spot.y);
    const auto mark = torch_flame();
    one.x = stand.middle + mark.x;
    one.y = stand.spot.y + mark.y;
    one.z = stand.spot.z + mark.z;
    one.now = frame.lighting.burning().at(one.kind, one.own, frame.time);
    one.tall = 16.5f;
    one.gone = 1 - left;
    one.bed = {6.1f, 4.8f, 0.8f, 1.2f};
    flames_.begin(frame);
    flames_.draw(frame, one);
    flames_.end();
}

}  // namespace beyond
