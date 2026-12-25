#include "view/clipped.h"

#include "view/chance.h"
#include "view/leaves.h"
#include "view/snow_leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one twig to the next, so that they never stand in rows
constexpr double kFar = 1000;                      // behind everything
constexpr Vector kTop{0, 0.371, 0.929};            // The shears went around this place, which one sees in the middle of the dome.

class Clipped {
public:
    Clipped(const Tree& tree, int seed) : tree_(tree), seed_(seed), size_(0.97 + 0.06 * own(1)), tone_(own(2) - 0.5) {}
    std::vector<Corner> grow();

private:
    struct Dome {
        double north, size;
        int first;       // of its numbers
        double nearer;   // Whatever stands further south comes later.
    };
    // What the shears have made of a place: how deep it is cut, from 0 to 1, and how light it is, from -1 to 1
    struct Cut {
        double groove = 0, tone = 0;
    };
    double own(int which) const { return chance(seed_, which, 218); }  // a number from 0 to 1 that stays the same
    double lump(const Vector& way) const;
    Cut cut_at(const Vector& way) const;
    PlantCorner start() const;
    void add_dome(const Dome& dome);
    void add_stakes(const Dome& dome);
    void add_twig(const Dome& dome, int which, const Vector& way);
    SnowyDome snow_on(const Dome& dome) const;

    const Tree& tree_;
    const int seed_;
    const double size_, tone_;  // no two are the same
    Leaves leaves_;
};

PlantCorner Clipped::start() const {
    PlantCorner corner;
    corner.x = tree_.middle;
    corner.high = static_cast<int>(tree_.high);
    corner.colours = tree_.colours;
    corner.form = LeafForm::kSprig;
    corner.sway = 0.80;
    return corner;
}

std::vector<Corner> Clipped::grow() {
    constexpr double kSmaller = 0.94;
    if (tree_.behind > 0) add_dome({tree_.behind, kSmaller, 9000, 0});
    add_dome({0, 1, 100, tree_.behind > 0 ? kFar * 2 : 0});
    return leaves_.take();
}

void Clipped::add_dome(const Dome& dome) {
    const double over = tree_.blooms ? 1.9 : 2.2, each = tree_.blooms ? 0.62 : 0.36;  // So many lie over each other, and so much of its square each one covers.
    const double radius = tree_.radius * size_ * dome.size;
    if (tree_.tub <= 0) add_stakes(dome);
    leaves_.add_dark(start(), {0, -dome.north, -1}, radius * 0.93, dome.nearer - kFar);
    const int count = static_cast<int>(2 * kPi * radius * radius * over / (tree_.leaf * tree_.leaf * each));
    const Vector aside{1, 0, 0}, above = cross(kPlantEye, aside);
    for (int i = 0; i < count; i++) {
        const int which = dome.first + i * 9;
        const double up = 1 - 1.12 * (i + own(which)) / count, turn = i * kTurn + 0.7 * own(which + 1), flat = std::sqrt(std::max(1 - up * up, 0.0));
        add_twig(dome, which, kPlantEye * up + aside * (std::cos(turn) * flat) + above * (std::sin(turn) * flat));
    }
    if (tree_.snows) add_snow(leaves_, snow_on(dome));
}

SnowyDome Clipped::snow_on(const Dome& dome) const {
    const double size = size_ * dome.size;
    SnowyDome snow{start(), {0, -dome.north, 0}, tree_.radius * size, tree_.rise * size};
    snow.like.flex = tree_.soft;
    snow.nearer = dome.nearer + 1.6;
    snow.seed = seed_ + dome.first;
    return snow;
}

// Short ones hold what has no tub, all around its foot.
void Clipped::add_stakes(const Dome& dome) {
    constexpr double kEach = 0.62, kHalf = 1.0, kTall = 4.4;  // from one to the next, as an angle, and the size of one
    const double radius = tree_.radius * size_ * dome.size, foot = -tree_.high * 0.60;
    for (int i = -2; i <= 2; i++) {
        const double turn = i * kEach, x = std::sin(turn) * radius * 0.90, y = std::cos(turn) * radius * 0.88 - dome.north, lean = std::sin(turn) * 0.5;
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            const double aside = k == 1 || k == 2 ? 1 : -1, up = k < 2 ? 1 : 0;
            PlantCorner& corner = corners[k] = start();
            corner.shape = PlantShape::kStave;
            corner.colours = kBarkColours;
            corner.own = 0.62 + 0.30 * own(40 + i);
            corner.sway = 0;
            corner.x += x + aside * kHalf + lean * up;
            corner.y = y;
            corner.z = foot + up * kTall;
            corner.turned_x = aside * 0.5 + std::sin(turn) * 0.4;
            corner.turned_y = 0.75;
            corner.light = 0.55 + 0.35 * up;
            corner.across = aside;
            corner.along = 1 - up;
        }
        leaves_.add(dome.nearer - kFar * 1.1 + y, corners);
    }
}

// It is never quite round: soft waves over all of it, from -1 to 1.
double Clipped::lump(const Vector& way) const {
    return 0.5 * std::sin(way.x * 4.1 + own(3) * 6) + 0.5 * std::sin(way.y * 3.7 - way.z * 2.9 + own(4) * 6);
}

// As the game draws them. All distances are parts of the radius.
Clipped::Cut Clipped::cut_at(const Vector& way) const {
    const double high = dot(way, kTop), out = std::sqrt(std::max(1 - high * high, 0.0));
    if (tree_.tub <= 0) {
        if (tree_.behind > 0) return {0, 1.6 * softly(0.74, 0.50, out) - 0.9};
        // Bands go around the small one, and its tip is nearly white.
        return {0, way.z > 0.93 ? 1.5 : 0.85 * std::cos((way.z - 0.84) * 2 * kPi / 0.46)};
    }
    constexpr double kRing = 0.33, kWide = 0.17, kLight = 0.78;  // the middle of the ring that is cut into it, half its width, and how far the light one reaches around it
    const double groove = high < 0 ? 0 : 1 - softly(0.35, 1.0, std::fabs(out - kRing) / kWide);
    double reach = kLight;
    if (tree_.blooms) reach += 0.16 * std::cos(std::atan2(way.x, way.z * kTop.y - way.y * kTop.z) * tree_.boughs[0]);  // One ray of the star points to the north.
    return {groove, 1.7 * softly(reach + 0.04, reach - 0.04, out) - 1.5 * groove - 0.85};
}

void Clipped::add_twig(const Dome& dome, int which, const Vector& way) {
    const auto chances = [&](int salt) { return own(which + 2 + salt); };
    const Cut cut = cut_at(way);
    const double waves = lump(way), order = chances(6);
    const double radius = tree_.radius * size_ * dome.size * (0.96 + 0.03 * order + 0.015 * waves - 0.15 * cut.groove);
    const Vector root{way.x * radius, way.y * radius - dome.north, way.z * radius * (way.z > 0 ? tree_.rise / tree_.radius : 0.65)};
    const Vector outline = way - kPlantEye * dot(way, kPlantEye), aside = unit(cross(way, Vector{0.3, 0.9, 0.1})), above = cross(way, aside);
    const double edge = softly(0.70, 1.0, length(outline)), turn = chances(1) * 2 * kPi, sunny = dot(way, kPlantLight), nearer = dome.nearer + dot(root, kPlantEye);
    // Whatever the colour, the light falls on the top, and the foot is dark.
    PlantCorner like = start();
    like.light = (0.12 + 0.88 * softly(-0.30, 0.85, sunny)) * softly(-0.75, 0.42, way.z) * (1 - 0.55 * cut.groove) * (0.70 + 0.30 * order);
    like.flex = tree_.soft;
    like.bough = static_cast<int>((std::atan2(way.y, way.x) / kPi + 1) * 3) * 5;
    // Below the edge of the snow it is dark.
    if (tree_.snows) like.light *= 1 - 0.35 * softly(0.22, 0.02, snow_on(dome).line_at(std::atan2(way.y, way.x)) - way.z);
    const bool berries = tree_.snows && tree_.blooms;
    if (tree_.blooms && !(berries && chances(7) < 0.45)) {
        // Small blossoms, each a little aside of the next, and between them it is dark.
        like.shape = PlantShape::kBlossom;
        like.colours = tree_.blossoms;
        like.own = std::clamp(0.44 + 0.08 * tone_ + 0.04 * waves + 0.42 * cut.tone + 0.14 * (chances(4) - 0.5), 0.0, 1.0);
        const Vector faces = unit(way + aside * (0.7 * (chances(2) - 0.5)) + above * (0.7 * (chances(3) - 0.5)) + outline * (0.25 * edge));
        const double half = tree_.leaf * (0.44 + 0.16 * chances(5));
        if (berries) {
            like.own *= 0.62;
            leaves_.add_berries(like, root, faces, half * 1.1, dome.nearer + 1.4 * order);
            return;
        }
        if (which % 5 > 0) {
            leaves_.add_blossom(like, root, faces, half, dome.nearer + 1.4 * order);
            return;
        }
        // Large ones in the shade of the others close the gaps.
        like.light *= 0.6;
        like.own *= 0.5;
        leaves_.add_blossom(like, root * 0.96, way, half * 1.8, dome.nearer - 3);
        return;
    }
    // Twigs point in every direction, but lie close to the dome: somebody was here with the shears.
    const Vector down = unit((aside * std::cos(turn) + above * std::sin(turn)) * (1 - 0.30 * edge) + outline * (0.10 + 0.20 * edge) + way * (0.04 + 0.16 * chances(2)));
    Vector normal = way - down * dot(way, down);
    normal = length(normal) > 0.05 ? unit(normal) : above;
    const double tilt = (chances(3) - 0.5) * 0.6;
    normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
    if (dot(normal, kPlantEye) < 0) normal = normal * -1;
    like.own = std::clamp(0.36 + 0.16 * tone_ + 0.08 * waves + 0.34 * cut.tone + 0.30 * order * chances(4), 0.0, 0.94);
    const double size = (berries ? 1.35 : 1) * tree_.leaf * (0.82 + 0.36 * chances(5));
    if (berries) like.colours = kNeedleColours;
    leaves_.add({like, root - down * (size * 0.4), down, normal, size, 0.86, 0.4}, nearer + (berries ? 0 : 1.6) * order);
}

}  // namespace

std::vector<Corner> grow_clipped(const Tree& tree, int seed) { return Clipped(tree, seed).grow(); }

}  // namespace beyond
