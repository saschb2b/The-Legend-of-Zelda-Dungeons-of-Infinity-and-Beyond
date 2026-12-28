// Who walks through a picture, and where. Most of the time that is one. Each of several who share it bends the grass, leaves prints of his own and frightens the
// animals. Whoever floats beside his friend as a light does none of that.
#pragma once

#include <array>
#include <cmath>

namespace beyond {

class Heroes {
public:
    static constexpr int kMost = 4;     // in one picture (world/party.h)
    struct Place {
        int hero = 0;                   // which one of them (world/party.h)
        double x = 0, y = 0;            // where he walks,
        double seen_x = 0, seen_y = 0;  // and where he is seen, which is the same but for a picture between two steps (between.h)
    };
    // The one whose picture it is comes first.
    void add(int hero, double x, double y) {
        if (count_ < kMost) places_[static_cast<size_t>(count_++)] = {hero, x, y, x, y};
    }
    bool empty() const { return count_ == 0; }
    const Place* begin() const { return places_.data(); }
    const Place* end() const { return places_.data() + count_; }
    Place* begin() { return places_.data(); }
    Place* end() { return places_.data() + count_; }
    const Place& first() const { return places_[0]; }

    // This one, or nullptr if he isn't there.
    const Place* find(int hero) const {
        for (const Place& place : *this) {
            if (place.hero == hero) return &place;
        }
        return nullptr;
    }
    // The one next to a place, or nullptr if there is nobody.
    const Place* nearest(double x, double y) const {
        const Place* found = nullptr;
        double least = 0;
        for (const Place& place : *this) {
            const double far = std::hypot(x - place.x, y - place.y);
            if (!found || far < least) found = &place, least = far;
        }
        return found;
    }
    bool is_near(double x, double y, double far) const {
        const Place* const next = nearest(x, y);
        return next && std::hypot(x - next->x, y - next->y) < far;
    }

private:
    std::array<Place, kMost> places_;
    int count_ = 0;
};

}  // namespace beyond
