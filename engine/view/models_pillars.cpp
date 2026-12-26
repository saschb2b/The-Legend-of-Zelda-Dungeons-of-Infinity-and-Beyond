// What stands free in halls and is two tiles wide: square pillars, the stone knights of castle, basement and prison, the pearl of the temple
// and the crystal of the fortress.
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
constexpr double kMiddle = 8, kPi = 3.14159265358979323846;

// Its tiles take the place of the floor, so its foot hides all that lies under them.
void add_footing(Modeller& to, double high, const Paint& paint) { to.block({-0.5, 15.5, 0}, {16.5, 32.5, high}, 0.7, paint); }

// Four leaves around a knob, carved into the slab of a square pillar
void add_rosette(Modeller& to, double z, const Paint& pale, const Paint& shade) {
    const Dot middle{kMiddle, 24.2};
    to.plate(rounded(2.9, 19, 13.1, 29.4, 1), middle, z - 0.4, z + 0.12, 0.1, shade);
    for (int i = 0; i < 4; i++) {
        const double turn = (i + 0.5) * kPi / 2, x = std::cos(turn), y = std::sin(turn);
        const auto at = [&](double far, double aside) { return Dot{middle.x + x * far - y * aside, middle.y + y * far + x * aside}; };
        to.plate(softened({at(0.9, -0.7), at(3.2, -2), at(5.6, 0), at(3.2, 2), at(0.9, 0.7)}, 1), at(3, 0), z, z + 0.8, 0.4, pale, 0.3);
        to.rod({{{at(1.4, 0).x, at(1.4, 0).y, z + 1}, 0.15}, {{at(4.6, 0).x, at(4.6, 0).y, z + 0.9}, 0.22}}, shade);
    }
    to.ball({middle.x, middle.y, z + 0.4}, {1.5, 1.5, 1}, pale);
}

// On two steps, with an urn in a niche on its front. Small blocks carry the slab on its top.
void add_square_pillar(Modeller& to) {
    const Paint dark{0, 18}, shade{4, 16, Matter::kStone, 0.9}, mid{1, 20, Matter::kStone, 0.8}, pale{7, 18, Matter::kStone, 0.68};
    constexpr double kHigh = 25.4;
    add_footing(to, 2.4, mid);
    to.block({1, 17.4, 2.2}, {15, 31.2, 3.8}, 0.6, shade);
    to.tapered({1.9, 18, 14.1, 30.2, 3.6}, {2.2, 18.2, 13.8, 30, 18.6}, 0.7, shade);
    Modeller front = to.upright({kMiddle, 30, 18.6});
    front.plate({{-4, 0.4}, {4, 0.4}, {4, 9.4}, {2.8, 12.6}, {0, 14}, {-2.8, 12.6}, {-4, 9.4}}, {0, 6}, -0.4, 0.25, 0.1, dark);
    for (const double side : {-1.0, 1.0}) {
        front.block({side * 5 - 1.1, 0, -1}, {side * 5 + 1.1, 14.9, 1}, 0.5, mid);
        front.rod({{{side * 3.9, 9, 0.3}, 0.5}, {{side * 2.8, 12.4, 0.3}, 0.55}, {{0, 14, 0.4}, 0.6}}, mid);
    }
    to.turned(kMiddle, 30.1, {{1.6, 5.4}, {1.8, 6}, {1, 7}, {1.9, 8.6}, {2.9, 11}, {3, 13.4}, {2.3, 15}, {2.2, 15.8}, {3.3, 16.8}, {3.3, 17.6}, {0.1, 17.8}}, pale, 0.62);
    for (const double turn : {-0.75, 0.0, 0.75}) {
        const auto at = [&](double far, double z) { return Vector{kMiddle + std::sin(turn) * far, 30.1 + std::cos(turn) * far * 0.62, z}; };
        to.rod({{at(1.9, 8.4), 0.2}, {at(2.95, 11), 0.32}, {at(3.05, 13.2), 0.3}, {at(2.35, 14.9), 0.2}}, shade);
    }
    to.block({1.2, 17.4, 18.3}, {14.8, 31, 19.6}, 0.5, pale);
    to.block({2.4, 18.4, 19.4}, {13.6, 29.8, 21.8}, 0.3, dark);
    for (int i = 0; i < 6; i++) {
        const double x = 1.9 + i * 2.17;
        to.block({x, 28.6, 19.5}, {x + 1.35, 30.9, 21.8}, 0.3, mid);
    }
    to.tapered({1.2, 17.4, 14.8, 31.2, 21.6}, {0.2, 16.4, 15.8, 32, 23}, 0.4, shade);
    to.block({0, 16.2, 22.8}, {16, 32.2, kHigh}, 0.9, mid);
    to.cord(rounded(1.4, 17.6, 14.6, 30.8, 0.7), kHigh, 0.45, pale);
    add_rosette(to, kHigh, pale, shade);
}

// One in full armour who rests his hand on his sword. His helmet has wings. He is as pale as in the drawing only where his edges are, and stands on
// dark stone, so that one knows him in a dark corner.
void add_knight(Modeller& hall) {
    const Paint pale{7, 10, Matter::kStone, 0.96}, mid{5, 10, Matter::kStone, 1, 0.8}, body{5, 10, Matter::kStone, 0.76, 0.5}, shade{3, 12, Matter::kStone, 0.8, 0.6}, dark{2, 14, Matter::kStone, 0.9};
    add_footing(hall, 2.2, shade);
    hall.block({0.9, 17.2, 2}, {15.1, 31.4, 3.4}, 0.5, dark);
    Modeller to = hall.sized({kMiddle, 26, 3.4}, 1.15);
    // The cloak behind him reaches to the ground. Its outer side is seen by an eye that goes around him.
    const auto cloak = [](double across, double below, double more) {
        const double turn = (across - 0.5) * 3.4, wide = 3.8 + below * 2.4 + 0.35 * std::cos(across * 25) + more;
        return Vector{kMiddle + std::sin(turn) * wide, 24.6 - std::cos(turn) * wide * 0.5, 18.6 - below * 15.2};
    };
    to.surface(8, 4, dark, [&](double across, double below) { return cloak(across, below, 0); });
    if (AllAround::is_on()) {
        to.surface(to.is_fine() ? 20 : 8, 4, shade, [&](double across, double below) { return cloak(1 - across, below, 0.35); });
        // Its hem, and the clasps on his shoulders
        std::vector<Modeller::Knot> hem;
        for (int i = 0; i <= 16; i++) hem.push_back({cloak(i / 16.0, 0.985, 0.2), 0.42});
        to.rod(hem, body);
        to.rod({{{kMiddle - 3.6, 24.9, 18.8}, 0.6}, {{kMiddle, 22.9, 19}, 0.7}, {{kMiddle + 3.6, 24.9, 18.8}, 0.6}}, mid);
    }
    for (const double side : {-1.0, 1.0}) {
        const double x = kMiddle + side * 2.1;
        to.block({x - 1.3, 25, 3.3}, {x + 1.3, 29.8, 5}, 0.9, body);
        to.turned(x, 26.4, {{1.4, 4}, {1.25, 5.6}, {1.6, 7.6}, {1.7, 10.4}}, body);
        to.ball({x, 27.4, 7.8}, {1.25, 1.1, 1.1}, mid);
    }
    to.turned(kMiddle, 26, {{4.3, 8}, {4, 10}, {3.3, 12.6}, {0.1, 12.8}}, shade, 0.74);
    for (const double turn : {-0.8, -0.27, 0.27, 0.8}) {
        const auto at = [&](double far, double z) { return Vector{kMiddle + std::sin(turn) * far, 26 + std::cos(turn) * far * 0.74, z}; };
        to.rod({{at(4.3, 8), 0.75}, {at(4, 10), 0.7}, {at(3.3, 12.4), 0.5}}, body);
    }
    to.turned(kMiddle, 26, {{3.2, 12}, {3.7, 14.4}, {4.3, 16.6}, {3.9, 18.4}, {2.2, 19.4}, {0.1, 19.6}}, body, 0.72);
    to.turned(kMiddle, 26, {{3.3, 12.2}, {3.6, 12.6}, {3.6, 13.4}, {3.3, 13.8}}, shade, 0.76);
    // His sword and the hand on it
    Modeller blade = to.upright({12.4, 29.4, 13});
    blade.plate({{-0.9, 0}, {0.9, 0}, {0.8, 7.6}, {0, 9.4}, {-0.8, 7.6}}, {0, 4}, -0.4, 0.3, 0.3, pale);
    to.rod({{{10.2, 29.4, 13.2}, 0.6}, {{14.6, 29.4, 13.2}, 0.6}}, mid);
    to.rod({{{12.4, 29.4, 13.4}, 0.5}, {{12.4, 29.4, 16.4}, 0.5}}, shade);
    to.ball({12.4, 29.4, 17.2}, {0.9, 0.9, 0.9}, pale);
    to.rod({{{12.6, 26, 17.6}, 1.35}, {{14, 27.6, 14.6}, 1.2}, {{12.5, 29.6, 15.2}, 1}}, body);
    // His shield
    Modeller shield = to.leaning({4, 29.2, 12.4}, 0.2);
    shield.plate(oval({0, 0}, 3.8, 4.3, 20), {0, 0}, -0.8, 0.5, 0.5, body, 0.7);
    shield.cord(oval({0, 0}, 3.5, 4, 20), 0.5, 0.42, pale);
    shield.ball({0, 0, 1}, {1.2, 1.3, 0.8}, pale);
    for (const double side : {-1.0, 1.0}) {
        to.ball({kMiddle + side * 4.4, 26, 18}, {2, 2.2, 1.9}, body);
        to.ball({kMiddle + side * 4.6, 26.4, 18.7}, {1.5, 1.7, 1.2}, mid);
    }
    // His head
    to.turned(kMiddle, 26, {{2.2, 18.8}, {2.5, 19.4}, {2, 20.2}}, dark, 0.85);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.rod({{at(2.2, 25.6, 21.2), 0.9}, {at(4.2, 25.2, 22), 0.85}, {at(5.6, 25, 23.6), 0.3}}, shade);
        to.rod({{at(2.2, 25.6, 22.2), 0.95}, {at(4.8, 25.2, 23.6), 0.9}, {at(6.6, 25, 25.8), 0.3}}, mid);
        to.rod({{at(2, 25.6, 23.2), 0.9}, {at(5, 25.2, 25.4), 0.85}, {at(7.2, 25, 28.4), 0.25}}, pale);
    }
    to.ball({kMiddle, 25.8, 22.2}, {2.9, 2.8, 3.1}, mid);
    Modeller face = to.leaning({kMiddle, 27.8, 22.4}, 0.35);
    face.plate(softened({{-2.5, -2.4}, {0, -3.2}, {2.5, -2.4}, {2, 0.8}, {0, 3.2}, {-2, 0.8}}, 1), {0, 0}, -1, 0.6, 0.5, body, 0.5);
    face.plate({{-2.1, -0.9}, {0, -0.3}, {2.1, -0.9}, {1.9, 0}, {0, 0.7}, {-1.9, 0}}, {0, 0}, 0.4, 1, 0.1, dark);
    face.rod({{{0, 0.7, 1.05}, 0.28}, {{0, 2.6, 0.7}, 0.2}}, dark);
    to.rod({{{kMiddle, 28, 23.6}, 0.5}, {{kMiddle, 26, 25.6}, 0.6}, {{kMiddle, 23.6, 24.4}, 0.5}}, pale);
}

// A pearl in a cup of glazed stone
void add_pearl(Modeller& to) {
    const Paint deep{0, 4, Matter::kGlaze}, body{1, 4, Matter::kGlaze}, mid{4, 4, Matter::kGlaze}, pale{6, 4, Matter::kGlaze}, pearl{5, 5, Matter::kGlass}, shine{7, 4, Matter::kGlass};
    constexpr double kDown = 24.2;
    add_footing(to, 1, deep);
    to.turned(kMiddle, kDown, {{7.7, 0.6}, {7.9, 1}, {7.3, 2}, {6, 3}, {5.2, 5}, {5.4, 7.6}, {6.4, 10.4}, {7.2, 11.6}, {0.1, 11.8}}, body, 0.96);
    to.turned(kMiddle, kDown, {{7.3, 1.6}, {7.7, 2}, {7.2, 2.6}, {6.4, 2.9}}, mid, 0.96);
    // What is carved on it
    Modeller front = to.leaning({kMiddle, kDown + 5.4, 7.2}, -0.3);
    front.plate(softened({{-3.4, -2.6}, {3.4, -2.6}, {2.6, 0.8}, {0, 3}, {-2.6, 0.8}}, 1), {0, 0}, -0.8, 0.5, 0.4, deep);
    front.plate(softened({{-2.2, -1.9}, {2.2, -1.9}, {1.7, 0.5}, {0, 2}, {-1.7, 0.5}}, 1), {0, -0.2}, 0.3, 1.1, 0.5, mid, 0.4);
    front.ball({0, -0.5, 1.2}, {0.9, 0.8, 0.5}, pale);
    for (const double turn : {-1.1, 1.1}) {
        const auto at = [&](double far, double z) { return Vector{kMiddle + std::sin(turn) * far, kDown + std::cos(turn) * far * 0.96, z}; };
        to.rod({{at(5.7, 8.8), 0.5}, {at(5.5, 7), 0.9}, {at(5.5, 5), 0.5}}, mid);
    }
    to.turned(kMiddle, kDown, {{7.2, 11.4}, {7.9, 12}, {7.9, 13.6}, {7.2, 14.2}, {0.1, 14.3}}, mid, 0.96);
    to.turned(kMiddle, kDown, {{7.7, 13.2}, {7.9, 13.7}, {7.3, 14.2}}, pale, 0.96);
    // A shell holds the pearl: its back stands, its front is low.
    const auto shell = [](double across, double below, double thick) {
        const double turn = across * 2 * kPi, back = 0.5 - 0.5 * std::cos(turn), wave = 0.5 + 0.5 * std::cos(turn * 7);
        const double far = 6.6 - thick - below * 2.2 - 0.5 * wave * (1 - below), high = 14 + (2.2 + 6.6 * back + 0.8 * wave) * (1 - below);
        return Vector{kMiddle + std::sin(turn) * far, kDown + std::cos(turn) * far, high};
    };
    to.surface(12, 3, body, [&](double across, double below) { return shell(across, below, 0); });
    to.surface(12, 3, mid, [&](double across, double below) { return shell(1 - across, below, 0.35); });
    to.turned(kMiddle, kDown, {{3.4, 15.5}, {4.8, 17.3}, {5.4, 19.6}, {5, 21.8}, {3.8, 23.5}, {2, 24.6}, {0.05, 25}}, pearl);
    to.ball({kMiddle - 1.6, kDown + 2.2, 23}, {1.3, 1.1, 0.8}, shine);
    std::vector<Modeller::Knot> edge;
    for (int i = -4; i <= 4; i++) {
        const double turn = i * 0.34;
        edge.push_back({{kMiddle + std::sin(turn) * 6.7, kDown + std::cos(turn) * 6.7, 14.6 + (i % 2 ? 1.5 : 0.7)}, 0.6});
    }
    to.rod(edge, mid);
}

// A block of pale crystal that stands with one edge to the front. A collar with four tongues holds it on ribs of grey stone. Two black lines run
// down to that edge like a stern brow.
void add_crystal(Modeller& to) {
    const Paint black{7, 29, Matter::kStone, 0.4}, grey = wall_paint(11, 4, 0.86), floor{1, 30, Matter::kStone, 0.9}, olive{1, 16, Matter::kStone, 0.92}, tan{3, 12, Matter::kCrystal, 0.94, 0.7}, pale{7, 4, Matter::kCrystal, 0.98}, edge{3, 12, Matter::kStone, 0.98};
    constexpr double kDown = 24, kDeep = 0.9, kHigh = 30, kCollar = 20.4;
    // On one of the two sides that one sees: from the edge in front to the one beside, so far out and so high
    const auto on_side = [&](double side, double part, double radius, double z) { return Vector{kMiddle + side * radius * part, kDown + radius * kDeep * (1 - part), z}; };
    const auto add_layer = [&](double radius, double from, double until, double round, const Paint& paint) {
        to.plate({{kMiddle, kDown - radius * kDeep}, {kMiddle + radius, kDown}, {kMiddle, kDown + radius * kDeep}, {kMiddle - radius, kDown}}, {kMiddle, kDown}, from, until, round, paint);
    };
    add_footing(to, 1, floor);
    for (int i = 0; i < 3; i++) {
        const double low = 0.8 + i * 3;
        add_layer(7.2, low, low + 1.2, 0.1, black);
        add_layer(8 - i * 0.15, low + 1, low + 3, 0.8, grey);
    }
    add_layer(6.9, 9.6, kCollar - 2.6, 0.1, black);
    for (const double side : {-1.0, 1.0}) {
        struct Tongue {
            double from, until, low;
        };
        for (const Tongue& tongue : {Tongue{0.7, 0.98, 11.4}, Tongue{0.08, 0.5, 10.2}}) {
            const auto place = [&](double across, double above) {
                const double narrow = 0.16 * (1 - above) * (1 - above), part = tongue.from + (tongue.until - tongue.from) * (narrow + across * (1 - 2 * narrow));
                return on_side(side, side < 0 ? tongue.until + tongue.from - part : part, 7.7 - 0.5 * (1 - above), tongue.low + (kCollar - 2.8 - tongue.low) * above);
            };
            to.mantle(2, 3, olive, place);
            to.rod({{place(side < 0 ? 0.9 : 0.1, 0.12) + Vector{0, 0.4, 0}, 0.2}, {place(side < 0 ? 0.94 : 0.06, 0.6) + Vector{0, 0.4, 0}, 0.36}, {place(side < 0 ? 0.94 : 0.06, 0.98) + Vector{0, 0.4, 0}, 0.36}}, edge);
        }
    }
    add_layer(8.1, kCollar - 3.2, kCollar, 0.8, olive);
    for (const double side : {-1.0, 1.0}) to.rod({{on_side(side, 0.99, 7.9, kCollar - 0.2), 0.36}, {on_side(side, 0.01, 7.9, kCollar - 0.2), 0.36}}, edge);
    add_layer(7.4, kCollar - 0.4, kCollar + 2, 0.1, black);
    to.rod({{{kMiddle, kDown + 8.1 * kDeep, kCollar + 0.2}, 0.9}, {{kMiddle, kDown + 8.1 * kDeep, kCollar - 3.4}, 1}}, black);
    // Its sides are dull but for a band below its top, and that shines within dull edges.
    add_layer(6.8, kCollar + 1.8, kHigh, 0.5, tan);
    add_layer(6.4, kHigh - 0.3, kHigh + 0.2, 0.2, pale);
    for (const double side : {-1.0, 1.0}) {
        to.rod({{on_side(side, 0.97, 6.8, kHigh - 1.7), 0.3}, {on_side(side, 0.6, 6.8, kHigh - 1.8), 0.5}, {on_side(side, 0.05, 6.8, kHigh - 1.7), 0.3}}, pale);
        to.rod({{on_side(side, 0.99, 6.8, kHigh), 0.32}, {on_side(side, 0.01, 6.8, kHigh), 0.32}}, olive);
    }
}

}  // namespace

Model find_pillar_model(int kind, bool is_other) {
    constexpr int kPrison = 2, kTemple = 8, kFortress = 11;
    if (!is_other) return add_square_pillar;
    return kind <= kPrison ? add_knight : kind == kTemple ? add_pearl : kind == kFortress ? add_crystal : add_square_pillar;
}

}  // namespace beyond
