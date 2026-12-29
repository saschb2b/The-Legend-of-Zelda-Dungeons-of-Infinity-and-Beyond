// How light comes on in the rooms and goes out again, and what of them a window shows that has more in it than the game's picture.
#include <algorithm>

#include "view/all_around.h"
#include "view/rooms.h"
#include "view/stage.h"

namespace beyond {

// --- Their light ----------------------------------------------------------------------------------------------------

void RoomModels::light_up(bool is_first, float passed) {
    const int here = level_.here(), next = level_.next();
    const bool is_wide = beside_ != TiltedCamera::Sides(), stays_outside = is_open(here) && (next < 0 || is_open(next));
    const RoomModel *const from = find(here), *const to = next == here ? nullptr : find(next);
    const int left = leaving_;
    leaving_ = slides_ ? here : -1;
    const bool passes = !slides_ && from && to && (from->hall || to->hall);
    const double gone = passes ? way(from->place, to->place, x_, y_) : 0;
    const bool is_around = AllAround::is_on();
    // What lies around the village gives way to a cave before that lights up, and comes back when nobody sees the cave any more.
    const bool has_land = stays_outside && std::none_of(models_.begin(), models_.end(), [](const std::unique_ptr<RoomModel>& model) { return model->relief.indoors && model->present > 0; });
    for (const std::unique_ptr<RoomModel>& model : models_) {
        const bool was_dark = model->present <= 0, is_new = was_dark && model->dark <= 0;
        float& land = model->ways[Relief::kAround];
        land = has_land ? std::min(land + (is_new ? 1 : passed / 20), 1.0f) : std::max(land - (is_new ? 1 : passed / 6), 0.0f);
        model->ways[Relief::kOverEdge] = land;
        // Under the open sky the land goes on from one room into the next, so there none lights up, and none fades away when no more than its
        // cliffs and crowns reach into the picture: a part of the land would be black. But a window that shows more shows how one goes into a cave.
        const bool is_left = model.get() == from, is_near = is_left || model.get() == to;
        // Around an eye behind the player every room has what rises over its walls, and their depths say what hides what.
        const Passing now = is_around ? Passing() : !is_near ? Passing{1, 0, 1, 0} : !passes ? Passing() : Passing::after(is_left ? gone : 1 - gone);
        if (slides_ && is_near) model->present = 1, model->dark = 0;
        else if (model->index == left && !is_near) model->present = model->dark = 0;
        else light(*model, is_first || (!model->relief.indoors && (!is_wide || (stays_outside && model->dark <= 0))), passed, now.room);
        if (is_wide && was_dark != (model->present <= 0)) version_++;  // whoever keeps what `each` visits has to look again: the water
        model->rises = now.rises;
        model->above = now.above;
        model->solid = now.around;
        model->passes = passes && !is_around;
    }
    for (const std::unique_ptr<RoomModel>& model : models_) {
        for (const Relief::Side side : {Relief::kNorth, Relief::kWest, Relief::kEast, Relief::kSouth}) {
            float& way = model->ways[side];
            way = slides_ ? 1 : neighbour(*model, side) ? 0 : !is_wide ? 1 : std::min(way + 0.1f * passed, 1.0f);
        }
        join(*model, passed);
    }
}

// In a wide window a room is a dark shape before it has light and after that. `most`: on the way between two halls it has no more.
void RoomModels::light(RoomModel& room, bool at_once, float passed, float most) const {
    const bool is_there = is_shown(room), is_wide = beside_ != TiltedCamera::Sides();
    const float less = std::max(room.present - 0.07f * passed, 0.0f);
    if (at_once) {
        room.present = is_there ? 1 : room.relief.indoors ? less : 0;
    } else if (!is_there) {
        room.dark = !is_wide ? 0 : room.present > 0 ? 1 : std::max(room.dark - passed / 24, 0.0f);
        room.present = less;
    } else if (is_wide && room.present <= 0 && room.dark < 1) {
        room.dark = std::min(room.dark + passed / 6, 1.0f);
    } else {
        room.present = std::min(room.present + 0.1f * passed, 1.0f);
    }
    room.present = std::min(room.present, most);
    if (!room.relief.indoors && room.present >= 1) room.dark = 0;
}

RoomModels::Passing RoomModels::Passing::after(double way) {
    constexpr float kIsDark = 0.18f, kIsAlone = 0.46f;  // what rises has no light any more, and is no more
    const float gone = static_cast<float>(way);
    const float above = 1 - softly(part_of(gone, 0, kIsDark));
    return {1 - softly(part_of(gone, 1 - kIsAlone, 1 - kIsDark)), above, above, 1 - softly(part_of(gone, kIsDark, kIsAlone))};
}

double RoomModels::way(const Level::Room& from, const Level::Room& to, double x, double y) {
    const bool beside = to.y < from.bottom() && to.bottom() > from.y;
    const double over = beside ? (to.x < from.x ? from.x - x : x + kPictureWidth - from.right()) : to.y < from.y ? from.y - y : y + kPictureHeight - from.bottom();
    return std::clamp(over / (beside ? kPictureWidth : kPictureHeight), 0.0, 1.0);
}

// The other room that is there, as far as its ways to one side go.
const RoomModel* RoomModels::neighbour(const RoomModel& room, Relief::Side side) const {
    constexpr double kLong = kRim * kTile;
    const Level::Room& place = room.place;
    const double left = side == Relief::kWest ? place.x - kLong : side == Relief::kEast ? place.right() : place.x;
    const double top = side == Relief::kNorth ? place.y - kLong : side == Relief::kSouth ? place.bottom() : place.y;
    const double right = side == Relief::kWest ? place.x : side == Relief::kEast ? place.right() + kLong : place.right();
    const double bottom = side == Relief::kNorth ? place.y : side == Relief::kSouth ? place.bottom() + kLong : place.bottom();
    const auto found = std::find_if(models_.begin(), models_.end(), [&](const std::unique_ptr<RoomModel>& other) {
        const Level::Room& its = other->place;
        return other.get() != &room && other->present > 0 && its.x < right && its.right() > left && its.y < bottom && its.bottom() > top;
    });
    return found != models_.end() ? found->get() : nullptr;
}

// Its light falls off along the passage to the room beside it (way_light.h). When that is no longer there its ways get their light back.
void RoomModels::join(RoomModel& room, float passed) const {
    constexpr struct { Relief::Side side; int across, down; } kOut[] = {{Relief::kNorth, 0, -1}, {Relief::kWest, -1, 0}, {Relief::kEast, 1, 0}, {Relief::kSouth, 0, 1}};
    const auto seen = [&](const RoomModel& one) { return WayLight::seen(one.present, level_.is_dark(one.index)); };
    for (const auto& out : kOut) {
        const RoomModel* const other = room.relief.indoors ? neighbour(room, out.side) : nullptr;
        if (!other) continue;
        WayLight passage;
        for (const Doorway& doorway : room.doorways) {
            const Door& door = doorway.door;
            const double x = door.x + Door::kWide / 2.0, y = door.y + Door::kWide / 2.0;
            const bool leads_there = out.across ? y > other->place.y && y < other->place.bottom() : x > other->place.x && x < other->place.right();
            if (door.across == out.across && door.down == out.down && leads_there) passage.add(door, room.place);
        }
        passage.light = room.passage.light;
        room.passage = passage;
        return room.passage.light_up(seen(room), seen(*other), passed);
    }
    room.passage.light_up(1, 1, passed);
}

RoomModels::Shown RoomModels::shown_at(double x, double y) const {
    constexpr double kSoon = 0.3;  // of the game's picture lies in a room when all who are in there can be seen
    const bool is_wide = beside_ != TiltedCamera::Sides();
    const RoomModel* const room = room_at(x, y);
    const int here = level_.here(), next = level_.next();
    if (slides_ || !room || (!is_wide && !room->passes)) return {};
    // Of a hall that lies in the dark nothing is seen at all.
    Shown shown{room->present, room->passes ? room->present : std::min(room->dark + room->present, 1.0f)};
    if (is_wide && next >= 0 && next != here && (room->index == here || room->index == next)) {
        const Level::Room& place = room->place;
        const double across = std::min(x_ + kPictureWidth, place.right()) - std::max(x_, place.x), down = std::min(y_ + kPictureHeight, place.bottom()) - std::max(y_, place.y);
        shown.there *= softly(part_of(static_cast<float>(std::min(across / kPictureWidth, down / kPictureHeight)), 0, static_cast<float>(kSoon)));
    }
    return shown;
}

// --- What is beside the game's picture --------------------------------------------------------------------------------

bool RoomModels::is_elsewhere(double x, double y) const {
    if (x >= x_ && y >= y_ && x < x_ + kPictureWidth && y < y_ + kPictureHeight) return false;
    return std::any_of(others_.begin(), others_.end(), [&](const Level::Room& place) { return x >= place.x && y >= place.y && x < place.right() && y < place.bottom(); });
}

bool RoomModels::is_open(int index) const {
    Level::Room place;
    return index >= 0 && level_.find_room(index, place) && place.is_outdoors;
}

// Nobody looks out of a cave.
TiltedCamera::Sides RoomModels::beside(const Level::Room& place) const {
    return level_.floor() == 0 || (place.is_outdoors && is_outside_) ? reach_ : TiltedCamera::Sides();
}

TiltedCamera::Sides RoomModels::land_at(const Level::Room& place) const { return level_.floor() == 0 || place.is_outdoors ? land() : TiltedCamera::Sides(); }

// Whether a room lies in the picture or less than `margin` beside it.
bool RoomModels::is_near(const Level::Room& place, double margin) const {
    const TiltedCamera::Sides more = beside(place);
    return place.x < x_ + kPictureWidth + more.right + margin && place.right() > x_ - more.left - margin && place.y < y_ + kPictureHeight + more.bottom + margin &&
        place.bottom() > y_ - more.top - margin;
}

bool RoomModels::is_shown(const RoomModel& model) const {
    if (model.index == level_.here() || model.index == level_.next() || sees_far(model.place)) return true;
    // Past the edges of the picture one sees a little more of the lower floor. Under the open sky the land goes on there.
    const RoomModel* const here = current();
    const double more = here && here->relief.meadow && model.relief.meadow ? 1 - kLowerFloor : 0;
    const TiltedCamera::Sides around = beside(model.place);
    return model.left < x_ + kPictureWidth + around.right + more / 2 && model.right > x_ - around.left - more / 2 &&
        model.top < y_ + kPictureHeight + around.bottom + (around.bottom > 0 ? more : 0) && model.bottom > y_ - around.top - more;
}

}  // namespace beyond
