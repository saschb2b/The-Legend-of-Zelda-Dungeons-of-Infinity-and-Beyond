// Behind a hearth or a shelf that reaches into the wall of a house that wall is open for an eye that goes around in it (view/wall_niches.h): nothing of the
// furniture is hidden, one sees nowhere that a piece of the wall is missing, and what stands elsewhere opens nothing.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/wall_niches.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr float kFoot = (kHallRoof + kHallWall) * static_cast<float>(kTile);  // of the northern wall, which leans back from there
constexpr float kLeft = 13 * static_cast<float>(kTile);

// A face that looks to the south: the upper left corner, the upper right, the lower left and the lower right one, as a Modeller gives them
void add_face(std::vector<Corner>& to, float left, float right, float y, float low, float high) {
    for (int i = 0; i < 4; i++) {
        Corner corner{};
        corner.x = i % 2 ? right : left;
        corner.y = y;
        corner.z = i / 2 ? low : high;
        corner.colour = 0xff00ff80u;
        to.push_back(corner);
    }
}

// Two piers with a hollow between them, whose back lies so far behind the foot of the wall
std::vector<Corner> hearth(float x, float y, float deep) {
    constexpr float kWide = 32, kPier = 6, kHigh = 28;
    std::vector<Corner> body;
    add_face(body, x + kPier, x + kWide - kPier, y - deep, 0, kHigh);
    add_face(body, x, x + kPier, y + 6, 0, kHigh);
    add_face(body, x + kWide - kPier, x + kWide, y + 6, 0, kHigh);
    return body;
}

bool is_same(const Relief& a, const Relief& b) {
    return a.corners.size() == b.corners.size() && std::equal(a.corners.begin(), a.corners.end(), b.corners.begin(), [](const Corner& one, const Corner& other) { return one.x == other.x && one.y == other.y && one.z == other.z; });
}

// Where the wall is open it has a back in the shade and four sides that look into the hole. All faces go around the same way, or one would not see some of them.
void check_niche(const Relief& before, const Relief& after, const std::string& name) {
    constexpr float kBack = 13;
    struct Seen {
        double all = 0, both = 0, back = 0, light = 0, dark = 0, aside = 0;
        std::vector<std::pair<Vector, Vector>> sides;  // of the niche: the middle of each and where it looks
    } had, has;
    const auto look = [&](const Relief& relief, Seen& seen) {
        for (const Relief::Part& part : relief.parts) {
            if (part.across != 0 || part.down != 1) continue;
            for (size_t quad = size_t{part.first} * 4; quad < size_t{part.first + part.count} * 4; quad += 4) {
                const Corner* const at = &relief.corners[quad];
                Vector normal;  // as long as twice the face is large
                for (const int i : {1, 2}) {
                    const Vector one{at[i].x - at[0].x, at[i].y - at[0].y, at[i].z - at[0].z}, other{at[i + 1].x - at[0].x, at[i + 1].y - at[0].y, at[i + 1].z - at[0].z};
                    normal = normal + cross(one, other);
                }
                const double behind = kFoot - (static_cast<double>(at[0].y) + static_cast<double>(at[2].y)) / 2, light = static_cast<double>(at[0].colour >> 16 & 255);
                const bool is_side = std::fabs(normal.y) < 1e-3 * length(normal);
                seen.all += normal.y, seen.both += std::fabs(normal.y);
                if (is_side) seen.aside += length(normal);
                if (is_side && std::fabs(at[0].y - at[2].y) > kBack) seen.sides.push_back({Vector{at[0].x + at[2].x, at[0].y + at[2].y, at[0].z + at[2].z} * 0.5, normal});
                else (behind > kBack ? seen.back : seen.light) += (behind > kBack ? 1 : light) * std::fabs(normal.y);
                if (!is_side && behind > kBack) seen.dark += light * std::fabs(normal.y);
            }
        }
    };
    look(before, had);
    look(after, has);
    check(std::fabs(has.all - had.all) < 1e-3 * had.both && std::fabs(has.both - had.both) < 1e-3 * had.both, "nothing of the wall is missing, and every stone still looks into the room" + name + ": " + std::to_string(had.all) + ", " + std::to_string(has.all));
    check(had.back == 0 && has.back > 40 && has.dark / has.back < 0.5 * had.light / had.both, "it goes back behind the hearth, into the shade" + name + ": " + std::to_string(has.back) + ", " + std::to_string(has.dark / has.back) + " of " + std::to_string(had.light / had.both));
    const Vector middle{kLeft + 16, 0, 14};
    size_t inward = 0;
    for (const auto& [at, looks] : has.sides) inward += ((middle.x - at.x) * looks.x + (middle.z - at.z) * looks.z) * had.all > 0;
    check(has.aside > had.aside + 100 && has.sides.size() >= 4 && inward == has.sides.size(), "and has sides that look into it" + name + ": " + std::to_string(inward) + " of " + std::to_string(has.sides.size()));
}

void test_a_hearth() {
    for (int kind = kWallKinds; kind < kWallKinds + kHouseKinds; kind++) {
        const std::string name = " in the house of kind " + std::to_string(kind - kWallKinds);
        const BuiltHall built(make_hall(kind, false));
        for (const float deep : {4.0f, 10.0f}) {
            WallNiches niches;
            niches.add(hearth(kLeft, kFoot, deep));
            BuiltHall other(make_hall(kind, false));
            Relief& open = other.relief;
            const int hidden = niches.count_hidden(built.relief);
            niches.open(open);
            check(hidden > 20, "the wall hides a part of the hearth" + name + ": " + std::to_string(hidden));
            check(niches.count_hidden(open) == 0, "and nothing of it once it is open there" + name + ": " + std::to_string(niches.count_hidden(open)));
            check(niches.count_open(built.relief, open) == 0, "which nobody sees" + name + ": " + std::to_string(niches.count_open(built.relief, open)));
            check_niche(built.relief, open, name);
            uint32_t next = 0;
            for (const Relief::Part& part : open.parts) check(part.first == next, "and its parts still follow each other" + name), next = part.first + part.count;
            check(next * 4 == open.corners.size(), "up to the last one" + name);
        }
        BuiltHall same(make_hall(kind, false));
        WallNiches elsewhere;
        elsewhere.add(hearth(kLeft, kFoot + 40, 4));
        elsewhere.add({});
        elsewhere.open(same.relief);
        check(is_same(same.relief, built.relief), "furniture in the middle of the room opens no wall" + name);
    }
}

// Two boards with a crack between them, as wide as a pixel: the wall behind it is a dark line, and no bright one.
void test_a_crack() {
    BuiltHall built(make_hall(kWallKinds, false));
    Relief& open = built.relief;
    std::vector<Corner> body;
    add_face(body, kLeft, kLeft + 10, kFoot - 6, 0, 24);
    add_face(body, kLeft + 11, kLeft + 22, kFoot - 6, 0, 24);
    WallNiches niches;
    niches.add(body);
    niches.open(open);
    int in_crack = 0;
    for (const Relief::Part& part : open.parts) {
        if (part.across != 0 || part.down != 1) continue;
        for (size_t quad = size_t{part.first} * 4; quad < size_t{part.first + part.count} * 4; quad += 4) {
            const auto [least, most] = std::minmax({open.corners[quad].x, open.corners[quad + 1].x, open.corners[quad + 2].x, open.corners[quad + 3].x});
            const auto [low, high] = std::minmax({open.corners[quad].z, open.corners[quad + 1].z, open.corners[quad + 2].z, open.corners[quad + 3].z});
            const float front = std::max({open.corners[quad].y, open.corners[quad + 1].y, open.corners[quad + 2].y, open.corners[quad + 3].y});
            in_crack += least < kLeft + 10.9f && most > kLeft + 10.1f && low < 20 && high > 3 && high - low > 0.5f && front > kFoot - 11;
        }
    }
    check(in_crack == 0, "no stone of the wall shines through a crack: " + std::to_string(in_crack));
    check(niches.count_hidden(open) == 0, "and none hides a board");
}

}  // namespace

int main() {
    AllAround::set(true);
    test_a_hearth();
    test_a_crack();
    return result();
}
