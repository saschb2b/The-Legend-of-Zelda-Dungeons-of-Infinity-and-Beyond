// The toys on the shelves of the arcade (arcade_furniture.h).
#pragma once

#include <cstdint>

#include "view/modeller.h"

namespace beyond {

enum class Prize : uint8_t { kCucco, kMask, kKite, kHeart, kBomb, kBear, kSword };

Prize prize_at(int shelf, int number);  // from the lowest of the three shelves up, and from the left. The flat picture has the same
void add_prize(Prize prize, Modeller& to, const Vector& at);

}  // namespace beyond
