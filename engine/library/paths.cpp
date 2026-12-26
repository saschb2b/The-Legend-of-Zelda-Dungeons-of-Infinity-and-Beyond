// The game's paths and animation curves: path_*, animcurve_*.
//
// This game has three paths, all of them open lines with corners. It names functions for curves (its library for controllers can
// make them rumble along one), but has no curve, so those only have to say so.
#include <algorithm>
#include <cmath>

#include "library/library.h"
#include "library/world.h"

namespace beyond {

namespace {

const Game::Path* path(Call& call) {
    const size_t number = static_cast<size_t>(call.whole(0));
    const std::vector<Game::Path>& paths = call.engine().game.paths;
    return number < paths.size() ? &paths[number] : nullptr;
}

double length_of(const Game::Path& path, size_t part) {
    const Game::Point &from = path.points[part], &to = path.points[(part + 1) % path.points.size()];
    // The plain root, which is the same on every chip. std::hypot is not: Android's and the browser's C library round it in their own ways.
    const double across = to.x - from.x, down = to.y - from.y;
    return static_cast<float>(std::sqrt(across * across + down * down));
}
size_t parts_of(const Game::Path& path) { return path.points.empty() ? 0 : path.points.size() - (path.closed ? 0 : 1); }

double length_of(const Game::Path& path) {
    double length = 0;
    for (size_t part = 0; part < parts_of(path); part++) length += length_of(path, part);
    return length;
}

// Where somebody stands who has gone this part of the whole length, 0 to 1.
template <float Game::Point::*kField>
Value path_get(Call& call) {
    const Game::Path* const along = path(call);
    if (!along || along->points.empty()) return -1;
    double rest = std::clamp(call.real(1), 0.0, 1.0) * length_of(*along);
    for (size_t part = 0; part < parts_of(*along); part++) {
        const double length = length_of(*along, part);
        if (rest > length) {
            rest -= length;
            continue;
        }
        const double from = along->points[part].*kField, to = along->points[(part + 1) % along->points.size()].*kField;
        return length > 0 ? from + (to - from) * rest / length : from;
    }
    return (along->closed ? along->points.front() : along->points.back()).*kField;
}

Value path_exists(Call& call) { return path(call) ? 1 : 0; }
Value path_get_name(Call& call) { return path(call) ? Value(path(call)->name) : Value("<undefined>"); }
Value path_get_length(Call& call) { return path(call) ? length_of(*path(call)) : 0; }
Value path_get_number(Call& call) { return path(call) ? static_cast<int>(path(call)->points.size()) : 0; }
Value path_get_closed(Call& call) { return path(call) && path(call)->closed ? 1 : 0; }
Value path_get_kind(Call& call) { return path(call) && path(call)->smooth ? 1 : 0; }

// --- Nobody here goes along a path or a timeline, but scripts can ask -------------------------------------------------

template <int kNumber>
Value always(Call&) {
    return kNumber;
}
Value no_path(Call&) { return Value::reference(Thing::kPath, -1); }

// --- Curves ----------------------------------------------------------------------------------------------------------

Value animcurve_exists(Call&) { return 0; }
Value no_curve(Call& call) { return call.fail("this game has no animation curves"); }

const Function path_functions[] = {
    {"path_exists", 1, 1, path_exists},
    {"path_get_name", 1, 1, path_get_name},
    {"path_get_length", 1, 1, path_get_length},
    {"path_get_number", 1, 1, path_get_number},
    {"path_get_closed", 1, 1, path_get_closed},
    {"path_get_kind", 1, 1, path_get_kind},
    {"path_get_x", 2, 2, path_get<&Game::Point::x>},
    {"path_get_y", 2, 2, path_get<&Game::Point::y>},
    {"animcurve_exists", 1, 1, animcurve_exists},
    {"animcurve_get", 1, 1, no_curve},
    {"animcurve_get_channel", 2, 2, no_curve},
    {"animcurve_channel_evaluate", 2, 2, no_curve},
};

const Variable path_variables[] = {
    {"path_index", no_path, nullptr},
    {"path_position", always<0>, nullptr},
    {"path_speed", always<0>, nullptr},
    {"path_scale", always<1>, nullptr},
    {"path_orientation", always<0>, nullptr},
    {"path_endaction", always<0>, nullptr},
    {"timeline_index", always<-1>, nullptr},
    {"timeline_position", always<-1>, nullptr},
    {"timeline_speed", always<-1>, nullptr},
    {"timeline_running", always<0>, nullptr},
    {"timeline_loop", always<0>, nullptr},
    {"in_sequence", always<0>, nullptr},
};

}  // namespace

void add_path_functions(Scripts& scripts) {
    scripts.add(path_functions);
    scripts.add(path_variables);
}

}  // namespace beyond
