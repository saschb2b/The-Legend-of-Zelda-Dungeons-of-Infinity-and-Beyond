#include "view/models_parts.h"

#include <algorithm>
#include <cmath>

namespace beyond {

using Paint = Modeller::Paint;

void add_throne(Modeller& to, const ThroneTones& tones, void (*add_back)(Modeller&, const ThroneTones&)) {
    to.block({1.6, 9.4, 0}, {30.4, 32, 2.4}, 0.9, tones.dark);
    to.block({3, 11, 2.2}, {29, 31, 4.2}, 0.7, tones.frame);
    Modeller back = to.upright({0, 11, 25});
    const Outline outline = softened(mirrored({{4.6, 21}, {3.6, 13}, {1.6, 7.4}, {0.4, 2.2}, {3.6, 5}, {5.8, 0}, {8.6, 3.8}, {11.2, -1.4}, {13.8, 2.4}, {16, -2.8}}, 16), 1);
    back.plate(outline, {16, 11}, 0, 2.6, 0.9, tones.frame);
    add_back(back, tones);
    to.block({6.4, 13, 4}, {25.6, 30.2, 8.6}, 0.8, tones.frame);
    to.block({7.4, 13.6, 8.4}, {24.6, 29.4, 10.9}, 1.7, tones.seat, 1.2);
    to.cord(rounded(7.8, 14, 24.2, 29, 2.4), 10.3, 0.42, tones.edge);
    // It is buttoned in the middle.
    for (const double side : {-1.0, 1.0}) {
        for (const double end : {-1.0, 1.0}) to.rod({{{16 + side * 5.6, 21.4 + end * 5.2, 11.6}, 0.22}, {{16 + side * 1.2, 21.4 + end * 1.1, 11.9}, 0.3}}, tones.seam);
    }
    to.ball({16, 21.4, 11.9}, {1.1, 1.1, 0.7}, tones.seam);
    Modeller apron = to.upright({0, 30.2, 8});
    apron.plate({{16, 0.6}, {18.6, 2.2}, {16, 3.8}, {13.4, 2.2}}, {16, 2.2}, 0, 0.8, 0.3, tones.gem);
    for (const double x : {4.0, 28.0}) {
        to.block({x - 2.4, 13, 4}, {x + 2.4, 28.4, 12.6}, 0.9, tones.frame);
        to.block({x - 2.1, 13.6, 12.4}, {x + 2.1, 26.6, 14.4}, 1.3, tones.back, 0.5);
        to.turned(x, 29, {{3.2, 0}, {3.2, 2}, {2.3, 2.8}, {2.4, 7}, {2.7, 11.8}, {3.4, 12.6}, {3.4, 13.8}, {2.2, 14.6}, {0.1, 14.8}}, tones.frame);
        to.turned(x, 29, {{3.5, 12.9}, {3.7, 13.3}, {3.5, 13.7}}, tones.edge);
        to.ball({x, 29, 16.2}, {2, 2, 1.9}, tones.gem);
    }
}

void add_basin(Modeller& to, Matter::Kind stone) {
    const Paint plate{1, 5, Matter::kStone, 0.74}, step{1, 5, Matter::kStone, 0.85}, belly{16, 5, stone, 0.74}, rim{16, 5, stone, 0.8}, edge{14, 3, stone, 0.66}, inside{16, 5, stone, 0.5, 0.6},
        dark{15, 12, Matter::kStone}, setting{14, 22, Matter::kGold}, mid{14, 23, Matter::kCrystal}, gem{15, 23, Matter::kCrystal};
    constexpr double kMiddle = 16, kDown = 17.4;
    to.block({0.6, 2.6, 0}, {31.4, 32, 2.2}, 0.8, plate);
    to.block({2.6, 4.6, 2.1}, {29.4, 30.2, 3.2}, 0.6, step);
    const auto add_rib = [&](double turn) {
        const auto at = [&](double far, double z) { return Vector{kMiddle + std::sin(turn) * far, kDown + std::cos(turn) * far, z}; };
        to.rod({{at(11.8, 13), 1}, {at(13.7, 10.4), 1.4}, {at(14, 7.6), 1.5}, {at(12.7, 5), 1.4}, {at(12.4, 3.7), 1.6}, {at(14.2, 3.4), 1.2}}, edge);
    };
    for (const double turn : {-2.4, 2.4}) add_rib(turn);
    // First what one sees inside of it: a ledge, and the hole in the middle
    to.turned(kMiddle, kDown, {{9.6, 14}, {9.8, 11.4}, {8.6, 9.4}, {6, 8.8}}, inside);
    to.turned(kMiddle, kDown, {{6, 8.8}, {5.4, 7}, {0.01, 6.4}}, dark);
    to.turned(kMiddle, kDown, {{9.2, 3}, {9.6, 4}, {12.2, 5.6}, {13.6, 8}, {13.4, 10.2}, {11.9, 12}, {10.8, 13}}, belly);
    for (const double turn : {-1.15, 1.15}) add_rib(turn);
    to.turned(kMiddle, kDown, {{10.7, 12.6}, {12.2, 13}, {12.4, 13.9}, {11.6, 14.8}, {9.9, 14.8}, {9.3, 14.2}, {9.4, 13.2}}, rim);
    to.turned(kMiddle, kDown, {{12.2, 13.7}, {12.3, 14.2}, {11.8, 14.7}, {11.5, 14.8}}, edge);
    for (const double turn : {-0.6, 0.6, 0.0}) {
        const Vector way{std::sin(turn), std::cos(turn), 0}, at = Vector{kMiddle, kDown, 8.4} + way * 13;
        to.ball(at, {2.8, 2.1, 2.4}, setting);
        to.ball(at + way * 0.9 + Vector{0, 0, 0.6}, {2, 1.6, 1.8}, mid);
        to.ball(at + way * 1.8 + Vector{0, 0, 1.2}, {1, 0.9, 0.9}, gem);
    }
}

void add_pedestal(Modeller& to) {
    // Its top is large and pale, so it gets little light.
    const Paint light{8, 6, Matter::kMarble, 0.7}, mid{2, 3, Matter::kMarble, 0.6}, slab{2, 3, Matter::kMarble, 0.64}, shade{1, 1, Matter::kMarble, 0.84}, foot{1, 1, Matter::kMarble, 0.72},
        dark{14, 26, Matter::kStone, 0.8}, gem{14, 28, Matter::kCrystal}, shine{15, 27, Matter::kCrystal};
    to.block({0.4, 4, 0}, {31.6, 32, 2.4}, 0.7, foot);
    to.block({2, 5.4, 2.2}, {30, 30.8, 8.6}, 0.9, shade);
    to.block({0.9, 4.2, 8.2}, {31.1, 31.4, kPedestalHigh}, 0.9, slab);
    to.block({3.2, 6.6, kPedestalHigh - 0.3}, {28.8, 29, kPedestalHigh + 0.35}, 0.4, mid);
    const Outline field = {{8, 9}, {24, 9}, {24, 11}, {26.4, 11}, {26.4, 24.6}, {24, 24.6}, {24, 26.6}, {8, 26.6}, {8, 24.6}, {5.6, 24.6}, {5.6, 11}, {8, 11}};
    to.cord(field, kPedestalHigh + 0.3, 0.36, light);
    for (const Dot& at : {Dot{12, 14.6}, {20, 14.6}, {12, 21}, {20, 21}}) {
        to.plate({{at.x, at.y - 1.7}, {at.x + 1.5, at.y}, {at.x, at.y + 1.7}, {at.x - 1.5, at.y}}, at, kPedestalHigh + 0.25, kPedestalHigh + 0.7, 0.2, light);
    }
    Modeller front = to.upright({0, 30.6, 9.4});
    front.plate(softened({{9.6, 9.2}, {10.4, 3.4}, {12.6, 0.6}, {19.4, 0.6}, {21.6, 3.4}, {22.4, 9.2}}, 1), {16, 5}, -0.6, 0.9, 0.5, mid);
    front.plate(softened({{12.4, 8.8}, {12.8, 4.4}, {14, 2.6}, {18, 2.6}, {19.2, 4.4}, {19.6, 8.8}}, 1), {16, 6}, 0.8, 1, 0.1, dark);
    front.ball({16, 5.8, 0.6}, {2.5, 2.6, 1.5}, gem);
    front.ball({15.2, 4.6, 1.5}, {0.9, 0.8, 0.5}, shine);
}

void add_carved_table(Modeller& to) {
    const Paint light{1, 5, Matter::kVarnish}, wood{2, 1, Matter::kVarnish}, dark{2, 6, Matter::kVarnish};
    for (const double y : {9.0, 28.2}) {
        for (const double x : {4.2, 27.8}) to.tapered({x - 1.4, y - 1.4, x + 1.4, y + 1.4, 0}, {x - 2.2, y - 2.2, x + 2.2, y + 2.2, 5}, 0.7, dark);
    }
    to.block({0.8, 5.4, 4.6}, {31.2, 31.4, 8.8}, 0.8, dark);
    // Three boards. Their carvings go on from one to the next.
    constexpr double kBoard = 8.6, kTop = 10.6;
    for (int i = 0; i < 3; i++) {
        const double y = 5.4 + i * kBoard, middle = y + kBoard / 2;
        to.block({0.5, y, 8.6}, {31.5, y + kBoard, kTop}, 0.6, wood);
        const double turn = i % 2 ? -1 : 1;
        for (const double x : {5.4, 16.0, 26.6}) {
            to.plate({{x - 4.4, middle}, {x, middle - 3}, {x + 4.4, middle}, {x, middle + 3}}, {x, middle}, kTop - 0.2, kTop + 0.5, 0.3, dark);
            to.ball({x, middle, kTop + 0.4}, {1.3, 1.1, 0.7}, light);
        }
        for (const double x : {10.7, 21.3}) to.rod({{{x - 2.4, middle + turn * 3, kTop}, 0.3}, {{x, middle - turn * 1, kTop + 0.1}, 0.45}, {{x + 2.4, middle + turn * 3, kTop}, 0.3}}, light);
    }
    Modeller front = to.upright({0, 31.4, 8.8});
    front.rod({{{1.6, 3.4, 0}, 0.3}, {{30.4, 3.4, 0}, 0.3}}, light);
    for (int i = 0; i < 5; i++) front.ball({4 + i * 6.0, 1.8, 0}, {1.2, 0.9, 0.5}, wood);
}

void add_skull(Modeller to, const Vector& at, double size, const SkullTones& tones) {
    const auto place = [&](double x, double y, double z) { return at + Vector{x, y, z} * size; };
    const auto large = [&](double x, double y, double z) { return Vector{x, y, z} * size; };
    // Its brow lies furthest up, and its teeth to the south.
    to.block(place(-0.5, 0.4, 0), place(0.5, 1.14, 0.62), 0.2 * size, tones.shade);
    to.ball(place(0, -0.06, 0.36), large(1, 0.9, 0.86), tones.bone);
    for (const double side : {-1.0, 1.0}) {
        to.ball(place(side * 0.68, 0.44, 0.5), large(0.32, 0.28, 0.3), tones.bone);
        to.ball(place(side * 0.4, 0.32, 0.9), large(0.32, 0.29, 0.2), tones.dark);
        // It frowns.
        to.rod({{place(side * 0.8, 0.02, 0.86), 0.1 * size}, {place(side * 0.42, 0.04, 1.06), 0.14 * size}, {place(side * 0.08, 0.16, 1.08), 0.1 * size}}, tones.bone);
    }
    to.ball(place(0, 0.68, 0.72), large(0.13, 0.17, 0.12), tones.dark);
    for (const double x : {-0.36, -0.12, 0.12, 0.36}) to.block(place(x - 0.1, 0.98, 0.1), place(x + 0.1, 1.24, 0.6), 0.05 * size, tones.bone);
}

void add_bone(Modeller& to, const Vector& from, const Vector& until, double thick, const Paint& paint) {
    const Vector way = unit(until - from), aside = unit(cross(way, {0, 0, 1})) * (thick * 0.9);
    to.rod({{from, thick * 0.9}, {(from + until) * 0.5, thick * 0.68}, {until, thick * 0.9}}, paint);
    for (const Vector& end : {from, until}) {
        for (const double side : {-1.0, 1.0}) to.ball(end + aside * side, {thick * 1.15, thick * 1.15, thick * 1.1}, paint);
    }
}

void add_skull_slab(Modeller& to) {
    const Paint bone{11, 6, Matter::kBone, 0.78}, mid{9, 6, Matter::kBone, 0.8}, rib{5, 5, Matter::kBone, 0.94}, shade{2, 6, Matter::kStone}, slab{1, 1, Matter::kStone, 0.9}, dark{13, 10, Matter::kStone, 0.5};
    to.block({0.6, 2.4, 0}, {31.4, 32, 2.2}, 0.9, shade);
    to.block({2.6, 4.4, 2.1}, {29.4, 30, 3}, 0.5, slab);
    for (int i = 0; i < 5; i++) {
        const double y = 6.4 + i * 4.8, far = 12.8 - std::fabs(i - 1.6) * 1.1;
        for (const double side : {-1.0, 1.0}) {
            to.rod({{{16 + side * 4, y - 0.6, 3.4}, 0.8}, {{16 + side * (far - 3), y - 0.2, 7.4}, 1.15}, {{16 + side * far, y + 1.2, 6}, 1.1}, {{16 + side * (far + 0.6), y + 2.8, 3.2}, 0.7}}, rib);
        }
    }
    add_skull(to, {16, 14, 4.4}, 8.6, {bone, mid, dark});
}

// A place on the way of a band, and half its width there
struct Stitch { double x, y, half; };

// The way goes smoothly through all of them. `at` is from 0 to 1.
Stitch on_way(const std::vector<Stitch>& way, double at) {
    const int last = static_cast<int>(way.size()) - 1, from = std::min(static_cast<int>(at * last), last - 1);
    const double part = at * last - from;
    const auto of = [&](int which) -> const Stitch& { return way[static_cast<size_t>(std::clamp(which, 0, last))]; };
    const auto curve = [&](double Stitch::*value) {
        const double before = of(from - 1).*value, here = of(from).*value, next = of(from + 1).*value, after = of(from + 2).*value;
        return here + 0.5 * part * (next - before + part * (2 * before - 5 * here + 4 * next - after + part * (3 * (here - next) + after - before)));
    };
    return {curve(&Stitch::x), curve(&Stitch::y), curve(&Stitch::half)};
}

void add_banner(Modeller& to) {
    const Paint pale{4, 1, Matter::kStone, 0.8}, stone{15, 6, Matter::kStone, 0.72}, blue{2, 12, Matter::kCloth}, red{12, 11, Matter::kCloth}, seam{12, 11, Matter::kCloth, 0.45}, thread{4, 1, Matter::kCloth, 0.95};
    constexpr double kTop = 7, kPoint = 8;  // it ends in a point every eight pixels, and its folds are as wide
    const auto fold = [](double x, double y) { return 1.4 + 0.8 * std::cos(x * 0.785398) * std::min((y - kTop) / 9, 1.0) + (y - kTop) * 0.04; };
    const auto end = [](double x) {
        const double from = std::fabs(x - 16), beside = std::fabs(std::fmod(from + kPoint / 2, kPoint) - kPoint / 2);
        return from < kPoint ? 23.6 - beside * 0.86 : 23.6 - (from - kPoint) * 0.94;
    };
    const auto cloth = [&](double left, double right, const Paint& paint, double less, double over) {
        const int columns = static_cast<int>(right - left + 0.5);
        to.surface(to.is_fine() ? columns : columns / 2, to.is_fine() ? 5 : 3, paint, [&](double across, double below) {
            const double x = left + (right - left) * across, y = kTop + (end(x) - less - kTop) * below;
            return Vector{x, y, fold(x, y) + over};
        });
    };
    cloth(0.8, 31.2, blue, 0, 0);
    cloth(4.2, 27.8, seam, 2.6, 0.15);
    cloth(4.9, 27.1, red, 3.4, 0.3);
    // A broad band winds over it, with a bow in its middle and a crossbar at both ends.
    std::vector<Stitch> way{{8, 11.6, 1.05}, {7.9, 13.2, 1.1}, {8.8, 15.2, 1.25}, {11, 16.1, 1.3}, {12.8, 14.9, 1.3}, {14, 13.3, 1.3}, {16, 12.6, 1.3}};
    for (size_t i = way.size() - 1; i-- > 0;) way.push_back({32 - way[i].x, way[i].y, way[i].half});
    to.surface(to.is_fine() ? 36 : 14, to.is_fine() ? 4 : 2, thread, [&](double across, double below) {
        constexpr double kStep = 0.01, kThick = 0.75;
        const Stitch at = on_way(way, across), before = on_way(way, std::max(across - kStep, 0.0)), after = on_way(way, std::min(across + kStep, 1.0));
        const double along_x = after.x - before.x, along_y = after.y - before.y, aside = (below * 2 - 1) * at.half / std::hypot(along_x, along_y);
        const double x = at.x - along_y * aside, y = at.y + along_x * aside;
        return Vector{x, y, fold(at.x, at.y) + 0.35 + kThick * (1 - (below * 2 - 1) * (below * 2 - 1))};
    });
    for (const double x : {8.0, 24.0}) to.ball({x, 11.4, fold(x, 11.4) + 0.5}, {1.9, 0.8, 0.7}, thread);
    for (const double x : {8.0, 16.0, 24.0}) {
        constexpr double kY = 18.6;
        to.plate({{x - 1.5, kY}, {x, kY - 1.7}, {x + 1.5, kY}, {x, kY + 1.7}}, {x, kY}, fold(x, kY), fold(x, kY) + 0.8, 0.5, thread, 0.3);
    }
    // The rail that holds it hangs with two broad hooks from the crown of the wall.
    for (const double x : {8.2, 23.8}) to.tapered({x - 3.7, 1.2, x + 3.7, 6.4, 0}, {x - 2.8, 1.8, x + 2.8, 6, 2.5}, 0.9, pale);
    to.block({0.5, 4.6, 0}, {31.5, 8.2, 3}, 1, stone);
    to.block({0.8, 6.2, 2.4}, {31.2, 8, 3.7}, 0.7, pale);
}

void add_drops(Modeller& to) {
    const Paint main{9, 1, Matter::kGlaze}, shade{7, 1, Matter::kGlaze}, light{11, 2, Matter::kGlaze, 0.9};
    const auto drop = [&](double x, double y, double wide, double tall, double thick) {
        to.ball({x, y, 0.2}, {wide + 0.3, tall + 0.3, thick}, main);
        to.ball({x + wide * 0.3, y - tall * 0.4, thick * 0.86}, {wide * 0.2, tall * 0.2, 0.4}, light);
    };
    for (const double x : {0.0, 16.0}) {
        // One that is still running down: its tail, its head, and the thread to the one that has fallen from it
        to.rod({{{x + 12.2, 5, 0.5}, 0.8}, {{x + 12.2, 10, 0.5}, 0.6}}, shade);
        to.rod({{{x + 6.4, 1.2, 0.4}, 0.5}, {{x + 8.6, 1.6, 0.5}, 1}, {{x + 10.6, 2.8, 0.5}, 1.6}, {{x + 11.8, 4.4, 0.5}, 2}}, main);
        drop(x + 12, 4.8, 2.3, 2.7, 2.2);
        drop(x + 12.2, 11.8, 1.9, 2.8, 1.9);
        // And those that hang between
        drop(x + 1.9, 6.6, 1.2, 2.4, 1.4);
        drop(x + 4.6, 15.8, 3.2, 5.4, 2.6);
        drop(x + 10.6, 20, 1.5, 2.6, 1.6);
    }
}

Modeller looking_up(const Modeller& to, const Vector& from) {
    constexpr double kTurn = 0.62;
    return to.laid(from, {0, std::cos(kTurn), std::sin(kTurn)}, {0, -std::sin(kTurn), std::cos(kTurn)});
}

Outline flipped(const Outline& outline, double line) {
    Outline other(outline.rbegin(), outline.rend());
    for (Dot& dot : other) dot.x = 2 * line - dot.x;
    return other;
}

void add_plinth(Modeller& to, const Paint& stone, const Paint& edge) {
    to.block({0.8, 3, 0}, {31.2, 32, 2}, 0.8, stone);
    to.block({2.4, 4.8, 1.9}, {29.6, 30.2, kPlinthHigh}, 0.6, edge);
}

}  // namespace beyond
