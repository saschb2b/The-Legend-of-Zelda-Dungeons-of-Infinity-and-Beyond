#include "view/air_marks.h"

#include <algorithm>
#include <cmath>

#include "view/figure_page.h"
#include "view/rooms.h"
#include "view/shader_tools.h"

namespace beyond {

// It gets only a little softer with the height: whoever flies high has to be found just as well. And its edge is as sharp for a large one as for a small one.
bool AirMarks::find(const SolidThings& bodies, const Stand& stand, Mark& mark) {
    constexpr double kThere = 4;  // so high it is all there
    constexpr double kSoft = 1.4, kSofter = 0.03, kSoftest = 2.6;  // pixels of its edge, on the floor and for each of height
    constexpr float kDark = 0.92f;
    const Stand::Touch& touch = stand.touch;
    // What the game has put somewhere is on the scenery below it, and what flies there is as high above that.
    if (touch.air <= kStarts || !(stand.is_up() || stand.is_over_floor()) || stand.twin || (stand.form ? stand.cell.width == 0 : touch.half <= 0)) return false;
    mark = {};
    mark.whose = &stand;
    mark.on_lower = stand.low ? touch.on_own : touch.on_other;
    mark.on_upper = stand.low ? touch.on_other : touch.on_own;
    if (!mark.on_lower && !mark.on_upper) return false;
    mark.x = touch.x + stand.spot.aside;
    mark.y = stand.spot.y + touch.y - stand.spot.foot;
    mark.half = touch.half;
    mark.deep = std::clamp(touch.half * 0.5, 2.0, 9.0);
    if (stand.form) {
        const SolidThings::Hull& hull = bodies.hull(stand);
        if (hull.tall <= 0) return false;
        mark.x = stand.left + stand.spot.aside + static_cast<double>(hull.x);
        mark.y = stand.spot.y + static_cast<double>(hull.y);
        mark.half = static_cast<double>(hull.wide);
        mark.deep = static_cast<double>(hull.deep);
    }
    if (lies(stand)) {
        // All of it is over the floor, and not only its lower end.
        const Rectangle place = FigurePage::place_of(stand);
        mark.x = static_cast<double>(place.left + place.right) / 2 + stand.spot.aside;
        mark.half = static_cast<double>(place.right - place.left) / 2;
        mark.deep = static_cast<double>(place.bottom - place.top) / 2;
        mark.y -= mark.deep;
    }
    mark.half += 1;
    mark.deep += 1;
    mark.dark = kDark * static_cast<float>(std::min((touch.air - kStarts) / (kThere - kStarts), 1.0)) * stand.figure.seen;
    mark.core = static_cast<float>(std::max(1 - std::min(kSoft + kSofter * touch.air, kSoftest) / mark.half, 0.3));
    return true;
}

void AirMarks::begin(const Frame& frame, const RoomModels& rooms) {
    marks_.clear();
    on_scenery_ = 0;
    for (const Stand& stand : frame.stands) {
        Mark mark;
        if (!find(frame.bodies, stand, mark)) continue;
        const RoomModel* const room = rooms.room_at(mark.x, mark.y);
        if (!room || frame.lighting.room(room->index).rain) continue;  // there everything has shadows of another kind (storm_shade.h)
        for (const float across : {-0.8f, 0.0f, 0.8f}) {
            for (const float down : {-0.8f, 0.0f, 0.8f}) {
                const double x = mark.x + mark.half * static_cast<double>(across), y = mark.y + mark.deep * static_cast<double>(down);
                mark.on_scenery = mark.on_scenery || (mark.on_lower && room->heights.lower.has_scenery(x, y)) || (mark.on_upper && room->heights.upper.has_scenery(x, y));
            }
        }
        marks_.push_back(mark);
        on_scenery_ += mark.on_scenery;
    }
}

template <typename Lies>
void AirMarks::put(Graphics& graphics, Lies&& lies) const {
    float numbers[4 * kMost] = {};
    int count = 0;
    for (const Mark& mark : marks_) {
        if (count == kMost) break;
        if (!lies(mark)) continue;
        const float values[4] = {static_cast<float>(mark.x), static_cast<float>(mark.y), static_cast<float>(1 / mark.half), mark.dark};
        std::copy(values, values + 4, numbers + 4 * count++);
    }
    beyond::put(graphics, "Above", numbers);
}

// Not on what is in the air itself: that is right above its own.
void AirMarks::put_on(Graphics& graphics, const Frame& frame, const Stand& stand) const {
    const SolidThings::Hull& hull = frame.bodies.hull(stand);
    const double x = stand.left + stand.spot.aside + static_cast<double>(hull.x), y = stand.spot.y + static_cast<double>(hull.y);
    const bool stands = stand.is_over_floor() && stand.touch.air <= kStarts;
    put(graphics, [&](const Mark& mark) {
        return stands && (stand.low ? mark.on_lower : mark.on_upper) && std::fabs(mark.x - x) < mark.half + static_cast<double>(hull.wide) &&
            std::fabs(mark.y - y) < mark.deep + static_cast<double>(hull.deep);
    });
}

void AirMarks::put_on_scenery(Graphics& graphics, double from, double to, bool lower) const {
    put(graphics, [&](const Mark& mark) { return mark.on_scenery && (lower ? mark.on_lower : mark.on_upper) && mark.y + mark.deep > from - Props::kDeepest && mark.y - mark.deep < to; });
}

}  // namespace beyond
