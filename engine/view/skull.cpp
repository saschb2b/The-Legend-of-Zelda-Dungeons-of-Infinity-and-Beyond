#include "view/skull.h"

#include <algorithm>
#include <cmath>

#include "view/vector.h"

namespace beyond {

namespace {

using Spot = ShapeMaker::Spot;
constexpr double kPi = 3.14159265358979323846;
constexpr Matter::Kind kBone = Matter::kBone;
constexpr Spot kGolden = {8.5, 2.5}, kDark = {5.5, 6.5};

double mix(double from, double to, double part) { return from + (to - from) * part; }
double softly(double part) { part = std::clamp(part, 0.0, 1.0); return part * part * (3 - 2 * part); }

// A part of its face, round or longer than high. Everything on it is given as one sees it from the front: x to the right and y up from the middle of its
// face, in pixels, and z out of that.
struct Field {
    double x, y, wide, high;
    double sinks = 0;   // so much lower is its outer side, for each pixel
    double narrow = 0;  // so much of its width is missing above, and is there in addition below
    // 0 in its middle and 1 at its edge
    double far(double at_x, double at_y) const {
        const double up = (at_y - y + sinks * (at_x - x)) / high;
        return std::hypot((at_x - x) / (wide * (1 - narrow * std::clamp(up, -1.0, 1.0))), up);
    }
    // 1 in its middle, and at its edge it has gone over into what is around it
    double much(double at_x, double at_y) const { return softly(1 - far(at_x, at_y)); }
    // So far around it and on the way from its middle to its edge
    void place(double around, double part, double& at_x, double& at_y) const {
        const double up = std::sin(around * 2 * kPi) * part;
        at_x = x + std::cos(around * 2 * kPi) * part * wide * (1 - narrow * up);
        at_y = y + up * high - sinks * (at_x - x);
    }
};
constexpr Field kEye = {2.6, 0.3, 2.2, 2.0, 0.22}, kNose = {0, -2.2, 1.25, 1.3, 0, 0.45}, kBridge = {0, -0.4, 1.0, 1.9}, kCheek = {4.0, -1.8, 2.0, 1.1, 0.2}, kHollow = {3.4, -3.3, 1.5, 1.1},
                kMuzzle = {0, -4.0, 3.4, 2.1};
constexpr double kDeepEye = 2.8, kDeepNose = 1.6;

// Where it is rubbed smooth it is nearly level and looks up: so far out in the middle of such a place, and so much further back for each pixel upwards. There one sees the
// lamps in it (Surface::small), and there the drawing is white: on its forehead, at the outer ends of its brows, and on the bone of its nose.
struct Rubbed {
    Field where;
    double out;
};
constexpr Rubbed kRubbed[] = {{{0, 2.4, 1.9, 1.4}, 4.15}, {{4.0, 1.9, 1.9, 1.2}, 4.05}, {{0, -0.55, 1.6, 1.1}, 5.4}};
constexpr double kLooksUp = -0.37;

// How far away its outline is, so far around from the right side: round above, broad to its cheeks, and then only as wide as its jaw.
double outline(double angle) {
    const double x = std::cos(angle), y = std::sin(angle);
    const auto is_inside = [&](double far) {
        constexpr double kWide = 5.6, kMiddle = 0.8, kTop = 4.9, kCheeks = 4.1, kJawWide = 3.15, kChin = 5.5;
        const double at_x = std::fabs(x * far), at_y = y * far, up = at_y - kMiddle;
        if (up > 0) return std::hypot(at_x / kWide, up / kTop) < 1;
        return std::pow(at_x / kWide, 2.6) + std::pow(-up / kCheeks, 2.6) < 1 || (at_x < kJawWide && at_y > -kChin);
    };
    double inside = 0, outside = 8;
    for (int i = 0; i < 24; i++) (is_inside((inside + outside) / 2) ? inside : outside) = (inside + outside) / 2;
    return inside;
}

// How much something so far around belongs to its jaw.
double jaw(double angle) { return softly((std::fabs(std::remainder(angle + kPi / 2, 2 * kPi)) - 0.62) / -0.35); }

// How far a place of its face stands out.
double face(double x, double y) {
    constexpr double kDeep = 4.6;
    const double angle = std::atan2(y, x), part = std::min(std::hypot(x, y) / outline(angle), 1.0), side = std::fabs(x);
    double z = kDeep * std::sqrt(1 - std::pow(part, mix(2, 4, jaw(angle))));
    const double edge = softly((1 - part) * 5);
    const double brow = 2.35 - 0.11 * (side - 2.4) * (side - 2.4);  // a ridge over both eyes
    z += edge * (0.8 * std::exp(-(y - brow) * (y - brow) / 0.42) * softly((side - 0.3) / 1.2) * softly((5.6 - side) / 1.4) + 0.5 * kBridge.much(x, y) + 0.9 * kCheek.much(side, y) - 0.8 * kHollow.much(side, y) + 0.7 * kMuzzle.much(x, y));
    for (const Rubbed& place : kRubbed) {
        const double r = place.where.far(side, y);
        // The small convex lens is part of the brow itself. Its normal turns away on all sides.
        z = mix(z, place.out + kLooksUp * (y - place.where.y) + 0.05 * std::max(0.0, 1 - 4 * r * r), softly((1 - r) * 2.5));
    }
    return z - edge * (kDeepEye * softly((1 - kEye.far(side, y)) * 1.9) + kDeepNose * softly((1 - kNose.far(x, y)) * 1.9));
}

// Its middle is so high over the floor that the back of its head lies on that.
struct Skull {
    static constexpr double kX = 8, kY = -4.9, kBack = 4.2;
    static constexpr double kWide = 1.06, kTall = 0.86;  // The camera shows what looks at it taller than wide.
    double high = 0;

    Vector place(double x, double y, double z) const { return Vector{kX, kY, high} + Vector{kWide, 0, 0} * x + Vector{0, -kTowardsZ, kTowardsY} * (y * kTall) + Vector{0, kTowardsY, kTowardsZ} * z; }
    static ShapeMaker::Vector to(const Vector& at) { return {at.x, at.y, at.z}; }
};

struct Sample {
    Vector at, normal;
    double light = 1;
    const Rubbed* rub = nullptr;
};

// One side of the skull. The same twelve edges run around the face and the back, including the jaw.
class Carving {
public:
    Carving(ShapeMaker& make, const Skull& skull, double side) : make_(make), skull_(skull), side_(side), fine_(make.detail() > 2) {}
    void build();
    double height() const;

private:
    // The local y axis runs up the face. The normal points towards us.
    Vector turn(Vector n) const { return unit({side_ * n.x / Skull::kWide, -kTowardsZ * n.y / Skull::kTall + kTowardsY * n.z, kTowardsY * n.y / Skull::kTall + kTowardsZ * n.z}); }
    Sample bone(double x, double y) const;
    Sample outside(double angle, double part) const;
    void put(const Sample& a, const Sample& b, const Sample& c, const Sample& d, bool hollow = false) const;
    void panel(const Sample& a, const Sample& b, const Sample& c, const Sample& d, bool hollow) const;
    void socket(const Sample (&edge)[16]) const;
    void nose(const Sample (&edge)[16], const Sample& centre) const;
    void tooth(const Sample& left, const Sample& right, const Sample& end_left, const Sample& end_right) const;
    void crown(const Sample (&edge)[13]) const;

    static constexpr double kAngles[] = {90, 68, 46, 28, 14, 0, -14, -27, -42, -54};
    static double angle_of(int i) {
        if (i < 10) return kAngles[i] * kPi / 180;
        return std::atan2(-5.5, i == 10 ? 3.15 : i == 11 ? 1.48 : 0.0);
    }
    ShapeMaker& make_;
    const Skull& skull_;
    double side_;
    bool fine_;
};

double light_at(double x, double y, double z) {
    const double side = std::fabs(x);
    const double hidden = std::max({0.92 * softly((1 - kEye.far(side, y)) * 2.2), 0.9 * softly((1 - kNose.far(x, y)) * 2.2), 0.4 * kHollow.much(side, y)});
    return mix(0.55, 1, softly(z / 5)) * (1 - hidden);
}

Sample Carving::bone(double x, double y) const {
    // The span is small enough to follow the four rubbed places.
    const double h = fine_ ? 0.14 : 0.22;
    const Vector n{face(x - h, y) - face(x + h, y), face(x, y - h) - face(x, y + h), 2 * h};
    const Vector at = skull_.place(side_ * x, y, face(x, y));
    for (const Rubbed& spot : kRubbed) {
        if (x == spot.where.x && y == spot.where.y) return {at, turn({0, -kLooksUp, 1}), light_at(x, y, at.z), &spot};
    }
    return {at, turn(n), light_at(x, y, at.z)};
}

// So far from the outline towards the back. A shallow pair of sutures lies across the crown.
Sample Carving::outside(double angle, double part) const {
    const double theta = part * kPi / 2, r = outline(angle), far = std::cos(theta) * r;
    const double x = std::cos(angle), y = std::sin(angle);
    const double deep = Skull::kBack * mix(1, 0.35, jaw(angle) * (1 - softly(part)));
    const Vector at = skull_.place(side_ * x * far, y * far, -deep * std::sin(theta));
    return {at, turn({x * std::cos(theta), y * std::cos(theta), -std::sin(theta) * r / deep}), mix(0.5, 1, softly(at.z / 5))};
}

void Carving::put(const Sample& a, const Sample& b, const Sample& c, const Sample& d, bool hollow) const {
    // The polish is part of the shell. Carry the worn spot round its vertex, splitting
    // each adjoining face along the same two radii. Its centre rises by a twentieth.
    const Sample* const around[] = {&a, &b, &c, &d};
    if (!hollow) for (int i = 0; i < 4; i++) {
        const Sample& centre = *around[i];
        if (!centre.rub || (!fine_ && centre.rub != &kRubbed[1])) continue;
        const auto& spot = *centre.rub;
        const auto point = [&](const Sample& neighbour) {
            const Vector delta = neighbour.at - centre.at;
            const double x = delta.x * side_ / Skull::kWide;
            const double y = (delta.z * kTowardsY - delta.y * kTowardsZ) / Skull::kTall;
            const double r = std::hypot(x / spot.where.wide, y / spot.where.high);
            const double reach = std::min(0.65, 0.53 / std::max(r, 0.001));
            return Vector{x * reach, y * reach, 0};
        };
        const auto rubbed = [&](Vector offset) {
            const double x = offset.x, y = offset.y;
            const double u = x / spot.where.wide, v = y / spot.where.high;
            const double out = spot.out + kLooksUp * y + 0.05 - 0.2 * (u * u + v * v);
            const Vector n = turn({0.4 * u / spot.where.wide, -kLooksUp + 0.4 * v / spot.where.high, 1});
            return Sample{skull_.place(side_ * (spot.where.x + x), spot.where.y + y, out), n, centre.light};
        };
        const Sample &next = *around[(i + 1) % 4], &opposite = *around[(i + 2) % 4], &last = *around[(i + 3) % 4];
        const Vector first = point(next), end = point(last);
        const Sample start = rubbed(first), finish = rubbed(end), middle = rubbed((first + end) * 0.7);
        panel(rubbed({}), start, middle, finish, false);
        panel(start, next, opposite, middle, false);
        panel(middle, opposite, last, finish, false);
        return;
    }
    panel(a, b, c, d, hollow);
}

void Carving::panel(const Sample& a, const Sample& b, const Sample& c, const Sample& d, bool hollow) const {
    ShapeMaker::Pin pins[4];
    ShapeMaker::Vector normals[4];
    const Sample* const around[] = {&a, &b, &c, &d};
    // Use the surface normal even across broad faces at the far level.
    const Vector way = unit(cross(c.at - a.at, d.at - b.at)) * side_;
    // A broad patch can span the crest of a ridge. Keep the tilt of each sample but bring
    // the mean back to the outside of the patch. Its horizontal components carry the facing.
    const auto normal = [&](Vector n) {
        // The surface bends sharply at a socket. A sample across a crease belongs to the other face.
        // On this side of the crease use the wall of the socket, preserving the tilt along its edge.
        const double along = way.x * n.x + way.y * n.y;
        if (along >= 0.02 || (way.z > 0.98 && n.z > 0.9)) return n;
        const double across = way.x * way.x + way.y * way.y;
        if (across < 0.01) return way;
        return unit(n + Vector{way.x, way.y, 0} * ((0.04 - along) / across));
    };
    // The opening is a void, even where its floor happens to face the light.
    for (int i = 0; i < 4; i++) {
        const Sample& point = *around[side_ < 0 ? (4 - i) % 4 : i];
        pins[i] = {Skull::to(point.at), hollow ? kDark : kGolden, hollow ? 0.82 : point.light};
        normals[i] = Skull::to(normal(point.normal));
    }
    make_.panel(pins, normals, kBone);
}

void Carving::socket(const Sample (&edge)[16]) const {
    // Start at the inside of the brow. The lines crowd together where the eye meets the nose.
    constexpr double kDegrees[] = {123, 101, 69, 40, 17, -4, -29, -59, -79, -88, -103, -113, -127, -151, -177, -210};
    if (!fine_) {
        // Eight sides around the opening. Four pairs of short edges disappear on the way in.
        Sample rim[8], deep[8];
        constexpr int kFirst[] = {0, 2, 4, 6, 8, 10, 12, 14};
        for (int i = 0; i < 8; i++) {
            double x, y;
            const double angle = (kDegrees[kFirst[i]] + kDegrees[kFirst[i] + 1]) / 720;
            kEye.place(angle, i < 2 ? 1.04 : 1.0, x, y);
            rim[i] = bone(x, y);
            kEye.place(angle, 0.68, x, y);
            deep[i] = bone(x, y);
            deep[i].light = 0.15;
        }
        // Keep a row between the brow and the crown. Without it the bridge comes to a point.
        const Sample inner = bone(0.94, 2.76), middle = bone(2.40, 3.74), outer = bone(4, 1.9);
        put(edge[15], edge[0], inner, rim[7]);
        put(edge[0], edge[1], middle, inner);
        put(edge[1], edge[2], outer, middle);
        put(edge[2], edge[3], rim[1], outer);
        put(inner, middle, rim[0], rim[7]);
        put(middle, outer, rim[1], rim[0]);
        for (int i = 2; i < 8; i += 2) {
            const int j = i * 2;
            put(edge[j - 1], edge[j], rim[i], rim[i - 1]);
            put(edge[j], edge[j + 1], edge[j + 2], rim[i]);
            put(edge[j + 2], edge[j + 3], rim[i + 1], rim[i]);
        }
        for (int i = 0; i < 8; i++) {
            const int j = (i + 1) % 8;
            put(rim[i], rim[j], deep[j], deep[i]);
        }
        for (int i = 0; i < 3; i++) put(deep[i], deep[i + 1], deep[6 - i], deep[7 - i], true);
        return;
    }
    Sample last[16];
    std::copy(std::begin(edge), std::end(edge), last);
    {
        // Between the socket and the silhouette trace the upper brow and the ridge of the cheek.
        Sample ridge[16];
        for (int i = 0; i < 16; i++) {
            double x, y;
            kEye.place(kDegrees[i] / 360, 1.08, x, y);
            const Vector delta = edge[i].at - skull_.place(0, 0, 0);
            const double across = side_ * delta.x / Skull::kWide;
            const double up = (delta.z * kTowardsY - delta.y * kTowardsZ) / Skull::kTall;
            ridge[i] = bone(mix(x, across, 0.55), mix(y, up, 0.55));
        }
        ridge[15] = bone(0.74, 2.66);
        ridge[3] = bone(4, 1.9);
        for (int i = 0; i < 16; i++) {
            const int j = (i + 1) % 16;
            put(last[i], last[j], ridge[j], ridge[i]);
        }
        std::copy(std::begin(ridge), std::end(ridge), last);
    }
    for (double part : {1.06, 0.79, 0.62}) {
        Sample ring[16];
        for (int i = 0; i < 16; i++) {
            double x, y;
            kEye.place(kDegrees[i] / 360, part, x, y);
            ring[i] = bone(x, y);
            if (part == 0.62) ring[i].light = 0.07;
        }
        for (int i = 0; i < 16; i++) {
            const int j = (i + 1) % 16;
            put(last[i], last[j], ring[j], ring[i], part == 0.62);
        }
        std::copy(std::begin(ring), std::end(ring), last);
    }
    for (int i = 0; i < 7; i++) put(last[i], last[i + 1], last[14 - i], last[15 - i], true);
}

void Carving::nose(const Sample (&edge)[16], const Sample& centre) const {
    const Sample bound[] = {edge[13], edge[12], edge[11], edge[10], centre};
    Sample last[5];
    std::copy(std::begin(bound), std::end(bound), last);
    for (double scale : {1.0, 0.55}) {
        if (!fine_ && scale == 1) continue;
        const Sample ring[] = {bone(0, -2.2 + 1.23 * scale), bone(0.87 * scale, -2.2 + 0.47 * scale), bone(1.16 * scale, -2.2 - 0.35 * scale),
                               bone(0.85 * scale, -2.2 - scale), bone(0, -2.2 - 1.26 * scale)};
        for (int i = 0; i < 4; i++) put(last[i], last[i + 1], ring[i + 1], ring[i]);
        std::copy(std::begin(ring), std::end(ring), last);
    }
    if (!fine_) {
        // One side of the triangular opening, closed along the middle.
        put(last[0], last[1], last[2], last[3], true);
        put(last[0], last[3], last[4], last[4], true);
        return;
    }
    const Sample pit = bone(0, -2.2);
    put(last[0], last[1], last[2], pit, true);
    put(pit, last[2], last[3], last[4], true);
}

void Carving::tooth(const Sample& left, const Sample& right, const Sample& end_left, const Sample& end_right) const {
    // An incisor rounds over the lip and turns under. Between two is the hollow at their roots.
    const double x0 = (left.at.x - Skull::kX) * side_ / Skull::kWide, x1 = (right.at.x - Skull::kX) * side_ / Skull::kWide;
    const double middle = (x0 + x1) / 2;
    const auto at = [&](double along, double down) {
        const double angle = (1 - along) * kPi, root = softly(1 - down * 1.75);
        const double x = middle + std::cos(angle) * (down > 0.8 ? 0.49 : 0.56);
        const double y = mix(-4.3, middle > 2 ? -5.76 : -6.0, down);
        const double out = 0.12 + std::sin(angle) * (fine_ ? mix(down > 0.8 ? 0.35 : 0.5, 0.05, root) : 0);
        const Vector p = skull_.place(side_ * x, y, mix(face(middle, -4.9), face(x, y), root) + out);
        if (!fine_) return Sample{p, turn({std::cos(angle) * 0.42, -down * 0.58, 1}), 0.91};
        return Sample{p, turn({std::cos(angle), -down * 0.58, std::sin(angle) + 0.25}), 0.27 + 0.73 * std::sin(angle)};
    };
    const Sample a = at(0, 0.23), b = at(1, 0.23), c = at(1, 1), d = at(0, 1);
    if (!fine_) {
        // At this distance the tooth emerges directly from the jaw.
        put(left, right, c, d);
        put(d, c, end_right, end_left);
        put(left, d, end_left, left);
        put(right, end_right, c, right);
        return;
    }
    put(left, a, d, end_left);
    put(b, right, end_right, c);

    constexpr int count = 4;
    for (int i = 0; i < count; i++) {
        const double l = static_cast<double>(i) / count, r = static_cast<double>(i + 1) / count;
        const auto gum = [&](const Sample& from, const Sample& to, double part) {
            return Sample{from.at + (to.at - from.at) * part, unit(from.normal * (1 - part) + to.normal * part), 0.35};
        };
        put(gum(left, right, l), gum(left, right, r), at(r, 0.23), at(l, 0.23));
        put(at(l, 0.23), at(r, 0.23), at(r, 1), at(l, 1));
        put(at(l, 1), at(r, 1), gum(end_left, end_right, r), gum(end_left, end_right, l));
    }
}

void Carving::crown(const Sample (&edge)[13]) const {
    Sample last[13];
    std::copy(std::begin(edge), std::end(edge), last);
    for (double part : {0.22, 0.44, 0.67, 0.84}) {
        if (!fine_ && (part == 0.22 || part == 0.67)) continue;
        Sample ring[13];
        for (int i = 0; i <= 12; i++) {
            const double angle = angle_of(i);
            const bool seam = fine_ && i < 5 && (part == 0.22 || part == 0.67);
            ring[i] = outside(angle, part + (seam ? i % 2 ? 0.025 : -0.025 : 0));
        }
        for (int i = 0; i < 12; i++) {
            if (fine_ && i < 5 && (part == 0.22 || part == 0.67)) {
                // Both banks of a suture are part of the skull. The groove tapers away at the temple.
                const auto bank = [&](int j, double t) {
                    const double width = j < 5 ? 0.19 : 0;
                    const Vector delta = unit(last[j].at - ring[j].at);
                    const bool cut = t == 0.5;
                    const Vector n = unit(ring[j].normal + delta * (cut ? 0.75 : -0.75));
                    return Sample{ring[j].at + delta * (width * t) - ring[j].normal * (cut ? width * 0.45 : 0), n, cut ? 0.35 : ring[j].light};
                };
                put(last[i], bank(i, 1), bank(i + 1, 1), last[i + 1]);
                put(bank(i, 1), bank(i, 0.5), bank(i + 1, 0.5), bank(i + 1, 1));
                put(bank(i, 0.5), ring[i], ring[i + 1], bank(i + 1, 0.5));
            } else put(last[i], ring[i], ring[i + 1], last[i + 1]);
        }
        std::copy(std::begin(ring), std::end(ring), last);
    }
    // Three edges down the middle close the occiput. No pole has a fan.
    const Sample top = outside(kPi / 2, 0.92);
    const Sample middle = outside(0, 1);
    const Sample low = outside(-kPi / 2, 0.92);
    put(last[0], top, last[2], last[1]);
    put(last[2], top, last[4], last[3]);
    put(top, middle, last[5], last[4]);
    put(last[5], middle, last[7], last[6]);
    put(middle, low, last[8], last[7]);
    put(last[8], low, last[10], last[9]);
    put(last[10], low, last[12], last[11]);
}

// Only the occiput and the rim of the jaw can be lowest. Use their actual rows, including the last cap.
double Carving::height() const {
    double low = 0;
    for (double part : {0.0, 0.22, 0.44, 0.67, 0.84}) {
        if (!fine_ && (part == 0.22 || part == 0.67)) continue;
        for (int i = 5; i <= 12; i++) low = std::min(low, outside(angle_of(i), part).at.z);
    }
    return -std::min({low, outside(-kPi / 2, 0.92).at.z, -Skull::kBack * kTowardsZ});
}

void Carving::build() {
    Sample edge[16];
    for (int i = 0; i < 10; i++) edge[i] = outside(angle_of(i), 0);
    edge[10] = bone(1.48, -4.35);
    edge[11] = bone(1.45, -3.25);
    edge[12] = bone(1.35, -1.90);
    edge[13] = bone(0, -0.98);
    edge[14] = bone(0, -0.55);
    edge[15] = bone(0, 2.4);
    socket(edge);
    const Sample centre = bone(0, -4.35);
    nose(edge, centre);
    Sample rim[13];
    std::copy(edge, edge + 10, rim);
    for (int i = 10; i <= 12; i++) rim[i] = outside(angle_of(i), 0);
    tooth(centre, edge[10], rim[12], rim[11]);
    tooth(edge[10], edge[9], rim[11], rim[10]);
    crown(rim);
}

}  // namespace

void add_skull(ShapeMaker& make) {
    Skull skull;
    skull.high = Carving(make, skull, 1).height();
    for (double side : {-1.0, 1.0}) Carving(make, skull, side).build();
    make.add_foot(Skull::kX, Skull::kY, 6, 5, true);
}

}  // namespace beyond
