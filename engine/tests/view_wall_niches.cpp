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
            in_crack += least < kLeft + 10.9f && most > kLeft + 10.1f && low < 20 && high > 3;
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
