#include "view/lobed.h"

#include "view/all_around.h"
#include "view/chance.h"
#include "view/leaves.h"
#include "view/season_leaves.h"
#include "view/snow_leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one leaf to the next, so that they never stand in rows
constexpr double kFar = 1000;                      // behind everything
constexpr int kLobes = 7;  // around the middle, which is the eighth. One of them points at the eye, so there is a crease at the far side

class Lobed {
public:
    Lobed(const Tree& tree, int seed, int variant) : tree_(tree), seed_(seed), size_(0.96 + 0.08 * own(1)), crown_(tree, variant) {}
    std::vector<Corner> grow();

private:
    // A cushion: its middle, half its length outwards, half its width and its height
    struct Cushion {
        Vector middle, out, aside;
        double far, wide, high, tone;
        int number;
    };
    double own(int which) const { return chance(seed_, which, 219); }  // a number from 0 to 1 that stays the same
    PlantCorner start(int number) const;
    void fill(const Cushion& cushion);
    void add_leaf(const Cushion& cushion, int which, const Vector& way);

    const Tree& tree_;
    const int seed_;
    const double size_;  // no two are the same
    const SeasonCrown crown_;
    Leaves leaves_;
};

PlantCorner Lobed::start(int number) const {
    PlantCorner corner;
    corner.x = tree_.middle;
    corner.high = static_cast<int>(tree_.high);
    corner.colours = tree_.colours;
    corner.form = tree_.form;
    corner.bough = number * 5;
    corner.flex = tree_.soft;
    corner.sway = 0.85;
    return corner;
}

std::vector<Corner> Lobed::grow() {
    const double far = tree_.radius * size_, rise = tree_.rise * size_;
    PlantCorner dark = start(0);
    if (tree_.season.is(Season::kAutumn)) dark.colours = kBarkColours;
    if (AllAround::is_on()) leaves_.add_core(dark, {0, 0, rise * 0.10}, far * 0.70, rise * 0.62, rise * 0.45);
    else leaves_.add_dark(dark, {0, 0, 0.5}, far * 0.74, -kFar);
    for (int i = 0; i < kLobes; i++) {
        const double turn = kPi / 2 + (i + 0.12 * (own(10 + i) - 0.5)) * 2 * kPi / kLobes, length = 0.94 + 0.12 * own(20 + i);
        const Vector out{std::cos(turn), std::sin(turn), 0};
        fill({out * (far * 0.61 * length) + Vector{0, 0, rise * 0.10}, out, {-out.y, out.x, 0}, far * 0.42 * length, far * 0.31, rise * 0.72, own(30 + i) - 0.5, i});
    }
    fill({{0, 0, rise * 0.42}, {0, -1, 0}, {1, 0, 0}, far * 0.36, far * 0.36, rise * 0.58, 0.5, kLobes});
    // Less than on what nobody cuts or lifts
    if (tree_.snows) add_snow(leaves_, {start(kLobes), {0, 0, rise * 0.10}, far * 0.92, rise * 0.92, 0.80, 2, seed_});
    return leaves_.take();
}

void Lobed::fill(const Cushion& cushion) {
    const bool is_middle = cushion.number == kLobes;
    const double over = is_middle ? 2.4 : 2.5, a = cushion.far, b = cushion.wide, c = cushion.high;  // so many lie over each other
    const double seen = AllAround::is_on() ? 1.70 : 1.15 + 0.35 * std::max(cushion.out.y, 0.0);  // of half a ball
    const int count = std::max(static_cast<int>(2 * kPi * (a * b + a * c + b * c) / 3 * over / (tree_.leaf * tree_.leaf * Leaves::kWide * 0.62) * (AllAround::is_on() ? 1.35 : 1)), 9);
    for (int i = 0; i < count; i++) {
        const int which = 100 + cushion.number * 900 + i * 9;
        const double up = 1 - seen * (i + own(which)) / count, turn = i * kTurn + 0.7 * own(which + 1), flat = std::sqrt(std::max(1 - up * up, 0.0));
        add_leaf(cushion, which, cushion.out * (std::cos(turn) * flat) + cushion.aside * (std::sin(turn) * flat) + Vector{0, 0, up});
    }
}

// `way` leads from the middle of a cushion to its skin.
void Lobed::add_leaf(const Cushion& cushion, int which, const Vector& way) {
    const auto chances = [&](int salt) { return own(which + 2 + salt); };
    const bool is_middle = cushion.number == kLobes;
    const double along = dot(way, cushion.out), aside = dot(way, cushion.aside);
    const Vector root = cushion.middle + cushion.out * (along * cushion.far) + cushion.aside * (aside * cushion.wide) + Vector{0, 0, way.z * cushion.high};
    const Vector normal_there = unit(cushion.out * (along / cushion.far) + cushion.aside * (aside / cushion.wide) + Vector{0, 0, way.z / cushion.high});
    if (dot(normal_there, kPlantEye) < 0.04 && !AllAround::is_on()) return;
    // They point away from the middle of the bush and hang a little.
    const Vector away = is_middle ? unit(Vector{root.x + 0.01, root.y + 0.02, 0}) : cushion.out;
    Vector down = away + cushion.aside * (0.5 * aside + 0.9 * (chances(0) - 0.5)) + Vector{0, 0, -0.35};
    down = unit(unit(down - normal_there * dot(down, normal_there)) + normal_there * (0.06 + 0.20 * chances(1)));
    Vector normal = normal_there - down * dot(normal_there, down);
    normal = unit(normal);
    const double tilt = (chances(2) - 0.5) * 0.7;
    normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
    if (dot(normal, AllAround::is_on() ? normal_there : kPlantEye) < 0) normal = normal * -1;

    // The creases between the lobes and the foot of the bush are dark, the outer ends of the lobes and the middle light.
    const double crease = is_middle ? softly(0.70, 1.0, std::hypot(along, aside)) : softly(0.45, 1.0, std::fabs(aside)), low = softly(-0.35, 0.60, way.z);
    const double inner = is_middle ? 0 : softly(-0.10, -0.80, along);
    PlantCorner like = start(cushion.number);
    like.light = (0.20 + 0.80 * softly(-0.35, 0.90, dot(normal_there, kPlantLight))) * (1 - 0.72 * crease) * (0.35 + 0.65 * low) * (1 - 0.65 * inner);
    like.own = std::clamp(0.14 + 0.22 * cushion.tone + 0.30 * chances(3) + 0.34 * softly(0.0, 0.9, is_middle ? way.z : along) * low - 0.20 * crease, 0.0, 0.94);
    const double size = tree_.leaf * (0.82 + 0.36 * chances(4)) * (is_middle ? 0.86 : 1);
    if (!tree_.season.is(Season::kNone)) {
        const SeasonLeaf season = crown_.leaf(is_middle ? 0.9 : 0.35 + 0.4 * cushion.tone + 0.4 * low, chance(seed_, which, 1219));
        if (season.what == SeasonLeaf::kGone) return;
        like.colours = season.colours;
        // Few enough of them that the leaves below hold the ball together, and none in a crease
        if (season.what == SeasonLeaf::kBlossom && low > 0.4 && crease < 0.5) {
            PlantCorner blossom = like;
            blossom.shape = PlantShape::kBlossom;
            blossom.light = 0.55 + 0.45 * like.light;
            blossom.own = 0.45 + 0.5 * chances(3);
            leaves_.add_blossom(blossom, root, unit(normal_there + Vector{0, 0.2, 0.3}), 1.05 + 0.45 * chances(4), 1.5);
        }
        if (season.what == SeasonLeaf::kBlossom) like.colours = tree_.colours;
    }
    leaves_.add({like, root - down * (size * 0.45), down, normal, size, Leaves::kWide, 0.4});
}

}  // namespace

std::vector<Corner> grow_lobed(const Tree& tree, int seed, int variant) { return Lobed(tree, seed, variant).grow(); }

}  // namespace beyond
