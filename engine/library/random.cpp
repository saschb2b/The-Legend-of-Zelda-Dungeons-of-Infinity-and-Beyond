// Random numbers and shuffling. All of it takes its draws from Engine::random, in the same order as GameMaker's player does:
// also when the answer is certain, because every later draw depends on it. docs/LANGUAGE.md has the rules.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Random& generator(Call& call) { return call.scripts().engine.random; }

// Another number for every start of the game, unless --seed wants a certain one.
Value randomize(Call& call) {
    const Options& options = call.engine().options;
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const uint32_t seed = options.seeded ? options.seed : static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(now).count());
    generator(call).seed(seed);
    return seed;
}
Value random_set_seed(Call& call) {
    generator(call).seed(static_cast<uint32_t>(call.int64(0)));
    return 0;
}
Value random_get_seed(Call& call) { return generator(call).seeded_with(); }

Value random(Call& call) { return generator(call).real() * call.real(0); }
Value random_range(Call& call) {
    const double a = call.real(0), b = call.real(1);
    return std::min(a, b) + generator(call).real() * std::fabs(b - a);
}

// How many whole numbers there are from `lowest` to `highest`. Without a sign, because more than int64 holds would be an error.
int64_t count_between(int64_t lowest, int64_t highest) { return static_cast<int64_t>(static_cast<uint64_t>(highest) - static_cast<uint64_t>(lowest) + 1); }
Value irandom(Call& call) {
    const int64_t most = call.int64(0);
    return most < 0 ? -generator(call).below(count_between(most, 0)) : generator(call).below(count_between(0, most));
}
Value irandom_range(Call& call) {
    const int64_t lowest = std::min(call.int64(0), call.int64(1)), highest = std::max(call.int64(0), call.int64(1));
    return lowest + generator(call).below(count_between(lowest, highest));
}

Value choose(Call& call) { return call[static_cast<int>(generator(call).draw() % static_cast<uint32_t>(call.count()))]; }

void shuffle(Random& random, std::vector<Value>& values, size_t first, int count) {
    random.shuffle(static_cast<int64_t>(first), count, [&values](int64_t a, int64_t b) { std::swap(values[static_cast<size_t>(a)], values[static_cast<size_t>(b)]); });
}

// Gives the part in another order and leaves the array alone.
Value array_shuffle(Call& call) {
    const Array* array = call.array(0);
    if (!array) return {};
    const Stretch part = call.stretch(1, array->values.size());
    Ref<Array> shuffled = call.memory().make_array();
    const auto first = array->values.begin() + static_cast<ptrdiff_t>(part.lowest());
    shuffled->values.assign(first, first + part.count);
    shuffle(generator(call), shuffled->values, 0, part.count);
    return shuffled;
}
Value array_shuffle_ext(Call& call) {
    Array* array = call.array(0);
    if (!array) return {};
    const Stretch part = call.stretch(1, array->values.size());
    shuffle(generator(call), array->values, part.lowest(), part.count);
    return {};
}

Value ds_list_shuffle(Call& call) {
    if (List* list = find_list(call, 0)) shuffle(generator(call), list->values, 0, static_cast<int>(list->values.size()));
    return {};
}
Value ds_grid_shuffle(Call& call) {
    Grid* grid = find_grid(call, 0);
    if (!grid) return {};
    const uint32_t width = static_cast<uint32_t>(grid->width), height = static_cast<uint32_t>(grid->height);
    for (size_t times = 8 * grid->cells.size(); times > 0; times--) {
        const uint32_t x = generator(call).draw() % width, other_x = generator(call).draw() % width;
        const uint32_t y = generator(call).draw() % height, other_y = generator(call).draw() % height;
        std::swap(grid->cells[y * size_t{width} + x], grid->cells[other_y * size_t{width} + other_x]);
    }
    return {};
}

const Function random_functions[] = {
    {"randomize", 0, 0, randomize},
    {"random_set_seed", 1, 1, random_set_seed},
    {"random_get_seed", 0, 0, random_get_seed},
    {"random", 1, 1, random},
    {"random_range", 2, 2, random_range},
    {"irandom", 1, 1, irandom},
    {"irandom_range", 2, 2, irandom_range},
    {"choose", 1, kAnyNumber, choose},
    {"array_shuffle", 1, 3, array_shuffle},
    {"array_shuffle_ext", 1, 3, array_shuffle_ext},
    {"ds_list_shuffle", 1, 1, ds_list_shuffle},
    {"ds_grid_shuffle", 1, 1, ds_grid_shuffle},
};

}  // namespace

void add_random_functions(Scripts& scripts) { scripts.add(random_functions); }

}  // namespace beyond
