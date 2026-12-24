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

void Pace::Place::add(double passed) {
    seconds += passed;
    slowest = std::max(slowest, passed);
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

void Pace::shown(double now) {
    const double passed = last_ < 0 ? 0 : now - last_;
    if (drawn_ && drawn_ != here_) {
        drawn_->begin = std::max(drawn_->begin, passed);
        left_ = here_;
        here_ = drawn_;
        if (drawn_->played || !latest_ || !latest_->played) latest_ = drawn_;
    } else if (drawn_ && drawn_ == before_ && passed > 0) {
        drawn_->add(passed);
    }
    before_ = drawn_;
    drawn_ = nullptr;
    last_ = now;
}

const Pace::Place* Pace::take_left() { return std::exchange(left_, nullptr); }

double Pace::played() const {
    double seconds = 0;
    for (const Place& place : places_) seconds += place.played ? place.seconds : 0;
    return seconds;
}

}  // namespace beyond
