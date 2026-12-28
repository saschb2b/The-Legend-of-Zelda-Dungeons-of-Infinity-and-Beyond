#include "view/footing.h"

#include <algorithm>
#include <cmath>

#include "view/kerb_boards.h"
#include "view/matter.h"
#include "view/plants.h"
#include "view/solids.h"
#include "view/wood.h"

namespace beyond {

namespace {

// In pixels. What lies there is as high as this at most, and so wide at least.
constexpr float kLeast = 0.02f, kFlat = 2, kWide = 2;
// A side of what stands there begins below the first one, is as high as the second and has a foot as level as the third. Something round has rings, and
// the lowest is no higher than that of a slab. So a low one that is no farther than this from what lies there belongs to it.
constexpr float kFoot = 1.6f, kSide = 1.2f, kLevel = 0.5f, kEdge = 1;
constexpr float kOfPlants = 0.6f;  // the height of what grows for a pixel of its picture, where one sees it from the side

bool is_solid(uint32_t colour) {
    const int flags = static_cast<int>(colour >> 24), matter = flags & 31;
    return matter != Matter::kShade && matter != Matter::kFire && ((flags & kIsCard) || !(flags & kLies));
}

// How high the corners of a quad are over that floor
struct Heights {
    float of[4], low, top;
    Heights(const Corner* corners, float floor, Props::Kind kind) {
        // A card and what grows say of every corner how high that is over its foot.
        const bool is_card = kind == Props::kBodies && (corners[0].colour >> 24 & kIsCard);
        for (int i = 0; i < 4; i++) {
            of[i] = corners[i].z - floor;
            if (is_card) of[i] += static_cast<float>(corners[i].colour >> 16 & 255) * static_cast<float>(kSolidRise);
            if (kind != Props::kBodies) of[i] += static_cast<float>(high_of(corners[i])) * kOfPlants;
        }
        low = *std::min_element(of, of + 4), top = *std::max_element(of, of + 4);
    }
    bool is_side() const { return low <= kFoot && top >= std::max(low, 0.0f) + kSide; }
};

void stand(const Corner* corners, const Heights& high, std::vector<Footing::Side>& to) {
    int first = -1, last = -1;
    for (int i = 0; i < 4; i++) {
        if (high.of[i] <= high.low + kLevel) (first < 0 ? first : last) = i;
    }
    if (last >= 0) to.push_back({corners[first].x, corners[first].y, corners[last].x, corners[last].y});
}

bool is_edge_of(const Rectangle& slab, const Footing::Side& side) {
    const float x = (side.left_x + side.right_x) / 2, y = (side.left_y + side.right_y) / 2;
    return x > slab.left - kEdge && x < slab.right + kEdge && y > slab.top - kEdge && y < slab.bottom + kEdge;
}

}  // namespace

Footing find_footing(const Props& props, bool upper) {
    constexpr double kEverywhere = 1e6;
    Footing footing;
    std::vector<Footing::Side> low;
    const float floor = upper ? 0 : static_cast<float>(kLowerFloor);
    for (const KerbBoard& board : props.kerb_boards) {
        if (board.lower == upper) continue;
        const Rectangle place = board.place(props.x, props.y);
        footing.timbers.push_back(place);
        for (const float x : {place.left, place.right}) footing.standing.push_back({x, place.top, x, place.bottom});
        for (const float y : {place.top, place.bottom}) footing.standing.push_back({place.left, y, place.right, y});
    }
    for (int group = Props::kOnLower; group < Props::kGroups; group++) {
        const bool lower = group == Props::kOnLower || group == Props::kReachingUp || group == Props::kFeetLower || group == Props::kHungLower;
        if (lower == upper) continue;
        const auto each = [&](Props::Kind kind, auto&& visit) {
            const Props::Range range = props.between(static_cast<Props::Group>(group), -kEverywhere, kEverywhere, kind);
            for (uint32_t quad = range.first; quad < range.first + range.count; quad++) {
                const Corner* const corners = &props.corners[4 * static_cast<size_t>(quad)];
                visit(corners, Heights(corners, floor, kind));
            }
        };
        each(Props::kBodies, [&](const Corner* corners, const Heights& high) {
            if (high.low >= kLeast && high.top <= kFlat) {
                const auto [left, right] = std::minmax({corners[0].x, corners[1].x, corners[2].x, corners[3].x});
                const auto [back, front] = std::minmax({corners[0].y, corners[1].y, corners[2].y, corners[3].y});
                const float x = (left + right) / 2, y = (back + front) / 2;
                const auto is_there = [&](const Rectangle& timber) { return x > timber.left && x < timber.right && y > timber.top && y < timber.bottom; };
                if (right - left <= kWide || front - back <= kWide || std::any_of(footing.timbers.begin(), footing.timbers.end(), is_there)) return;
                footing.lying.push_back({left, back, right, front});
            } else if (high.is_side() && is_solid(corners[0].colour)) {
                stand(corners, high, high.top > kFlat ? footing.standing : low);
            }
        });
        each(Props::kWood, [&](const Corner* corners, const Heights& high) {
            if (!is_wood(corners[0]) || (kind_of_wood(corners[0]) != WoodKind::kBark && kind_of_wood(corners[0]) != WoodKind::kCut)) return;
            if (high.is_side()) stand(corners, high, footing.standing);
        });
        // Stakes, and the ribs of a cactus
        each(Props::kPlants, [&](const Corner* corners, const Heights& high) {
            if (corners[0].v >= 0 && !is_wood(corners[0]) && part_of(corners[0]) == PlantPart::kStem && high.is_side()) stand(corners, high, footing.standing);
        });
    }
    for (const Footing::Side& side : low) {
        if (std::none_of(footing.lying.begin(), footing.lying.end(), [&](const Rectangle& slab) { return is_edge_of(slab, side); })) footing.standing.push_back(side);
    }
    return footing;
}

}  // namespace beyond
