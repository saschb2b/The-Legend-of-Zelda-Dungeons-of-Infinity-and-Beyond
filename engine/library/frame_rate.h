// The frame rate that a player can have in the corner of the picture: how many pictures came to the display in the last second, and how evenly
// (NovaPace.gml).
//
// Only what the game has drawn anew counts. A display that is faster than the game shows the same picture several times.
#pragma once

#include <array>
#include <cstddef>

namespace beyond {

class FrameRate {
public:
    // One has come to the display now, by any clock that counts seconds. It is late if it comes more than so many seconds after the one before.
    void shown(double now, double late_after);
    // The game stood still, because nobody could see it. With the next picture everything begins anew.
    void interrupt();

    // Both change only twice a second, so that somebody can read them.
    // Pictures in the last second, or -1 as long as nobody knows. Where that second begins between two of them, a part of the first one counts,
    // so an even game has one number and not two that take turns.
    int speed() const { return speed_; }
    // The longest time from one picture to the next that ended in that second, in seconds.
    double longest() const { return longest_; }

    // The last two seconds as a line with a place for each step of the game. A picture has as many of them as it took steps, and its stroke
    // stands in the last one.
    // Several pictures that come within a step share one, which stands for the longest of them.
    static constexpr int kPlaces = 120;
    struct Stroke {
        int place = 0;       // 0 is the oldest
        double seconds = 0;  // since the picture before
        bool is_late = false;
    };
    using Strokes = std::array<Stroke, kPlaces>;
    // From the newest one on. Gives how many there are.
    int strokes(Strokes& to) const;

private:
    struct Picture {
        double seconds = 0;
        bool is_late = false;
    };
    static constexpr int kKept = 1000;  // pictures: two seconds of a display with 500 Hz
    const Picture& before(int count) const { return pictures_[static_cast<size_t>((newest_ + kKept - count) % kKept)]; }
    void count();

    std::array<Picture, kKept> pictures_;    // the last ones, in a ring
    int newest_ = 0, known_ = 0;
    double last_ = -1;                       // when the newest one came,
    double counted_ = 0;                     // and when they were counted
    int speed_ = -1;
    double longest_ = 0;
};

}  // namespace beyond
