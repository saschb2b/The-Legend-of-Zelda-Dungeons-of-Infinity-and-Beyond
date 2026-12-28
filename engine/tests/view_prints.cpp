// The prints that the player leaves in wet ground (view/prints.h).
#include <cmath>

#include "system_checks.h"
#include "view/prints.h"

using namespace beyond;

int main() {
    Prints prints;
    check(prints.count() == 0 && prints.at(0).deep == 0, "nobody has walked anywhere yet");
    int64_t time = 100;
    for (int i = 0; i < 40; i++) prints.follow(50, 60, time++);
    check(prints.count() == 0, "whoever stands leaves none");

    for (int i = 1; i <= 120; i++) prints.follow(50 + i * 1.5, 60, time++);
    const int walked = prints.count();
    check(walked >= 18 && walked <= 21, "a print for every stride");
    bool in_turns = true, in_line = true, older = true;
    for (int i = 0; i + 1 < walked; i++) {
        const Prints::Print one = prints.at(i), next = prints.at(i + 1);
        in_turns = in_turns && (one.y - 60) * (next.y - 60) < 0;
        in_line = in_line && one.across > 0.99 && std::fabs(one.y - 60) < 4 && one.x - next.x > 7 && one.x - next.x < 11;
        older = older && next.water >= one.water;
    }
    check(in_turns, "one foot after the other");
    check(in_line, "beside his way, and pointing along it");
    check(older && prints.at(0).water == 0 && prints.at(walked - 1).water > 0.3, "water collects in them");
    check(prints.at(0).deep == 1, "the last one is deep");

    const Prints::Print before = prints.at(3);
    for (int i = 0; i < 300; i++) prints.follow(230, 60, time++);
    check(prints.at(3).x == before.x && prints.at(3).y == before.y && prints.at(3).water == 1, "they stay where they are, and are full in the end");
    double last = 1;
    bool closes = true;
    for (int i = 0; i < Prints::kStays; i++) {
        prints.follow(230, 60, time++);
        closes = closes && prints.at(0).deep <= last && last - prints.at(0).deep < 0.02;
        last = prints.at(0).deep;
    }
    check(closes, "they close slowly");
    check(prints.count() == 0 && last == 0, "and are gone after a while");

    for (int i = 1; i <= 900; i++) prints.follow(230 + 60 * std::sin(i * 0.05), 60 + 60 * std::cos(i * 0.05), time++);
    check(prints.count() == Prints::kMost && prints.at(Prints::kMost - 1).deep < 0.2, "the oldest ones make room before they are forgotten");
    prints.follow(1000, 1000, time++);
    check(prints.count() == 0, "a jump leaves none");

    for (int i = 1; i <= 60; i++) prints.follow(1000 + i * 1.5, 1000, time++);
    const int left = prints.count();
    const Prints::Print newest = prints.at(0);
    for (int i = 0; i < 100; i++) prints.go_on(time++);
    check(left > 8 && prints.count() == left && prints.at(0).x == newest.x && prints.at(0).water > 0.4, "they stay when he is elsewhere, and water collects in them");
    prints.follow(1090, 1000, time++);
    check(prints.count() == left, "also if he comes back to that place");
    for (int i = 0; i <= Prints::kStays; i++) prints.go_on(time++);
    check(prints.count() == 0, "and without him they are gone after a while, too");
    return result();
}
