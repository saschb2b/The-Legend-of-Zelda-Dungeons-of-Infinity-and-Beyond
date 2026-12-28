// The generator behind GML's random functions. A seed gives the same numbers as in GameMaker's player.
#pragma once

#include <array>
#include <cstdint>

namespace beyond {

class Random {
public:
    explicit Random(uint32_t seed_value = 0) { seed(seed_value); }

    // Starts the numbers that belong to a seed over again, and what they were started with.
    void seed(uint32_t value);
    uint32_t seeded_with() const { return seed_; }

    // Where it is in its numbers. Put back, it gives the same ones from there on.
    using State = std::array<uint32_t, 17>;
    State state() const;
    void put_back(const State& state);

    // The next 32 random bits. All other functions are made of these draws.
    uint32_t draw();

    // One draw as a number from 0 up to 1, which it never reaches.
    double real() { return draw() * 0x1p-32; }

    // Two draws as a whole number from 0 up to count - 1. `irandom(n)` is below(n + 1).
    // They are also taken when `count` is 0 or less and the answer is always 0.
    int64_t below(int64_t count);

    // Mixes `count` things of a list from the place `first` on, by calling swap(place, other_place) again and again.
    // The two places can be the same.
    template <typename Swap>
    void shuffle(int64_t first, int64_t count, Swap&& swap) {
        for (int64_t times = 8 * count; times > 0; times--) {
            const int64_t one = first + draw() % count;
            const int64_t other = first + draw() % count;
            swap(one, other);
        }
    }

private:
    uint32_t state_[16];
    uint32_t index_ = 0;
    uint32_t seed_ = 0;
};

}  // namespace beyond
