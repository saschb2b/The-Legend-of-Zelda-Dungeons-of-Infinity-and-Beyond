#include "view/model_pieces.h"

#include "view/all_around.h"
#include "view/solids.h"

namespace beyond {

void ModelPieces::Box::take(float x, float y, float z, float around) {
    const float at[3] = {x, y, z};
    for (int way = 0; way < 3; way++) low[way] = std::min(low[way], at[way] - around), high[way] = std::max(high[way], at[way] + around);
}

void ModelPieces::measure(const std::vector<Corner>& corners, size_t quads) {
    boxes_.assign((quads + kFaces - 1) / kFaces, {});
    for (size_t i = 0; i < quads * 4; i++) boxes_[i / (4 * kFaces)].take(corners[i].x, corners[i].y, corners[i].z);
}

void ModelPieces::measure_scenery(const std::vector<Corner>& corners) {
    constexpr float kWind = 16, kVane = 32, kTurns = 131072;  // The row of a corner that turns with the wind is above that.
    boxes_.assign((corners.size() / 4 + kFaces - 1) / kFaces, {});
    for (size_t i = 0; i < corners.size(); i++) {
        const Corner& corner = corners[i];
        const uint32_t flags = corner.colour >> 24;
        const bool is_card = flags & kIsCard;
        const float rise = is_card ? static_cast<float>(corner.colour >> 16 & 255) : 0, around = corner.v >= kTurns ? kVane : is_card && flags & kSways ? kWind : 0;
        Box& box = boxes_[i / (4 * kFaces)];
        box.take(corner.x, corner.y, corner.z, around);
        if (is_card) box.take(corner.x, corner.y - rise * static_cast<float>(kTowardsZ), corner.z + rise * static_cast<float>(kTowardsY), around);
    }
}

// An eye that goes around him, or the one over the land at the title, sees more than its camera says.
bool ModelPieces::is_shown(const TiltedCamera& camera, const Box& box) { return AllAround::is_on() || camera.is_low() || camera.may_show(box.low, box.high); }

}  // namespace beyond
