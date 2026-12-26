#include "view/models_backs.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/models_parts.h"
#include "view/sculpted.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kPi = 3.14159265358979323846;

// How wide a back is to both sides at a row of the drawing, and how deep in its middle
struct Girth {
    double y, wide, deep;
};

// A back that is round from one side to the other, and goes in soft lines from one girth to the next. What else its height gets, comes from `More`.
template <typename More>
class Back {
public:
    // `flat` says how much of it is flat: 2 is an oval, and with more its sides get steep.
    Back(const Modeller& on, std::vector<Girth> girths, double flat, More more) : to_(other_side(on).laid({16, 0, 0}, {0, 1, 0}, {0, 0, 1})), girths_(std::move(girths)), flat_(flat), more_(more) {}

    void body(const Paint& paint) {
        to_.surface(columns(), rows(), paint, [&](double across, double below) { return place(static_cast<int>(std::lround(across * columns())), static_cast<int>(std::lround(below * rows()))); });
    }
    // How high its faces are there. What lies on it has to lie on them, and not on the shape that they are cut from.
    double high(double x, double y) const {
        const double down = std::clamp((y - girths_.front().y) / tall() * rows(), 0.0, rows() - 0.001);
        const int row = static_cast<int>(down);
        const double part = down - row;
        const auto line = [&](int column) {
            const Vector above = place(column, row), below = place(column, row + 1);
            return above + (below - above) * part;
        };
        Vector left = line(0);
        for (int column = 1; column <= columns(); column++) {
            const Vector right = line(column);
            if (x <= right.x || column == columns()) return left.z + (right.z - left.z) * std::clamp((x - left.x) / std::max(right.x - left.x, 0.01), 0.0, 1.0);
            left = right;
        }
        return left.z;
    }
    Modeller& to() { return to_; }

private:
    int columns() const { return to_.is_fine() ? 24 : 12; }
    int rows() const { return to_.is_fine() ? 22 : 10; }
    double tall() const { return girths_.back().y - girths_.front().y; }
    Vector place(int column, int row) const {
        // Closer to each other where it bends
        const double side = -std::cos(column * kPi / columns()), y = girths_.front().y + tall() * row / rows();
        const Girth here = at(y);
        return {side * here.wide, y, here.deep * std::sqrt(std::max(1 - std::pow(std::fabs(side), flat_), 0.0)) - 1 + more_(side * here.wide, y)};
    }
    Girth at(double y) const {
        size_t i = 1;
        while (i + 1 < girths_.size() && girths_[i].y < y) i++;
        const Girth &from = girths_[i - 1], &until = girths_[i];
        const double part = std::clamp((y - from.y) / (until.y - from.y), 0.0, 1.0), soft = part * part * (3 - 2 * part);
        return {y, from.wide + (until.wide - from.wide) * soft, from.deep + (until.deep - from.deep) * soft};
    }

    Modeller to_;
    std::vector<Girth> girths_;
    double flat_;
    More more_;
};
template <typename More>
Back<More> back_of(const Modeller& on, std::vector<Girth> girths, double flat, More more) { return Back<More>(on, std::move(girths), flat, more); }

// What lies on it follows it.
template <typename More>
auto on_it(Back<More>& back) {
    constexpr double kOver = 0.16;  // It is as straight as a face of the back is, but not where that has its edges.
    return Sculpted(back.to(), [&back](double x, double y) { return back.high(x, y) + kOver; });
}

Strokes six_sided(const Dot& middle, double wide, double tall) {
    constexpr Dot kCorners[] = {{-1, 0}, {-0.55, -1}, {0.55, -1}, {1, 0}, {0.55, 1}, {-0.55, 1}};
    constexpr int kPieces = 3;  // of each side, so that it can bend
    Strokes around;
    for (int i = 0; i <= 6 * kPieces; i++) {
        const Dot &from = kCorners[i / kPieces % 6], &until = kCorners[(i / kPieces + 1) % 6];
        const double part = static_cast<double>(i % kPieces) / kPieces;
        around.push_back({middle.x + (from.x + (until.x - from.x) * part) * wide, middle.y + (from.y + (until.y - from.y) * part) * tall, 0});
    }
    return around;
}

double plain(double, double) { return 0; }

}  // namespace

void add_beast_back(const Modeller& on, const BackTones& tones) {
    struct Scute {
        double x, y, wide, tall;
    };
    // Five down its middle and beside them, the other half as they are, as on its front
    constexpr Scute kScutes[] = {{0, 4.4, 4.6, 3}, {0, 12.2, 5.2, 3.9}, {0, 21, 5, 4}, {-8.4, 8, 3.2, 3.9}, {-8.8, 16.9, 3.2, 4.1}, {-8.2, 25.2, 3.4, 3.2}};
    auto back = back_of(on, {{0, 8.4, 0.6}, {1.4, 10.4, 5}, {5, 11.8, 9}, {14, 12.4, 11.4}, {24, 12.8, 10.6}, {29.6, 13, 8.4}}, 3, [&](double x, double y) {
        double out = 0;
        for (const Scute& scute : kScutes) {
            const double far = std::max(std::fabs((scute.x < 0 ? -std::fabs(x) : x) - scute.x) / scute.wide, std::fabs(y - scute.y) / scute.tall);
            if (far < 1.25) out = std::max(out, 1.1 * (far < 0.9 ? 1 : (1.25 - far) / 0.35));
        }
        return out;
    });
    back.body(tones.dark);
    auto shell = on_it(back);
    for (const Scute& scute : kScutes) {
        for (const double side : {-1.0, 1.0}) {
            if (scute.x == 0 && side > 0) continue;
            const Dot middle{scute.x * -side, scute.y};
            shell.inside(six_sided(middle, scute.wide, scute.tall), middle, tones.light, 0.1);
            shell.inside(six_sided(middle, scute.wide * 0.72, scute.tall * 0.7), middle, tones.main, 0.22);
        }
    }
}

void add_skull_slab_back(const Modeller& on, const BackTones& tones) {
    constexpr double kDeep = 11;
    Modeller behind = other_side(on);
    behind.plate(softened({{1.4, 30.6}, {1.4, 3}, {7, 1.2}, {25, 1.2}, {30.6, 3}, {30.6, 30.6}}), {16, 16}, -0.4, kDeep, 1.6, tones.dark);
    for (int i = 0; i < 5; i++) {
        const double y = 6.4 + i * 4.6, wide = 11.6 - std::fabs(i - 1.2) * 1.5;
        for (const double side : {-1.0, 1.0}) {
            behind.rod({{{16 + side * 1.4, y, kDeep + 0.2}, 0.7}, {{16 + side * wide * 0.6, y - 0.8, kDeep + 1}, 0.95}, {{16 + side * wide, y + 2.4, kDeep + 0.4}, 0.7}, {{16 + side * wide * 0.92, y + 4.4, kDeep - 0.2}, 0.4}}, i % 2 ? tones.main : tones.light);
        }
    }
    for (int i = 0; i < 9; i++) {
        const double y = 3.8 + i * 2.9;
        behind.plate(softened({{14.2, y - 0.6}, {15, y - 1.2}, {17, y - 1.2}, {17.8, y - 0.6}, {17.2, y + 1.1}, {14.8, y + 1.1}}), {16, y}, kDeep - 0.2, kDeep + 1.8, 0.7, tones.light);
    }
}

void add_ram_back(const Modeller& on, const BackTones& tones) {
    // Its fleece lies in rows of locks, each over the next.
    constexpr double kRow = 4.4, kLock = 6;
    const auto lock = [](double x, double y) {
        const double row = std::floor(y / kRow), across = x / kLock + (std::fmod(row, 2) != 0 ? 0.5 : 0), from = (across - std::floor(across)) * 2 - 1, down = y / kRow - row;
        return 1.5 * std::sqrt(std::max(1 - from * from, 0.0)) * down;
    };
    auto back = back_of(on, {{0.8, 9, 0.6}, {2.6, 12, 4.6}, {8, 13.6, 8.6}, {18, 14.6, 10}, {27, 14.4, 9}, {31.4, 13.8, 7.4}}, 2.8, lock);
    back.body(tones.main);
    auto fleece = on_it(back);
    for (int row = 0; row < 7; row++) {
        for (int i = -3; i <= 3; i++) {
            const double x = (i + (row % 2 ? 0 : 0.5)) * kLock, y = (row + 1) * kRow;
            if (std::fabs(x) > 11.6 || y > 30.6) continue;
            fleece.line({{x - 2.6, y - 2.2, 0.2}, {x - 1.6, y - 0.6, 0.5}, {x, y - 0.1, 0.6}, {x + 1.6, y - 0.6, 0.5}, {x + 2.6, y - 2.2, 0.2}}, tones.light);
            fleece.line({{x - 1.2, y - 2.6, 0.15}, {x, y - 1.6, 0.35}, {x + 1.2, y - 2.6, 0.15}}, tones.dark);
        }
    }
}

void add_owl_back(const Modeller& on, const BackTones& tones) {
    const Strokes edge{{-2.2, 8.6, 1}, {-0.9, 13, 1}, {-0.6, 19, 1}, {-1.6, 26, 0.8}};
    auto back = back_of(on, {{0.4, 7, 0.6}, {2, 12, 4.6}, {6, 14.6, 7.4}, {9, 14.4, 7}, {16, 15, 9.4}, {24, 13.6, 8.6}, {30.4, 9.4, 6}}, 2.8, [&](double x, double y) {
        // Both wings end in the middle, over its tail.
        return 1.4 * ridge(edge, -std::fabs(x), y) + (y > 9 ? 0.5 * std::cos((std::fabs(x) + (y - 9) * 0.34) * 2 * kPi / 3.2) : 0);
    });
    back.body(tones.main);
    auto feathers = on_it(back);
    // The hood over its head, and what hangs from it
    feathers.line({{-12.6, 7.4, 0.5}, {-7, 8.4, 1}, {0, 8.8, 1.1}, {7, 8.4, 1}, {12.6, 7.4, 0.5}}, tones.light);
    for (int i = 0; i < 4; i++) {
        const double x = 3.2 * i;
        feathers.two_worn_lines({{-3.4 - x * 0.98, 11, 0.4}, {-2.6 - x * 0.98, 16, 0.8}, {-1.6 - x * 0.9, 22.4 - i * 1.4, 0.8}, {-1.4 - x * 0.72, 27.6 - i * 2.4, 0.3}}, tones.light);
    }
    for (int i = 0; i < 3; i++) {
        for (int row = 0; row < 3; row++) feathers.two_patches({-4.4 - i * 3.1, 13.4 + row * 3.6 - i * 0.4}, 0.7, 0.8, tones.dark, 0.3);
    }
    feathers.two_lines({{-1, 27, 0.3}, {-1.6, 29.6, 0.5}}, tones.dark);
    feathers.line({{0, 24, 0.2}, {0, 29.8, 0.5}}, tones.dark);
}

void add_idol_back(const Modeller& on, const BackTones& tones) {
    // The folds of its front go on over its head and down its neck.
    const Strokes folds[] = {{{-1.2, 1.6, 1}, {-4.2, 6, 1.1}, {-5.2, 13, 1.1}, {-4.4, 22, 1}, {-4.8, 27.4, 1}}, {{-5.6, 3.4, 0.9}, {-8.6, 8.6, 1}, {-9.4, 15, 1.1}, {-8.4, 23, 1}, {-8.8, 27, 0.8}}};
    auto back = back_of(on, {{1.4, 5, 0.6}, {3, 8.4, 4.6}, {8, 10.6, 8.6}, {15, 12.4, 10}, {21, 12.8, 9}, {27.8, 11.6, 6.4}}, 2.4, [&](double x, double y) {
        const double left = -std::fabs(x);
        return 1.5 * ridge(folds[0], left, y) + 1.3 * ridge(folds[1], left, y);
    });
    back.body(tones.main);
    auto head = on_it(back);
    for (const Strokes& fold : folds) {
        Strokes thin(fold);
        for (Stroke& stroke : thin) stroke.wide *= 0.5;
        head.two_worn_lines(thin, tones.light, 0.2);
    }
    // A knob where all of them meet, and the backs of its ears
    head.patch({0, 5.4}, 1.8, 2, tones.dark, 0.2);
    head.patch({0, 5.2}, 1.1, 1.2, tones.light, 0.6);
    Modeller behind = other_side(on);
    add_two_plates(behind, softened({{4.8, 14}, {2.6, 12.4}, {1.8, 7}, {2.8, 1.4}, {5, 4.4}, {8, 6.6}, {8, 13}}), {4.8, 8.6}, -0.6, 2.2, 1.1, tones.main, 0.6);
}

void add_one_eyed_back(const Modeller& on, const BackTones& tones) {
    auto back = back_of(on, {{0.6, 8, 1.4}, {3.4, 11.8, 5}, {9, 13.8, 9}, {15, 15, 10.6}, {21, 14.6, 9.4}, {28, 8.4, 6}}, 2.2, [](double x, double y) {
        // Vertebrae push against its skin, and its shoulder blades beside them.
        const double bone = std::cos((y - 6) * 2 * kPi / 3.4);
        return 1.5 * std::exp(-x * x / 3) * (0.6 + 0.4 * bone) + 1.4 * swell(std::fabs(x) - 6.4, y - 11, 2.6, 4);
    });
    back.body(tones.main);
    auto skin = on_it(back);
    for (int i = 0; i < 6; i++) skin.patch({0, 6 + i * 3.4}, 1.3 - std::fabs(i - 2) * 0.1, 1.1, tones.light, 0.2);
    for (int i = 0; i < 3; i++) skin.two_worn_lines({{-2, 14.6 + i * 3.4, 0.25}, {-5.4, 14 + i * 3.2, 0.6}, {-9, 15.8 + i * 3, 0.25}}, tones.light);
    skin.two_worn_lines({{-3.8, 7.4, 0.3}, {-7.2, 7.8, 0.8}, {-9.2, 11.4, 0.7}, {-8.4, 14, 0.3}}, tones.light);
    skin.two_lines({{-3, 25.4, 0.3}, {0, 26.4, 0.5}}, tones.dark);
}

void add_wizard_back(const Modeller& on, const BackTones& tones, const Paint& hair, const Paint& hem) {
    // A robe that hangs down in folds, wide at its foot
    auto back = back_of(on, {{9.4, 4.8, 3}, {11, 6.4, 5}, {15, 9, 6.4}, {21, 10.6, 8}, {29.2, 11.8, 9.6}}, 2.4, [](double x, double y) { return 0.9 * std::cos(x * 2 * kPi / 4.4) * std::clamp((y - 11) / 9, 0.0, 1.0); });
    back.body(tones.main);
    auto robe = on_it(back);
    for (const double x : {-8.8, -4.4, 0.0, 4.4, 8.8}) robe.line({{x * 0.6, 13, 0.2}, {x * 0.9, 19, 0.6}, {x, 27, 0.7}}, tones.light);
    for (const double x : {-6.6, -2.2, 2.2, 6.6}) robe.line({{x * 0.6, 13.6, 0.2}, {x * 0.9, 19, 0.5}, {x, 27, 0.7}}, tones.dark);
    robe.line({{-11, 28.2, 0.7}, {-5, 28.4, 0.8}, {0, 28.4, 0.8}, {5, 28.4, 0.8}, {11, 28.2, 0.7}}, hem, 0.3);
    robe.line({{-5.6, 11.4, 0.5}, {0, 12.6, 0.8}, {5.6, 11.4, 0.5}}, hem, 0.4);
    // Long white hair
    auto head = back_of(on, {{0.2, 2.6, 0.4}, {1.6, 5, 3.6}, {5, 6, 5.8}, {9, 5.4, 6}, {13.6, 3.4, 6.4}, {17, 1, 6.6}}, 2.2, [](double x, double y) { return 0.4 * std::cos(x * 2 * kPi / 2.2) * std::clamp((y - 3) / 5, 0.0, 1.0); });
    head.body(hair);
    // And the backs of his sleeves
    Modeller behind = other_side(on);
    add_two_plates(behind, softened({{8, 8.4}, {11.2, 12.4}, {11, 17.4}, {8.6, 21.8}, {3, 21.4}, {4.4, 15.4}, {6.2, 10}}), {7.4, 16}, -2.6, 1.6, 1.4, tones.main, 1);
    add_two_rods(behind, {{{7.2, 11, 2.2}, 0.3}, {{6.2, 15, 2.9}, 0.6}, {{5, 20.4, 1.8}, 0.4}}, tones.light);
}

void add_knight_back(const Modeller& on, const BackTones& tones, const Paint& gold) {
    // A helmet, plates that lie over each other, and a skirt of mail
    auto back = back_of(on, {{0.9, 3, 0.4}, {2.4, 4.8, 4}, {6, 5.6, 5.8}, {10, 5.2, 5}, {11.6, 9, 5.4}, {14.4, 10, 7}, {20, 8.6, 6.6}, {22, 9.8, 7}, {29.2, 12.4, 9}}, 2.4, [](double x, double y) {
        const double part = (y - 12) / 3;
        return y > 12 && y < 21 ? 0.8 * (part - std::floor(part)) : y >= 21 ? 0.7 * std::cos(x * 2 * kPi / 4) : 0;
    });
    back.body(tones.main);
    auto armour = on_it(back);
    armour.worn_line({{0, 1.6, 0.4}, {0, 5, 0.8}, {0, 9.4, 0.5}}, tones.light);
    armour.line({{-5, 9.6, 0.4}, {0, 10.4, 0.6}, {5, 9.6, 0.4}}, tones.dark);
    for (const double y : {14.8, 17.8, 20.8}) {
        armour.line({{-8.4, y - 0.5, 0.3}, {0, y, 0.4}, {8.4, y - 0.5, 0.3}}, tones.light, 0.2);
        armour.line({{-8.4, y + 0.3, 0.2}, {0, y + 0.8, 0.35}, {8.4, y + 0.3, 0.2}}, tones.dark, 0.2);
    }
    for (const double x : {-8.0, -4.0, 0.0, 4.0, 8.0}) armour.line({{x * 0.9, 22.4, 0.3}, {x, 27.8, 0.7}}, tones.light);
    // His shield and his sword from behind
    Modeller behind = other_side(on);
    behind.plate(flipped(softened({{18.4, 16}, {20, 13.3}, {29.2, 13.3}, {30.8, 16}, {30.6, 23.6}, {28.2, 27.8}, {21, 27.8}, {18.6, 23.6}}), 16), {7.4, 20}, -4.4, -2.6, 0.8, tones.dark, 0.6);
    behind.rod({{{3, 18.4, -1.8}, 0.6}, {{7.4, 17.8, -1.2}, 0.8}, {{12, 18.4, -1.8}, 0.6}}, gold);
    behind.plate(flipped(Outline{{2.9, 17.4}, {2.9, 6.6}, {5, 3}, {7.1, 6.6}, {7.1, 17.4}}, 16), {27, 10}, -3, -1.6, 0.5, tones.light);
}

void add_demon_back(const Modeller& on, const BackTones& tones, const Paint& skin, const Paint& horn) {
    // Its cape hangs from its shoulders down to the floor.
    auto cape = back_of(on, {{7.4, 10, 4}, {9, 14, 6.4}, {13, 15.4, 8}, {22, 15, 9}, {29.4, 14.4, 10}}, 6, [](double x, double y) { return 1.2 * std::cos(x * 2 * kPi / 5.2) * std::clamp((y - 8) / 9, 0.2, 1.0); });
    cape.body(tones.main);
    auto folds = on_it(cape);
    for (int i = -2; i <= 2; i++) folds.worn_line({{i * 5.2 * 0.8, 9.6, 0.4}, {i * 5.2, 16, 1}, {i * 5.2, 28.6, 1.1}}, tones.light);
    for (int i = -3; i <= 2; i++) folds.line({{(i + 0.5) * 5.2 * 0.8, 10.4, 0.3}, {(i + 0.5) * 5.2, 17, 0.8}, {(i + 0.5) * 5.2, 28.6, 1}}, tones.dark);
    // What stands up beside its head is lined.
    Modeller behind = other_side(on);
    behind.plate(softened({{3, 20}, {0.8, 14}, {0.4, 4}, {3, 1.4}, {29, 1.4}, {31.6, 4}, {31.2, 14}, {29, 20}}), {16, 10}, 1, 3.4, 1, tones.dark);
    for (int i = 0; i < 6; i++) {
        const double x = 3.2 + i * 5.1;
        behind.rod({{{x, 2.4, 3}, 0.9}, {{x + (15.9 - x) * 0.04, 8, 3.8}, 1.5}, {{x + (15.9 - x) * 0.05, 14, 3.6}, 1.3}}, i % 2 ? tones.light : tones.main);
    }
    auto head = back_of(on, {{0.8, 3, 1}, {2.4, 6, 9}, {6, 7, 11.4}, {10, 6.4, 11}, {13, 4.6, 9}}, 2.2, plain);
    head.body(skin);
    auto skull = on_it(head);
    skull.worn_line({{0, 1.6, 0.6}, {0, 5, 1}, {0, 10.4, 0.6}}, horn);
}

void add_fairy_back(const Modeller& on, const BackTones& tones) {
    auto back = back_of(on, {{0.4, 1.4, 0.4}, {1.8, 3.4, 3}, {6, 4.5, 4.6}, {10, 5.4, 4.4}, {12.6, 6.2, 4.6}, {17, 4.4, 3.8}, {19, 3.6, 3.4}}, 2.2, [](double x, double y) { return y > 10 ? 0.4 * std::cos(x * 2 * kPi / 2.6) : 0; });
    back.body(tones.main);
    auto cloak = on_it(back);
    cloak.line({{-4.8, 10.6, 0.4}, {0, 11.8, 0.6}, {4.8, 10.6, 0.4}}, tones.light);
    for (const double x : {-2.6, 0.0, 2.6}) cloak.line({{x, 12.8, 0.2}, {x * 0.9, 18.2, 0.4}}, tones.dark);
}

void add_panel_back(const Modeller& on, const Outline& outline, const Dot& middle, double z, const BackTones& tones) {
    Modeller behind = other_side(on);
    const Dot there{32 - middle.x, middle.y};
    const auto smaller = [&](double part) {
        Outline inner;
        for (const Dot& dot : flipped(outline, 16)) inner.push_back({there.x + (dot.x - there.x) * part, there.y + (dot.y - there.y) * part});
        return inner;
    };
    behind.plate(smaller(1), there, z - 1.4, z + 1, 0.9, tones.main);
    behind.plate(smaller(0.84), there, z + 0.6, z + 1.8, 0.7, tones.light);
    behind.plate(smaller(0.7), there, z + 1.4, z + 2, 0.3, tones.dark);
    behind.plate(smaller(0.62), there, z + 1.6, z + 2.6, 0.7, tones.main, 1);
}

}  // namespace beyond
