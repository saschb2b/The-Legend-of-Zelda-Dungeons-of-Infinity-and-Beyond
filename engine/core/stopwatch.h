// Adds up how long some kind of work takes, for the option --time. While it is off it costs a look at a bool.
//
//     Stopwatch watch;
//     watch.on = true;
//     { const Stopwatch::Lap lap(watch); … }      measures until the end of the block
//     const double seconds = watch.take();        everything since the last time
#pragma once

#include <chrono>
#include <utility>

namespace beyond {

class Stopwatch {
public:
    bool on = false;

    class Lap {
    public:
        explicit Lap(Stopwatch& watch) : watch_(watch.on ? &watch : nullptr) {
            if (watch_ && watch_->running_++ == 0) begin_ = now();
        }
        Lap(const Lap&) = delete;
        Lap& operator=(const Lap&) = delete;
        // Laps inside of another one of the same watch count only once.
        ~Lap() {
            if (watch_ && --watch_->running_ == 0) watch_->seconds_ += now() - begin_;
        }

    private:
        Stopwatch* watch_;
        double begin_ = 0;
    };

    double take() { return std::exchange(seconds_, 0); }

    // Seconds since some moment.
    static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

private:
    double seconds_ = 0;
    int running_ = 0;
};

}  // namespace beyond
