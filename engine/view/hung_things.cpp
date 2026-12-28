#include "view/hung_things.h"

#include <algorithm>
#include <cmath>

#include "view/hangings.h"
#include "view/prop_builder.h"
#include "view/wall_meshes.h"

namespace beyond {

namespace {

constexpr double kBefore = 8;  // The air is felt so far in front of the wall.

double flat_of(const WallFrame& frame) { return frame.side() == WallFrame::kWest || frame.side() == WallFrame::kEast ? 0.4 : 1; }

}  // namespace

void HungThings::close() {
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = 0;
    things_.clear();
    curtains_.clear();
    corners_.clear();
}

int HungThings::number(double place) { return static_cast<int>(std::lround(place)); }

bool HungThings::has(int room, int column, int row) const {
    return std::any_of(things_.begin(), things_.end(), [&](const Thing& thing) { return thing.is_at(room, column, row); });
}

// What it feels along its width, at the foot of its wall
void HungThings::listen(const Draughts& draughts, const WallFrame& frame, Swing::Air (&air)[Swing::kPlaces]) {
    const WallFrame::Place along = frame.way(1, 0, 0), out = frame.way(0, 0, 1);
    const double level = std::max(std::hypot(out.x, out.y), 0.01), out_x = out.x / level, out_y = out.y / level;
    for (int i = 0; i < Swing::kPlaces; i++) {
        const WallFrame::Place foot = frame.at(frame.wide() * (2 * i + 1) / (2 * Swing::kPlaces), frame.tall(), 0);
        const Draughts::Air here = draughts.at(static_cast<float>(foot.x + out_x * kBefore), static_cast<float>(foot.y + out_y * kBefore));
        air[i] = {static_cast<float>(here.across * along.x + here.down * along.y), static_cast<float>(here.across * out_x + here.down * out_y)};
    }
}

void HungThings::start(const Thing& thing, const Draughts& draughts) {
    Swing::Air air[Swing::kPlaces];
    listen(draughts, thing.frame, air);
    if (std::any_of(std::begin(air), std::end(air), [](const Swing::Air& here) { return here.is_felt(); })) things_.push_back(thing);
}

// What does not swing yet, but will
void HungThings::find(const Draughts& draughts) {
    rooms_.each([&](const RoomModel& room) {
        for (const Hanging& hanging : room.hangings) {
            if (hanging.swings == Swing::kNone || has(room.index, hanging.column, hanging.row)) continue;
            // Most are too far away, which the flat picture tells already.
            constexpr float kReach = 24;
            const float x = static_cast<float>(room.left) + static_cast<float>(hanging.column * kTile), y = static_cast<float>(room.top) + static_cast<float>(hanging.row * kTile);
            const float right = x + static_cast<float>(hanging.columns() * kTile), bottom = y + static_cast<float>(hanging.rows() * kTile);
            if (!draughts.reaches({x - kReach, y - kReach, right + kReach, bottom + kReach})) continue;
            Thing thing;
            thing.room = room.index;
            thing.column = hanging.column;
            thing.row = hanging.row;
            thing.swing = Swing(static_cast<Swing::Kind>(hanging.swings));
            if (frame_of(hanging, room.relief, room.left, room.top, thing.frame)) start(thing, draughts);
        }
    });
    for (const Curtain& curtain : curtains_) {
        Thing thing;
        thing.column = number(curtain.frame.left());
        thing.row = number(curtain.frame.top());
        if (has(thing.room, thing.column, thing.row)) continue;
        thing.swing = Swing(Swing::kRoots);
        thing.frame = curtain.frame;
        start(thing, draughts);
    }
}

void HungThings::step(const Draughts& draughts, int passed) {
    if (passed <= 0) return;
    if (!draughts.is_still()) find(draughts);
    constexpr int kMost = 6;  // After a longer pause nobody knows how it hung before.
    for (Thing& thing : things_) {
        Swing::Air air[Swing::kPlaces];
        listen(draughts, thing.frame, air);
        for (int i = 0; i < std::min(passed, kMost); i++) thing.swing.step(air);
    }
    things_.erase(std::remove_if(things_.begin(), things_.end(), [](const Thing& thing) { return thing.swing.is_still(); }), things_.end());
}

// Whether it is there, with its body
bool HungThings::prepare(Thing& thing) const {
    if (thing.room < 0) {
        for (const Curtain& curtain : curtains_) {
            if (number(curtain.frame.left()) != thing.column || number(curtain.frame.top()) != thing.row) continue;
            if (thing.picture == curtain.picture) return true;
            // Somebody has cut it, and what is left swings on.
            thing.picture = curtain.picture;
            const WallFrame own = curtain.frame.moved(-curtain.frame.left(), -curtain.frame.top());
            std::vector<Corner> corners;
            curtain.picture->add_faces(own, curtain.shape, curtain.fine, corners, {}, curtain.gate);
            WallMeshes::go_around(corners);
            thing.body.hang(Swing::kRoots, own, flat_of(own), std::move(corners), curtain.picture->kind == WallPicture::kCurtain ? HangingBody::kNothing : HangingBody::kHeap);
            return true;
        }
        return false;
    }
    const RoomModel* here = nullptr;
    rooms_.each([&](const RoomModel& room) { here = room.index == thing.room ? &room : here; });
    if (!here) return false;
    if (thing.serial == here->serial) return thing.body.quads() > 0;
    thing.serial = here->serial;
    thing.body.clear();
    for (const Hanging& hanging : here->hangings) {
        if (hanging.column != thing.column || hanging.row != thing.row || hanging.swings == Swing::kNone) continue;
        const int own = static_cast<int>(&hanging - here->hangings.data());
        Props props;
        props.y = here->props.y;
        PropBuilder builder(props, rooms_.has_leaves());
        add_hanging(builder, hanging, here->relief, here->left, here->top, own);
        builder.finish();
        for (const Props::Hung& hung : here->props.hung) {
            if (hung.number != own || props.hung.size() != 1 || props.hung[0].count != hung.count) continue;
            const auto from = props.corners.begin() + static_cast<ptrdiff_t>(4 * props.hung[0].first);
            thing.in_room = hung.first;
            thing.body.hang(thing.swing.kind(), thing.frame, flat_of(thing.frame), {from, from + static_cast<ptrdiff_t>(4 * hung.count)});
        }
    }
    return thing.body.quads() > 0;
}

void HungThings::begin(const Rectangle& seen, float early) {
    if (things_.empty()) return;
    corners_.clear();
    constexpr double kAround = 48;
    for (Thing& thing : things_) {
        thing.count = 0;
        const WallFrame::Place middle = thing.frame.at(thing.frame.wide() / 2, thing.frame.tall() / 2, 0);
        if (middle.x < seen.left - kAround || middle.x > seen.right + kAround || middle.y < seen.top - kAround || middle.y > seen.bottom + kAround || !prepare(thing)) continue;
        thing.first = static_cast<uint32_t>(corners_.size() / 4);
        thing.count = static_cast<uint32_t>(thing.body.quads());
        thing.body.move(thing.swing, early, corners_);
    }
    if (corners_.empty()) return;
    if (!mesh_) mesh_ = graphics_.add_mesh(nullptr, 0);
    graphics_.fill_mesh(mesh_, corners_.data(), corners_.size() / 4);
}

void HungThings::draw(const RoomModel& room, const Props::Range& range, int texture) const {
    uint32_t from = range.first;
    const uint32_t end = range.first + range.count;
    while (!things_.empty()) {
        // The next one that swings among them
        const Thing* next = nullptr;
        for (const Thing& thing : things_) {
            if (thing.count > 0 && thing.serial == room.serial && thing.in_room >= from && thing.in_room + thing.count <= end && (!next || thing.in_room < next->in_room)) next = &thing;
        }
        if (!next) break;
        graphics_.draw_mesh(room.props_mesh, from, next->in_room - from, texture);
        graphics_.draw_mesh(mesh_, next->first, next->count, texture);
        from = next->in_room + next->count;
    }
    graphics_.draw_mesh(room.props_mesh, from, end - from, texture);
}

bool HungThings::draw(const Curtain& curtain, int texture) const {
    for (const Thing& thing : things_) {
        if (thing.count == 0 || thing.picture != curtain.picture || !thing.is_at(-1, number(curtain.frame.left()), number(curtain.frame.top()))) continue;
        graphics_.draw_mesh(mesh_, thing.first, thing.count, texture);
        return true;
    }
    return false;
}

}  // namespace beyond
