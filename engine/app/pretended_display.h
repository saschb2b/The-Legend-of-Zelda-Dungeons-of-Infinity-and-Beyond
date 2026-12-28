// A display that is not there, for --display: showing a picture takes until the next refresh, as in front of a real one. At the end the log says how
// evenly the pictures came.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace beyond {

class PretendedDisplay {
public:
    void set_rate(double rate) { rate_ = rate; }  // refreshes a second, 0 for none
    double rate() const { return rate_; }
    // The graphics chip is through with a picture that shows this moment of the game, in steps. Waits until it can be seen.
    void show(double moment);
    void show_again();  // the last one
    // How many there were, and how far they were from an even distance: in all and in the last ten seconds
    std::string tell() const;

private:
    struct Shown {
        int64_t at = 0;  // the refresh
        bool is_new = true;
        // Seconds: how much longer or shorter the one before it stayed than the game goes on in this one. Nothing where the game waits for something
        std::optional<double> uneven;
    };

    void wait();
    std::string describe(int64_t after) const;

    double rate_ = 0;
    double begun_ = -1;
    int64_t refresh_ = 0;  // the last one
    int64_t new_at_ = -1;  // that of the last new picture,
    double moment_ = 0;    // and what it shows
    std::vector<Shown> shown_;
};

}  // namespace beyond
