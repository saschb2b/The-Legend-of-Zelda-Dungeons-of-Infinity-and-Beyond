#include "view/watcher.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/camera.h"
#include "view/chance.h"
#include "view/openings.h"
#include "view/rare.h"
#include "view/sunlight.h"

namespace beyond {

void Watcher::update(const Rare& storm, float flash, const Sunlight& light, const TiltedCamera& camera) {
    constexpr float kSeen = 3, kNotYet = 0.3f;  // He is there before the flash is at its brightest, and still there after that.
    const Opening* const opening = opening_of(light.style);
    if (storm.age() < 0 || !opening || !opening->haunted) {
        *this = {};
        return;
    }
    room_ = storm.where();
    if (!std::exchange(has_chosen_, true) || (!comes_ && camera.is_around())) come(storm.times(), light, camera);
    // The nearest windows are the first ones there, and that changes on the way through a large room.
    const Sunlight::Pane *const first = light.panes, *const last = first + light.count;
    const Sunlight::Pane* const his = !comes_ ? last : std::find_if(first, last, [&](const Sunlight::Pane& pane) { return is_his(pane.window); });
    window_ = his == last ? -1 : static_cast<int>(his - first);
    seen_ = his == last ? 0 : std::clamp(kSeen * flash - kNotYet, 0.0f, 1.0f);
}

float Watcher::seen(int room, const RoomWindow& window) const { return comes_ && is_his(window) ? seen(room) : 0; }

bool Watcher::is_his(const RoomWindow& window) const { return std::fabs(window.middle.x - x_) < 1 && std::fabs(window.middle.y - y_) < 1; }

// The one where he can stand highest. Among those that are alike in that it falls by lot.
void Watcher::come(int storm, const Sunlight& light, const TiltedCamera& camera) {
    constexpr double kTips = 35, kBeside = 4;  // from the foot of the glass to the tips of his horns, and so far beside their middle they are
    constexpr double kMargin = 3, kLowest = 12;
    const RoomWindow::Shape& shape = shape_of(light.style);
    double least = kLowest + 1;
    for (int i = 0; i < light.count; i++) {
        const RoomWindow& window = light.panes[i].window;
        if (window.side != WallFrame::kNorth) continue;
        double lower = 0;
        const auto is_seen = [&] {
            const RoomWindow::Way tips = window.at(0, static_cast<double>(shape.tall) - kTips + lower, 0);
            const TiltedCamera::Point at = camera.project(tips.x, tips.y, tips.z);
            return at.y > kMargin && at.x > kBeside + kMargin && at.x < camera.width() - kBeside - kMargin;
        };
        while (lower <= kLowest && !is_seen()) lower++;
        const double rating = lower + chance(storm, static_cast<int>(std::lround(window.middle.x)), 877);
        if (lower > kLowest || rating >= least) continue;
        least = rating;
        comes_ = true;
        lower_ = static_cast<float>(lower);
        x_ = window.middle.x;
        y_ = window.middle.y;
    }
}

}  // namespace beyond
