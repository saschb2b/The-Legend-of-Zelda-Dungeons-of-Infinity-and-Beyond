#include "view/storey_moment.h"

#include <algorithm>
#include <iterator>

namespace beyond {

void StoreyMoment::update(const Here& here, const UpperStorey* storey, const Habit& habit, int passed) {
    constexpr int kAsItGoes = 1000000;
    const bool suits = habit.goes && storey && here.is_calm && (here.is_dark ? habit.in_dark : habit.in_light), is_left = where() >= 0 && where() != here.room;
    clock_.update({kAsItGoes, habit.apart, habit.more}, here.floor, here.room, suits && !is_left ? Rare::kBest : Rare::kNowhere, passed);
    if (where() < 0) return;
    enters_ = habit.enters;
    std::fill(std::begin(way_), std::end(way_), 0.0f);
    // He may have left it behind. Then it fades where it was.
    if (where() == here.room && habit.goes && storey) {
        const int times = clock_.times() - 1, age = clock_.age();
        Lamp before;
        lamp_ = {};
        if (!habit.goes(*storey, times, age, lamp_)) return clock_.end();
        if (age > 0 && habit.goes(*storey, times, age - 1, before)) {
            const float now[3] = {lamp_.x, lamp_.y, lamp_.z}, last[3] = {before.x, before.y, before.z};
            for (int i = 0; i < 3; i++) way_[i] = now[i] - last[i];
        }
    }
    shown_ = lamp_;
    shown_.colour = lamp_.colour * clock_.shown();
    shown_.halo = lamp_.halo * clock_.shown();
}

void StoreyMoment::look_back(float early) {
    if (where() < 0) return;
    shown_.x = lamp_.x - way_[0] * early;
    shown_.y = lamp_.y - way_[1] * early;
    shown_.z = lamp_.z - way_[2] * early;
}

}  // namespace beyond
