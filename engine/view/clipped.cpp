#include "view/clipped.h"

#include "view/all_around.h"
#include "view/chance.h"
#include "view/leaves.h"
#include "view/season_leaves.h"
#include "view/snow_leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kTurn = kPi * 0.763932022500210;  // from one twig to the next, so that they never stand in rows
constexpr double kFar = 1000;                      // behind everything
constexpr Vector kTop{0, 0.371, 0.929};            // The shears went around this place, which one sees in the middle of the dome.
constexpr double kBare = 0.24;                     // Where so many leaves are gone one sees what is behind them.

class Clipped {
public:
    Clipped(const Tree& tree, int seed, int variant) : tree_(tree), seed_(seed), variant_(variant), size_(0.97 + 0.06 * own(1)), tone_(own(2) - 0.5), crown_(tree, variant) {}
    std::vector<Corner> grow();

private:
    struct Dome {
        Vector middle;
        double size;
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
    Vector yellow(const Dome& dome, const Vector& way, double wide, double rise) const;
    void add_root(double width, const Vector& lean = {});
    void add_sprig(PlantCorner like, int which, const Vector& root, const Vector& way, const Vector& along, double nearer);
    void add_inside(const Dome& dome);
    void add_boughs(const Dome& dome);
    void add_twig(const Dome& dome, int which, const Vector& way);
    SnowyDome snow_on(const Dome& dome) const;

    const Tree& tree_;
    const int seed_, variant_;
    const double size_, tone_;  // no two are the same
    const bool around_ = AllAround::is_on();  // It is seen from all sides.
    const Vector eye_ = around_ ? Vector{0, 0, 1} : kPlantEye;
    const SeasonCrown crown_;
    Leaves leaves_;
};

PlantCorner Clipped::start() const {
    PlantCorner corner;
    corner.x = tree_.middle;
    // From above the offset is part of the drawing. A moving eye needs a fixed centre in the room.
    if (around_) corner.z = tree_.tub > 0 ? 10.4 : tree_.high;
    else corner.high = static_cast<int>(tree_.high);
    corner.colours = tree_.colours;
    corner.form = LeafForm::kSprig;
    corner.sway = 0.80;
    return corner;
}

std::vector<Corner> Clipped::grow() {
    constexpr double kSmaller = 0.94;
    // Today's eye sees what is high further in the north, and there the game has drawn it.
    const double north = around_ ? tree_.stands : 0;
    if (!around_ || tree_.tub > 0) {
        if (tree_.tub <= 0) add_root(tree_.behind > 0 ? 3.2 : 1.5);
        if (tree_.behind > 0) add_dome({{0, -tree_.behind, 0}, kSmaller, 9000, 0});
        add_dome({{0, -north, 0}, 1, 100, tree_.behind > 0 ? kFar * 2 : 0});
    } else if (tree_.behind > 0) {
        // One tall crown. Its neighbour leans into the flank below the shoulder.
        add_root(3.2);
        const double side = own(6) < 0.5 ? -1 : 1;
        add_dome({{2.1 * side, -tree_.behind - 1.7, -4.8}, 0.71, 9000, 0});
        add_dome({{-0.5 * side, -2.6, -1.3}, 1, 100, kFar * 2});
    } else {
        // Three short stems fan out from the same root in the shade.
        for (int i = 0; i < 3; i++) {
            const double turn = 2 * kPi * (own(5) + i / 3.0);
            add_root(0.71, {std::cos(turn), std::sin(turn), 0});
        }
        if (variant_ == 4) {
            add_dome({{5.3, -1.2, -4.8}, 0.53, 9000, 0});
            add_dome({{-1.5, 0, -3.2}, 0.91, 100, 0});
        } else add_dome({{0, 0, -3.2}, 1, 100, 0});
    }
    return leaves_.take();
}

void Clipped::add_dome(const Dome& dome) {
    const double over = tree_.blooms ? 1.9 : 2.2, each = tree_.blooms ? 0.62 : 0.36;  // So many lie over each other, and so much of its square each one covers.
    const double radius = tree_.radius * size_ * dome.size;
    PlantCorner dark = start();
    if (tree_.season.is(Season::kAutumn)) dark.colours = kBarkColours;
    if (crown_.bare() >= kBare) add_boughs(dome);
    else if (!around_) leaves_.add_dark(dark, dome.middle - Vector{0, 0, 1}, radius * 0.93, dome.nearer - kFar);
    else add_inside(dome);
    constexpr double kSeen = 1.12, kAll = 2.0;  // of half a ball
    const double spread = around_ && tree_.tub <= 0 ? (tree_.behind > 0 ? 1.30 : 1.18) : 1;
    const int count = static_cast<int>(2 * kPi * radius * radius * over * spread / (tree_.leaf * tree_.leaf * each) * (around_ ? kAll / kSeen : 1));
    const Vector aside{1, 0, 0}, above = cross(eye_, aside);
    for (int i = 0; i < count; i++) {
        const int which = dome.first + i * 9;
        const double up = 1 - (around_ ? kAll : kSeen) * (i + own(which)) / count, turn = i * kTurn + 0.7 * own(which + 1), flat = std::sqrt(std::max(1 - up * up, 0.0));
        add_twig(dome, which, eye_ * up + aside * (std::cos(turn) * flat) + above * (std::sin(turn) * flat));
    }
    if (tree_.snows) add_snow(leaves_, snow_on(dome));
}

SnowyDome Clipped::snow_on(const Dome& dome) const {
    const double size = size_ * dome.size;
    SnowyDome snow{start(), dome.middle, tree_.radius * size, tree_.rise * size};
    if (around_ && tree_.picture == kYellowPicture) {
        const Vector tip = yellow(dome, {0, 0, 1}, 0, snow.rise);
        snow.middle.x = tip.x;
        // A little snow bridges the dip between the two shoulders.
        snow.rise = tip.z - dome.middle.z + (variant_ == 1 ? 1.8 : 0);
    }
    snow.like.flex = tree_.soft;
    snow.nearer = dome.nearer + 1.6;
    snow.seed = seed_ + dome.first;
    return snow;
}

// The two red crowns share their lower branches. They fill the space between them below the smaller one.
double spread_below(double up) { return 0.18 + 0.38 * softly(0.5, -0.5, up); }

// The shade under a dense crown closes it even when the eye looks straight through two leaves.
// In the tub the lowest ring sinks two pixels into the soil. The drawing has no trunk.
void Clipped::add_inside(const Dome& dome) {
    constexpr int kSides = 12;
    const bool tub = tree_.tub > 0;
    const double radius = tree_.radius * size_ * dome.size;
    const auto at = [&](int side, int row) {
        constexpr double kBush[] = {0.12, 0.42, 0.74, 0.53};
        constexpr double kWinter[] = {0.39, 0.74, 0.84, 0.56};
        constexpr double kWidth[] = {0.37, 0.71, 0.84, 0.58};
        constexpr double kHeight[] = {-0.64, -0.34, 0.04, 0.55};
        const double turn = side * 2 * kPi / kSides;
        PlantCorner p = start();
        p.shape = PlantShape::kHollow;
        p.along = 0.5;
        p.sway = 0;
        p.light = 0.10;
        p.turned_x = std::cos(turn);
        p.turned_y = std::sin(turn);
        // Winter berries leave more room between them than blossoms. The inner branches follow the broad skirt of each crown.
        const bool berries = tree_.snows && tree_.picture == kPinkBush;
        const double wide = radius * (tub ? kWidth[row] : berries ? kWinter[row] : kBush[row]);
        // The shade must lean with the flowers or its upper rim cuts through the back.
        Vector middle = dome.middle;
        if (tree_.picture == kYellowPicture) {
            middle = yellow(dome, {0, 0, kHeight[row]}, 0, tree_.rise * dome.size);
            p.colours = kNeedleColours;
        } else {
            const double depth = tree_.high + dome.middle.z + 2.0;
            middle.z += kHeight[row] * (tub ? 10.3 : row < 2 ? depth / 0.64 : tree_.rise * dome.size);
        }
        p.x += p.turned_x * wide + middle.x;
        p.y = p.turned_y * wide + middle.y;
        if (berries) {
            p.colours = kNeedleColours;
            if (dome.size == 1) p.y += p.turned_y * wide * spread_below(kHeight[row]);
        }
        p.z += middle.z;
        return p;
    };
    for (int i = 0; i < kSides; i++) {
        for (int j = 0; j < 3; j++) leaves_.add(dome.nearer - kFar, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
    }
}

// A single root at the centre, also where the shears have left two lobes.
void Clipped::add_root(double width, const Vector& lean) {
    constexpr int kSides = 8;
    const auto at = [&](int side, double up) {
        const double turn = side * 2 * kPi / kSides;
        const double thick = width * (1.02 - up * 0.29 + 0.14 * own(50 + side % kSides));
        PlantCorner p;
        p.shape = PlantShape::kStave;
        p.colours = kBarkColours;
        p.own = 0.24 + 0.18 * own(62 + side % kSides);
        p.turned_x = std::cos(turn);
        p.turned_y = std::sin(turn);
        const double out = 0.84 + 3.3 * up;
        p.x = tree_.middle + p.turned_x * thick + lean.x * out;
        p.y = p.turned_y * thick - tree_.behind * 0.5 + lean.y * out;
        p.z = up * 5.5;
        p.light = 0.32 - 0.18 * up;
        p.across = side % 2 ? 0.33 : -0.33;
        p.along = 1 - up;
        return p;
    };
    for (int i = 0; i < (around_ ? kSides : kSides / 2); i++) {
        leaves_.add(-kFar, {at(i, 1), at(i + 1, 1), at(i + 1, 0), at(i, 0)});
    }
}

void Clipped::add_boughs(const Dome& dome) {
    constexpr int kBoughs = 13, kTwigs = 4;
    const double radius = tree_.radius * size_ * dome.size;
    const auto place = [&](const Vector& way, double part) { return dome.middle + Vector{way.x * radius, way.y * radius, way.z * (way.z > 0 ? tree_.rise : radius * 0.65)} * part; };
    const auto add = [&](const Vector& from, const Vector& to, double wide, double own, int bough) {
        PlantCorner like = start();
        like.form = LeafForm::kPointed;
        like.colours = kDryColours;
        like.own = own;
        like.light = 0.45 + 0.45 * softly(-0.2, 1.0, to.z / radius);
        like.bough = bough * 5;
        const Vector way = to - from;
        Vector normal = kPlantEye - unit(way) * dot(unit(way), kPlantEye);
        leaves_.add({like, from, unit(way), unit(normal), length(way), wide / length(way), 0, 0.2}, dome.nearer + dot((from + to) * 0.5, kPlantEye) - radius * 0.5);
    };
    for (int i = 0; i < kBoughs; i++) {
        const int which = dome.first + 7000 + i * 19;
        const double up = 0.96 - 1.10 * (i + own(which)) / kBoughs, turn = i * kTurn + 0.8 * own(which + 1), flat = std::sqrt(std::max(1 - up * up, 0.0));
        const Vector way{std::cos(turn) * flat, std::sin(turn) * flat, up};
        const Vector stem = around_ && tree_.tub <= 0 ? Vector{0, -tree_.behind * 0.5, 4 - tree_.high} : dome.middle - Vector{0, 0, radius * 0.62};
        const Vector knee = place(unit(way + Vector{0, 0, 0.25}), 0.52);
        add(stem, knee, 1.1, 0.45 + 0.2 * own(which + 2), i);
        for (int k = 0; k < kTwigs; k++) {
            const auto aside = [&](int salt) { return 0.62 * (own(which + 3 + k * 4 + salt) - 0.5) * 2; };
            const Vector end = place(unit(way + Vector{aside(0), aside(1), aside(2) * 0.6}), 0.90 + 0.12 * own(which + 6 + k * 4));
            add(knee + (knee - stem) * -0.06, end, 0.60, 0.55 + 0.3 * own(which + 5 + k * 4), i);
        }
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
        const double band = way.z - 0.11 * std::fabs(way.x) - 0.84;
        return {0.28 * softly(0.1, 0.9, std::sin(band * 2 * kPi / 0.46)), way.z > 0.93 ? 1.5 : 0.85 * std::cos(band * 2 * kPi / 0.46)};
    }
    constexpr double kRing = 0.33, kWide = 0.17, kLight = 0.78;  // the middle of the ring that is cut into it, half its width, and how far the light one reaches around it
    const double groove = high < 0 ? 0 : 1 - softly(0.35, 1.0, std::fabs(out - kRing) / kWide);
    double reach = kLight;
    if (tree_.blooms) reach += 0.16 * std::cos(std::atan2(way.x, way.z * kTop.y - way.y * kTop.z) * tree_.boughs[0]);  // One ray of the star points to the north.
    return {groove, 1.7 * softly(reach + 0.04, reach - 0.04, out) - 1.5 * groove - 0.85};
}

// Most leaves lie flat behind the flowers. A few new shoots have grown through them.
void Clipped::add_sprig(PlantCorner like, int which, const Vector& root, const Vector& way, const Vector& along, double nearer) {
    like.colours = kNeedleColours;
    like.own = 0.18 + own(which) * 0.22;
    like.light = 0.08 + 0.20 * like.light;
    leaves_.add({like, root - way * 1.4 - along * 2.2, along, way, 5.5, 0.84, 0.3}, nearer - 2);
    if (tree_.picture == kYellowPicture && way.z > 0.0 && way.z < 0.8) {
        const Vector across = cross(way, along);
        leaves_.add({like, root - way * 1.7 - across * 2.2, across, way, 5.5, 0.84, 0.3}, nearer - 2);
    }
    if (way.z < -0.5 || own(which + 2) > 0.10) return;
    like.light += 0.38;
    for (double side : {-1.0, 1.0}) {
        const Vector tip = unit(way + along * side * 0.8), face = unit(way * 0.8 - along * side);
        leaves_.add({like, root - way * 0.95, tip, face, 3.55 + side * 0.6, 0.6, 0.26}, nearer + 1);
    }
}

// A broad skirt over the stems. The tips flatten out as they approach the ground.
Vector Clipped::yellow(const Dome& dome, const Vector& way, double wide, double rise) const {
    const double down = std::max(-way.z, 0.0);
    wide *= 1.0 + 0.27 * down;
    const double below = (tree_.high + dome.middle.z - 0.9) * (1.42 - 0.42 * down * down);
    Vector at = dome.middle + Vector{way.x * wide, way.y * wide, way.z * (way.z > 0 ? rise : below)};
    const double top = softly(-0.15, 0.95, way.z);
    switch (variant_) {
    case 0: at.x += 3.2 * top; break;  // leaning over the path
    case 1: at.z -= 3.7 * top * softly(0.52, 0, std::fabs(way.x + 0.14 * way.y)); break;  // a gap in the top
    case 2: at.z -= 2.4 * top; break;  // low and wide
    case 3: at.z += top * (1.2 - 3.4 * way.x); break;  // a high shoulder
    case 4: break;  // a smaller crown at the side
    case 5:
        at.x -= 2.1 * top;
        at.z += 2.3 * top * way.x;
        break;
    }
    return at;
}

void Clipped::add_twig(const Dome& dome, int which, const Vector& way) {
    const auto chances = [&](int salt) { return own(which + 2 + salt); };
    Cut cut = cut_at(way);
    // In spring the flowers grow over what the shears have cut.
    if (tree_.season.is(Season::kSpring) && !tree_.blooms) cut = {0.4 * cut.groove, cut.tone + 0.9 * cut.groove};
    const double waves = lump(way), order = chances(6);
    const double radius = tree_.radius * size_ * dome.size * (0.96 + 0.03 * order + (tree_.tub > 0 ? 0.060 : 0.015) * waves - 0.15 * cut.groove);
    double wide = radius, below_by = 0.65 * radius;
    if (around_ && tree_.tub > 0) {
        // The waist just clears the insides of the stakes. Below it the leaves disappear into the soil.
        wide = radius * (0.90 - 0.13 * softly(0.0, 0.55, -way.z));
        below_by = 6.6;
        if (way.z < -0.89) return;
    } else if (tree_.tub <= 0) {
        if (around_) {
            below_by = tree_.high + dome.middle.z + 1.5;
            wide *= (tree_.behind > 0 ? 1.03 : 1.13) + 0.09 * waves - 0.09 * way.z;
        } else if (tree_.behind == 0) wide *= 1.0 - 0.55 * softly(0.0, 1.0, -way.z);
    }
    const double rise = radius * tree_.rise / tree_.radius;
    Vector root = around_ && tree_.picture == kYellowPicture ? yellow(dome, way, wide, rise)
                                                            : dome.middle + Vector{way.x * wide, way.y * wide, way.z * (way.z > 0 ? rise : below_by)};
    if (around_ && tree_.blooms) {
        if (tree_.behind > 0 && dome.size == 1) root.y += way.y * wide * spread_below(way.z);
        root.z += (tree_.tub > 0 ? 1.25 : 0.90) * waves * softly(-0.9, 0.2, way.z);
    }
    const Vector outline = way - eye_ * dot(way, eye_), aside = unit(cross(way, Vector{0.3, 0.9, 0.1})), above = cross(way, aside);
    const double edge = softly(0.70, 1.0, length(outline)), turn = chances(1) * 2 * kPi, sunny = dot(way, kPlantLight), nearer = dome.nearer + dot(root, kPlantEye);
    // Whatever the colour, the light falls on the top, and the foot is dark.
    PlantCorner like = start();
    like.light = (0.12 + 0.88 * softly(-0.30, 0.85, sunny)) * softly(-0.75, 0.42, way.z) * (1 - 0.55 * cut.groove) * (0.70 + 0.30 * order);
    // Light comes through a thin crown.
    if (crown_.bare() >= kBare) like.light = 0.28 + 0.72 * like.light;
    like.flex = tree_.soft;
    like.bough = static_cast<int>((std::atan2(way.y, way.x) / kPi + 1) * 3) * 5;
    // Below the edge of the snow it is dark.
    if (tree_.snows) like.light *= 1 - 0.35 * softly(0.22, 0.02, snow_on(dome).line_at(std::atan2(way.y, way.x)) - way.z);
    // Snow on the ground reflects a little light into the low branches of the berry hedge.
    const bool hedge = around_ && tree_.snows && tree_.picture == kPinkBush;
    if (hedge) like.light += (1 - like.light) * (0.18 + 0.10 * order) * softly(0.25, -0.5, way.z);
    const bool berries = tree_.snows && tree_.blooms;
    SeasonLeaf season{tree_.blooms ? SeasonLeaf::kBlossom : SeasonLeaf::kGreen, tree_.blooms ? tree_.blossoms : tree_.colours};
    // What the light reaches turns first, and all around in soft patches.
    if (!tree_.season.is(Season::kNone)) season = crown_.leaf(0.5 + 0.3 * waves + 0.4 * way.z, std::clamp(0.80 * chance(seed_, which, 1218) + 0.10 + 0.10 * waves, 0.0, 0.9999));
    if (season.what == SeasonLeaf::kGone) return;
    const bool below = tree_.blooms && which % 5 == 0;  // These close the gaps between the others.
    if (below && tree_.season.is(Season::kSpring)) season = {SeasonLeaf::kBlossom, tree_.blossoms};
    if (season.what == SeasonLeaf::kBlossom && !(berries && chances(7) < 0.45)) {
        // Small blossoms, each a little aside of the next, and between them it is dark.
        like.shape = PlantShape::kBlossom;
        like.colours = season.colours;
        like.own = std::clamp(0.44 + 0.08 * tone_ + 0.04 * waves + 0.42 * cut.tone + 0.14 * (chances(4) - 0.5), 0.0, 1.0);
        if (around_ && tree_.blooms && !berries && which % (tree_.tub > 0 ? 4 : 2) == 0) {
            add_sprig(like, which, root, way, aside * std::cos(turn) + above * std::sin(turn), nearer);
        }
        const Vector faces = unit(way + aside * (0.7 * (chances(2) - 0.5)) + above * (0.7 * (chances(3) - 0.5)) + outline * (0.25 * edge));
        const double low = around_ && tree_.tub <= 0 ? 0.09 + 0.16 * softly(0.1, 0.75, -way.z) : 0;
        const double half = (tree_.blooms ? tree_.leaf : 3.3) * (0.44 + 0.16 * chances(5)) * (1 + low);
        if (berries) {
            // Along the lower edge the berries turn away from the path. A sprig behind them closes the gaps between clusters.
            if (hedge && way.z < -0.08 && which % 2 == 0) {
                add_sprig(like, which, root, way, aside * std::cos(turn) + above * std::sin(turn), nearer);
            }
            like.own *= 0.62;
            leaves_.add_berries(like, root, faces, half * 1.1, dome.nearer + 1.4 * order);
            return;
        }
        if (!below) {
            leaves_.add_blossom(like, root, faces, half, dome.nearer + 1.4 * order);
            return;
        }
        // Large ones in the shade of the others
        like.light *= 0.6;
        like.own *= 0.5;
        leaves_.add_blossom(like, root * 0.96 + dome.middle * 0.04, way, half * 1.8, dome.nearer - 3);
        return;
    }
    // Twigs point in every direction, but lie close to the dome: somebody was here with the shears.
    const Vector down = unit((aside * std::cos(turn) + above * std::sin(turn)) * (1 - 0.30 * edge) + outline * (0.10 + 0.20 * edge) + way * (0.04 + 0.16 * chances(2)));
    Vector normal = way - down * dot(way, down);
    normal = length(normal) > 0.05 ? unit(normal) : above;
    const double tilt = (chances(3) - 0.5) * 0.6;
    normal = unit(normal * std::cos(tilt) + unit(cross(normal, down)) * std::sin(tilt));
    if (dot(normal, around_ ? way : kPlantEye) < 0) normal = normal * -1;
    like.own = std::clamp(0.36 + 0.16 * tone_ + 0.08 * waves + 0.34 * cut.tone + 0.30 * order * chances(4), 0.0, 0.94);
    const double size = (tree_.blooms ? 1.35 : 1) * tree_.leaf * (0.82 + 0.36 * chances(5));
    if (below && !berries) like.light *= 0.75;
    like.colours = berries ? kNeedleColours : season.colours;
    leaves_.add({like, root - down * (size * 0.4), down, normal, size, 0.86, 0.4}, nearer + (berries ? 0 : 1.6) * order);
}

}  // namespace

std::vector<Corner> grow_clipped(const Tree& tree, int seed, int variant) { return Clipped(tree, seed, variant).grow(); }

}  // namespace beyond
