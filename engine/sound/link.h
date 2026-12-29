// The page and the audio worklet have separate memories. Both run our C++ code. A step crosses as one
// message with numbers in place of pointers. A file goes with its first start and stays at the receiver.
#pragma once

#include <array>
#include <vector>

#include "core/bytes.h"
#include "sound/orders.h"

namespace beyond {

class Mixer;

class SoundLink {
public:
    // On the page. A test can instead take a copy of the orders and let the local mixer play them too.
    Bytes take(Mixer& mixer, bool copy = false);
    void return_to_device(Mixer& mixer);  // the worklet stopped, continue through SDL
    using Reports = std::array<uint32_t, 1 + 3 * kVoices>;
    static void receive(Mixer& mixer, const Reports& reports);

    // In the worklet. Only a message needs memory, never a request for samples.
    void give(Mixer& mixer, Bytes message);
    static void report(const Mixer& mixer, Reports& reports);

private:
    struct State {
        int asleep = 0, delay = 0;
        float gain = 0;
    } last_;
    struct Sent {
        bool file = false, echoes = false;
    };
    void put(Mixer& mixer, const SoundOrder& order);
    std::vector<uint8_t> message_;
    std::vector<Sent> sent_;
    struct Start {
        bool loops = false, paused = false;
        float side = 0;
    };
    Start starts_[kVoices];  // what the game's Booking does not need, for a lost device
    struct Stored {
        bool known = false;
        std::vector<uint8_t> bytes;
    };
    std::vector<Stored> files_;
};

}  // namespace beyond
