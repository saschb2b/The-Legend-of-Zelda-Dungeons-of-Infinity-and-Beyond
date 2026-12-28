#include "view/pumpkin_form.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
using Hole = PumpkinForm::Hole;
using Box = PaintBox;

double square(double number) { return number * number; }

Hole mirror(const Hole& hole) {
    Hole other;
    for (auto cut = hole.rbegin(); cut != hole.rend(); ++cut) other.push_back({-cut->at, cut->top, cut->foot});
    return other;
}
Hole round_hole(double x, double y, double wide, double high, int parts) {
    Hole hole;
    for (int i = 0; i <= parts; i++) {
        const double angle = kPi * (1 - static_cast<double>(i) / parts), up = std::sin(angle) * high;
        hole.push_back({x + std::cos(angle) * wide, y + up, y - up});
    }
    return hole;
}

}  // namespace

const PumpkinForm& PumpkinForm::of(int which) {
    static constexpr PumpkinForm kForms[kKinds] = {
        {6.15, 4.9, 8, Box::kPumpkin, Box::kDeepPumpkin, 1.0, 0.7},
        {5.55, 5.5, 7, Box::kDeepPumpkin, Box::kPumpkinShade, 1.12, -0.6},
        {6.45, 4.35, 9, Box::kPalePumpkin, Box::kPumpkin, 1.0, -0.9},
        {5.95, 4.75, 8, Box::kPumpkin, Box::kPumpkinShade, 0.90, 0.3},
    };
    return kForms[which % kKinds];
}

double PumpkinForm::turned_of(int which) {
    constexpr double kTurned[kKinds] = {0.10, -0.16, 0.05, -0.08};
    return kTurned[which % kKinds];
}

Vector PumpkinForm::on(double around, double up, double over, double turned) const {
    const double rib = std::fabs(std::cos((around - kPi / 2 - turned) * ribs / 2)), shoulder = std::pow(std::max(std::cos(up), 0.0), 0.82);
    const double far = wide * shoulder * (1 - 0.11 * (1 - rib) * (1 - rib)) + over * std::cos(up);
    // Where its stalk is, and below it, it goes in.
    const double hollow = 0.30 * std::exp(-square(far / (0.34 * wide))), up_there = high * std::sin(up) * (1 - hollow) + over * std::sin(up);
    return {std::cos(around) * far, std::sin(around) * far * 0.96, middle() + up_there};
}

std::vector<double> PumpkinForm::rows_of(bool fine) {
    return fine ? std::vector<double>{0.455, 0.31, 0.16, 0, -0.15, -0.285, kLowest} : std::vector<double>{0.455, 0.24, 0, -0.285, kLowest};
}

std::vector<Hole> PumpkinForm::face_of(int which, bool fine) {
    std::vector<Hole> face;
    const auto both = [&](const Hole& hole) { face.push_back(hole), face.push_back(mirror(hole)); };
    switch (which % kKinds) {
        case 0:
            // Three corners each, and a wide grin with two teeth
            both({{-3.5, 0.55, 0.45}, {-2.3, 2.75, 0.35}, {-1.05, 0.55, 0.45}});
            face.push_back({{-0.62, -0.55, -0.65}, {0, 0.45, -0.70}, {0.62, -0.55, -0.65}});
            face.push_back({{-4.2, -0.35, -0.50}, {-3.2, -1.15, -2.10}, {-2.05, -1.55, -2.75}, {-2.0, -2.20, -2.78}, {-1.0, -2.40, -3.08}, {-0.95, -1.72, -3.08}, {0.55, -1.75, -3.10}, {0.6, -1.75, -2.45},
                            {1.6, -1.65, -2.32}, {1.65, -1.62, -2.90}, {3.2, -1.15, -2.10}, {4.2, -0.35, -0.50}});
            break;
        case 1:
            // One that is up to something: its eyes come down to the middle, and its mouth goes up and down
            both({{-3.7, 2.7, 2.45}, {-2.9, 2.15, 0.85}, {-1.9, 1.45, 0.45}, {-0.85, 0.65, 0.35}});
            face.push_back({{-4.1, -0.25, -0.40}, {-3.2, -1.75, -2.35}, {-2.3, -1.05, -2.0}, {-1.4, -2.05, -2.95}, {-0.45, -1.30, -2.4}, {0.45, -2.1, -3.1}, {1.4, -1.25, -2.3}, {2.3, -1.85, -2.75}, {3.2, -0.85, -1.65},
                            {4.1, -0.25, -0.40}});
            break;
        case 2:
            // One that is surprised
            both(round_hole(-2.3, 1.45, 1.0, 1.1, fine ? 5 : 3));
            face.push_back({{-0.5, -0.10, -0.20}, {0, 0.50, -0.25}, {0.5, -0.10, -0.20}});
            face.push_back(round_hole(0, -1.55, 1.35, 0.95, fine ? 6 : 4));
            break;
        default:
            // And one that has just woken up, with a tooth
            both({{-3.6, 2.05, 1.85}, {-3.05, 2.15, 0.75}, {-2.2, 2.10, 0.25}, {-1.35, 1.95, 0.65}, {-0.8, 1.80, 1.60}});
            face.push_back({{-0.62, -0.72, -0.82}, {0, 0.02, -0.86}, {0.62, -0.72, -0.82}});
            face.push_back({{-3.7, -1.35, -1.55}, {-2.6, -1.60, -2.35}, {-0.55, -1.75, -2.70}, {-0.5, -1.75, -2.10}, {0.6, -1.75, -2.10}, {0.65, -1.75, -2.70}, {2.6, -1.60, -2.35}, {3.7, -1.35, -1.55}});
            break;
    }
    return face;
}

}  // namespace beyond
