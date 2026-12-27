// How long a picture takes once the graphics chip is awake (view/steady_time.h).
#include <vector>

#include "system_checks.h"
#include "view/steady_time.h"

using namespace beyond;

namespace {

struct Measured {
    double seconds = 0;
    double spent = 0;  // until that was known
    size_t parts = 0;
    int pictures = 0;
};

// `takes` gives what a picture takes after so many seconds of work.
template <typename Takes>
Measured measure(Takes&& takes) {
    SteadyTime time;
    double spent = 0;
    int pictures = 0;
    for (; !time.is_known() && spent < 10; pictures++) {
        const double seconds = takes(spent);
        time.add(seconds);
        spent += seconds;
    }
    return {time.seconds(), spent, time.parts().size(), pictures};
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
    check(is_about(very.seconds, 2.0) && very.pictures == 2, "and two, if one takes seconds");
}

// While the first picture is drawn a driver may still have work with its shaders, and something else may come between. The first row is from a PC with Windows.
void test_held_up() {
    const std::vector<std::vector<double>> rows = {{0.1757}, {0.1757, 0.1757}, {0.5, 0.5}, {3.0}};
    for (const std::vector<double>& row : rows) {
        size_t next = 0;
        const Measured one = measure([&](double) { return next < row.size() ? row[next++] : 0.0022; });
        check(is_about(one.seconds, 0.0022), std::to_string(row.size()) + " of " + std::to_string(row[0] * 1000) + " ms at first decide alone");
        check(one.parts >= 4, "after that it is measured as ever");
    }
}

// A phone's chip begins late with what it is given, and says late that it is through.
void test_waits() {
    constexpr double kPicture = 0.0008, kWait = 0.0020;
    check(is_about(without_waits(kWait + kPicture, kWait + 3 * kPicture, 3), kPicture), "a wait that comes once does not count");
    check(is_about(without_waits(0.005, 0.015, 3), 0.005), "without one nothing changes");
    check(is_about(without_waits(0.005, 0.030, 3), 0.005) && is_about(without_waits(0.006, 0.0042, 3), 0.0007), "and nonsense stays within what can be");
    for (const double wait : {0.0, 0.003, 0.010, 0.016}) {
        for (const double picture : {0.0005, 0.004, 0.009, 0.012, 0.030, 0.300}) {
            int drawn = 0;
            const double seconds = time_without_waits(picture + wait, 0.010, [&](int count) { return drawn += count, count * picture + wait; });
            const std::string name = std::to_string(picture * 1000) + " ms and a wait of " + std::to_string(wait * 1000) + ": ";
            check(seconds >= picture - 1e-6 && (seconds <= 0.010) == (picture <= 0.010), name + "that says " + std::to_string(seconds * 1000));
            check(drawn * picture < 0.13, name + std::to_string(drawn) + " more were drawn for that");
        }
    }
    std::vector<double> times{0.009, 0.003, 0.050, 0.004, 0.003};
    check(typical(times) == 0.003, "one of the faster times counts");
    SteadyTime sizes;
    for (int i = 0; !sizes.is_known() && i < 1000; i++) sizes.add(0.0001, 0.005);
    check(is_about(sizes.seconds(), 0.0001) && sizes.parts().size() == 6, "pictures of other sizes are compared by what one pixel took");
}

}  // namespace

int main() {
    test_awake();
    test_idle();
    test_disturbed();
    test_slow();
    test_held_up();
    test_waits();
    return result();
}
