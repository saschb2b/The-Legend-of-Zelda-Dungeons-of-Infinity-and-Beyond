#include "view/rare.h"

#include <algorithm>

#include "view/chance.h"

namespace beyond {

void Rare::update(const Kind& kind, int floor, int room, Place place, int passed) {
    constexpr int kSecond = 60, kFirst = 3 * kSecond, kBeside = 8 * kSecond, kLong = 100000;
    constexpr float kFades = 0.5f * kSecond;
    if (floor != floor_) {
        *this = {};
        floor_ = floor;
    }
    if (room != room_) met_here_ = false;
    here_ = room == room_ ? std::min(here_ + passed, kLong) : 0;
    room_ = room;
    since_ = std::min(since_ + passed, kLong);
    if (age_ >= 0) {
        const float step = static_cast<float>(passed) / kFades;
        shown_ = std::clamp(shown_ + (place == kNowhere ? -step : step), 0.0f, 1.0f);
        if ((age_ += passed) >= kind.lasts || shown_ == 0) age_ = -1, shown_ = 0;
    }
    if (age_ >= 0 || place == kNowhere || here_ < kFirst) return;
    if (kind.visits > 0 && (met_here_ || times_ >= kind.visits)) return;
    // Whoever has met it only elsewhere so far does not wait for it here, but two of them are never close to each other.
    const bool is_first = place == kBest && !met_ && (times_ == 0 || since_ >= kBeside);
    if (since_ < next_ && !is_first) return;
    age_ = since_ = 0;
    shown_ = 1;
    times_++;
    where_ = room;
    met_here_ = true;
    met_ = met_ || place == kBest;
    next_ = kind.apart + static_cast<int>(chance(floor, times_, 811) * kind.more);
}

}  // namespace beyond
