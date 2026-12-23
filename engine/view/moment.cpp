#include "view/moment.h"

#include <algorithm>
#include <cmath>

#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr int kOpensChest = 8, kHoldsUp = 9;  // LinkState of the merged game: TreasureOpening and HoldingItem
constexpr float kPace = 0.05f;                // for each picture
}  // namespace

Moment::Moment(World& world)
    : world_(world), state_(world.memory.names.number("State")), link_(find_object(world.game, "oLink")), item_(find_object(world.game, "oItem")) {}

void Moment::update(const std::vector<Stand>& stands) {
    Instance* const link = world_.first(link_);
    const int state = link ? read_whole(link->find(state_), 0) : 0;
    part_ = std::clamp(part_ + (state == kOpensChest || state == kHoldsUp ? kPace : -kPace), 0.0f, 1.0f);
    find_ = nullptr;
    if (!link || part_ <= 0) return;
    x_ = link->x;
    y_ = link->y;
    double nearest = 40;
    for (const Stand& stand : stands) {
        if (stand.object == link_) z_ = stand.spot.z;
        const double far = std::fabs(stand.middle - x_) + std::fabs(stand.spot.foot - y_ + 16);
        if (stand.level != kLevelHighest || !world_.lists.is_a(stand.object, item_) || far >= nearest) continue;
        nearest = far;
        find_ = &stand;
    }
}

}  // namespace beyond
