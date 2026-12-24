#include "view/ways.h"

#include <algorithm>
#include <cmath>

namespace beyond {

std::vector<Reached> rooms_by_way(const std::vector<Way>& ways, int here, double x, double y, int doors) {
    struct Stop {
        int room;
        double x, y, far;  // where he comes in, how far that is,
        double begins;     // and how far it is to where this way begins
        int doors;
        bool is_done;
    };
    std::vector<Stop> stops{{here, x, y, 0, 0, 0, false}};
    std::vector<Reached> order;
    for (;;) {
        Stop* nearest = nullptr;
        for (Stop& stop : stops) {
            if (!stop.is_done && (!nearest || stop.far < nearest->far)) nearest = &stop;
        }
        if (!nearest) return order;
        nearest->is_done = true;
        const Stop from = *nearest;
        if (from.room != here) order.push_back({from.room, from.doors, from.begins});
        if (from.doors == doors) continue;
        for (const Way& way : ways) {
            if (way.from != from.room) continue;
            const double begins = from.far + std::hypot(way.x - from.x, way.y - from.y) + way.detour, far = begins + std::hypot(way.end_x - way.x, way.end_y - way.y);
            const Stop next{way.to, way.end_x, way.end_y, far, begins, from.doors + 1, false};
            const auto known = std::find_if(stops.begin(), stops.end(), [&](const Stop& stop) { return stop.room == way.to; });
            if (known == stops.end()) stops.push_back(next);
            else if (!known->is_done && far < known->far) *known = next;
        }
    }
}

}  // namespace beyond
