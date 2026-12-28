#include "view/lanterns.h"

#include <cmath>
#include <vector>

#include "view/fires.h"
#include "view/gleams.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;

constexpr double kGround = kLowerFloor;
constexpr double kSag = 7;      // so much lower a cord is in its middle than between its ends
constexpr int kOfCord = 3;      // so many lanterns hang on one
constexpr double kBelow = 6.2;  // the middle of one below its cord
constexpr uint8_t kHangs = kLies;  // Light passes below what hangs in the air. Shadows would take it for something that stands there (height_map.h).

// Poles stand in the fences beside two houses and in the hedge, and on two corners of the jeweller's roof. The gate needs none.
struct Pole {
    double x, y, foot, top;
};
constexpr double kHigh = 29, kOnRoof = 2;
constexpr Pole kPoles[] = {{149, 351, kGround, kHigh}, {149, 447, kGround, kHigh}, {381, 367, kGround, kHigh}, {402, 432, kGround, kHigh}, {220, 349, kOnRoof, kHigh}, {308, 349, kOnRoof, kHigh}};
struct Cord {
    Vector from, to;
};
constexpr Cord kCords[] = {
    {{149, 351, kHigh}, {220, 349, kHigh}}, {{308, 349, kHigh}, {381, 367, kHigh}}, {{149, 447, kHigh}, {219, 490, 32}}, {{309, 490, 32}, {402, 432, kHigh}},
};

Vector on_cord(const Cord& cord, double part) {
    return {cord.from.x + (cord.to.x - cord.from.x) * part, cord.from.y + (cord.to.y - cord.from.y) * part, cord.from.z + (cord.to.z - cord.from.z) * part - 4 * kSag * part * (1 - part)};
}

// Oiled paper between ribs all around, and two lids of wood. Its flame is seen through what faces the eye, and less of it at its sides and its upper end.
void add_lantern(Modeller& to, const Vector& at, bool red, double sleeps) {
    constexpr int kPanels = 5;        // on each half
    constexpr double kPi = 3.14159265358979;
    struct Ring { double radius, z, light; };
    constexpr Ring kRings[] = {{2.1, -3.7, 0.86}, {3.4, -2.2, 1.0}, {3.9, -0.1, 0.92}, {3.4, 2.0, 0.70}, {2.2, 3.6, 0}};
    const Paint wood = painted(Box::kUmber, Matter::kWood, 0.9, 0.8, kHangs);
    const double z = at.z - kBelow;
    const auto on = [&](double part, double radius, double up) {
        const double angle = kPi * (1 - part);
        return Vector{at.x + std::cos(angle) * radius, at.y + std::sin(angle) * radius, z + up};
    };
    to.rod({{{at.x, at.y, at.z}, 0.3}, {{at.x, at.y, z + 4.4}, 0.3}}, wood);
    to.turned(at.x, at.y, {{0.01, z - 4.8}, {1.6, z - 4.8}, {2.1, z - 4.1}, {2.1, z - 3.6}}, wood);
    for (int row = 0; row < 4; row++) {
        const Ring &low = kRings[row], &high = kRings[row + 1];
        for (int i = 2 * kPanels - 1; i >= 0; i--) {  // The half that a camera in the south never sees comes first.
            const double from = static_cast<double>(i) / kPanels, till = static_cast<double>(i + 1) / kPanels, faces = std::fabs(std::sin(kPi * (from + till) / 2));
            to.surface(1, 1, of_window(painted(red ? Box::kEmber : Box::kDimGlow, Matter::kFire, low.light * (0.55 + 0.45 * faces)), sleeps), [&](double across, double below) {
                const Ring& ring = below < 0.5 ? high : low;
                return on(from + (till - from) * across, ring.radius, ring.z);
            });
        }
    }
    to.turned(at.x, at.y, {{2.5, z + 3.4}, {2.5, z + 4.1}, {1.3, z + 4.8}, {0.01, z + 4.9}}, wood);
}

class Hanger {
public:
    Hanger(PropBuilder& builder, Props& props, bool fine) : builder_(builder), props_(props), fine_(fine) {}
    void add(const Pole& pole);
    void add(const Cord& cord, int number);

private:
    template <typename Build>
    void put(double y, double x, Build&& build);

    PropBuilder& builder_;
    Props& props_;
    const bool fine_;
};

// A piece of its own, which is drawn after everything that stands further back.
template <typename Build>
void Hanger::put(double y, double x, Build&& build) {
    std::vector<Corner> corners;
    Modeller to(space_on_floor(props_.x, props_.y, 0, 0, 0), fine_, corners);
    build(to, corners);
    const double line = props_.y + y;
    builder_.add_body({Props::kOnLower, builder_.row_of(line), PropBuilder::kRoofTurn, line, props_.x + x}, corners);
}

void Hanger::add(const Pole& pole) {
    put(pole.y + 1, pole.x, [&](Modeller& to, std::vector<Corner>&) {
        to.rod({{{pole.x, pole.y, pole.foot}, 1.1}, {{pole.x, pole.y, pole.top + 1}, 0.8}}, painted(Box::kBark, Matter::kWood, 1.2, 0.8));
        to.ball({pole.x, pole.y, pole.top + 1.8}, {1.5, 1.5, 1.4}, painted(Box::kGold, Matter::kGold));
    });
}

void Hanger::add(const Cord& cord, int number) {
    constexpr double kGlow = 10, kPool = 30;
    const Paint rope = painted(Box::kDark, Matter::kCloth, 0.9, 0.75, kHangs);
    for (int i = 0; i <= kOfCord; i++) {
        const double from = static_cast<double>(i) / (kOfCord + 1), till = static_cast<double>(i + 1) / (kOfCord + 1);
        const Vector a = on_cord(cord, from), b = on_cord(cord, (from + till) / 2), c = on_cord(cord, till);
        put(std::max(a.y, c.y), b.x, [&](Modeller& to, std::vector<Corner>&) { to.rod({{a, 0.35}, {b, 0.35}, {c, 0.35}}, rope); });
        if (i == kOfCord) break;
        const bool red = (i + number) % 2 > 0;
        // The paper, the air around it and the light on the snow breathe as its flame does.
        const double sleeps = Burning::last_with(number * kOfCord + i);
        const auto glow = [&](Box::Colour colour, double strong) { return of_window(painted(colour, Matter::kShade, strong), sleeps); };
        const Vector middle{c.x, c.y, c.z - kBelow};
        put(c.y + 1, c.x, [&](Modeller& to, std::vector<Corner>& corners) {
            add_lantern(to, c, red, sleeps);
            // The air around it, as the camera sees it
            add_gleam(corners, Vector{props_.x + middle.x, props_.y + middle.y + 4, middle.z + 4}, {kGlow, 0, 0}, {0, -kGlow * 0.829, kGlow * 0.559}, glow(red ? Box::kEmber : Box::kDimGlow, 0.45));
        });
        // And the snow below it
        put(c.y - kPool * 0.8, c.x, [&](Modeller&, std::vector<Corner>& corners) {
            add_gleam(corners, Vector{props_.x + c.x, props_.y + c.y, kGround + 0.3}, {kPool, 0, 0}, {0, -kPool * 0.8, 0}, glow(Box::kDimGlow, 0.12));
        });
        if (i == kOfCord / 2) props_.fires.push_back({props_.x + middle.x, props_.y + middle.y, middle.z, 0, true, RoomFire::kLantern, sleeps});
    }
}

}  // namespace

void hang_lanterns(PropBuilder& builder, Props& props, bool fine) {
    if (!props.evening || !props.pole.there) return;
    Hanger hanger(builder, props, fine);
    for (const Pole& pole : kPoles) hanger.add(pole);
    int number = 0;
    for (const Cord& cord : kCords) hanger.add(cord, number++);
}

}  // namespace beyond
