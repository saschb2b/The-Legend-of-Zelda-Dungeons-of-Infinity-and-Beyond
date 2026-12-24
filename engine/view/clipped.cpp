#include "view/clipped.h"

#include "view/chance.h"
#include "view/leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one twig to the next, so that they never stand in rows
constexpr double kFar = 1000;                      // behind everything

class Clipped {
public:
    Clipped(const Tree& tree, int seed) : tree_(tree), seed_(seed), size_(0.95 + 0.10 * own(1)), tone_(own(2) - 0.5) {}
    std::vector<Corner> grow();

private:
    double own(int which) const { return chance(seed_, which, 218); }  // a number from 0 to 1 that stays the same
    double lump(const Vector& way) const;
    PlantCorner start() const;
    void add_twig(int which, const Vector& way);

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
    corner.form = LeafForm::kNeedles;
    corner.sway = 0.80;
    return corner;
}

std::vector<Corner> Clipped::grow() {
    constexpr double kOver = 2.3;  // so many lie over each other
    PlantCorner inside = start();
    leaves_.add_dark(inside, {0, 0, -1}, tree_.radius * size_ * 0.93, -kFar);
    const int count = static_cast<int>(2 * kPi * tree_.radius * tree_.radius * kOver / (tree_.leaf * tree_.leaf * 0.36));
    const Vector aside{1, 0, 0}, above = cross(kPlantEye, aside);
    for (int i = 0; i < count; i++) {
        const double up = 1 - 1.12 * (i + own(100 + i * 9)) / count, turn = i * kTurn + 0.7 * own(101 + i * 9), flat = std::sqrt(std::max(1 - up * up, 0.0));
        add_twig(100 + i * 9, kPlantEye * up + aside * (std::cos(turn) * flat) + above * (std::sin(turn) * flat));
    }
    return leaves_.take();
}

// It is never quite round: soft waves over all of it, from -1 to 1.
double Clipped::lump(const Vector& way) const {
    return 0.5 * std::sin(way.x * 4.1 + own(3) * 6) + 0.5 * std::sin(way.y * 3.7 - way.z * 2.9 + own(4) * 6);
}

void Clipped::add_twig(int which, const Vector& way) {
    constexpr double kGroove = 0.78, kGrooveWide = 0.08;  // around its top, as high as this
    const auto chances = [&](int salt) { return own(which + 2 + salt); };
    const double groove = 1 - softly(0.3, 1.0, std::fabs(way.z - kGroove) / kGrooveWide), waves = lump(way), order = chances(6);
    const double radius = tree_.radius * size_ * (0.95 + 0.05 * order + 0.02 * waves - 0.09 * groove);
    const Vector root{way.x * radius, way.y * radius, way.z * radius * (way.z > 0 ? tree_.rise / tree_.radius : 0.8)};
    // They point in every direction, but at the outline away from it. A few have grown out again.
    const Vector outline = way - kPlantEye * dot(way, kPlantEye), aside = unit(cross(way, Vector{0.3, 0.9, 0.1})), above = cross(way, aside);
    const double edge = softly(0.70, 1.0, length(outline)), turn = chances(1) * 2 * kPi;
    const bool grown_out = chances(0) > 0.988;
    const Vector down = unit((aside * std::cos(turn) + above * std::sin(turn)) * (1 - 0.55 * edge) + outline * (0.20 + 0.50 * edge) + way * (grown_out ? 1.6 : 0.10 + 0.30 * chances(2)));
    Vector normal = way - down * dot(way, down);
    normal = length(normal) > 0.05 ? unit(normal) : above;
    const double tilt = (chances(3) - 0.5) * 0.8;
    normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
    if (dot(normal, kPlantEye) < 0) normal = normal * -1;
    PlantCorner like = start();
    like.light = (0.16 + 0.84 * softly(-0.35, 0.95, dot(way, kPlantLight))) * (1 - 0.45 * groove) * (0.62 + 0.38 * order);
    like.own = grown_out ? 0.95 : std::clamp(0.12 + 0.24 * tone_ + 0.10 * waves + 0.42 * order * chances(4) + 0.34 * softly(0.1, 1.0, dot(way, kPlantLight)), 0.0, 0.90);
    like.flex = tree_.soft;
    like.bough = static_cast<int>((std::atan2(way.y, way.x) / kPi + 1) * 3) * 5;
    const double size = tree_.leaf * (0.82 + 0.36 * chances(5));
    leaves_.add({like, root - down * (size * 0.4), down, normal, size, 0.66, 0.4}, dot(root, kPlantEye) + 2.2 * order);
}

}  // namespace

std::vector<Corner> grow_clipped(const Tree& tree, int seed) { return Clipped(tree, seed).grow(); }

}  // namespace beyond
