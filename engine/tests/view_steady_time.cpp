// How long a picture takes once the graphics chip is awake (view/steady_time.h).
#include "system_checks.h"
#include "view/steady_time.h"

using namespace beyond;

namespace {

struct Measured {
    double seconds = 0;
    double spent = 0;  // until that was known
    size_t parts = 0;
};

// `takes` gives what a picture takes after so many seconds of work.
template <typename Takes>
Measured measure(Takes&& takes) {
    SteadyTime time;
    double spent = 0;
    while (!time.is_known() && spent < 10) {
        const double seconds = takes(spent);
        time.add(seconds);
        spent += seconds;
    }
    return {time.seconds(), spent, time.parts().size()};
}

bool is_about(double value, double wanted) { return value > 0.97 * wanted && value < 1.03 * wanted; }

void test_awake() {
    const Measured one = measure([](double) { return 0.003; });
    check(is_about(one.seconds, 0.003) && one.spent < 0.35 && one.parts == 6, "a chip that is awake is measured in a third of a second");
}

// As on the laptop of the first player: 10 ms at first, and 2.8 a moment later
void test_idle() {
    const Measured one = measure([](double spent) { return spent < 0.12 ? 0.010 : spent < 0.2 ? 0.006 : 0.0028; });
    check(is_about(one.seconds, 0.0028) && one.spent < 0.5, "one that had nothing to do gets the time to wake up");
    const Measured late = measure([](double spent) { return spent < 0.29 ? 0.010 : 0.0028; });
    check(is_about(late.seconds, 0.0028) && late.spent < 0.5, "also if it does not notice for a while");
    const Measured slow = measure([](double spent) { return 0.010 / (1 + 3 * spent); });
    check(slow.spent < 1, "but not for ever");
}

void test_disturbed() {
    int picture = 0;
    const Measured some = measure([&](double) { return ++picture % 5 == 0 ? 0.020 : 0.004; });
    check(is_about(some.seconds, 0.004), "single pictures that something else holds up do not count");
    const Measured late = measure([](double spent) { return spent < 0.1 ? 0.004 : 0.008; });
    check(is_about(late.seconds, 0.004), "and what it could do once it can do");
}

void test_slow() {
    const Measured one = measure([](double) { return 0.060; });
    check(is_about(one.seconds, 0.060) && one.spent < 0.4, "where every picture takes long a few are enough");
    const Measured very = measure([](double) { return 2.0; });
    check(is_about(very.seconds, 2.0) && very.parts == 1, "and one, if it takes seconds");
}

}  // namespace

int main() {
    test_awake();
    test_idle();
    test_disturbed();
    test_slow();
    return result();
}
