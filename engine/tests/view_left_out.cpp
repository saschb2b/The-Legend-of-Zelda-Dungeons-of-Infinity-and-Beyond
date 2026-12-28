// What of a mesh is left out when a part of it is drawn (view/left_out.h).
#include <random>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/left_out.h"

using namespace beyond;

namespace {

std::string drawn(const LeftOut& left_out, uint32_t first, uint32_t count) {
    std::string all;
    left_out.each_other(first, count, [&](uint32_t from, uint32_t many) { all += (all.empty() ? "" : " ") + std::to_string(from) + "+" + std::to_string(many); });
    return all;
}

void test_runs() {
    LeftOut left_out;
    left_out.join();
    check(drawn(left_out, 10, 30) == "10+30", "nothing is left out");
    left_out.add(50, 10);
    left_out.add(20, 5);
    left_out.add(25, 5);
    left_out.add(0, 0);
    left_out.add(52, 20);
    left_out.join();
    check(drawn(left_out, 10, 100) == "10+10 30+20 72+38", "what touches is one gap: " + drawn(left_out, 10, 100));
    check(drawn(left_out, 22, 6).empty(), "a part within a gap");
    check(drawn(left_out, 22, 10) == "30+2" && drawn(left_out, 10, 15) == "10+10", "parts that begin or end in one");
    check(drawn(left_out, 30, 20) == "30+20", "and between two");
    left_out.only_from(12);
    check(drawn(left_out, 10, 100) == "10+40 72+38", "Short gaps are drawn after all: " + drawn(left_out, 10, 100));
    left_out.clear();
    check(drawn(left_out, 10, 100) == "10+100", "and all of it at the end");
}

void test_any_order() {
    std::mt19937 dice(3);
    const auto below = [&](uint32_t most) { return static_cast<uint32_t>(dice() % most); };
    int wrong = 0;
    for (int turn = 0; turn < 300; turn++) {
        std::vector<bool> is_out(200);
        LeftOut left_out;
        for (int i = 0; i < 12; i++) {
            const uint32_t first = below(180), count = below(20);
            left_out.add(first, count);
            for (uint32_t quad = first; quad < first + count; quad++) is_out[quad] = true;
        }
        left_out.join();
        const uint32_t from = below(100), many = below(100);
        std::vector<int> times(200);
        left_out.each_other(from, many, [&](uint32_t first, uint32_t count) {
            for (uint32_t quad = first; quad < first + count; quad++) times[quad]++;
        });
        for (uint32_t quad = 0; quad < 200; quad++) wrong += times[quad] != (quad >= from && quad < from + many && !is_out[quad] ? 1 : 0);
    }
    check(wrong == 0, "every other quad is drawn once: " + std::to_string(wrong));
}

}  // namespace

int main() {
    test_runs();
    test_any_order();
    return result();
}
