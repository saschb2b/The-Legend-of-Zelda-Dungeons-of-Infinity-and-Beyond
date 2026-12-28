#include "view/sheet_way.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void SheetWay::go_to(float next, Slack around) {
    const float before = step;
    step = next - now;
    speed = before * step > 0 ? (before + step) / 2 : step;
    now = next;
    slack = around;
}

bool SheetWay::jumps() const {
    constexpr float kJump = 48;
    return std::fabs(step) > kJump;
}

float SheetWay::begin(float back) const {
    if (step == 0 || jumps()) return now;
    return now + (step > 0 ? slack.after - back : back - slack.before);
}

float SheetWay::lasts(float begins) const {
    constexpr float kForEver = 1000, kUneven = 1;  // so far off is a place in the mean
    if (step == 0) return kForEver;
    return ((step > 0 ? begins - now + slack.before : now + slack.after - begins) + kUneven) / std::fabs(speed);
}

// The first has to be painted before it ends, the second one, too, and so on. One picture is to spare, because the camera may get faster.
int sheets_due(float* ends, int count) {
    std::sort(ends, ends + count);
    int due = 0;
    for (int i = 0; i < count; i++) {
        const int pictures = std::max(static_cast<int>(ends[i]), 0) + 1, sheets = i + 1;  // from this one on
        if (pictures <= sheets) due = std::max(due, (sheets + pictures - 1) / pictures);
    }
    return due;
}

int parts_due(int left, float lasts, bool is_busy) {
    const int pictures = static_cast<int>(std::min(lasts, static_cast<float>(left))) + 2;  // from this one on
    return std::max(pictures > left ? 0 : (left + pictures - 1) / pictures, is_busy ? 0 : 1);
}

}  // namespace beyond
