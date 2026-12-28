// Today's camera has no depths. What of a chest hides what comes from the order of its faces alone (view/chest.h), and those that look away from the eye are left out. So here
// chests are drawn both ways, like that and with depths, as eyes over many places of the picture see them while they open. The two pictures have to be the same. No game, no window.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "tests/system_checks.h"
#include "view/chest.h"
#include "view/chest_motion.h"
#include "view/solids.h"

#include "tests/model_pack.h"

using namespace beyond;

namespace {

constexpr int kFine = 5, kWide = 46 * kFine, kTall = 44 * kFine;  // so many dots for each pixel of the game
constexpr double kFar = 460;                                      // from the eye to the middle of the picture (TiltedCamera)

struct Place {
    const char* name;
    double right, down;  // where in the picture the middle of its foot is, from the middle of that
};
constexpr Place kPlaces[] = {{"in the middle", 0, 0}, {"on the left", -200, 0}, {"on the right", 200, 0}, {"above on the left", -190, -100}, {"below on the right", 190, 105},
                             {"above", 0, -105}, {"below", 0, 110}, {"a little to the left", -30, 0}, {"half beside it", 12, 60}};

struct Dot {
    double near = -1e9;
    uint8_t colour[3] = {60, 90, 70};
};
struct Point {
    double x, y, near;
};

class Picture {
public:
    explicit Picture(const Pixels& paint) : paint_(paint), dots_(static_cast<size_t>(kWide) * kTall) {}
    // Its corners as the lists of a shape have them: the upper left, the upper right, the lower left and the lower right one. `sorted`: in the order in which they come, and only
    // from the front. Otherwise what is nearer hides the rest, and what looks away is glaring.
    void add(const Corner* corners, const Point (&at)[4], bool sorted) {
        for (const auto& half : {std::array{0, 2, 3}, std::array{3, 1, 0}}) {
            const int a = half[0], b = half[1], c = half[2];
            const Point &p = at[a], &q = at[b], &r = at[c];
            const double twice = (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y);
            const bool looks_here = twice < 0;
            if (std::fabs(twice) < 1e-9 || (sorted && !looks_here)) continue;
            const auto first = [](double one, double two, double three) { return std::max(static_cast<int>(std::floor(std::min({one, two, three}))), 0); };
            const auto last = [](double one, double two, double three, int most) { return std::min(static_cast<int>(std::ceil(std::max({one, two, three}))), most - 1); };
            for (int y = first(p.y, q.y, r.y); y <= last(p.y, q.y, r.y, kTall); y++) {
                for (int x = first(p.x, q.x, r.x); x <= last(p.x, q.x, r.x, kWide); x++) {
                    const double right = x + 0.5 - p.x, down = y + 0.5 - p.y;
                    const double u = (right * (r.y - p.y) - (r.x - p.x) * down) / twice, v = ((q.x - p.x) * down - right * (q.y - p.y)) / twice;
                    if (u < 0 || v < 0 || u + v > 1) continue;
                    Dot& dot = dots_[static_cast<size_t>(y) * kWide + static_cast<size_t>(x)];
                    const double near = p.near + u * (q.near - p.near) + v * (r.near - p.near);
                    if (!sorted && near < dot.near) continue;
                    dot.near = near;
                    const auto on_paint = [&](float Corner::*way, int size) {
                        const double place = corners[a].*way + u * (corners[b].*way - corners[a].*way) + v * (corners[c].*way - corners[a].*way);
                        return std::clamp(static_cast<int>(place), 0, size - 1);
                    };
                    const uint8_t* const colour = &paint_.rgba[static_cast<size_t>(4 * (on_paint(&Corner::v, paint_.height) * paint_.width + on_paint(&Corner::u, paint_.width)))];
                    for (int i = 0; i < 3; i++) dot.colour[i] = looks_here ? colour[i] : i == 1 ? 0 : 255;
                }
            }
        }
    }
    // The area in pixels of the game that differs. What is only as wide as a dot is the edge between two faces.
    double differs_from(const Picture& other) const {
        const auto is_other = [&](int x, int y) {
            const size_t i = static_cast<size_t>(y) * kWide + static_cast<size_t>(x);
            int most = 0;
            for (int part = 0; part < 3; part++) most = std::max(most, std::abs(dots_[i].colour[part] - other.dots_[i].colour[part]));
            return most > 40;
        };
        int many = 0;
        for (int y = 1; y + 1 < kTall; y++) {
            for (int x = 1; x + 1 < kWide; x++) many += is_other(x, y) && is_other(x - 1, y) && is_other(x + 1, y) && is_other(x, y - 1) && is_other(x, y + 1);
        }
        return static_cast<double>(many) / (kFine * kFine);
    }

private:
    const Pixels& paint_;
    std::vector<Dot> dots_;
};

// How much of the picture is wrong
double compare(const ChestKind& kind, bool fine, double since, const Place& place, const Pixels& paint) {
    const ChestPose pose = pose_of(kind, since);
    const int lid = lid_near(pose.lid / open_of(kind));
    const ChestPieces::Eye eye = eye_on(kind, place.right);
    ShapeFaces shape;
    const ChestPieces pieces = add_chest(kind, part_of(lid), shape, fine, eye);
    const Vector looks_from{kind.wide / 2.0 - place.right, kFar * kTowardsY - place.down, kFar * kTowardsZ};
    Picture ordered(paint), deep(paint);
    for (const ChestPieces::Piece piece : ChestPieces::kSeenOrder[eye]) {
        const ChestPlace stands = place_in(pose, part_of(lid) * open_of(kind), piece, pieces.hinges);
        for (const bool is_seen : {true, false}) {
            const ChestPieces::Block& block = (is_seen ? pieces.seen : pieces.behind)[piece];
            for (size_t face = block.from; face < block.from + block.count; face++) {
                const Corner* const corners = &(is_seen ? shape.seen : shape.behind)[4 * face];
                Point at[4];
                for (int i = 0; i < 4; i++) {
                    const Vector corner = stands.moved + turned(Vector{corners[i].x, corners[i].y, corners[i].z}, stands.turn);
                    const double grows = looks_from.z / (looks_from.z - corner.z);
                    at[i] = {(looks_from.x + (corner.x - looks_from.x) * grows + 7) * kFine, (looks_from.y + (corner.y - looks_from.y) * grows - 7) * kFine + kTall, grows};
                }
                if (is_seen) ordered.add(corners, at, true);
                deep.add(corners, at, false);
            }
        }
    }
    return ordered.differs_from(deep);
}

}  // namespace

int main() {
    open_models();
    const Pixels paint = paint_chests();
    for (const ChestKind& kind : kChestTable) {
        if (kind.is_present) continue;
        for (const bool fine : {true, false}) {
            for (const double since : {0.0, 4.0, 7.0, 10.0, 13.0, 16.0, 20.0, 1.0 * kChestCalm}) {
                double most = 0;
                const char* where = "";
                for (const Place& place : kPlaces) {
                    if (const double wrong = compare(kind, fine, since, place, paint); wrong > most) most = wrong, where = place.name;
                }
                check(most < 0.35, std::string(kind.sprite) + (fine ? "" : " as a simple shape") + " after " + std::to_string(std::lround(since)) + " steps, " + where + ": " + std::to_string(most) + " pixels of it are drawn in a wrong order");
            }
        }
    }
    return result();
}
