// Some drivers hold one lock for both contexts. After a link or a first draw the worker lets
// the window show a picture before asking the driver for the next one. Never bank old pictures.
#pragma once

#include <SDL.h>
#include <atomic>
#include <cstddef>

#include "system/clock.h"

namespace beyond {

class ShaderTurns {
public:
    ShaderTurns() = default;
    ~ShaderTurns() { if (next_) SDL_DestroySemaphore(next_); }
    ShaderTurns(const ShaderTurns&) = delete;
    ShaderTurns& operator=(const ShaderTurns&) = delete;

    bool ready() const { return next_ != nullptr; }
    bool stopped() const { return stopped_; }
    bool waiting() const { return waiting_; }
    double waited() const { return waited_; }

    // The window only ever signals. An in-flight swap, or one before the work, cannot give a turn.
    void shown() {
        if (waiting_ && waiting_.exchange(false)) SDL_SemPost(next_);
    }
    void stop() {
        stopped_ = true;
        SDL_SemPost(next_);
    }

    // The worker alone waits, including while its programs are handed over to the window.
    void wait_for_window() {
        const double before = Clock::now();
        waiting_ = true;
        SDL_SemWait(next_);
        waited_ += Clock::now() - before;
    }
    void wait_for_take() {
        while (!stopped_) SDL_SemWait(next_);
    }

    // Without parallel linking each program has to finish in its own turn. With completion
    // queries, allow up to six outstanding links, but still submit only one per picture.
    template<class Send, class Finish>
    int link(size_t count, bool parallel, Send send, Finish finish) {
        constexpr size_t kAtOnce = 6;
        int deferred = 0;
        size_t sent = 0, done = 0;
        while (done < count && !stopped_) {
            const bool first = sent == done;
            if (first) send(sent++);
            if (stopped_) break;
            if (finish(done, parallel)) ++done;
            else {
                ++deferred;
                if (!first && sent < count && sent - done < kAtOnce && !stopped_) send(sent++);
            }
            wait_for_window();
        }
        return deferred;
    }

    template<class Draw>
    void draw(Draw one) {
        bool more = true;
        while (!stopped_ && more) {
            more = one();
            wait_for_window();
        }
    }

private:
    double waited_ = 0;
    SDL_sem* next_ = SDL_CreateSemaphore(0);
    std::atomic<bool> waiting_{false};
    std::atomic<bool> stopped_{false};
};

}  // namespace beyond
