// Keep one consumer of the mixer's orders. Only the processor that runs it can change.
#pragma once

namespace beyond::ctr {

template <typename Start>
auto start_thread(bool playback, int requested, Start start) {
    if (!playback) return start(requested);
    if (auto thread = start(2)) return thread;
    return start(0);  // the launcher may have granted only the main core
}

}  // namespace beyond::ctr
