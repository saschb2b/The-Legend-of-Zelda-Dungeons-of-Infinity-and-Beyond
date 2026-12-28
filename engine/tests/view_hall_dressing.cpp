// The cloths in the halls (view/hall_dressing.h). Seen from above whatever is sewn onto them is drawn after them. An eye that goes around the player has depths
// instead (AllAround): it has to see the same signs and borders, whole and from every side.
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/hall_dressing.h"

using namespace beyond;

namespace {

using Hang = std::function<void(Modeller&, bool)>;
constexpr double kTop = 57, kHalf = 24, kOut = 4.2;

// The faces of a cloth on a wall in the north
std::vector<Corner> made(const Hang& hang, bool fine, bool around) {
    ModelSpace space{};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    std::vector<Corner> corners;
    Modeller model(space, fine, corners);
    AllAround::set(around);
    hang(model, fine);
    AllAround::set(false);
    return corners;
}

// All faces as an eye far away sees them that looks along `way`
class Sight {
public:
    struct Seen {
        bool there = false;
        std::pair<float, float> paint{};  // where its colour lies in the paint box
        Vector at;
    };
    Sight(const std::vector<Corner>& corners, const Vector& way) : way_(unit(way)), across_(unit(cross(way_, {0, 0, 1}))), up_(cross(across_, way_)) {
        for (size_t face = 0; face + 3 < corners.size(); face += 4) {
            for (const std::array<size_t, 3>& three : {std::array<size_t, 3>{0, 1, 3}, std::array<size_t, 3>{3, 2, 0}}) {
                Triangle next;
                next.paint = {corners[face].u, corners[face].v};
                for (size_t i = 0; i < 3; i++) {
                    const Corner& corner = corners[face + three[i]];
                    next.at[i] = {corner.x, corner.y, corner.z};
                    next.on[i] = shown(next.at[i]);
                }
                next.left = std::min({next.on[0].x, next.on[1].x, next.on[2].x}) - 1e-6;
                next.right = std::max({next.on[0].x, next.on[1].x, next.on[2].x}) + 1e-6;
                triangles_.push_back(next);
            }
        }
    }
    Dot shown(const Vector& at) const { return {dot(at, across_), dot(at, up_)}; }

    // What is at that spot of its picture: the nearest, or what has been drawn last
    Seen at(const Dot& spot, bool by_depth) const {
        Seen seen;
        double least = 1e9;
        for (const Triangle& next : triangles_) {
            if (spot.x < next.left || spot.x > next.right) continue;
            const Dot &a = next.on[0], &b = next.on[1], &c = next.on[2];
            const double whole = turned(a, b, c);
            if (std::fabs(whole) < 1e-9) continue;
            const double first = turned(spot, b, c) / whole, second = turned(a, spot, c) / whole, third = 1 - first - second;
            if (std::min({first, second, third}) < -1e-9) continue;
            const Vector at = next.at[0] * first + next.at[1] * second + next.at[2] * third;
            const double far = dot(at, way_);
            if (by_depth && far >= least) continue;
            least = far;
            seen = {true, next.paint, at};
        }
        return seen;
    }

private:
    struct Triangle {
        std::array<Vector, 3> at;
        std::array<Dot, 3> on;
        double left = 0, right = 0;  // in the picture
        std::pair<float, float> paint{};
    };
    static double turned(const Dot& a, const Dot& b, const Dot& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

    Vector way_, across_, up_;
    std::vector<Triangle> triangles_;
};

// Where to look: between those heights, a place every so many pixels
struct Part {
    double from, till, step;
};
constexpr Part kCloth{1, kTop - 2, 0.36}, kFringe{-2.2, 1, 0.12};

// Of a thousand places there those with another colour than the one that is drawn there, or so far beside: from the side one sees a little below the edge of
// what is sewn on.
double wrong_from(const std::vector<Corner>& corners, const Sight& drawn, const Vector& way, const Part& part, double half, double besides) {
    const Sight sight(corners, way);
    int all = 0, wrong = 0;
    for (double z = part.from; z < part.till; z += part.step) {
        for (double x = 1 - half; x < half - 1; x += part.step) {
            const Sight::Seen seen = sight.at(sight.shown({x, kOut, z}), true);
            if (!seen.there) continue;
            const auto is_drawn = [&](double aside, double over) { return drawn.at(drawn.shown({seen.at.x + aside, 0, seen.at.z + over}), false).paint == seen.paint; };
            bool is_right = is_drawn(0, 0);
            for (int i = 0; i < 18 && !is_right; i++) {
                const double far = i < 9 ? besides / 2 : besides;
                is_right = is_drawn((i % 3 - 1) * far, (i / 3 % 3 - 1) * far);
            }
            all++;
            wrong += !is_right;
        }
    }
    return wrong * 1000.0 / std::max(all, 1);
}

}  // namespace

int main() {
    const struct {
        const char* name;
        double half, besides;  // One that hangs in narrow folds shows more of what lies below an edge.
        Hang hang;
    } kCloths[] = {
        {"the great cloth", kHalf, 0.6, [](Modeller& to, bool fine) { hang_great_cloth(to, 0, kHalf, 0, kTop, kOut, fine); }},
        {"the torn one", kHalf, 0.6, [](Modeller& to, bool fine) { hang_torn_cloth(to, 0, kHalf, 0, kTop, kOut, fine); }},
        {"a narrow one", 6.6, 1.5, [](Modeller& to, bool fine) { hang_cloth(to, 0, 6.6, 0, kTop, 1.3, fine); }},
    };
    for (const auto& cloth : kCloths) {
        for (const bool fine : {true, false}) {
            const Sight drawn(made(cloth.hang, fine, false), {0, -1, 0});
            const std::vector<Corner> corners = made(cloth.hang, fine, true);
            const std::string name = std::string(cloth.name) + (fine ? "" : " in simple shapes");
            const double front = wrong_from(corners, drawn, {0, -1, 0}, kCloth, cloth.half, 0.05);
            check(front < 1, name + " shows its sign from the front, but at " + std::to_string(front) + " places of 1000");
            for (const Vector& way : {Vector{0.7, -0.7, 0}, Vector{-0.7, -0.7, 0}, Vector{0.3, -0.7, 0.6}, Vector{-0.3, -0.7, -0.6}}) {
                const double side = wrong_from(corners, drawn, way, kCloth, cloth.half, cloth.besides);
                check(side < 1, name + " shows it from the side, but at " + std::to_string(side) + " places of 1000");
            }
        }
    }
    // Its fringe, as wide as the cloth between two windows may be: a tassel in simple shapes is as wide as a fold.
    for (const double half : {12.5, 16.0, 19.5, 25.0}) {
        for (const bool fine : {true, false}) {
            const Hang hang = [half](Modeller& to, bool is_fine) { hang_great_cloth(to, 0, half, 0, kTop, kOut, is_fine); };
            const Sight drawn(made(hang, fine, false), {0, -1, 0});
            const std::vector<Corner> corners = made(hang, fine, true);
            const std::string name = "The fringe of a cloth " + std::to_string(half * 2) + " wide" + (fine ? "" : " in simple shapes");
            const double front = wrong_from(corners, drawn, {0, -1, 0}, kFringe, half, 0.25);
            check(front < 1, name + " is whole from the front, but at " + std::to_string(front) + " places of 1000");
            for (const double x : {0.7, -0.7}) {
                const double side = wrong_from(corners, drawn, {x, -0.7, 0}, kFringe, half, 0.6);
                check(side < 1, name + " is whole from the side, but at " + std::to_string(side) + " places of 1000");
            }
        }
    }
    return result();
}
