#include "core/random.h"

#include <algorithm>
#include <iterator>

namespace beyond {

// The generator is WELL512a by Panneton, L'Ecuyer and Matsumoto, with GameMaker's own way to fill it from a seed.

void Random::seed(uint32_t value) {
    seed_ = value;
    index_ = 0;
    for (uint32_t& word : state_) {
        value = (value * 214013u + 2531011u) >> 16;
        word = value;
    }
}

Random::State Random::state() const {
    State state;
    std::copy(std::begin(state_), std::end(state_), state.begin());
    state.back() = index_;
    return state;
}

void Random::put_back(const State& state) {
    std::copy(state.begin(), state.end() - 1, std::begin(state_));
    index_ = state.back() & 15;
}

uint32_t Random::draw() {
    uint32_t a = state_[index_];
    uint32_t c = state_[(index_ + 13) & 15];
    const uint32_t b = a ^ c ^ (a << 16) ^ (c << 15);
    c = state_[(index_ + 9) & 15];
    c ^= c >> 11;
    a = state_[index_] = b ^ c;
    const uint32_t d = a ^ ((a << 5) & 0xDA442D24u);
    index_ = (index_ + 15) & 15;
    a = state_[index_];
    state_[index_] = a ^ b ^ d ^ (a << 2) ^ (b << 18) ^ (c << 28);
    return state_[index_];
}

int64_t Random::below(int64_t count) {
    const uint64_t low = draw();
    const uint64_t high = draw() & 0x7FFFFFFFu;
    if (count <= 0) return 0;
    return static_cast<int64_t>((high << 32 | low) % static_cast<uint64_t>(count));
}

}  // namespace beyond
