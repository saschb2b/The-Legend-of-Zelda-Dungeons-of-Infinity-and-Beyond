// GameMaker's random number generator (WELL512 with GameMaker's seeding), so seeded sequences
// match GameMaker's native players and are identical on every platform the runner is built for.
// Fitted to sequences recorded from GameMaker's own Android player (see BEYOND.md).
#pragma once

#include <cstdint>
#include <utility>

namespace gm {

class GMRandom {
public:
    explicit GMRandom(uint32_t s = 0) { seed(s); }

    void seed(uint32_t s) {
        seed_ = s;
        for (uint32_t& word : state_) word = s = (s * 214013u + 2531011u) >> 16;
        index_ = 0;
    }
    uint32_t currentSeed() const { return seed_; }

    uint32_t bits() {
        uint32_t a = state_[index_];
        uint32_t c = state_[(index_ + 13) & 15];
        uint32_t b = a ^ c ^ (a << 16) ^ (c << 15);
        c = state_[(index_ + 9) & 15];
        c ^= c >> 11;
        a = state_[index_] = b ^ c;
        uint32_t d = a ^ ((a << 5) & 0xDA442D24u);
        index_ = (index_ + 15) & 15;
        a = state_[index_];
        return state_[index_] = a ^ b ^ d ^ (a << 2) ^ (b << 18) ^ (c << 28);
    }
    // A value from 0 up to but not including 1.
    double next() { return bits() / 4294967296.0; }
    // A whole number from 0 up to but not including n. Takes two draws.
    int64_t below(int64_t n) {
        uint64_t low = bits();
        uint64_t both = low | static_cast<uint64_t>(bits()) << 32;
        return static_cast<int64_t>(both & 0x7fffffffffffffffu) % n;
    }
    // GameMaker shuffles by swapping eight random pairs for every element.
    template <class Item>
    void shuffle(Item* items, size_t count) {
        for (size_t i = 0; i < count * 8; i++) {
            size_t a = bits() % count;
            size_t b = bits() % count;
            if (a != b) std::swap(items[a], items[b]);
        }
    }

private:
    uint32_t state_[16];
    int index_ = 0;
    uint32_t seed_ = 0;
};

}  // namespace gm
