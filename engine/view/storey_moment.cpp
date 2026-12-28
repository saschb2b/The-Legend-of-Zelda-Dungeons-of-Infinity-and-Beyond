#include "view/storey_moment.h"

#include <algorithm>
#include <iterator>

namespace beyond {

void StoreyMoment::update(const Here& here, const UpperStorey* storey, const Habit& habit, int passed) {
    constexpr int kAsItGoes = 1000000;
    const bool closed = here.is_shop || here.is_lair;
    if (closed && habit.shadow) clock_.end();
    const bool suits = habit.goes && storey && here.is_calm && !closed && (here.is_dark ? habit.in_dark : habit.in_light), is_left = where() >= 0 && where() != here.room;
    // Where it has no way at all nobody has met it.
    Lamp begins;
    const bool has_way = suits && !is_left && (where() >= 0 || habit.goes(*storey, clock_.times(), 0, begins));
    const bool is_best = !habit.is_for_the_dark || here.is_dark;
    clock_.update({kAsItGoes, habit.apart, habit.more, habit.visits}, here.floor, here.room, !has_way || (!is_best && clock_.times() == 0) ? Rare::kNowhere : is_best ? Rare::kBest : Rare::kAnywhere, passed);
    if (where() < 0) return;
    enters_ = habit.enters;
    std::copy(std::begin(habit.walkers), std::end(habit.walkers), std::begin(walkers_));
    behind_ = habit.behind;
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
    early_ = early;
    if (where() < 0) return;
    shown_.x = lamp_.x - way_[0] * early;
    shown_.y = lamp_.y - way_[1] * early;
    shown_.z = lamp_.z - way_[2] * early;
}

}  // namespace beyond
