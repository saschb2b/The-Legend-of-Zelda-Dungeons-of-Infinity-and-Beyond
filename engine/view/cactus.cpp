#include "view/cactus.h"

#include "view/chance.h"
#include "view/leaves.h"
#include "view/snow_leaves.h"

namespace beyond {

// The two pairs by the houses and the two rows along the paths were planted together.
// The sand has one old plant below the ox skull. Numbers a page apart share a small picture.
int cactus_at(int column, int row) {
    constexpr int kPage = kPlantCells[kCactusPicture].variants;
    if (row == 22 && column == 28) return 0;
    if (row == 22 && column == 32) return 1;
    if (column == 45) return row == 22 ? 3 : 4;
    if (column == 62) return kPage + std::clamp((row - 44) / 3, 0, 2);
    if (column == 47) {
        constexpr int kRow[] = {9, 2, 10, 0};
        return kPage * 2 + kRow[std::clamp((row - 54) / 3, 0, 3)];
    }
    if (column == 34 && row == 36) return 11;
    if (column == 33) return row == 18 ? 6 : 2;
    if (column == 51) return 5;
    if (column == 26) return 9;
    if (column == 3) return 1 + 2 * kPage;
    if (column == 21) return 8;
    if (column == 5) return 10;
    if (column == 44) return 3 + kPage;
    return 7;
}

namespace {

constexpr double kCircle = 6.283185307179586;
constexpr Vector kUp{0, 0, 1};
Vector out(double turn) { return {std::cos(turn), std::sin(turn), 0}; }

enum Kind { kBarrel, kChildren, kColumn, kSquat, kOld };
struct Stem {
    Vector foot, lean;
    double radius, high, turn;
    int ribs;
    bool small = false;
};

class Cactus {
public:
    Cactus(const Tree& tree, int variant) : tree_(tree), seed_(variant * 7919 + tree.left * 131 + tree.top), picture_(variant % kPlantCells[kCactusPicture].variants),
        kind_(picture_ < 3 ? kBarrel : picture_ < 6 ? kChildren : picture_ < 9 ? kColumn : picture_ < 11 ? kSquat : kOld) {}
    std::vector<Corner> grow();

private:
    double own(int n) const { return chance(seed_, n, 216); }
    double between(int n, double a, double b) const { return a + (b - a) * own(n); }
    void face(const PlantCorner& a, const PlantCorner& b, const PlantCorner& c, const PlantCorner& d, double nearer = 0);
    void point(Vector a, Vector b, Vector c, Vector tip, PlantColours colour, double tone, double nearer, LeafForm form = LeafForm::kSolid);
    void stem(const Stem& plant);
    void arm(const Stem& plant, int rib, const Vector (&edge)[6]);
    void hole(const Vector (&edge)[6], Vector away);
    void flower(const Stem& plant);
    void ground(const Stem& plant);

    const Tree& tree_;
    const int seed_, picture_;
    const Kind kind_;
    Leaves leaves_;
};

PlantCorner solid(Vector at, Vector normal, PlantColours colour, double tone) {
    PlantCorner corner;
    corner.x = at.x;
    corner.y = at.y;
    corner.z = at.z;
    corner.shape = PlantShape::kRib;
    corner.form = LeafForm::kSolid;
    corner.colours = colour;
    corner.own = tone;
    corner.turned_x = normal.x;
    corner.turned_y = normal.y;
    return corner;
}

void Cactus::face(const PlantCorner& a, const PlantCorner& b, const PlantCorner& c, const PlantCorner& d, double nearer) {
    const Vector sum{a.x + b.x + c.x + d.x, a.y + b.y + c.y + d.y, a.z + b.z + c.z + d.z};
    leaves_.add(dot(sum, kPlantEye) * 0.25 + nearer, {a, b, c, d});
}

// Two quads, folded on opposite edges, close a point on all four sides.
void Cactus::point(Vector a, Vector b, Vector c, Vector tip, PlantColours colour, double tone, double nearer, LeafForm form) {
    const Vector root = (a + b + c) * (1.0 / 3), along = unit(tip - root);
    const auto base = [&](Vector at) { return solid(at, unit(at - root + along * 0.15), colour, tone * 0.72); };
    PlantCorner first = base(a), second = base(b), third = base(c), end = solid(tip, along, colour, tone);
    first.form = second.form = third.form = end.form = form;
    face(first, second, third, end, nearer);
    face(second, first, end, third, nearer);
}

std::vector<Corner> Cactus::grow() {
    const double turn = own(1) * kCircle;
    const Vector foot{tree_.middle, -tree_.stands, 0};
    Stem main{foot, out(turn) * between(3, 0.18, 1.25), tree_.radius * between(4, 0.85, 1.01), tree_.rise * between(2, 0.90, 1.07), turn, 8 + 2 * static_cast<int>(own(5) * 3)};
    if (picture_ == 0) main.radius *= 0.92;
    if (picture_ == 1) {
        main.ribs = 10;
        main.high *= 0.94;
    }
    if (kind_ == kOld) main = {foot, {-2.7, 0.45, 0}, 6.1, 19.2, kCircle * 0.225, 10};
    if (kind_ == kSquat) main = {foot, main.lean * 0.5, 7.1, between(2, 11.6, 13.6), turn, 12};
    if (kind_ == kColumn) main = {foot, main.lean * 0.6, between(4, 3.25, 3.85), 20.5 + own(2), between(6, -0.5, 0.5), 8};
    if (kind_ == kChildren) {
        main.radius = between(4, 4.4, 4.85);
        main.ribs = 8;
        main.lean = {0, -0.85, 0};
        for (int i = 0; i < (picture_ == 4 ? 1 : 2); i++) {
            const double angle = (i ? 2.58 : 0.54) + between(7 + i, -0.26, 0.26);
            const Vector way = out(angle);
            const double radius = between(12 + i, 1.8, 2.18);
            stem({foot + way * (main.radius + radius - 0.35), way * 0.7, radius, between(14 + i, 5.3, 9.2), turn + i, 6, true});
        }
    }
    ground(main);
    stem(main);
    flower(main);
    if (tree_.snows) {
        PlantCorner snow;
        snow.colours = kWhiteColours;
        add_snow(leaves_, {snow, foot + main.lean + kUp * (main.high - 3.8), main.radius, 4.1, 0.70, 40, seed_});
    }
    return leaves_.take();
}

// At the foot, the belly and the shoulder use the old barrel's profile. The two sides of a
// furrow meet at one place, but their normals turn away from one another there.
void Cactus::stem(const Stem& plant) {
    constexpr double kAt[] = {0, 0.18, 0.42, 0.66, 0.84, 0.95, 1};
    constexpr double kWide[] = {0.80, 0.95, 1, 0.94, 0.76, 0.48, 0.16};
    constexpr double kTall[] = {0.92, 0.98, 1, 1, 0.98, 0.76, 0.27};
    constexpr double kUpward[] = {0, 0, 0, 0.18, 0.45, 0.75, 0.98};
    constexpr int kAlong[] = {0, 2, 6, 10, 13, 14, 15};
    const int ribs = plant.ribs, step = plant.small ? 2 : 1;
    const double arc = kCircle / ribs, tone = between(10, 0.37, 0.54);
    const auto at = [&](int half, int row) {
        const double turn = plant.turn + half * arc / 2;
        const double wide = kind_ == kColumn ? kTall[row] : kWide[row];
        const double radius = plant.radius * wide * (half % 2 && row < 6 ? 0.84 : 1);
        const double scar = kind_ == kOld && (row == 2 || row == 3) ? between(250 + (half + 2 * ribs) % (2 * ribs), -0.07, 0.06) : 0;
        // At the two arm holes bring the shoulder edges closer to the diameter of the shoot.
        const double neck = kind_ != kColumn ? 0 : row == 1 ? 0.045 : row == 3 ? -0.045 : 0;
        return plant.foot + (plant.lean + kUp * plant.high) * (kAt[row] + neck + scar) + out(turn) * radius;
    };
    for (int i = 0; i < ribs; i++) {
        const int crest = 2 * i;
        const double turn = plant.turn + i * arc;
        const Vector away = out(turn), side = out(turn + kCircle / 4);
        const int shift = i % 2;
        const bool elbow = kind_ == kColumn && (i == 0 || (i == ribs / 2 && picture_ != 6));
        const int joint = elbow ? (i == 0 ? 2 : 1) : kind_ == kOld && i == 0 ? 2 : -1;
        for (int row = 0; row < 6; row += step) {
            const int next = row + step;
            if (row == joint) {
                const Vector edge[] = {at(crest - 1, row), at(crest, row), at(crest + 1, row), at(crest + 1, next), at(crest, next), at(crest - 1, next)};
                if (elbow) arm(plant, i, edge);
                else hole(edge, away);
                continue;
            }
            const bool cork = kind_ == kOld && row < 2 + static_cast<int>(own(80 + i) * 2);
            const auto corner = [&](int which, int h) {
                const double up = kUpward[h], flat = std::sqrt(1 - up * up);
                const Vector normal = out(turn + which * (arc / 2 + 0.95)) * flat + kUp * up;
                const bool woody = h == 0 || (cork && (h < 2 || h == row || which != 0));
                PlantCorner p = solid(at(crest + which, h), normal, woody ? kBarkColours : tree_.colours, woody ? 0.03 + 0.14 * own(90 + i) : tone);
                p.light = (h == 0 ? 0.21 : 0.46 + 0.54 * kAt[h]) * (which ? 0.66 : 1);
                if (cork) p.shape = PlantShape::kStave;
                if (!cork && !plant.small) p.form = LeafForm::kPointed;
                p.across = which * (cork ? 0.67 : 1.0);
                p.along = std::min(kAlong[h] + shift, 15) / 15.0;
                return p;
            };
            for (int j : {-1, 0}) face(corner(j, next), corner(j + 1, next), corner(j + 1, row), corner(j, row));
            // The shader draws the little star of short spines. The long one stands on the
            // same line, interpolated on the actual edge between two rings, even on a lean.
            if (cork || (plant.small && row != 2)) continue;
            for (int mark : {3, 8, 13}) {
                const int line = mark - shift;
                if (line < kAlong[row] || line >= kAlong[next] || (plant.small && mark != 8)) continue;
                const double part = static_cast<double>(line - kAlong[row]) / (kAlong[next] - kAlong[row]);
                const Vector a = at(crest, row), b = at(crest, next), root = a + (b - a) * part;
                const Vector along = unit(b - a), normal = unit(cross(side, along));
                const double wide = plant.small ? 0.25 : 0.51, size = plant.small ? 0.88 : kind_ == kSquat ? 2.67 : kind_ == kColumn ? 1.62 : 2.20;
                const Vector high = root + along * wide, low = root - along * (0.5 * wide);
                const Vector tip = root + (normal + along * 0.24 + side * between(110 + 3 * i + mark, -0.17, 0.17)) * (size * between(170 + i + mark, 0.82, 1.10));
                point(high, low + (side - normal * 0.56) * wide, low - (side + normal * 0.56) * wide, tip, kDryColours, 1, dot(normal, kPlantEye) * 1.2, LeafForm::kSpine);
            }
        }
    }
    const auto top = [&](int i) { return solid(at(i, 6), kUp, kBarkColours, 0.15); };
    for (int i = 0; i < ribs - 1; i++) face(top(i), top(i + 1), top(2 * ribs - 2 - i), top(2 * ribs - 1 - i));
}

// One patch of the skin folds out into an elbow, then upwards. It has no cut end inside the stem.
void Cactus::arm(const Stem& plant, int rib, const Vector (&edge)[6]) {
    const Vector away = out(plant.turn + rib * kCircle / plant.ribs), across = cross(kUp, away);
    const Vector base = (edge[1] + edge[4]) * 0.5;
    const double high = rib ? 6.4 : 5.3;
    // Carry a round cross section along a level shoot, a quarter circle and the upright end.
    // The inside radius of the turn stays positive even on the crest of a rib.
    constexpr int kSides = 10;
    constexpr double kBend = 2.42, kStart = 0.70, kThick = 1.62;
    const auto ring = [&](int row, int i) {
        constexpr double kDegrees[] = {7, 42, 77, 90};
        const double turn = (i - 1) * kCircle / kSides, bend = kDegrees[row] * kCircle / 360;
        const double rise = row == 3 ? high - 0.78 : kBend * (1 - std::cos(bend));
        const Vector centre = base + away * (kStart + kBend * std::sin(bend)) + kUp * rise;
        const Vector outer = away * std::sin(bend) - kUp * std::cos(bend);
        const Vector normal = outer * std::cos(turn) + across * std::sin(turn);
        const double radius = kThick * (i % 2 ? 0.84 : 1.0) * (row == 3 ? 0.88 : 1);
        PlantCorner p = solid(centre + normal * radius, unit(normal + kUp * (row == 3 ? 0.76 : 0.0)), tree_.colours, i % 2 ? 0.31 : 0.45);
        p.light = (i % 2 ? 0.72 : 1.0) * (0.63 + 0.12 * row);
        p.across = i % 2;
        p.along = (row == 3 ? 8 : 5 + row) / 15.0;
        p.form = LeafForm::kPointed;
        return p;
    };
    // Two extra intervals on either flank turn the six edges of the opening into five ribs.
    constexpr int kJoin[] = {0, 1, 2, 5, 6, 7, 10};
    for (int i = 0; i < 6; i++) {
        const int a = kJoin[i], b = kJoin[i + 1];
        const auto join = [&](int n) {
            const Vector offset = edge[n] - base;
            PlantCorner p = solid(edge[n], unit(away + (offset - away * dot(offset, away)) * 0.38), tree_.colours, 0.36);
            p.light = n % 3 == 1 ? 0.82 : 0.53;
            return p;
        };
        const PlantCorner first = join(i), next = join((i + 1) % 6);
        if (b == a + 1) face(first, next, ring(0, b), ring(0, a));
        else {
            face(first, next, ring(0, b), ring(0, b - 1));
            face(first, ring(0, b - 1), ring(0, a + 1), ring(0, a));
        }
    }
    const Vector tip = base + away * (kStart + kBend) + kUp * high;
    const PlantCorner cap = solid(tip, kUp, tree_.colours, 0.52);
    for (int i = 0; i < kSides; i++) {
        for (int j = 0; j < 3; j++) face(ring(j, i), ring(j, i + 1), ring(j + 1, i + 1), ring(j + 1, i));
        if (i % 2) continue;
        face(cap, ring(3, i), ring(3, i + 1), ring(3, i + 2));
        const PlantCorner crest = ring(3, i);
        const Vector root{crest.x, crest.y, crest.z}, normal = unit(Vector{crest.turned_x, crest.turned_y, 0}), side = cross(normal, kUp);
        const Vector low = root - kUp * 0.16 - normal * 0.21;
        point(root + kUp * 0.32, low - side * 0.33, low + side * 0.33, root + normal * 1.25 + kUp * 0.48, kDryColours, 1, 0.6, LeafForm::kSpine);
    }
}

// A round wound across the rib. The lip rolls inward before the light dies away.
void Cactus::hole(const Vector (&edge)[6], Vector away) {
    constexpr int kSides = 12;
    const Vector centre = (edge[1] + edge[4]) * 0.5 - away * 0.28, side = cross(kUp, away);
    const auto at = [&](int i, int row) {
        const double angle = (i - 2) * kCircle / kSides;
        const Vector out = side * std::sin(angle) - kUp * std::cos(angle);
        if (row == 0) {
            const Vector place = i % 2 ? (edge[i / 2] + edge[(i / 2 + 1) % 6]) * 0.5 : edge[i / 2 % 6];
            return solid(place, unit(away + out * 0.36), kBarkColours, 0.17);
        }
        constexpr double kRadius[] = {0, 1.40, 1.11, 0.93}, kDepth[] = {0, 0.26, 0.18, -1.35};
        constexpr double kTone[] = {0, 0.31, 0.21, 0}, kFace[] = {0, 0.40, -0.75, -1.10};
        const Vector place = centre + out * kRadius[row] + away * (kDepth[row] - 0.31 * std::abs(std::sin(angle)));
        PlantCorner p = solid(place, unit(away + out * kFace[row]), kBarkColours, kTone[row]);
        p.light = row == 3 ? 0.03 : 0.64;
        return p;
    };
    for (int i = 0; i < kSides; i++) {
        for (int row = 0; row < 3; row++) face(at(i, row), at(i + 1, row), at(i + 1, row + 1), at(i, row + 1));
    }
    for (int i = 0; i < 5; i++) face(at(i, 3), at(i + 1, 3), at(10 - i, 3), at(11 - i, 3));
}

// Six stiff, folded rays around a dark centre. On an old barrel the straw is worn down to wool.
void Cactus::flower(const Stem& plant) {
    const Vector top = plant.foot + plant.lean + kUp * plant.high;
    if (kind_ == kOld || (picture_ == 5 && !tree_.snows)) return;
    const bool wool = kind_ == kSquat, bud = picture_ == 4 || picture_ == 7;
    const double spread = wool ? 0.53 : bud ? 0.28 : picture_ == 2 || picture_ == 6 ? 0.60 : picture_ == 1 ? 0.75 : 0.89;
    for (int i = 0; i < (wool ? 11 : 6); i++) {
        const double turn = plant.turn + (i + between(40 + i, -0.07, 0.07)) * kCircle / (wool ? 11 : 6);
        const Vector away = out(turn), side = cross(kUp, away);
        const double wide = plant.radius * spread * between(60 + i, 0.86, 1.03), half = wool ? 0.92 : std::min(1.05, wide * 0.24);
        const Vector root = top + away * 0.55, middle = root + away * (wide * 0.44) + kUp * 0.65;
        const Vector tip = top + away * wide + kUp * (bud ? 2.0 : between(70 + i, 0.25, 1.20));
        const PlantColours straw = kDryColours;
        const double tone = wool ? 1 : between(50 + i, 0.73, 1);
        const auto edge = [&](double s) { return solid(middle + side * (half * s), unit(kUp + side * s), straw, tone * 0.75); };
        const PlantCorner stem = solid(root, kUp, straw, 0.2), end = solid(tip, unit(kUp + away), straw, tone);
        const PlantCorner ridge = solid(middle + kUp * 0.55, kUp, straw, tone), under = solid(middle - kUp * 0.4, away, straw, 0.32);
        face(stem, edge(-1), end, ridge, 4);
        face(stem, ridge, end, edge(1), 4);
        face(stem, under, end, edge(-1), 3);
        face(stem, edge(1), end, under, 3);
    }
    const Vector axis = out(plant.turn), side = cross(kUp, axis);
    const double eye = std::min(1.48, plant.radius * 0.24);
    point(top + axis * eye, top + (side - axis * 0.65) * eye, top - (side + axis * 0.65) * eye, top + kUp * 1.58, wool ? kDryColours : kBarkColours, wool ? 0.8 : 0, 6);
}

void Cactus::ground(const Stem& plant) {
    const double radius = plant.radius * (kind_ == kColumn ? 0.92 : 0.80);
    for (int i = 0; i < 12; i++) {
        const auto rim = [&](int n, bool inner) {
            const Vector way = out(plant.turn + n * kCircle / 12);
            const double size = inner ? radius * 0.86 : radius + between(230 + n % 12, 0.12, 1.5);
            PlantCorner soil = solid(plant.foot + way * size + kUp * (inner ? 0.61 : 0.03), unit(kUp + way * 0.35), kBarkColours, inner ? 0 : 0.09);
            soil.light = inner ? 0.12 : 0.38;
            return soil;
        };
        face(rim(i, true), rim(i, false), rim(i + 1, false), rim(i + 1, true), -3);
    }
    const int stones = kind_ == kChildren ? 2 : 3;
    for (int i = 0; i < stones; i++) {
        const Vector way = out(plant.turn + i * 2.4), across = cross(kUp, way), root = plant.foot + way * (radius + 1.45);
        point(root + way, root - way * 0.7 - across, root - way * 0.7 + across, root + kUp * between(245 + i, 0.7, 1.2), kDryColours, 0.52, 0.2);
    }
}

}  // namespace

std::vector<Corner> grow_cactus(const Tree& tree, int variant) { return Cactus(tree, variant).grow(); }

}  // namespace beyond
