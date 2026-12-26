// How long somebody waits for a slow server, with a clock that this test turns.
#include "system/patience.h"

#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr double kTurn = 0.1;  // seconds between two pictures of a slow device

// The seconds until it is over for a server that sends so many bytes a second, after `first` at once. It waits an hour at most.
double lasts(double speed, uint64_t first = 0) {
    constexpr double kHour = 3600, kBegin = 1000;
    Patience patience;
    patience.begin(kBegin);
    double waited = 0, owed = static_cast<double>(first);
    while (waited < kHour) {
        const uint64_t count = static_cast<uint64_t>(owed);
        owed += speed * kTurn - static_cast<double>(count);
        waited += kTurn;
        if (!patience.lasts(count, kBegin + waited)) break;
    }
    return waited;
}

void check_time(double got, double least, double most, const char* what) {
    check(got >= least && got <= most, std::string(what) + ": it waited for " + std::to_string(got) + " s");
}

void check_servers() {
    check_time(lasts(0), 49.9, 50.3, "a server that says nothing");
    check_time(lasts(2), 49.9, 50.3, "two bytes a second");
    check_time(lasts(0, 4096), 29.9, 30.4, "a good beginning and then nothing");
    check_time(lasts(0, 4095), 49.9, 50.3, "a byte less than that");
    check_time(lasts(100), 70, 81, "a hundred bytes a second");  // the first 4096 are there after 41 seconds
    check_time(lasts(140), 3600, 3601, "just enough");
    check_time(lasts(1e6), 3600, 3601, "a good server");
}

void check_clock() {
    Patience patience;
    patience.begin(0);
    check(patience.lasts(0, 5000) && patience.lasts(0, 9000), "the device has slept twice");
    for (int second = 1; second < 48; second++) check(patience.lasts(0, 9000 + second), "it has waited for less than 50 seconds");
    check(patience.lasts(0, 20), "somebody has set the clock back");
    check(!patience.lasts(0, 21), "and it goes on from there");
    patience.begin(21);
    check(patience.lasts(0, 22), "it begins anew with the next address");
}

}  // namespace

int main() {
    check_servers();
    check_clock();
    return result();
}
