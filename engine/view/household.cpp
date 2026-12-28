#include "view/household.h"

#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/houses.h"
#include "view/leaves.h"
#include "view/paint_box.h"

namespace beyond {

// Houses of the same colour differ in their signs and the number of bays or rows of their roofs.
Home home_of(const House& house) {
    if (house.door < 0) return Home::kNone;
    switch (house.front) {
        case House::Front::kGolden: return Home::kJeweller;
        case House::Front::kRubble: return house.open ? Home::kSmith : house.overgrown() ? Home::kBilly : Home::kScholar;
        case House::Front::kBlocks: return house.open ? Home::kMerv : Home::kGardener;
        case House::Front::kPlaster:
            if (house.grows_herbs()) return Home::kDoris;
            if (house.cover == House::Cover::kRed) return house.open ? Home::kMarket : Home::kPotter;
            if (house.cover == House::Cover::kGreen) return Home::kArcade;
            if (house.cover == House::Cover::kBlue) return house.columns > 12 ? Home::kPub : house.rows > 6 ? Home::kLibrary : Home::kPete;
            return Home::kNone;
    }
    return Home::kNone;
}

namespace {

using Box = PaintBox;
using Paint = Modeller::Paint;
constexpr double kPi = 3.14159265358979323846;

Paint timber(double light = 1) { return painted(Box::kBark, Matter::kWood, light); }
Paint iron(double light = 1) { return painted(Box::kSoot, Matter::kIron, light); }
Paint twine(double light = 1) { return painted(Box::kStraw, Matter::kCloth, light); }

// A few rings, from the edge against the wall or sill to the face of the object.
void rings(Modeller& to, int steps, double x, double y, std::initializer_list<Modeller::Ring> shape, const Paint& paint, double flat = 1) {
    const int rows = static_cast<int>(shape.size()) - 1;
    to.mantle(steps, rows, paint, [&](double around, double up) {
        const auto ring = shape.begin()[std::lround(up * rows)];
        const double turn = 2 * kPi * around;
        return Vector{x + ring.radius * std::sin(turn), y + ring.radius * flat * std::cos(turn), ring.z};
    });
}

// The brim, the rounded crown and a faded blue ribbon.
void straw_hat(Modeller& wall, double x) {
    const int steps = wall.is_fine() ? 16 : 8;
    rings(wall, 4, x, -18.38, {{0.46, 0}, {0.6, 2.73}, {0, 2.73}}, timber(), 0.75);
    const auto straw = painted(Box::kStrawInside, Matter::kSand, 0.88);
    // It hangs a little askew. One side of the brim curls up and the other dips.
    const auto at = [&](double dx, double dy, double out) {
        const double curl = 0.014 * dx * dy + 0.006 * (dy * dy - dx * dx);
        return Vector{x + dx + 0.16 * out, -13.6 + 0.69 * (dy - 0.12 * out - 0.013 * dx * dx), 2.33 - 0.048 * dx + 0.09 * dy + curl + out};
    };
    const auto round = [&](double around, double radius, double out) {
        return at(radius * std::sin(2 * kPi * around), radius * std::cos(2 * kPi * around), out);
    };
    wall.surface(steps, 1, straw, [&](double around, double in) { return round(around, 7.3 - 3.5 * in, -1.32 * in); });
    wall.surface(steps, 1, straw, [&](double around, double across) { return round(around, 4 + 3.3 * across, 0.32 * (1 - across)); });
    wall.surface(steps, 1, painted(Box::kSlate, Matter::kCloth), [&](double around, double down) { return round(around, 2.92 + 1.08 * down, 1.24 - 0.92 * down); });
    // Bend a single patch over the crown, so the light has no seam at its pole.
    wall.surface(steps / 4, steps / 4, straw, [&](double across, double down) {
        const double u = 2 * across - 1, v = 2 * down - 1;
        const double dx = std::sin(u * kPi / 4) * std::cos(v * kPi / 4), dy = std::sin(v * kPi / 4) * std::cos(u * kPi / 4);
        const double height = std::cos(u * kPi / 2) * std::cos(v * kPi / 2);
        const double span = 2.92 * std::sqrt(2.0);
        return at(span * dx, span * dy, 1.24 + 1.85 * height);
    });
}

// A loose end hangs down the front of the coil.
void coil(Modeller& wall, double x) {
    wall.rod({{{x, -15.1, 0.5}, 0.49}, {{x, -15.5, 4.3}, 0.64}}, timber());
    const int count = wall.is_fine() ? 3 : 2;
    for (int i = 0; i < count; i++) {
        wall.cord(oval({x + (i - 1) * 0.24, -10.9 - 0.43 * i}, 4.64 - i * 0.94, 5.84 - i * 0.57, wall.is_fine() ? 16 : 10), 1.64 + 0.74 * i, 0.43, twine(0.82 + 0.09 * i));
    }
    wall.rod({{{x + 1.4, -15.9, 3.3}, 0.42}, {{x + 2.7, -13, 3.8}, 0.5}, {{x + 2.1, -8, 4.1}, 0.44}, {{x + 2.8, -4.1, 4.1}, 0.37}}, twine());
}

void horseshoe(Modeller& wall, double x, double high, double out) {
    const auto at = [&](double side, double above) { return Vector{x + side, -high - above, out}; };
    wall.rod({{at(-2.2, 1.91), 0.72}, {at(-2.8, -0.5), 0.61}, {at(-2.0, -1.73), 0.65}, {at(0, -2.25), 0.72}, {at(2.0, -1.73), 0.65}, {at(2.8, -0.5), 0.61}, {at(2.2, 1.91), 0.72}}, iron());
    for (const double side : {-1.0, 1.0}) wall.ball(at(2.41 * side, 1.19) + Vector{0, 0, 0.6}, {0.31, 0.25, 0.2}, painted(Box::kIron, Matter::kIron));
}

void tongs(Modeller& wall) {
    for (const double side : {-1.0, 1.0}) {
        wall.rod({{{17.5 + side * 0.84, -6.1, 2}, 0.46}, {{17.5 + side * 1.92, -7.5, 2}, 0.37}, {{17.5, -9.7, 2 + side * 0.28}, 0.49}, {{17.5 - side * 2.8, -19.34, 1.7}, 0.37}}, iron());
    }
    wall.rod({{{17.5, -9.7, 0.05}, 0.49}, {{17.5, -9.7, 2.95}, 0.55}}, painted(Box::kIron, Matter::kIron));
}

// One string of onions on the end of a beam, plaited together by their tops.
void onions(Modeller& to, double x, double line) {
    const double y = line + 2.3;
    to.rod({{{x, line, 22.5}, 0.39}, {{x, y, 22.7}, 0.4}, {{x + 0.24, y, 14}, 0.26}}, twine(0.81));
    for (int i = 0; i < 7; i++) {
        const double side = i == 6 ? 0 : i % 2 ? 1 : -1;
        const double a = x + side * (0.87 + chance(i, 0, 46) * 0.53), z = 19.7 - 1.22 * i;
        to.turned(a, y + 0.3 * (i % 3), {{0.21, z - 1.14}, {1.19, z - 0.73}, {1.31, z}, {0.43, z + 0.9}, {0.17, z + 1.53}}, painted(i % 3 == 0 ? Box::kRose : Box::kHoney, Matter::kSand, 0.82 + i * 0.024));
    }
}

// A tin lantern with a loop above its cap. The panes stand between the four ribs.
void lantern(Modeller& to, double x, double line, double high, bool lit, double sleeps, bool violet = false) {
    const double y = line + 3.14;
    const auto at = [&](double above, double out) { return Vector{x, line + out, high + above}; };
    to.rod({{at(5.1, 0), 0.38}, {at(5.1, 3.23), 0.39}, {at(4.21, 3.14), 0.21}}, iron());
    to.upright({x, y, high}).cord(oval({0, -3.74}, 0.85, 0.75, 8), 0, 0.18, iron());
    to.turned(x, y, {{1.44, high - 2.62}, {2.04, high - 2.31}, {1.65, high - 1.85}}, iron());
    const Paint pane = lit ? of_window(painted(violet ? Box::kPaleAmethyst : Box::kDimGlow, Matter::kFire), sleeps) : painted(violet ? Box::kAmethyst : Box::kHoney, Matter::kGlass, 0.84);
    to.mantle(4, 1, pane, [&](double around, double above) {
        const double a = (2 * around + 0.25) * kPi;
        return Vector{x + 1.67 * std::sin(a), y + 1.67 * std::cos(a), high - 1.85 + 3.77 * above};
    });
    for (const double side : {-1.0, 1.0}) {
        for (const double out : {-1.0, 1.0}) {
            const double a = x + side * 1.2, b = y + out * 1.2;
            to.rod({{{a, b, high - 2}, 0.18}, {{a, b, high + 2}, 0.18}}, iron());
        }
    }
    to.turned(x, y, {{2.08, high + 1.89}, {2.13, high + 2.16}, {0.59, high + 3.08}, {0.31, high + 3.36}}, iron());
    // Usually it is lit when the lamps behind the windows are, and by day one sees nothing of that.
    const auto glow = [&](double strong) { return painted(violet ? Box::kAmethyst : Box::kHoney, Matter::kShade, strong); };
    to.upright({x, y + 1.44, high}).gleam({}, {4.7, 0, 0}, {0, 4.2, 0}, lit ? glow(0.44) : of_window(glow(0.18), sleeps, true));
}

// Glazed rims on the board, feet up. In the pub it is the handles that catch the light.
void crockery(Modeller& to, double x, double line, bool mugs) {
    const double y = line + 3.49;
    for (int i = -1; i <= 1; i++) {
        const double a = x + i * 4.27;
        const Paint clay = painted(i == 0 ? Box::kWarmCream : mugs ? Box::kWornCopper : Box::kRose, Matter::kClay, 0.88);
        if (mugs) {
            to.turned(a, y, {{1.32, 7.15}, {1.19, 9.91}, {1.04, 10.02}}, clay);
            to.upright({a, y, 8.53}).cord(oval({1.37, 0}, 0.74, 0.83, 8), 0, 0.19, clay);
        } else {
            const double r = i ? 1.77 : 1.91;
            if (to.is_fine()) rings(to, 9, a, y, {{r, 7.15}, {r - 0.22, 8.07}, {0.79, 8.68}, {0.73, 8.97}, {0, 8.97}}, clay);
            else rings(to, 6, a, y, {{r, 7.15}, {0.76, 8.88}, {0, 8.88}}, clay);
        }
    }
}

void fishing_net(Modeller& wall, double x) {
    // Hung from opposite ends of the sill and gathered towards the middle.
    for (const double side : {-1.0, 1.0}) {
        wall.rod({{{x + side * 7.7, -6.11, 3.6}, 0.23}, {{x + side * 7.7, -6.01, 4.62}, 0.3}}, timber());
    }
    const auto at = [&](double u, double v) {
        const double sag = (1 - u * u) * 1.6;
        return Vector{x + 7.7 * u, -6.14 + sag + 3.18 * v, 4.29 - 0.94 * v + 0.24 * sag};
    };
    for (int j = -4; j <= 4; j++) {
        for (const double side : {-1.0, 1.0}) {
            if (j * side >= 4) continue;
            const double part = j * side == 3 ? 0.5 : 1.0;
            wall.surface(2, 1, twine(0.94), [&](double along, double down) {
                return at(j * 0.25 + 0.5 * side * along * part, along * part) + Vector{(0.5 - down) * 0.22, 0, 0.07 * side};
            });
        }
    }
    std::vector<Modeller::Knot> top;
    for (int j = -4; j <= 4; j++) {
        const Vector knot = at(j * 0.25, 0);
        top.push_back({knot, 0.25});
        if (j % 2) wall.ball(knot, {0.64, 0.46, 0.67}, painted(j < 0 ? Box::kRust : Box::kCream, Matter::kWood));
    }
    wall.rod(top, twine());
}

void pennants(Modeller& wall, double x) {
    const auto at = [&](double u) { return Vector{x + 14 * u, -22.6 - 1.65 * u * u, 3.35 - 1.25 * u * u}; };
    wall.surface(10, 1, twine(0.79), [&](double along, double down) { return at(2 * along - 1) + Vector{0, (down - 0.5) * 0.42, 0}; });
    constexpr Box::Colour kFlags[] = {Box::kRed, Box::kHoney, Box::kSlate, Box::kGreen, Box::kRed};
    for (int i = 0; i < 5; i++) {
        wall.surface(2, 1, painted(kFlags[i], Matter::kCloth), [&](double along, double down) {
            return at((i - 2) * 0.38 + (along - 0.5) * (0.31 - 0.28 * down)) + Vector{0.51 * down, 2.8 * down, 0.46 * down};
        });
    }
}

constexpr double kSoil = 3.7, kOut = 3.2;
void flowerpots(Modeller& to, const House& house, double line) {
    for (const int x : house.windows) {
        const double y = line + kOut;
        const Paint clay = painted(Box::kSpice, Matter::kClay, 0.82);
        rings(to, to.is_fine() ? 7 : 5, x, y, {{1.66, 0}, {2.38, kSoil}}, clay);
        rings(to, to.is_fine() ? 7 : 5, x, y, {{2.38, kSoil}, {0, kSoil + (house.snows ? 1.05 : -0.07)}},
              house.snows ? painted(Box::kSnow, Matter::kRough) : painted(Box::kUmber, Matter::kEarth, 0.65));
    }
}

}  // namespace

void add_household(Modeller& to, const House& house, double line) {
    Modeller wall = to.upright({0, line, 0});
    const bool lit = house.glow == House::kBright;
    const double middle = house.wide() / 2;
    switch (home_of(house)) {
        case Home::kPotter: crockery(to, middle + 28, line, false); break;
        case Home::kScholar: straw_hat(wall, 18); break;
        case Home::kGardener: flowerpots(to, house, line); break;
        case Home::kBilly:
            horseshoe(wall, middle, 22.26, 2.77);
            coil(wall, 18);
            break;
        case Home::kLibrary: lantern(to, 9.7, line, 14, lit, house.lantern(0)); break;
        case Home::kArcade: pennants(wall, middle); break;
        case Home::kPub:
            for (const int side : {0, 1}) lantern(to, middle + (2 * side - 1) * 42, line, 15, lit, house.lantern(side));
            crockery(to, middle - 28, line, true);
            break;
        case Home::kMarket: onions(to, middle + 42, line); break;
        case Home::kSmith:
            tongs(wall);
            horseshoe(wall, 26, 15, 1.18);
            break;
        case Home::kMerv:
            lantern(to, 67, line, 14, lit, house.lantern(0), true);
            wall.rod({{{29, -18.4, 0.43}, 0.37}, {{29, -18.4, 3.33}, 0.51}}, timber());
            break;
        case Home::kPete:
            fishing_net(wall, middle + 28);
            lantern(to, 86.38, line, 13.3, lit, house.lantern(0));
            break;
        default: break;
    }
}

void add_flowers(Leaves& leaves, const ModelSpace& space, const House& house, double line, bool fine) {
    const bool dry = home_of(house) == Home::kMerv;
    if (house.snows && !dry) return;
    for (const int x : house.windows) {
        const Vector soil = space.place(dry ? Vector{29, line + 2.6, 18.45} : Vector{static_cast<double>(x), line + kOut, kSoil - 0.1});
        const auto blade = [&](Vector root, Vector stem, double width, double tone) {
            PlantCorner leaf;
            leaf.colours = dry ? kDryColours : kBushColours;
            leaf.form = width > 1 ? LeafForm::kSprig : LeafForm::kPointed;
            leaf.light = 0.69 + 0.33 * tone;
            leaf.own = tone;
            const Vector way = unit(stem);
            leaves.add({leaf, soil + root, way, unit(kPlantEye - way * dot(way, kPlantEye)), length(stem), width / length(stem), 0.09});
        };
        for (int i = 0; i < (fine ? 31 : 17); i++) {
            const double turn = i * 2.4, own = chance(house.seed, x, i), radius = 1.93 + 1.43 * own;
            const Vector across{std::cos(turn), std::sin(turn) * 0.71, 0};
            const Vector root = across * (dry ? 0.24 : 0.63);
            if (i < 6) {
                const Vector tip = across * (dry ? radius * 0.74 : radius) + Vector{0, 0, dry ? -7.76 + 2.58 * own : 5.29 - 2.67 * own};
                blade(root, tip - root, dry ? 0.53 : 0.29, own);
                PlantCorner flower;
                flower.shape = PlantShape::kBlossom;
                flower.colours = dry ? kVioletColours : (i + x / 16) % 3 ? kRedColours : kYellowColours;
                leaves.add_blossom(flower, soil + tip, unit({0.52 * across.x, 1, dry ? -0.24 : 0.41}), dry ? 1.13 : 1.23);
            } else {
                blade(root, across * radius + Vector{0, 0, dry ? -5.81 + 2 * own : 3.76 - 3.52 * own}, dry ? 1.35 : 1.92, own);
            }
        }
        if (dry) break;
    }
}

}  // namespace beyond
