// When a page is held up by what works beside it, and when it is only slow by itself.
#include <string>
#include <vector>

#include "app/page_pace.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

// So many pictures pass until one says that the page is held up, 0 if none does. `usual` are those before anything worked beside it.
int held_up_after(const std::vector<double>& usual, const std::vector<double>& beside, int times) {
    PagePace pace;
    for (const double seconds : usual) pace.see_usual(seconds);
    int count = 0;
    for (int i = 0; i < times; i++) {
        for (const double seconds : beside) {
            count++;
            if (pace.is_held_up(seconds)) return count;
        }
    }
    return 0;
}

void check_quick_page() {
    const std::vector<double> usual(30, 0.016);
    check_same(held_up_after(usual, {0.017}, 200), 0, "a page that goes on as before");
    check_same(held_up_after(usual, {0.045}, 200), 0, "a page with 22 pictures a second, which are enough for it");
    check_same(held_up_after(usual, {0.120, 0.016}, 200), 0, "every second picture is late");
    check_same(held_up_after(usual, {0.080}, 200), 4, "each picture is late");
    check_same(held_up_after(usual, {0.300, 0.300, 0.016}, 200), 8, "two of three are late");
}

void check_slow_page() {
    const std::vector<double> usual{0.700, 0.300, 0.005, 0.095, 0.085, 0.400, 0.085, 0.090};
    check_same(held_up_after(usual, {0.090, 0.130, 0.110}, 200), 0, "a page that is slow by itself, and hardly slower now");
    check_same(held_up_after(usual, {0.600}, 200), 4, "one that is slow by itself, and now stands still");
}

void check_known() {
    PagePace pace;
    int needed = 0;
    for (; !pace.is_known(); needed++) pace.see_usual(needed < 3 ? 2.0 : 0.016);
    check_same(needed, 8, "so many pictures say how it goes on by itself");
    int found = 0;
    for (int i = 0; i < 12; i++) found += pace.is_held_up(0.1);
    check_same(found, 3, "after each time it begins anew, and the first pictures do not count");
}

}  // namespace

int main() {
    check_quick_page();
    check_slow_page();
    check_known();
    return result();
}
