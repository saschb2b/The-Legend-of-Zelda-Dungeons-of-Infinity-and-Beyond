#include "view/door_motion.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kPace = 1 / 14.0f, kHalfWay = 0.55f;
// One that is up has its lower edge behind the lintel. It falls from where that comes out, and once it is down it jumps so far up again.
constexpr float kUnderLintel = 0.72f, kJolt = 0.05f;
constexpr int kJolts = 5;  // steps
constexpr int kSnaps = 2;  // steps in which a lock springs open. Then it falls to the floor, which is so far below it
constexpr double kBelowLock = 4.4;

bool is_shut(Door::Status status) { return status == Door::kClosed || status == Door::kLocked; }
bool is_half(Door::Status status) { return status == Door::kHalfClosed || status == Door::kHalfLocked; }
float wanted(Door::Status status) { return is_shut(status) ? 0 : is_half(status) ? kHalfWay : 1; }

float eased(float part) { return part * part * (3 - 2 * part); }
// Which part gives that much
float before_easing(float much) { return 0.5f - std::sin(std::asin(1 - 2 * std::clamp(much, 0.0f, 1.0f)) / 3); }

}  // namespace

DoorMotion::DoorMotion(Door::Status status)
    : status_(status), is_locked_(status == Door::kLocked || status == Door::kHalfLocked), open_(wanted(status)), last_(open_) {}

void DoorMotion::go(Door::Status status, int steps) {
    has_landed_ = has_dropped_ = false;
    if (steps <= 0) return;
    const Door::Status was = status_;
    status_ = status;
    steps_ = steps;
    if (is_shut(status)) drops_ = -1;
    else if (was == Door::kLocked) drops_ = 0;
    if (drops_ >= 0) {
        drops_ += steps;
        has_dropped_ = drops_ >= kDrops;
        if (has_dropped_) drops_ = -1;
    }
    if (is_shut(status) || is_half(status)) {
        if (is_open()) falls_ = 0;
        is_locked_ = status == Door::kLocked || status == Door::kHalfLocked;
    } else if (falls_ >= 0) {  // It opens again on its way down.
        open_ = before_easing(is_locked_ ? swung() : raised());
        falls_ = -1;
    }
    last_ = open_;
    if (falls_ < 0) {
        open_ = std::clamp(wanted(status), open_ - kPace * static_cast<float>(steps), open_ + kPace * static_cast<float>(steps));
        return;
    }
    const int before = falls_;
    falls_ += steps;
    if (is_shut(status) && is_half(was)) falls_ = std::max(falls_, kFalls);
    has_landed_ = before < kFalls && falls_ >= kFalls;
    if (falls_ < kFalls + kJolts) return;
    falls_ = -1;
    open_ = last_ = 0;
}

// It gets faster and faster.
float DoorMotion::fallen(float early) const {
    const float part = std::clamp((static_cast<float>(falls_) - early) / static_cast<float>(kFalls), 0.0f, 1.0f);
    return std::pow(part, 1.7f);
}

float DoorMotion::raised(float early) const {
    if (falls_ < 0) return eased(open_ + (last_ - open_) * early / static_cast<float>(steps_));
    const float after = (static_cast<float>(falls_ - kFalls) - early) / static_cast<float>(kJolts);
    return after > 0 && after < 1 ? 4 * after * (1 - after) * kJolt : kUnderLintel * (1 - fallen(early));
}

float DoorMotion::swung(float early) const {
    return falls_ < 0 ? eased(open_ + (last_ - open_) * early / static_cast<float>(steps_)) : 1 - fallen(early);
}

DoorMotion::Lock DoorMotion::lock(float early) const {
    constexpr double kSprings = 0.30, kTips = 0.35;
    const double time = std::max(static_cast<double>(drops_) - static_cast<double>(early), 0.0), snapped = std::min(time / kSnaps, 1.0);
    const double fell = std::clamp((time - kSnaps) / (kDrops - kSnaps), 0.0, 1.0);
    return {kBelowLock * fell * fell, kSprings * snapped + kTips * fell};
}

}  // namespace beyond
