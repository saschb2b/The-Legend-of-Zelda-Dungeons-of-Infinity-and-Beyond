#include "library/pace.h"

#include <algorithm>
#include <utility>

namespace beyond {

double Pace::Place::speed() const {
    int pictures = 0;
    double time = 0;
    for (const Second& second : last_) pictures += second.pictures, time += second.time;
    return time > 0 ? pictures / time : 0;
}

double Pace::Place::slowest_now() const {
    double most = 0;
    for (const Second& second : last_) most = std::max(most, second.slowest);
    return most;
}

void Pace::Place::add(double passed, const TimeSpent& spent) {
    seconds += passed;
    if (passed > slowest) slowest = passed, why_slowest = spent.text(passed);
    pictures_++;
    Second& second = last_[at_];
    second.pictures++;
    second.time += passed;
    second.slowest = std::max(second.slowest, passed);
    if (second.time < 1) return;
    if (++whole_ >= kStretch) lowest_ = lowest_ > 0 ? std::min(lowest_, speed()) : speed();
    at_ = (at_ + 1) % kStretch;
    last_[at_] = {};
}

void Pace::show(const std::string& name, bool played) {
    const auto known = std::find_if(places_.begin(), places_.end(), [&](const Place& place) { return place.name == name; });
    drawn_ = known != places_.end() ? &*known : &places_.emplace_back(name, played);
}

void Pace::shown(double now, const TimeSpent& spent) {
    const double passed = last_ < 0 ? 0 : now - last_;
    if (drawn_ && drawn_ != here_) {
        if (passed > drawn_->begin) drawn_->begin = passed, drawn_->why_begin = spent.text(passed);
        left_ = here_;
        here_ = come_ = drawn_;
        if (drawn_->played || !latest_ || !latest_->played) latest_ = drawn_;
    } else if (drawn_ && drawn_ == before_ && passed > 0) {
        drawn_->add(passed, spent);
        if (!stay_begins_) stay_->add(passed, spent);
        for (Place* const place : {drawn_, &*stay_}) place->is_limited = place->is_limited || is_limited_;
    }
    if (drawn_ && std::exchange(stay_begins_, false)) stay_->begin = passed;
    before_ = drawn_;
    drawn_ = nullptr;
    last_ = now;
}

const Pace::Place* Pace::take_left() { return std::exchange(left_, nullptr); }
const Pace::Place* Pace::take_come() { return std::exchange(come_, nullptr); }

Pace::Place Pace::take_stay() {
    const Place stay = *stay_;
    stay_.emplace("", true);
    stay_begins_ = true;
    return stay;
}

double Pace::played() const {
    double seconds = 0;
    for (const Place& place : places_) seconds += place.played ? place.seconds : 0;
    return seconds;
}

}  // namespace beyond
