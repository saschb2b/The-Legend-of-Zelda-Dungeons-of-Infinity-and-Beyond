#include "view/crowns.h"

#include "view/chance.h"
#include "view/vector.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one leaf to the next, so that they never stand in rows
constexpr Vector kToEye{0, 0.559, 0.829};          // the camera's, for what stands upright
constexpr Vector kFromLight{-0.45, 0.20, 0.87};    // most of the light
constexpr double kLeafWide = 0.74;                 // of its length
constexpr double kFar = 1000;                      // behind everything

double smooth(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

class Crown {
public:
    Crown(const Tree& tree, int seed) : tree_(tree), seed_(seed), thick_(tree.leaf / 9.5) {}
    std::vector<Corner> grow();

private:
    struct Bough {
        Vector middle;    // from that of the crown
        double radius;
        Vector hangs;     // the way that its leaves point
        double tone;      // how much lighter it is than others
        int ring;
    };
    struct Leaf {
        double depth;  // how close to the eye
        PlantCorner corners[4];
    };
    double own(int which) const { return chance(seed_, which, 211); }  // a number from 0 to 1 that stays the same
    double between(int which, double least, double most) const { return least + (most - least) * own(which); }
    void place_boughs();
    void add_bough(double turn, double out, double high, double radius, int ring);
    void add_dark(PlantCorner corner, const Vector& middle, double wide, double depth);
    void fill(int number);
    void add_leaf(int number, int which, const Vector& way);
    double open_at(int number, const Vector& at) const;
    PlantCorner start(int number) const;

    const Tree& tree_;
    const int seed_;
    const double thick_;  // how far everything stands out, measured by an old leaf
    std::vector<Bough> boughs_;
    std::vector<Leaf> leaves_;
};

std::vector<Corner> Crown::grow() {
    place_boughs();
    // Nobody looks through the crown.
    PlantCorner inside = start(0);
    inside.sway = 0.80;
    add_dark(inside, {0, 0, -2 * thick_}, tree_.radius * 0.84, -kFar);
    for (int i = 0; i < static_cast<int>(boughs_.size()); i++) fill(i);
    std::stable_sort(leaves_.begin(), leaves_.end(), [](const Leaf& a, const Leaf& b) { return a.depth < b.depth; });
    std::vector<Corner> corners;
    corners.reserve(leaves_.size() * 4);
    for (const Leaf& leaf : leaves_) {
        for (const PlantCorner& corner : leaf.corners) corners.push_back(corner.packed());
    }
    return corners;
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
    corner.high = static_cast<int>(tree_.high);
    corner.colours = tree_.colours;
    corner.bough = number * 5;
    corner.sway = 0.80 + 0.20 * smooth(0, tree_.rise, bough.middle.z);
    return corner;
}

// The dark between leaves: a disc that faces the eye.
void Crown::add_dark(PlantCorner corner, const Vector& middle, double wide, double depth) {
    Leaf dark;
    dark.depth = depth;
    corner.turned_y = 0.3;
    corner.light = 0.25;
    corner.shape = PlantShape::kHollow;
    for (int k = 0; k < 4; k++) {
        const double across = k == 1 || k == 2 ? 1 : -1, up = k < 2 ? 1 : -1;
        corner.x = tree_.middle + middle.x + across * wide;
        corner.y = middle.y - up * wide * kToEye.z;
        corner.z = middle.z + up * wide * kToEye.y;
        corner.across = across;
        corner.along = k < 2 ? 0 : 1;
        dark.corners[k] = corner;
    }
    leaves_.push_back(dark);
}

// Leaves all over a bough, but none where nobody sees them
void Crown::fill(int number) {
    const Bough& bough = boughs_[static_cast<size_t>(number)];
    PlantCorner inside = start(number);
    inside.flex = tree_.soft * 0.8;
    add_dark(inside, bough.middle, bough.radius * 0.97, dot(bough.middle, kToEye) - bough.radius * 0.15);

    const double over = bough.ring == Tree::kRings - 1 ? 2.6 : 1.8;  // so many lie over each other
    const double size = tree_.leaf * tree_.leaf * kLeafWide * 0.62;
    const int count = static_cast<int>(4 * kPi * bough.radius * bough.radius * over / size);
    for (int i = 0; i < count; i++) {
        const int which = number * 1000 + i;
        const double up = 1 - 2 * (i + chance(seed_, which, 213)) / count, turn = i * kTurn + 0.7 * chance(seed_, which, 214) + number, flat = std::sqrt(std::max(1 - up * up, 0.0));
        const Vector aside{1, 0, 0}, above = cross(kToEye, aside);
        const Vector way = kToEye * up + aside * (std::cos(turn) * flat) + above * (std::sin(turn) * flat);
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
        const double before = dot(way, kToEye), beside = length(way - kToEye * before);
        if (before < 0 && beside < other.radius * 0.86) return 0;
        // What lies above takes more away.
        open *= 1 - (0.72 - 0.26 * std::clamp(way.z / other.radius, -1.0, 1.0)) * (1 - smooth(-2.0 * thick_, 6.5 * thick_, away));
    }
    return open;
}

// One that grows on a bough in this way from its middle.
void Crown::add_leaf(int number, int which, const Vector& way) {
    const auto chances = [&](int salt) { return chance(seed_ + 17, which, 220 + salt); };
    const Bough& bough = boughs_[static_cast<size_t>(number)];
    const Vector root = bough.middle + way * (bough.radius * (0.92 + 0.10 * chances(0)));
    const double open = open_at(number, root);
    if (open <= 0.02) return;

    // Most hang down and away from the tree. At the outline of the bough their tips reach over it.
    const Vector outline = way - kToEye * dot(way, kToEye);
    const double edge = smooth(0.55, 1.0, length(outline)), top = bough.ring == Tree::kRings - 1 ? 1 : 0;
    Vector down = bough.hangs * (1 - 0.55 * edge) + outline * (0.35 + 0.75 * edge);
    down = unit(down - way * (dot(down, way) * 0.9));
    const double turned = (chances(1) - 0.5) * (1.6 + 2.6 * top);
    const Vector beside = cross(way, down);
    down = unit(down * std::cos(turned) + beside * std::sin(turned) + way * (0.10 + 0.40 * chances(2)));
    Vector normal = unit(way - down * dot(way, down));
    // Each is tilted to one side.
    const double tilt = (chances(3) - 0.5) * 0.9;
    Vector across = unit(cross(normal, down));
    normal = unit(normal * std::cos(tilt) + across * std::sin(tilt));
    if (dot(normal, kToEye) < 0) normal = normal * -1;
    across = unit(cross(normal, down));

    const double kind = chances(4);
    const bool young = chances(5) < 0.05 + 0.20 * edge * open + 0.10 * top;
    const double size = (young ? 0.62 : kind < 0.30 ? 0.74 : kind < 0.74 ? 1.0 : 1.26) * (1 - 0.12 * top) * (0.92 + 0.16 * chances(6));
    const double long_by = tree_.leaf * size, half_wide = long_by * kLeafWide * 0.5 * 1.25;
    const Vector tip = root + down * long_by + normal * (0.4 * thick_), belly = root + down * (long_by * 0.4) + normal * (0.9 * thick_);

    // It is darker on the lower side of a bough, and in the gaps.
    const double low = 0.26 + 0.74 * smooth(-0.35, 0.72, dot(way, kFromLight)), light = open * low;
    const double number_of = young ? 0.94 : std::clamp(0.12 + 0.46 * chances(7) + 0.44 * bough.tone + 0.18 * bough.ring, 0.0, 0.88);
    Leaf leaf;
    leaf.depth = dot(root, kToEye) + 0.35 * dot(tip - root, kToEye);
    const Vector places[4] = {root, belly + across * half_wide - normal * (0.9 * thick_), tip, belly - across * half_wide - normal * (0.9 * thick_)};
    const Vector faces[4] = {normal - down * 0.30, normal + across * 0.55, normal + down * 0.42, normal - across * 0.55};
    constexpr double kAcross[4] = {0, 1, 0, -1}, kAlong[4] = {0, 0.4, 1, 0.4};
    const double rolls = std::clamp(dot(root - bough.middle, unit(cross(bough.hangs, kToEye))) / bough.radius, -1.0, 1.0);
    for (int k = 0; k < 4; k++) {
        PlantCorner& corner = leaf.corners[k] = start(number);
        const Vector faced = unit(faces[k]);
        corner.x = tree_.middle + places[k].x;
        corner.y = places[k].y;
        corner.z = places[k].z;
        corner.turned_x = faced.x;
        corner.turned_y = faced.y;
        corner.light = light;
        corner.shape = PlantShape::kLeaf;
        corner.across = kAcross[k];
        corner.along = kAlong[k];
        corner.own = number_of;
        corner.flex = tree_.soft * (0.78 + 0.22 * kAlong[k]);
        corner.beside = rolls;
    }
    leaves_.push_back(leaf);
}

}  // namespace

std::vector<Corner> grow_crown(const Tree& tree, int seed) { return Crown(tree, seed).grow(); }

}  // namespace beyond
