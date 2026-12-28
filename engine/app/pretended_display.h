// A display that is not there, for --display: showing a picture takes until the next refresh, as in front of a real one. At the end the log says how
// evenly the pictures came.
#pragma once

#include <cstdint>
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
    // How many there were since the last call, and how far they were from an even distance
    std::string tell();

private:
    void wait();

    double rate_ = 0;
    double begun_ = -1;
    int64_t refresh_ = 0;       // the last one
    int64_t first_ = 0;
    int64_t new_at_ = -1;       // that of the last new picture,
    double moment_ = 0;         // and what it shows
    int again_ = 0, stands_ = 0;
    int64_t stood_ = 0;         // refreshes in which the game stood still
    std::vector<double> uneven_;  // seconds: how much longer or shorter each of them stayed than the game went on in the next one
};

}  // namespace beyond
