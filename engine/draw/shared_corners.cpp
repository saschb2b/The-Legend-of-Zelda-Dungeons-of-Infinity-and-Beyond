#include "draw/shared_corners.h"

#include <algorithm>
#include <cstring>

#include "draw/graphics.h"

namespace beyond {

namespace {

// Where a corner that looks the same was seen last. One that has been pushed out by another is only sent once more.
class Seen {
public:
    uint32_t& number(const Corner& corner) {
        uint64_t parts[3];
        static_assert(sizeof parts == sizeof corner, "a corner has no holes");
        std::memcpy(parts, &corner, sizeof parts);
        uint64_t sum = parts[0] * 0x9E3779B97F4A7C15u;
        sum = (sum ^ sum >> 29 ^ parts[1]) * 0xBF58476D1CE4E5B9u;
        sum = (sum ^ sum >> 32 ^ parts[2]) * 0x94D049BB133111EBu;
        return numbers_[sum >> 52];
    }

private:
    uint32_t numbers_[4096] = {};  // from 1 on
};

bool are_same(const Corner& a, const Corner& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

}  // namespace

SharedCorners share_corners(const Corner* corners, size_t quads, size_t stretch, bool one_sided) {
    constexpr size_t kTried = 4096;  // quads. Leaves and blades have nothing in common, however many there are
    constexpr double kWorthIt = 0.85;
    const auto is_worth_it = [](const SharedCorners& all, size_t count) { return static_cast<double>(all.corners.size()) <= kWorthIt * 4 * static_cast<double>(count); };
    SharedCorners shared;
    if (quads < 2) return shared;
    shared.corners.reserve(4 * quads);
    shared.order.reserve(6 * quads);
    Seen seen;
    for (size_t quad = 0; quad < quads; quad++) {
        if (quad == kTried && !is_worth_it(shared, quad)) return {};
        if (quad % stretch == 0) shared.firsts.push_back(static_cast<uint32_t>(shared.corners.size()));
        const uint32_t first = shared.firsts.back();
        uint16_t numbers[4];
        for (size_t i = 0; i < 4; i++) {
            const Corner& corner = corners[4 * quad + i];
            uint32_t& number = seen.number(corner);
            if (number <= first || number + kFarthestShared < shared.corners.size() || !are_same(shared.corners[number - 1], corner)) {
                shared.corners.push_back(corner);
                number = static_cast<uint32_t>(shared.corners.size());
            }
            numbers[i] = static_cast<uint16_t>(number - 1 - first);
        }
        // The two triangles that Graphics has for quads which share nothing
        const size_t third = one_sided ? 2 : 3, fourth = one_sided ? 3 : 2;
        for (const uint16_t number : {numbers[0], numbers[1], numbers[2], numbers[third], numbers[fourth], numbers[0]}) shared.order.push_back(number);
    }
    return is_worth_it(shared, quads) ? shared : SharedCorners();
}

}  // namespace beyond
