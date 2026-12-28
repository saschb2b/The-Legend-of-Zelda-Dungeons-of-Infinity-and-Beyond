// The time of the year in the village (NovaSeasons.gml). The village stays what it is: stone, wood and roofs keep their colours, and only what grows there changes, with all that
// falls from it. Winter is older and has files of its own (snow.h).
#pragma once

#include <cstdint>

namespace beyond {

struct Season {
    enum Kind : uint8_t { kNone, kSpring, kSummer, kAutumn };
    Kind kind = kNone;
    float far = 0;  // how far it has come: above 0 on its first day and 1 on its last one

    bool is(Kind other) const { return kind == other; }
    bool operator==(const Season& other) const { return kind == other.kind && far == other.far; }
    bool operator!=(const Season& other) const { return !(*this == other); }
};

}  // namespace beyond
