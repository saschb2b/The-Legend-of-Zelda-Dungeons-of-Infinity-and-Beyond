#include "view/rocks.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr double kFarthest = 1.06;  // that a rock reaches, in halves of its width

double along(const Vector& a, const Vector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// What lies before this plane is broken off.
struct Cut {
    Vector way;
    double far;
};

// The part of a face that lies behind another cut
std::vector<Vector> cut_off(const std::vector<Vector>& face, const Cut& cut) {
    std::vector<Vector> left;
    for (size_t i = 0; i < face.size(); i++) {
        const Vector &here = face[i], &next = face[(i + 1) % face.size()];
        const double from = along(here, cut.way) - cut.far, to = along(next, cut.way) - cut.far;
        if (from <= 0) left.push_back(here);
        if ((from < 0 && to > 0) || (from > 0 && to < 0)) left.push_back(here + (next - here) * (from / (from - to)));
    }
    return left;
}

// No two of its faces are as large, and none faces exactly to a side.
std::vector<Cut> cuts_of(int count, int seed) {
    std::vector<Cut> cuts;
    for (int i = 0; i < count; i++) {
        const double up = 1 - (i + 0.5) / count * 1.12, angle = i * 2.4 + 0.9 * chance(seed, i, 256) + 6 * chance(seed, 0, 257), flat = std::sqrt(std::max(1 - up * up, 0.0));
        cuts.push_back({{std::cos(angle) * flat, std::sin(angle) * flat, up}, 0.76 + 0.24 * chance(seed, i, 258)});
    }
    cuts.push_back({{0, 0, -1}, 0});
    return cuts;
}

// How its faces are painted
struct Coat {
    const Modeller::Paint* paints;  // one for each of them, or the same for all
    bool same;
    const Modeller::Paint* edge;    // or none
    double worn;                    // how wide that is,
    double lowest;                  // and on which edges it is: 1 is above the middle of a face, -1 below it
    const Fireside* fire;
    const Vector* wall = nullptr;
};

void add_faces(Modeller& to, const Vector& foot, const Vector& half, const std::vector<Cut>& cuts, const Coat& coat, int seed) {
    const Fireside* const fire = coat.fire;
    // The last cut is the foot. The floor normally closes it.
    const size_t count = coat.wall ? cuts.size() : cuts.size() - 1;
    for (size_t i = 0; i < count; i++) {
        const Vector& way = cuts[i].way;
        const Vector faces = unit(Vector{way.x / half.x, way.y / half.y, way.z / half.z});
        if (faces.y * kTowardsY + faces.z * kTowardsZ < 0.02 && !AllAround::is_on()) continue;
        constexpr double kWide = 3;  // of the plane, more than the rock has
        const Vector right = unit(cross(way, std::fabs(way.z) < 0.9 ? Vector{0, 0, 1} : Vector{0, 1, 0})), down = cross(way, right), middle = way * cuts[i].far;
        std::vector<Vector> face{middle - right * kWide - down * kWide, middle + right * kWide - down * kWide, middle + right * kWide + down * kWide, middle - right * kWide + down * kWide};
        for (size_t k = 0; k < cuts.size() && face.size() > 2; k++) {
            if (k != i) face = cut_off(face, cuts[k]);
        }
        if (face.size() < 3) continue;
        Vector centre{0, 0, 0};
        for (const Vector& corner : face) centre = centre + corner * (1.0 / static_cast<double>(face.size()));
        // Where two cuts meet at a sharp angle their corner would stick out far beyond the rock.
        const auto place = [&](const Vector& at) {
            return Vector{foot.x + std::clamp(at.x, -kFarthest, kFarthest) * half.x, foot.y + std::clamp(at.y, -kFarthest, kFarthest) * half.y, foot.z + std::min(at.z, 1.0) * half.z};
        };
        // Its foot is in the shade of the ground.
        Modeller::Paint own = fire && along(faces, unit(fire->middle - place(centre))) > 0.3 ? fire->paint : coat.paints[coat.same ? 0 : i];
        const double high = std::clamp(centre.z * 1.4, 0.0, 1.0);
        own.light = std::min(own.light * (own.foot + (1 - own.foot) * high) * (0.84 + 0.30 * chance(seed, static_cast<int>(i), 259)), 1.0);
        own.foot = 1;
        const Vector first = place(face[0]);
        for (size_t k = 1; k + 1 < face.size(); k += 2) {
            // Pair the corners. With one left on a hanging rock, split the last edge to keep the cut closed.
            const Vector here = place(face[k]), next = place(face[k + 1]);
            const Vector last = k + 2 < face.size() ? place(face[k + 2]) : coat.wall ? (first + next) * 0.5 : first + (next - here) * 0.002;
            to.surface(1, 1, own, [&](double across, double below) { return below < 0.5 ? (across < 0.5 ? first : here) : (across < 0.5 ? last : next); });
        }
        // There is no worn stripe on a cut facing back into the wall.
        if (!coat.edge || i + 1 == cuts.size() || (coat.wall && along(faces, *coat.wall) < -0.8)) continue;
        // Worn light along the edges that lie above
        const double light = std::min(own.light * 1.2, 1.0) / std::max(coat.paints[coat.same ? 0 : i].light, 0.01) * coat.edge->light;
        own = *coat.edge;
        own.light = std::min(light, 1.0);
        own.foot = 1;
        for (size_t k = 0; k < face.size(); k++) {
            const Vector &a = face[k], &b = face[(k + 1) % face.size()];
            const Vector out = unit(place((a + b) * 0.5) - place(centre));
            if (out.z < (way.z > 0.4 ? coat.lowest : 0.25) || length(place(a) - place(b)) < 1.2) continue;
            const double wide = std::min(coat.worn / std::max(length(place((a + b) * 0.5) - place(centre)), 0.4), 0.3);
            const auto inwards = [&](const Vector& at) { return place(at + (centre - at) * wide); };
            const Vector outer[] = {place(a), place(b)}, inner[] = {inwards(a), inwards(b)};
            to.surface(1, 1, own, [&](double across, double below) { return (below < 0.5 ? outer : inner)[across < 0.5 ? 0 : 1]; });
        }
    }
}

}  // namespace

void add_rock(Modeller& to, const Vector& foot, const Vector& half, const Modeller::Paint& paint, int seed, bool is_small, const Fireside* fire) {
    add_faces(to, foot, half, cuts_of(is_small ? 8 : to.is_fine() ? 17 : 9, seed), {&paint, true, to.is_fine() && !is_small ? &paint : nullptr, 0.34, 0.25, fire}, seed);
}

void add_wall_rock(Modeller& to, const Vector& facing, const Vector& foot, const Vector& half, const Modeller::Paint& paint, int seed) {
    const Vector* wall = AllAround::is_on() ? &facing : nullptr;
    auto cuts = cuts_of(to.is_fine() ? 17 : 9, seed);
    // Cut the underside with the sides. The projecting lip hangs a little lower than the wall end.
    if (wall) cuts.back().way = unit(Vector{-0.25 * facing.x * half.x, -0.25 * facing.y * half.y, -half.z});
    add_faces(to, foot, half, cuts, {&paint, true, to.is_fine() ? &paint : nullptr, 0.34, 0.25, nullptr, wall}, seed);
}

void add_rock(Modeller& to, const Vector& foot, const Vector& half, const std::vector<RockFace>& faces, const Modeller::Paint& edge, int seed) {
    std::vector<Cut> cuts;
    std::vector<Modeller::Paint> paints;
    for (const RockFace& face : faces) {
        cuts.push_back({unit(face.way), face.far});
        paints.push_back(face.paint);
    }
    cuts.push_back({{0, 0, -1}, 0});
    add_faces(to, foot, half, cuts, {paints.data(), false, &edge, 0.6, -0.5, nullptr}, seed);
}

}  // namespace beyond
