// The tiles of a house tell what hangs beside its door, as they do for the rooms behind it.
#pragma once

#include <cstdint>

namespace beyond {

struct House;
class Modeller;
class Leaves;
struct ModelSpace;

enum class Home : uint8_t { kNone, kDoris, kPotter, kScholar, kGardener, kBilly, kLibrary, kArcade, kPub, kMarket, kSmith, kJeweller, kMerv, kPete };
Home home_of(const House& house);
void add_household(Modeller& to, const House& house, double line);
void add_flowers(Leaves& leaves, const ModelSpace& space, const House& house, double line, bool fine);

}  // namespace beyond
