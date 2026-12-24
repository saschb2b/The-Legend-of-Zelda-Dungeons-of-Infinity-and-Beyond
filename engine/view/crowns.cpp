#include "view/crowns.h"

#include "view/chance.h"
#include "view/leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one leaf to the next, so that they never stand in rows
constexpr double kFar = 1000;                      // behind everything

class Crown {
public:
    Crown(const Tree& tree, int seed, const Vector& eye) : tree_(tree), seed_(seed), thick_(tree.leaf / 9.5), eye_(eye), leaves_(eye) {}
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
    PlantCorner start(int number) const;

    const Tree& tree_;
    const int seed_;
    const double thick_;  // how far everything stands out, measured by an old leaf
    const Vector eye_;
    std::vector<Bough> boughs_;
    Leaves leaves_;
};

std::vector<Corner> Crown::grow() {
    place_boughs();
    // Nobody looks through the crown.
    PlantCorner inside = start(0);
    inside.sway = 0.80;
    leaves_.add_dark(inside, {0, 0, -2 * thick_}, tree_.radius * 0.84, -kFar);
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

// Leaves all over a bough, but none where nobody sees them
void Crown::fill(int number) {
    const Bough& bough = boughs_[static_cast<size_t>(number)];
    PlantCorner inside = start(number);
    inside.flex = tree_.soft * 0.8;
    leaves_.add_dark(inside, bough.middle, bough.radius * 0.97, bough.radius * -0.15);

    const double over = bough.ring == Tree::kRings - 1 ? 2.6 : 1.8;  // so many lie over each other
    const double size = tree_.leaf * tree_.leaf * Leaves::kWide * 0.62;
    const int count = static_cast<int>(4 * kPi * bough.radius * bough.radius * over / size);
    for (int i = 0; i < count; i++) {
        const int which = number * 1000 + i;
        const double up = 1 - 2 * (i + chance(seed_, which, 213)) / count, turn = i * kTurn + 0.7 * chance(seed_, which, 214) + number, flat = std::sqrt(std::max(1 - up * up, 0.0));
        const Vector aside{1, 0, 0}, above = cross(eye_, aside);
        const Vector way = eye_ * up + aside * (std::cos(turn) * flat) + above * (std::sin(turn) * flat);
        if (up > -0.12) add_leaf(number, which, way);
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
        if (before < 0 && beside < other.radius * 0.86) return 0;
        // What lies above takes more away.
        open *= 1 - (0.72 - 0.26 * std::clamp(way.z / other.radius, -1.0, 1.0)) * (1 - softly(-2.0 * thick_, 6.5 * thick_, away));
    }
    return open;
}

// One that grows on a bough in this way from its middle, or a blossom.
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
    if (dot(normal, eye_) < 0) normal = normal * -1;

    PlantCorner like = start(number);
    // It is darker on the lower side of a bough, and in the gaps.
    const double low = 0.26 + 0.74 * softly(-0.35, 0.72, dot(way, kPlantLight));
    like.light = open * low;
    like.flex = tree_.soft;
    like.beside = std::clamp(dot(root - bough.middle, unit(cross(bough.hangs, eye_))) / bough.radius, -1.0, 1.0);
    if (chances(8) < tree_.bloom) {
        like.shape = PlantShape::kBlossom;
        like.colours = tree_.blossoms;
        like.own = std::clamp(0.20 + 0.50 * chances(7) + 0.50 * bough.tone + 0.15 * bough.ring, 0.0, 1.0);
        const Vector faces = unit(way + down * (0.55 * (chances(9) - 0.35)) + beside * (0.7 * (chances(10) - 0.5)));
        leaves_.add_blossom(like, root + way * (tree_.leaf * (0.10 + 0.22 * chances(11))), faces, tree_.leaf * (0.40 + 0.18 * chances(6)));
        return;
    }
    like.form = tree_.form;
    if (tree_.turned > 0 && chances(12) < tree_.turned) like.colours = kTurnedColours;
    const double kind = chances(4);
    const bool young = chances(5) < 0.05 + 0.20 * edge * open + 0.10 * top;
    const double size = (young ? 0.62 : kind < 0.30 ? 0.74 : kind < 0.74 ? 1.0 : 1.26) * (1 - 0.12 * top) * (0.92 + 0.16 * chances(6));
    like.own = young ? 0.94 : std::clamp(0.12 + 0.46 * chances(7) + 0.44 * bough.tone + 0.18 * bough.ring, 0.0, 0.88);
    leaves_.add({like, root, down, normal, tree_.leaf * size, Leaves::kWide, thick_});
}

}  // namespace

std::vector<Corner> grow_crown(const Tree& tree, int seed, const Vector& eye) { return Crown(tree, seed, eye).grow(); }

}  // namespace beyond
