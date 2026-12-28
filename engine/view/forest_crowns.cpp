#include "view/forest_crowns.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/leaves.h"
#include "view/limbs.h"
#include "view/vector.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one leaf to the next, as in crowns.cpp
constexpr double kFar = 1000;                      // behind everything

Vector out_to(double turn) { return {std::cos(turn), std::sin(turn), 0}; }

// What they have in common
class Grower {
public:
    Grower(const Tree& tree, int seed, const PlantSight& sight)
        : tree_(tree), seed_(seed), eye_{0, sight.sine, sight.cosine}, around_(sight.around), leaves_(eye_) {}

protected:
    double own(int which) const { return chance(seed_, which, 611); }  // a number from 0 to 1 that stays the same
    double own(int which, double least, double most) const { return least + (most - least) * own(which); }
    bool is_seen(const Vector& way, double least = -0.12) const { return around_ || dot(way, eye_) > least; }
    // What a leaf of this bough has, so high over the middle of the crown
    PlantCorner start(int bough, double up) const {
        PlantCorner corner;
        corner.x = tree_.middle;
        corner.high = static_cast<int>(tree_.high);
        corner.colours = tree_.colours;
        corner.form = tree_.form;
        corner.bough = bough * 5;
        corner.sway = 0.80 + 0.20 * softly(0, tree_.rise, up);
        corner.flex = tree_.soft;
        return corner;
    }
    // Out of a plane any four corners around it, each with its place, its way and where in the shape it is
    struct Knot {
        Vector at, facing;
        double across, along, light = 1, flex = 0;
    };
    void add(double depth, const PlantCorner& like, const Knot (&knots)[4]) {
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            const Vector normal = unit(knots[k].facing);
            PlantCorner& corner = corners[k] = like;
            corner.x += knots[k].at.x;
            corner.y += knots[k].at.y;
            corner.z += knots[k].at.z;
            corner.turned_x = normal.x;
            corner.turned_y = normal.y;
            corner.across = knots[k].across;
            corner.along = knots[k].along;
            corner.light = like.light * knots[k].light;
            corner.flex = knots[k].flex;
        }
        leaves_.add(depth, corners);
    }
    // A bough: round, along a smooth line, and only on the sides that one sees. It stands where the crown does, which leans back in the picture by its height.
    using Bend = Limb::Bend;
    // `behind`: so much further away its first piece counts as, which begins inside of another one.
    void add_bough(const std::vector<Bend>& bends, double moss, int number, double behind = 0);

    const Tree& tree_;
    const int seed_;
    const Vector eye_;
    const bool around_;
    Leaves leaves_;
};

void Grower::add_bough(const std::vector<Bend>& bends, double moss, int number, double behind) {
    // The shader adds the same height for all of them, but none where a crown is made by itself (grow_lobe). What goes around them sees them upright.
    const bool is_aloft = tree_.high > 0;
    const Vector stands = (around_ ? Vector{0, 0, 1} : Vector{0, -eye_.z, eye_.y}) * (is_aloft ? tree_.high - WoodCorner::kAloft : 0) + Vector{tree_.middle, 0, 0};
    Limb limb;
    limb.bends = bends;
    limb.bark = tree_.bark;
    limb.moss = moss;
    limb.around = 12 + 50 * own(710 + number);
    limb.along = 8 + 40 * own(700 + number);
    limb.is_aloft = is_aloft;
    if (around_ && bends.front().thick > 2) limb.sides = 8;
    for (LimbQuad& quad : grow_limb(limb)) {
        if (!is_seen(quad.facing, -0.6)) continue;
        for (WoodCorner& corner : quad.corners) corner.at = corner.at + stands;
        leaves_.add(dot(quad.middle, eye_) + 0.12 * quad.thick * dot(quad.facing, eye_) - (quad.step <= static_cast<size_t>(limb.steps) ? behind : 0), quad.corners);
    }
}

// --- Of clouds -------------------------------------------------------------------------------------------------------

// A cushion of leaves at the end of a bough
struct Cloud {
    Vector middle;            // from that of the crown, in its radius
    double wide, tall;        // half of it, too
    double tone = 0;          // how much lighter it is than others
};

class OfClouds : public Grower {
public:
    using Grower::Grower;

protected:
    void place(const Cloud* first, const Cloud* last, double moves);
    void fill(int number, double over, double dark, double deep);
    double open_at(int number, const Vector& at) const;
    bool is_hidden(int number, const Vector& at) const;
    std::vector<Cloud> clouds_;

private:
    static Vector scaled(const Cloud& cloud, const Vector& way) { return {way.x / cloud.wide, way.y / cloud.wide, way.z / cloud.tall}; }
};

// Each a little beside its place, and all of them turned around in every other tree
void OfClouds::place(const Cloud* first, const Cloud* last, double moves) {
    const double turned = own(1) < 0.5 ? -1 : 1, size = tree_.radius;
    for (const Cloud* one = first; one != last; one++) {
        const int which = 10 + static_cast<int>(one - first) * 5;
        Cloud cloud = *one;
        cloud.middle = Vector{(cloud.middle.x + own(which, -moves, moves)) * turned, cloud.middle.y + own(which + 1, -moves, moves), cloud.middle.z + own(which + 2, -moves, moves)} * size;
        const double grows = own(which + 3, 0.92, 1.08) * size;
        cloud.wide *= grows;
        cloud.tall *= grows;
        cloud.tone += own(which + 4) - 0.5;
        clouds_.push_back(cloud);
    }
}

// Whether another cloud lies between that place and the eye
bool OfClouds::is_hidden(int number, const Vector& at) const {
    if (around_) return false;
    constexpr double kSure = 0.80;
    for (int i = 0; i < static_cast<int>(clouds_.size()); i++) {
        if (i == number) continue;
        const Cloud& other = clouds_[static_cast<size_t>(i)];
        const Vector from = scaled(other, at - other.middle), way = scaled(other, eye_);
        const double along = -dot(from, way) / dot(way, way);
        if (along > 0 && length(from + way * along) < kSure) return true;
    }
    return false;
}

// How much light gets to a place of a cloud past the others. 0 inside of another one.
double OfClouds::open_at(int number, const Vector& at) const {
    double open = 1;
    for (int i = 0; i < static_cast<int>(clouds_.size()); i++) {
        if (i == number) continue;
        const Cloud& other = clouds_[static_cast<size_t>(i)];
        const Vector way = scaled(other, at - other.middle);
        const double away = (length(way) - 1) * other.tall;
        if (away < -1.2) return 0;
        const double above = std::clamp((other.middle.z - at.z) / other.tall, -1.0, 1.0);
        open *= 1 - (0.30 + 0.44 * above) * (1 - softly(-1.0, 6.5, away));
    }
    return open;
}

// Leaves all over a cloud, those at its edge larger and pointing away. `dark`: so far out one sees shade between them, and beyond that what is behind the tree.
// `deep`: how high up its shade begins for the game's own eye, up to 1. That looks nearly along the light, so all of a cloud would be bright, and the clouds of trees beside
// each other one carpet.
void OfClouds::fill(int number, double over, double dark, double deep) {
    const Cloud& cloud = clouds_[static_cast<size_t>(number)];
    const double thick = tree_.leaf / 9.5;
    PlantCorner inside = start(number, cloud.middle.z);
    inside.flex = tree_.soft * 0.8;
    // Its upper edge lies further away than its middle, because it is flat.
    if (around_) leaves_.add_core(inside, cloud.middle, cloud.wide * 0.66, cloud.tall * 0.50, cloud.tall * 0.50);
    else leaves_.add_dark(inside, cloud.middle, std::hypot(cloud.wide * eye_.z, cloud.tall * eye_.y) * dark, -0.34 * cloud.wide - 1.5);

    const double skin = std::pow((std::pow(cloud.wide, 3.2) + 2 * std::pow(cloud.wide * cloud.tall, 1.6)) / 3, 1 / 1.6);
    const double size = tree_.leaf * tree_.leaf * Leaves::kWide * 0.62;
    const int count = static_cast<int>(4 * kPi * skin * over / size);
    const double first = 6 * own(900 + number), second = 6 * own(920 + number);
    // From the front one sees its shaded side, and all the sky on its flat top.
    const double from_above = around_ ? 0 : softly(0.50, 0.83, dot(eye_, kPlantLight)), shade = -0.30 + 0.48 * deep * from_above, bright = shade + 1 - 0.22 * deep * from_above;
    const double least = 0.12 - 0.07 * deep * from_above, most = around_ ? 1 : 0.84 + 0.16 * from_above;
    for (int i = 0; i < count; i++) {
        const int which = number * 1000 + i;
        const auto chances = [&](int salt) { return chance(seed_ + 17, which, 620 + salt); };
        const double up = 1 - 2 * (i + chances(9)) / count, turn = i * kTurn + 0.7 * chances(10) + number, flat = std::sqrt(std::max(1 - up * up, 0.0));
        const Vector ball{std::cos(turn) * flat, std::sin(turn) * flat, up};
        const Vector way = unit({ball.x / cloud.wide, ball.y / cloud.wide, ball.z / cloud.tall});
        if (!is_seen(way) || up < -0.62) continue;
        // It is no even ball but has knobs.
        const double knobs = 1 + flat * (0.10 * std::sin(3 * turn + first) + 0.07 * std::sin(5 * turn + second)) + 0.05 * std::sin(7 * up + first);
        const Vector root = cloud.middle + Vector{ball.x * cloud.wide, ball.y * cloud.wide, ball.z * cloud.tall} * (knobs * (0.93 + 0.10 * chances(0)));
        if (is_hidden(number, root)) continue;
        const double open = open_at(number, root);
        if (open <= 0.02) continue;
        const Vector outline = way - eye_ * dot(way, eye_);
        const double edge = around_ ? 0.5 : softly(0.55, 1.0, length(outline));
        // They stand out to the sides like a hand, and hang only below.
        Vector down = unit(Vector{ball.x, ball.y, 0} * (0.9 + 0.5 * edge) + Vector{0, 0.12, -0.25 - 0.55 * (1 - std::max(up, 0.0))});
        down = unit(down - way * (dot(down, way) * 0.85));
        const double turned = (chances(1) - 0.5) * (2.1 + 1.4 * up);
        down = unit(down * std::cos(turned) + cross(way, down) * std::sin(turned) + way * (0.08 + 0.34 * chances(2)));
        Vector normal = unit(way - down * dot(way, down));
        const double tilt = (chances(3) - 0.5) * 0.9;
        normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
        if (dot(normal, around_ ? way : eye_) < 0) normal = normal * -1;

        PlantCorner like = start(number, cloud.middle.z);
        // Each has a light top, a dark lower side and a shadow below it: that is what makes it a cloud.
        like.light = open * (least + (most - least) * softly(shade, bright, dot(way, kPlantLight)));
        like.beside = std::clamp(ball.x, -1.0, 1.0);
        const bool young = chances(5) < 0.06 + 0.16 * edge * open;
        const double kind = chances(4), large = (young ? 0.66 : kind < 0.30 ? 0.80 : kind < 0.74 ? 1.0 : 1.18) * (0.92 + 0.16 * chances(6));
        like.own = young ? 0.94 : std::clamp(0.02 + 0.30 * chances(7) + 0.26 * cloud.tone + 0.62 * softly(-0.05 + 0.25 * deep * from_above, 0.90, up), 0.0, 0.94);
        // Those at its top lie over the middle of it, which would be a dark hole between them.
        leaves_.add({like, root - down * (tree_.leaf * large * 0.62 * softly(0.50, 0.92, up)), down, normal, tree_.leaf * large, Leaves::kWide, thick});
    }
}

// One by itself, at the end of a low bough
class OneCloud : public OfClouds {
public:
    using OfClouds::OfClouds;
    std::vector<Corner> grow(double wide, double tall) {
        clouds_.push_back({{0, 0, 0}, wide, tall, 0.1});
        fill(0, 2.6, 0.92, 1);
        return leaves_.take();
    }
};

class Oak : public OfClouds {
public:
    using OfClouds::OfClouds;
    std::vector<Corner> grow() {
        // Two storeys: three that make its flat top, and three below it that reach further out. Between them there is air, and in it one sees the boughs, or they would be one
        // ball again.
        constexpr Cloud kClouds[] = {
            {{-0.46, -0.10, 0.62}, 0.47, 0.30, 0.30}, {{0.10, -0.26, 0.58}, 0.40, 0.27, 0.10}, {{0.54, -0.02, 0.50}, 0.42, 0.28, 0.15}, {{-0.80, 0.40, -0.04}, 0.34, 0.25, 0}, {{0.78, 0.44, -0.16}, 0.34, 0.25, 0.1},
            {{0, 0.66, -0.18}, 0.45, 0.27, 0.1},
        };
        // Whoever stands below it sees all of its sides: four lower clouds around it, and three over them.
        constexpr Cloud kAround[] = {
            {{0.84, 0.18, -0.16}, 0.38, 0.23, 0.10}, {{-0.22, 0.86, -0.06}, 0.40, 0.24, 0}, {{-0.88, -0.22, -0.20}, 0.37, 0.22, 0.05}, {{0.30, -0.84, 0.02}, 0.39, 0.24, -0.05},
            {{0.44, 0.30, 0.42}, 0.42, 0.27, 0.20}, {{-0.42, 0.22, 0.50}, 0.44, 0.28, 0.25}, {{0.02, -0.40, 0.58}, 0.42, 0.27, 0.10},
        };
        if (around_) place(std::begin(kAround), std::end(kAround), 0.05);
        else place(std::begin(kClouds), std::end(kClouds), 0.03);
        for (int i = 0; i < static_cast<int>(clouds_.size()); i++) fill(i, around_ ? 2.6 : 4.2, 0.92, 1);
        // Its trunk goes on up to where the boughs that carry them leave it. One sees them in the gaps.
        const double size = tree_.radius;
        if (!around_) add_bough({{{0, 0.38 * size, -1.36 * size}, 2.6, 0.55}, {{0, 0.36 * size, -1.22 * size}, 6.2, 0.55}, {{-0.02 * size, 0.30 * size, -0.80 * size}, 6.0, 0.6}, {{0.03 * size, 0.16 * size, -0.34 * size}, 4.4, 0.7}, {{-0.04 * size, 0.02 * size, 0.10 * size}, 3.0, 0.7}}, 0.5, 40);
        for (int i = 0; i < static_cast<int>(clouds_.size()); i++) {
            const Cloud& cloud = clouds_[static_cast<size_t>(i)];
            const Vector to = cloud.middle;
            const double leaves_at = to.z > 0.3 * size ? -0.30 * size : -0.62 * size;  // the upper ones further up
            const std::vector<Bend> bends = {{{0, 0.20 * size, leaves_at}, 3.6, 0.6}, {{to.x * 0.34, 0.16 * size + to.y * 0.30, leaves_at + 0.30 * (to.z - leaves_at)}, 3.0, 0.75}, {{to.x * 0.76, to.y * 0.74 + 0.04 * size, to.z - 0.26 * size}, 2.2, 0.75}, {to, 1.2, 0.5}};
            add_bough(bends, 0.35, i);
        }
        return leaves_.take();
    }
};

// --- An egg ----------------------------------------------------------------------------------------------------------

class Lime : public Grower {
public:
    using Grower::Grower;
    std::vector<Corner> grow();

private:
    // So wide at this height, from -1 at its lower end to 1 at its tip, measured by its radius
    static double wide_at(double up) { return std::sqrt(std::max(1 - std::pow(std::fabs(up), up < 0 ? 3.0 : 2.0), 0.0)) * (1 - 0.24 * up - 0.06 * up * up); }
    double bulge(double turn, double up, double& gap, int& bough) const;
    double uneven(double turn, double up, double& inside) const;
};

// Three of its boughs have outgrown the others, and in one place one sees into it. As even as an egg it would look clipped.
double Lime::uneven(double turn, double up, double& inside) const {
    const auto near = [&](double there, double high, double aside, double along) {
        const double across = std::remainder(turn - there, 2 * kPi) / aside, upward = (up - high) / along;
        return std::exp(-across * across - upward * upward);
    };
    double out = 0;
    // Those that show at its sides, where its outline is, and one higher up
    const double first = own(20) < 0.5 ? 0 : kPi;
    out += (0.34 + 0.12 * own(23)) * near(first + 0.5 * (own(21) - 0.5), -0.16 + 0.22 * own(26), 0.42, 0.17);
    out += (0.30 + 0.12 * own(24)) * near(first + kPi + 0.5 * (own(22) - 0.5), 0.30 + 0.20 * own(27), 0.40, 0.15);
    out += (0.46 + 0.16 * own(25)) * near(first + 0.6 + 0.5 * own(28), 0.74, 0.60, 0.13);
    // Below each of them the outline goes in.
    out -= 0.20 * near(first, 0.36 + 0.10 * own(26), 0.55, 0.14) + 0.18 * near(first + kPi, -0.16, 0.55, 0.16);
    inside = near(kPi / 2 + 1.5 * (own(29) - 0.5), 0.02 + 0.30 * own(30), 0.55, 0.17);
    return out - 0.55 * inside;
}

// Its boughs rise steeply side by side, so its skin has soft folds that run up to the tip.
double Lime::bulge(double turn, double up, double& gap, int& bough) const {
    // The lower ones hang out below those above them.
    constexpr double kTiers = 2.1;
    const double wave = 0.22 * std::sin(2 * turn + 6 * own(4)) + 0.14 * std::sin(5 * turn + 6 * own(5)), level = (up + 1 + wave) * kTiers, tier = level - std::floor(level);
    const double count = up > 0.62 ? 3 : 5, at = turn / (2 * kPi) * count + 0.5 * std::floor(level) + 0.25 * std::sin(up * 4 + 6 * own(3)) + own(2), part = at - std::floor(at);
    const double round = 4 * part * (1 - part), below = softly(0.70, 1.0, tier) * (up < 0.70 ? 1 : 0);
    bough = static_cast<int>(std::floor(at)) * 7 + static_cast<int>(std::floor(level)) * 3 + 40;
    gap = std::max(1 - softly(0.0, 0.50, round), 0.9 * below);
    return 0.70 + 0.25 * std::sqrt(round) + 0.13 * (1 - tier);
}

std::vector<Corner> Lime::grow() {
    const double tall = tree_.rise, wide = tree_.radius, thick = tree_.leaf / 9.5;
    if (around_) {
        PlantCorner inside = start(0, 0);
        inside.sway = 0.80;
        leaves_.add_core(inside, {0, 0, 0}, wide * 0.64, tall * 0.78, tall * 0.72);
    }
    for (const double up : {-0.45, 0.0, 0.42, 0.74}) {
        if (around_) break;
        PlantCorner inside = start(0, up * tall);
        inside.sway = 0.80;
        leaves_.add_dark(inside, {0, 0, up * tall}, wide * wide_at(up) * 0.88, -kFar);
    }
    const double skin = std::pow((std::pow(wide, 3.2) + 2 * std::pow(wide * tall, 1.6)) / 3, 1 / 1.6), size = tree_.leaf * tree_.leaf * 0.80 * 0.62;
    const int count = static_cast<int>(4 * kPi * skin * 1.75 / size);
    const double leans = (own(6) - 0.5) * 0.07 * wide;
    for (int i = 0; i < count; i++) {
        const auto chances = [&](int salt) { return chance(seed_ + 17, i, 640 + salt); };
        const double up = 1 - 2 * (i + chances(9)) / count, turn = i * kTurn + 0.5 * chances(10);
        double gap = 0;
        int bough = 0;
        double inside = 0;
        const double more = uneven(turn, up, inside), out = wide_at(up) * (bulge(turn, up, gap, bough) + more), tone = own(800 + bough);
        if (inside > 0.30 && chances(11) < 0.40) continue;
        gap = std::max(gap, inside);
        // Its tip is not quite in the middle, and here and there a leaf looks out of the others.
        const Vector side = out_to(turn), root = side * (wide * out * (0.96 + (chances(8) < 0.12 ? 0.14 : 0.06) * chances(0))) + Vector{leans * (1 + up) * (1 + up), 0, up * tall};
        const double slope = (wide_at(up + 0.02) - wide_at(up - 0.02)) / 0.04 * wide / tall;  // how fast it gets wider on the way up
        const Vector way = unit(side - Vector{0, 0, slope});
        if (!is_seen(way) || up < -0.80) continue;
        const Vector outline = way - eye_ * dot(way, eye_);
        const double edge = around_ ? 0.5 : softly(0.60, 1.0, length(outline));
        // They hang down over each other like scales, all in one way.
        Vector down = Vector{0, 0.05, -1} + side * (0.35 + 0.5 * edge);
        down = unit(down - way * (dot(down, way) * 0.92));
        const double turned = (chances(1) - 0.5) * (2.6 + 1.2 * softly(0.6, 1.0, up));
        down = unit(down * std::cos(turned) + cross(way, down) * std::sin(turned) + way * (0.12 + 0.30 * chances(2)));
        Vector normal = unit(way - down * dot(way, down));
        const double tilt = (chances(3) - 0.5) * 1.0;
        normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
        if (dot(normal, around_ ? way : eye_) < 0) normal = normal * -1;

        PlantCorner like = start(bough, up * tall);
        like.light = (1 - 0.80 * gap) * (0.24 + 0.76 * softly(-0.55, 0.75, 0.65 * dot(way, kPlantLight) + 0.50 * up));
        like.beside = std::clamp(side.x, -1.0, 1.0);
        const double large = (chances(4) < 0.4 ? 0.84 : 1.0) * (0.92 + 0.20 * chances(6));
        like.own = std::clamp(0.04 + 0.28 * chances(7) + 0.30 * (1 - gap) + 0.20 * softly(-0.4, 0.9, up) + 0.30 * tone, 0.0, 0.94);
        leaves_.add({like, root, down, normal, tree_.leaf * large, 0.80, thick});
    }
    return leaves_.take();
}

// --- Of strands ------------------------------------------------------------------------------------------------------

class Willow : public Grower {
public:
    using Grower::Grower;
    std::vector<Corner> grow();

private:
    struct Head {             // a part of the crown, from which strands fall to all sides
        Vector middle;        // its top
        double reach, falls;  // how far they go out from there, and how far down they hang
        int locks;
    };
    void add_strand(const Head& head, int number, double turn, double from, double out, double falls, double tone, int bough);
};

// From near the middle outwards, over the edge and down. Each piece of it is a twig with narrow leaves on both sides.
void Willow::add_strand(const Head& head, int number, double turn, double from, double out, double falls, double tone, int bough) {
    // On the far side the eye sees little of it but how it goes up, so its top lies there.
    const double wide = tree_.leaf * 0.40, piece = tree_.leaf * 1.5, reach = head.reach * out * (1 - 0.42 * softly(-0.2, 0.9, -std::sin(turn)));
    const Vector aside = out_to(turn + kPi / 2);
    const double winds = own(300 + number) * 6, drifts = (own(1300 + number) - 0.5) * 5;
    // They do not all come out of one place.
    const Vector begins = Vector{own(1700 + number) - 0.5, 0.6 * (own(1900 + number) - 0.5), 0} * (0.62 * head.reach);
    const auto place = [&](double far) {  // so far along it
        // First it is a bow over the crown, then it hangs.
        const double bow = reach * 1.10, over = std::min(far / bow, 1.0), side = reach * (from + (1 - from) * std::sin(over * kPi / 2)), hangs = std::max(far - bow * 0.55, 0.0);
        const double free = softly(8, 40, far);
        return head.middle + begins + out_to(turn) * (side - 0.05 * hangs) + aside * (1.2 * std::sin(far * 0.16 + winds) * free + drifts * free) - Vector{0, 0, 0.30 * reach * over * over + hangs};
    };
    const double length_of = reach * 0.70 + falls;
    double far = 0;
    for (int i = 0; far < length_of - 1; i++) {
        const double next = std::min(far + (i == 0 ? piece * (0.45 + 0.6 * own(1500 + number)) : piece), length_of);
        const Vector a = place(far), b = place(next), along = unit(b - a), side = out_to(turn);
        const Vector to_side = side * 0.62 + Vector{0, 0, 0.55}, facing = unit(to_side - along * dot(to_side, along));
        const double part = far / length_of, after = next / length_of, hung = softly(0.35, 1.0, part);
        far += (next - far) * 0.84;
        if (!is_seen(facing, -0.05)) continue;
        // It lies flat to the eye, or it would be a line.
        Vector across = cross(facing, along);
        if (!around_) across = unit(across * 0.35 + unit(cross(eye_, along)) * (dot(cross(eye_, along), across) < 0 ? -0.65 : 0.65));
        PlantCorner like = start(bough, a.z);
        like.shape = PlantShape::kLeaf;
        like.own = std::clamp(0.14 + 0.62 * tone + 0.14 * chance(seed_, number * 20 + i, 651), 0.0, 0.98);
        like.beside = std::clamp(std::cos(turn), -1.0, 1.0);
        like.light = (0.26 + 0.74 * softly(-0.4, 0.8, dot(facing, kPlantLight))) * (1 - 0.40 * hung) * (0.55 + 0.45 * tone);
        const double flex = tree_.soft, half = wide * (after >= 1 ? 0.75 : 1);
        const Vector normal_left = facing - across * 0.5, normal_right = facing + across * 0.5;
        const Knot knots[4] = {{a - across * half, normal_left, -1, 0, 1, flex * part}, {a + across * half, normal_right, 1, 0, 1, flex * part},
                               {b + across * half, normal_right, 1, 1, 1, flex * after}, {b - across * half, normal_left, -1, 1, 1, flex * after}};
        add(dot((a + b) * 0.5, eye_), like, knots);
    }
}

std::vector<Corner> Willow::grow() {
    constexpr int kInLock = 7, kInside = 3;
    const double size = tree_.radius, turned = own(1) < 0.5 ? -1 : 1;
    // One head above the others, and three lower ones that look out below it. Whatever hangs falls over the next one.
    const Head heads[] = {{{-0.10, -0.42, 0.74}, 0.74, 1.05, 9}, {{0.56, -0.16, 0.46}, 0.50, 1.20, 7}, {{-0.62, -0.02, 0.36}, 0.48, 1.15, 7}, {{0.06, 0.34, 0.34}, 0.62, 1.15, 8}};
    PlantCorner inside = start(0, 0);
    inside.sway = 0.80;
    if (around_) leaves_.add_core(inside, {0, 0, 0.30 * size}, size * 0.42, size * 0.34, size * 0.30);
    else {
        leaves_.add_dark(inside, {0, 0, 0.06 * size}, size * 0.66, -kFar);
        leaves_.add_dark(inside, {0, 0.08 * size, -0.26 * size}, size * 0.40, -kFar);
    }
    // One sees its trunk between the strands.
    if (!around_) add_bough({{{0, 0.44 * size, -1.34 * size}, 2.6, 0.5}, {{0, 0.40 * size, -1.18 * size}, 6.2, 0.5}, {{0.03 * size, 0.24 * size, -0.62 * size}, 5.8, 0.5}, {{-0.04 * size, 0.04 * size, 0.10 * size}, 4.0, 0.5}}, 0.5, 40);
    int number = 0, lock = 0;
    for (const Head& one : heads) {
        const Head head{Vector{one.middle.x * turned + own(20 + lock, -0.05, 0.05), one.middle.y, one.middle.z} * size, one.reach * size, one.falls * size * (around_ ? 1.75 : 1), one.locks};
        const double first = own(30 + lock) * 2 * kPi;
        if (!around_) leaves_.add_dark(inside, head.middle + Vector{0, 0.20 * head.reach, -0.40 * head.reach}, head.reach * 0.54, -0.55 * head.reach);
        for (int i = 0; i < head.locks; i++, lock++) {
            // They hang in locks, and between two of these it is dark.
            const double turn = first + 2 * kPi * (i + own(40 + lock, -0.25, 0.25)) / head.locks, tone = own(60 + lock), longer = own(80 + lock, 0.72, 1.12);
            for (int k = 0; k < kInLock; k++, number++) {
                const double beside = (k - (kInLock - 1) / 2.0) / kInLock, layer = own(400 + number);
                const double at = turn + beside * 2 * kPi / head.locks * 0.84, front = softly(0.0, 0.7, std::sin(at));
                // Those in front hide where the trunk ends, and none hangs down much further.
                const double falls = std::max(head.falls * (0.62 + 0.70 * own(500 + number)) * longer, around_ ? 0.0 : front * (head.middle.z + (0.66 + 0.66 * own(500 + number)) * size));
                add_strand(head, number, at, 0.02 + 0.30 * layer, 1.03 - 0.36 * layer - 0.17 * own(700 + number), std::min(falls, head.middle.z + (around_ ? 2.35 : 1.32) * size),
                           std::clamp(0.45 * tone + 0.60 * own(600 + number) - 0.25 * layer + 0.18, 0.0, 1.0), lock);
            }
            // Between two locks one sees others further inside, not a hole.
            for (int k = 0; k < kInside; k++, number++) {
                const double at = turn + (0.5 + 0.22 * (k - 1)) * 2 * kPi / head.locks;
                add_strand(head, number, at, 0.05, 0.62 + 0.10 * k, std::min(head.falls * (0.9 + 0.3 * own(500 + number)), head.middle.z + (around_ ? 1.9 : 1.25) * size), 0.04 + 0.10 * own(600 + number), lock);
            }
        }
    }
    return leaves_.take();
}

// --- Of tiers --------------------------------------------------------------------------------------------------------

class Fir : public Grower {
public:
    using Grower::Grower;
    std::vector<Corner> grow();

private:
    void add_twig(const Vector& from, const Vector& to, double wide, double light, double tone, int bough, double flex);
};

void Fir::add_twig(const Vector& from, const Vector& to, double wide, double light, double tone, int bough, double flex) {
    const Vector along = unit(to - from);
    Vector facing = unit(Vector{0, 0, 1} - along * along.z);
    if (!is_seen(facing, 0.05)) return;
    Vector across = unit(cross(facing, along));
    if (!around_) across = unit(across * 0.6 + unit(cross(eye_, along)) * (dot(cross(eye_, along), across) < 0 ? -0.4 : 0.4));
    PlantCorner like = start(bough, from.z);
    like.shape = PlantShape::kLeaf;
    like.own = std::clamp(tone, 0.0, 0.98);
    like.light = light;
    like.beside = std::clamp(along.x, -1.0, 1.0);
    const double half = wide / 2;
    const Knot knots[4] = {{from - across * half, facing - across * 0.45, -1, 0, 0.55, flex * 0.6}, {from + across * half, facing + across * 0.45, 1, 0, 0.55, flex * 0.6},
                           {to + across * half, facing + across * 0.45 + along * 0.3, 1, 1, 1, flex}, {to - across * half, facing - across * 0.45 + along * 0.3, -1, 1, 1, flex}};
    add(dot(from * 0.4 + to * 0.6, eye_), like, knots);
}

std::vector<Corner> Fir::grow() {
    const int kTiers = around_ ? 10 : 8;
    const double wide = tree_.radius, low = -tree_.rise, tall = 2 * tree_.rise;
    for (int tier = 0; tier < kTiers; tier++) {
        const double part = (tier + 0.15) / kTiers, reach = wide * std::pow(1 - part, 0.82) * own(20 + tier, 0.92, 1.06), up = low + tall * std::pow(part, 0.92);
        PlantCorner inside = start(tier, up);
        inside.sway = 0.80;
        if (tier + 1 < kTiers) {
            if (around_) leaves_.add_core(inside, {0, 0, up - 0.01 * tall}, reach * 0.42, 0.05 * tall, 0.03 * tall);
            else leaves_.add_dark(inside, {0, 0, up - 0.02 * tall}, reach * 0.62, -4);
        }
        const int count = std::max(static_cast<int>(std::lround(6 + 8 * (1 - part))), 5);
        const double first = own(40 + tier) * 2 * kPi;
        for (int i = 0; i < count; i++) {
            const int which = 100 + tier * 40 + i * 2;
            const double turn = first + 2 * kPi * (i + own(which, -0.20, 0.20)) / count, far = reach * own(which + 1, 0.86, 1.10), falls = far * 0.36;
            const Vector way = out_to(turn), beside{-way.y, way.x, 0}, root = way * (far * 0.10) + Vector{0, 0, up + 0.05 * tall}, knee = way * (far * 0.62) + Vector{0, 0, up - falls * 0.55}, tip = way * far + Vector{0, 0, up - falls};
            const double lit = 0.42 + 0.58 * softly(-0.6, 0.9, dot(way, Vector{-0.45, 0.20, 0}) * 1.4 + 0.2) * (0.7 + 0.3 * part), tone = 0.25 + 0.45 * own(which) + 0.20 * part;
            add_twig(root, knee, far * 0.44, lit * 0.55, tone * 0.7, tier, tree_.soft * 0.4);
            for (const double side : {-1.0, 1.0}) add_twig(way * (far * 0.42) + Vector{0, 0, up - falls * 0.30}, tip * 0.88 + beside * (side * far * 0.26), far * 0.30, lit * 0.85, tone, tier, tree_.soft * 0.8);
            add_twig(way * (far * 0.50) + Vector{0, 0, up - falls * 0.36}, tip, far * 0.32, lit, tone + 0.15, tier, tree_.soft);
        }
    }
    // Its tip
    const Vector top{0, 0, low + tall};
    for (int i = 0; i < 4; i++) {
        const Vector way = out_to(kPi * (0.25 + 0.5 * i));
        add_twig(top + Vector{0, 0, 3}, top + way * (wide * 0.13) - Vector{0, 0, 3.5}, wide * 0.14, 1, 0.8, kTiers, tree_.soft);
    }
    return leaves_.take();
}

// --- The oldest one --------------------------------------------------------------------------------------------------

// Lightning has struck it long ago. Its great boughs stand bare over what is left of its leaves.
class Ancient : public OfClouds {
public:
    using OfClouds::OfClouds;
    std::vector<Corner> grow();

private:
    void add_twigs(const Vector& from, const Vector& way, double long_by, double thick, int number, int depth, double behind = 0);
};

void Ancient::add_twigs(const Vector& from, const Vector& way, double long_by, double thick, int number, int depth, double behind) {
    const Vector side = unit(cross(way, eye_)) * ((number % 2 ? 1 : -1) * own(1700 + number, 0.25, 0.6) * long_by * 0.45);
    const Vector knee = from + way * (long_by * 0.5) + side * 0.8, tip = from + way * long_by + side * 0.2 + Vector{0, 0, long_by * 0.12};
    add_bough({{from, thick, 0.9}, {knee, thick * 0.66, 1}, {tip, 0.35, 1}}, 0.15, 60 + number, behind);
    if (depth <= 0) return;
    add_twigs(knee, unit(way * 0.7 - side * (1.1 / std::max(length(side), 0.1))), long_by * 0.52, thick * 0.5, number * 2 + 1, depth - 1);
    add_twigs(from + (tip - from) * 0.72, unit(way * 0.8 + side * (0.9 / std::max(length(side), 0.1))), long_by * 0.36, thick * 0.36, number * 2 + 2, depth - 1);
}

std::vector<Corner> Ancient::grow() {
    constexpr Cloud kClouds[] = {{{-0.72, 0.18, -0.08}, 0.36, 0.25, 0}, {{0.64, 0.42, -0.20}, 0.38, 0.26, 0.1}, {{-0.24, 0.70, -0.36}, 0.29, 0.20, -0.1}, {{0.72, -0.30, 0.18}, 0.27, 0.19, -0.2}};
    place(std::begin(kClouds), std::end(kClouds), 0.03);
    for (int i = 0; i < static_cast<int>(clouds_.size()); i++) fill(i, 2.7, 0.74, 0.4);
    const double size = tree_.radius;
    // Its trunk goes on far up, bends twice and ends in bare twigs. Its boughs leave it one after the other.
    // The eye from above sees all of that lean to the north. For one that goes around it stands in the middle of the trunk, and its lower end is hidden in there.
    std::vector<Bend> trunk = {{{0, 0.48 * size, -1.20 * size}, 3.0, 0.5}, {{0, 0.44 * size, -1.04 * size}, 7.0, 0.5}, {{-0.05 * size, 0.30 * size, -0.66 * size}, 6.6, 0.7}, {{0.05 * size, 0.12 * size, -0.28 * size}, 5.4, 0.9},
                                     {{0.01 * size, -0.12 * size, 0.18 * size}, 4.3, 0.95}, {{0.13 * size, -0.34 * size, 0.60 * size}, 3.2, 1},
                                     {{0.04 * size, -0.50 * size, 0.98 * size}, 2.0, 1}, {{0.13 * size, -0.64 * size, 1.34 * size}, 0.35, 1}};
    const double leans = around_ ? 0.16 : 1;
    for (Bend& bend : trunk) bend.at.y *= leans;
    if (around_) trunk[0].thick = 0.5;
    add_bough(trunk, 0.8, 40);
    add_twigs(trunk[6].at, unit({-0.60, -0.30, 0.75}), 0.36 * size, 1.5, 19, 1);
    add_twigs(trunk[6].at + (trunk[7].at - trunk[6].at) * 0.45, unit({0.72, -0.24, 0.66}), 0.28 * size, 1.1, 18, 1);
    const struct { Vector at, way; double far, thick; int depth; } limbs[] = {
        {{0.01 * size, 0.16 * size, -0.36 * size}, {-0.78, -0.16, 0.56}, 1.22 * size, 3.8, 2}, {{0.03 * size, -0.02 * size, 0.00}, {0.80, -0.30, 0.50}, 1.10 * size, 3.4, 2},
        {{0.05 * size, -0.20 * size, 0.34 * size}, {-0.52, -0.40, 0.72}, 0.78 * size, 2.6, 2}, {{-0.03 * size, 0.30 * size, -0.62 * size}, {-0.62, 0.45, 0.24}, 0.80 * size, 2.8, 1},
        {{0.02 * size, 0.22 * size, -0.48 * size}, {0.62, 0.50, 0.12}, 0.80 * size, 2.8, 1}};
    int number = 1;
    for (const auto& limb : limbs) add_twigs({limb.at.x, limb.at.y * leans, limb.at.z}, unit(limb.way), limb.far, limb.thick, number, limb.depth, limb.way.y < 0 ? 8 : 0), number += 16;
    // Ivy climbs around it
    for (int i = 0; i < 74; i++) {
        const auto chances = [&](int salt) { return chance(seed_ + 23, i, 670 + salt); };
        const double part = std::pow(chances(0), 1.25) * 3.9 + 0.5, step = std::floor(part), t = part - step;
        const size_t from = static_cast<size_t>(step);
        const Vector at = trunk[from].at * (1 - t) + trunk[from + 1].at * t;
        const double turn = 2.6 * part + 0.9 * (chances(1) - 0.5) + (i % 2 ? 2.4 : 0), thick = trunk[from].thick * (1 - t) + trunk[from + 1].thick * t;
        const Vector way = out_to(turn);
        if (!is_seen(way, 0.0)) continue;
        PlantCorner like = start(0, 0);
        like.colours = kVineColours;
        like.form = LeafForm::kLobed;
        like.flex = 0.25;
        like.light = 0.35 + 0.65 * chances(2);
        like.own = 0.05 + 0.55 * chances(3);
        const Vector down = unit(Vector{0.7 * (chances(4) - 0.5), 0, -1} + way * 0.35);
        leaves_.add({like, at + way * (thick * 1.02), down, unit(way - down * dot(way, down)), 4.4 * (0.8 + 0.5 * chances(5)), 1.0, 0.4});
    }
    return leaves_.take();
}

}  // namespace

std::vector<Corner> grow_oak(const Tree& tree, int seed, const PlantSight& sight) { return Oak(tree, seed, sight).grow(); }
std::vector<Corner> grow_cloud(const Tree& tree, int seed, const PlantSight& sight, double wide, double tall) { return OneCloud(tree, seed, sight).grow(wide, tall); }
std::vector<Corner> grow_lime(const Tree& tree, int seed, const PlantSight& sight) { return Lime(tree, seed, sight).grow(); }
std::vector<Corner> grow_willow(const Tree& tree, int seed, const PlantSight& sight) { return Willow(tree, seed, sight).grow(); }
std::vector<Corner> grow_fir(const Tree& tree, int seed, const PlantSight& sight) { return Fir(tree, seed, sight).grow(); }
std::vector<Corner> grow_ancient(const Tree& tree, int seed, const PlantSight& sight) { return Ancient(tree, seed, sight).grow(); }

}  // namespace beyond
