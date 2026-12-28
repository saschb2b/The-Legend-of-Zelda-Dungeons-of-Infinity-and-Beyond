// How fast the game shows its pictures, and where it is slow: for Options > About and log.txt.
//
// While the scripts draw a picture they say which place it shows (beyond_place). One that shows no place is a page, and the time of pages
// does not count. The program says when each picture has come to the display, and what it did until then.
#pragma once

#include <deque>
#include <optional>
#include <string>

#include "library/time_spent.h"

namespace beyond {

class Pace {
public:
    static constexpr int kStretch = 10;  // so many seconds together give the speed

    class Place {
    public:
        Place(const std::string& its_name, bool is_played) : name(its_name), played(is_played) {}

        const std::string name;  // "Floor 3, Castle Prison"
        const bool played;       // the title is a place, too, but nobody plays there
        double seconds = 0;      // that it was seen
        double begin = 0;        // seconds until its first picture came. A floor is made in that time. 0 if there was no picture before
        double slowest = 0;      // the longest time from one picture to the next, in seconds
        std::string why_begin, why_slowest;  // what the program did then (TimeSpent::text)
        bool is_limited = false;  // For some of that time the player wanted fewer pictures than the game has steps. So it says nothing about the device.

        // Pictures a second in the last stretch, or in less if there is no more, and the longest time between two of them.
        double speed() const;
        double slowest_now() const;
        // Pictures a second in the slowest stretch, and in all the time.
        double lowest() const { return lowest_ > 0 ? lowest_ : speed(); }
        double average() const { return seconds > 0 ? pictures_ / seconds : 0; }

        void add(double passed, const TimeSpent& spent);

    private:
        struct Second {
            int pictures = 0;
            double time = 0, slowest = 0;
        };
        Second last_[kStretch];
        int pictures_ = 0;
        int at_ = 0, whole_ = 0;  // the second that goes on, and how many are over
        double lowest_ = 0;       // 0 before the first whole stretch
    };

    // While a picture is drawn: this is what it shows.
    void show(const std::string& name, bool played);
    // That picture is on the display now, by any clock that counts seconds, and that was done since the last one.
    void shown(double now, const TimeSpent& spent = {});
    // The game stood still, because nobody could see it.
    void interrupt() { last_ = -1; }
    // From now on, or no more: is_limited is true for whatever is shown.
    void limit(bool on) { is_limited_ = on; }

    // All of them, in the order in which they were seen first.
    const std::deque<Place>& places() const { return places_; }
    // Where the game was played last, or the title as long as it was not played at all. nullptr if nothing was seen yet.
    const Place* latest() const { return latest_; }
    // What the player has left and has come to since the last call, or nullptr.
    const Place* take_left();
    const Place* take_come();
    // How long the game has been played, in seconds.
    double played() const;
    // Whether the last picture was a page.
    bool shows_page() const { return !before_; }

    // The same for the statistics, whose places are smaller and have other names: how it went since the last take_stay().
    const Place& stay() const { return *stay_; }
    Place take_stay();

private:
    std::deque<Place> places_;       // which never moves them
    Place* drawn_ = nullptr;         // on the picture that is being drawn,
    Place* before_ = nullptr;        // and on the one before. nullptr for a page
    const Place* here_ = nullptr;    // on the last one that was no page
    const Place* latest_ = nullptr;
    const Place* left_ = nullptr;
    const Place* come_ = nullptr;
    double last_ = -1;               // when a picture came last
    bool is_limited_ = false;
    std::optional<Place> stay_ = Place("", true);
    bool stay_begins_ = true;        // it has no picture yet
};

}  // namespace beyond
