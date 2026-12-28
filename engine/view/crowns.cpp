#include "view/crowns.h"

#include "view/all_around.h"
#include "view/chance.h"
#include "view/leaves.h"
#include "view/season_leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one leaf to the next, so that they never stand in rows
constexpr double kFar = 1000;                      // behind everything

class Crown {
public:
    Crown(const Tree& tree, int seed, const Vector& eye, int variant) : tree_(tree), seed_(seed), thick_(tree.leaf / 9.5), eye_(eye), season_(tree, variant), leaves_(eye) {}
    std::vector<Corner> grow();

private:
    struct Bough {
        Vector middle;    // from that of the crown
        double radius;
        Vector hangs;     // the way that its leaves point
        double tone;      // how much lighter it is than others
        int ring;
    };
    double own(int which) const { return chance(seed_, which, 211); }  // a number from 0 to 1 that stays the same
    double between(int which, double least, double most) const { return least + (most - least) * own(which); }
    void place_boughs();
    void add_bough(double turn, double out, double high, double radius, int ring);
    void fill(int number);
    void add_leaf(int number, int which, const Vector& way);
    double open_at(int number, const Vector& at) const;
    double over_snow_line(int number, const Vector& way) const;
    PlantCorner start(int number) const;
    PlantCorner dark(int number) const;  // what is between its leaves

    const Tree& tree_;
    const int seed_;
    const double thick_;  // how far everything stands out, measured by an old leaf
    const Vector eye_;
    const bool around_ = AllAround::is_on();  // It is seen from all sides.
    const SeasonCrown season_;
    std::vector<Bough> boughs_;
    Leaves leaves_;
};

std::vector<Corner> Crown::grow() {
    place_boughs();
    // Nobody looks through the crown.
    PlantCorner inside = dark(0);
    inside.sway = 0.80;
    if (around_) leaves_.add_core(inside, {0, 0, tree_.rise * 0.45}, tree_.radius * 0.62, tree_.rise * 0.42, tree_.rise * 0.45);
    else leaves_.add_dark(inside, {0, 0, -2 * thick_}, tree_.radius * 0.84, -kFar);
    for (int i = 0; i < static_cast<int>(boughs_.size()); i++) fill(i);
    return leaves_.take();
}

void Crown::place_boughs() {
    const double far = tree_.radius, bulge = tree_.bulge;
    // How far each ring is from the middle, and how high
    const double out[Tree::kRings] = {far - bulge * 0.72, far * 0.47, far * 0.13}, high[Tree::kRings] = {0, tree_.rise * 0.50, tree_.rise - bulge * 0.45};
    for (int ring = 0; ring < Tree::kRings; ring++) {
        const int count = tree_.boughs[ring];
        const double step = 2 * kPi / std::max(count, 1), first = own(10 + ring) * step;
        for (int i = 0; i < count; i++) {
            const int which = 20 + ring * 60 + i * 5;
            add_bough(first + (i + between(which, -0.24, 0.24)) * step, out[ring] * between(which + 1, 0.86, 1.08), high[ring] + between(which + 2, -0.16, 0.16) * far,
                      bulge * between(which + 3, 0.74, 1.20) * (count == 1 ? 1.35 : 1), ring);
        }
    }
}

void Crown::add_bough(double turn, double out, double high, double radius, int ring) {
    const Vector away{std::cos(turn), std::sin(turn), 0}, middle{away.x * out, away.y * out, high};
    const double falls = ring == 0 ? 0.95 : ring == 1 ? 0.60 : 0.15;
    boughs_.push_back({middle, radius, unit(away * (ring == 0 ? 0.60 : 0.80) + Vector{0, 0.25, -falls}), chance(seed_, static_cast<int>(boughs_.size()), 212) - 0.5, ring});
}

PlantCorner Crown::start(int number) const {
    const Bough& bough = boughs_[static_cast<size_t>(number)];
    PlantCorner corner;
    corner.x = tree_.middle;
    corner.high = static_cast<int>(tree_.high);
    corner.colours = tree_.colours;
    corner.bough = number * 5;
    corner.sway = 0.80 + 0.20 * softly(0, tree_.rise, bough.middle.z);
    return corner;
}

PlantCorner Crown::dark(int number) const {
    PlantCorner corner = start(number);
    if (tree_.season.is(Season::kAutumn)) corner.colours = kBarkColours;
    return corner;
}

// Leaves all over a bough, but none where nobody sees them
void Crown::fill(int number) {
    const Bough& bough = boughs_[static_cast<size_t>(number)];
    PlantCorner inside = dark(number);
    inside.flex = tree_.soft * 0.8;
    const double dark = bough.radius * 0.80;
    if (around_) leaves_.add_core(inside, bough.middle, dark, dark, dark);
    else leaves_.add_dark(inside, bough.middle, bough.radius * 0.97, bough.radius * -0.15);

    const double over = bough.ring == Tree::kRings - 1 ? 2.6 : 1.8;  // so many lie over each other
    const double size = tree_.leaf * tree_.leaf * Leaves::kWide * 0.62;
    const int count = static_cast<int>(4 * kPi * bough.radius * bough.radius * over / size);
    for (int i = 0; i < count; i++) {
        const int which = number * 1000 + i;
        const double up = 1 - 2 * (i + chance(seed_, which, 213)) / count, turn = i * kTurn + 0.7 * chance(seed_, which, 214) + number, flat = std::sqrt(std::max(1 - up * up, 0.0));
        const Vector aside{1, 0, 0}, above = cross(eye_, aside);
        const Vector way = eye_ * up + aside * (std::cos(turn) * flat) + above * (std::sin(turn) * flat);
        if (up > -0.12 || around_) add_leaf(number, which, way);
    }
}

// How much light gets to a place of a bough past the others. 0 inside of another one.
double Crown::open_at(int number, const Vector& at) const {
    double open = 1;
    for (int i = 0; i < static_cast<int>(boughs_.size()); i++) {
        if (i == number) continue;
        const Bough& other = boughs_[static_cast<size_t>(i)];
        const Vector way = at - other.middle;
        const double away = length(way) - other.radius;
        if (away < -2.2 * thick_) return 0;
        // Behind another one
        const double before = dot(way, eye_), beside = length(way - eye_ * before);
        if (before < 0 && beside < other.radius * 0.86 && !around_) return 0;
        // What lies above takes more away.
        open *= 1 - (0.72 - 0.26 * std::clamp(way.z / other.radius, -1.0, 1.0)) * (1 - softly(-2.0 * thick_, 6.5 * thick_, away));
    }
    return open;
}

// Snow lies on each bough down to a ragged line. Above 0 there is some.
double Crown::over_snow_line(int number, const Vector& way) const {
    constexpr double kEnds = 0.54, kRagged = 0.10;
    const double turn = std::atan2(way.y, way.x);
    return way.z - kEnds - kRagged * (std::sin(turn * 3 + 6 * chance(seed_, number, 215)) + std::sin(turn * 5 + 6 * chance(seed_, number, 216)));
}

// One that grows on a bough in this way from its middle.
void Crown::add_leaf(int number, int which, const Vector& way) {
    const auto chances = [&](int salt) { return chance(seed_ + 17, which, 220 + salt); };
    const Bough& bough = boughs_[static_cast<size_t>(number)];
    const Vector root = bough.middle + way * (bough.radius * (0.92 + 0.10 * chances(0)));
    const double open = open_at(number, root);
    if (open <= 0.02) return;

    // Most hang down and away from the tree. At the outline of the bough their tips reach over it.
    const Vector outline = way - eye_ * dot(way, eye_);
    const double edge = softly(0.55, 1.0, length(outline)), top = bough.ring == Tree::kRings - 1 ? 1 : 0;
    Vector down = bough.hangs * (1 - 0.55 * edge) + outline * (0.35 + 0.75 * edge);
    down = unit(down - way * (dot(down, way) * 0.9));
    const double turned = (chances(1) - 0.5) * (1.6 + 2.6 * top);
    const Vector beside = cross(way, down);
    down = unit(down * std::cos(turned) + beside * std::sin(turned) + way * (0.10 + 0.40 * chances(2)));
    Vector normal = unit(way - down * dot(way, down));
    // Each is tilted to one side.
    const double tilt = (chances(3) - 0.5) * 0.9;
    normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
    if (dot(normal, around_ ? way : eye_) < 0) normal = normal * -1;

    PlantCorner like = start(number);
    // It is darker on the lower side of a bough, and in the gaps.
    const double low = 0.26 + 0.74 * softly(-0.35, 0.72, dot(way, kPlantLight));
    like.light = open * low;
    like.flex = tree_.soft;
    like.beside = std::clamp(dot(root - bough.middle, unit(cross(bough.hangs, eye_))) / bough.radius, -1.0, 1.0);
    if (tree_.snows) {
        const double over = over_snow_line(number, way);
        if (over > 0) {
            like.light = (0.74 + 0.26 * softly(0, 0.25, over)) * (0.62 + 0.38 * open);
            like.own = 0.72 + 0.20 * chances(4);
            leaves_.add_clump(like, root + way * (1.4 * thick_), way, tree_.leaf * (0.42 + 0.14 * chances(6)), 1.6 * thick_);
            return;
        }
        // Right below it is dark.
        like.light *= 1 - 0.35 * softly(-0.22, -0.02, over);
    }
    SeasonLeaf season{SeasonLeaf::kGreen, tree_.colours};
    // What the light reaches turns first, and each bough has a time of its own.
    if (!tree_.season.is(Season::kNone)) season = season_.leaf(0.5 + 0.6 * bough.tone + 0.3 * way.z, std::clamp(0.13 + 0.74 * chances(8) + 0.26 * bough.tone, 0.0, 0.9999));
    if (season.what == SeasonLeaf::kGone) return;
    like.colours = season.colours;
    if (season.what == SeasonLeaf::kBlossom) {
        like.shape = PlantShape::kBlossom;
        like.own = std::clamp(0.30 + 0.34 * chances(7) + 0.36 * bough.tone + 0.10 * bough.ring, 0.0, 1.0);
        leaves_.add_blossom(like, root + way * (0.6 * thick_), unit(way + outline * (0.3 * edge)), tree_.leaf * (0.34 + 0.12 * chances(6)));
        return;
    }
    like.form = tree_.form;
    const double kind = chances(4);
    const bool young = chances(5) < 0.05 + 0.20 * edge * open + 0.10 * top;
    const double size = (young ? 0.62 : kind < 0.30 ? 0.74 : kind < 0.74 ? 1.0 : 1.26) * (1 - 0.12 * top) * (0.92 + 0.16 * chances(6));
    like.own = young ? 0.94 : std::clamp(0.12 + 0.46 * chances(7) + 0.44 * bough.tone + 0.18 * bough.ring, 0.0, 0.88);
    leaves_.add({like, root, down, normal, tree_.leaf * size, Leaves::kWide, thick_});
}

}  // namespace

std::vector<Corner> grow_crown(const Tree& tree, int seed, const Vector& eye, int variant) {
    constexpr Vector kAbove{0, 0, 1};
    return Crown(tree, seed, AllAround::is_on() ? kAbove : eye, variant).grow();
}

}  // namespace beyond
