// Colours are numbers: red + green * 256 + blue * 65536, each from 0 to 255.
#include <algorithm>
#include <cmath>

#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

struct Colour {
    int red, green, blue;
};
Colour colour(Call& call, int i) {
    const int number = call.whole(i);
    return {number & 255, number >> 8 & 255, number >> 16 & 255};
}
Value number_of(int red, int green, int blue) { return int64_t{red} + int64_t{green} * 256 + int64_t{blue} * 65536; }

// Numbers above 255 or below 0 run into the next part.
Value make_color_rgb(Call& call) { return number_of(call.whole(0), call.whole(1), call.whole(2)); }

Value color_get_red(Call& call) { return colour(call, 0).red; }
Value color_get_green(Call& call) { return colour(call, 0).green; }
Value color_get_blue(Call& call) { return colour(call, 0).blue; }

// Hue, saturation and value go from 0 to 255, too. The hue is a circle through red, yellow, green, cyan, blue and magenta.
Value make_color_hsv(Call& call) {
    const float hue = call.single(0) * 6 / 255, saturation = std::clamp(call.single(1) / 255, 0.0f, 1.0f), value = std::clamp(call.single(2), 0.0f, 255.0f);
    // How much each part has at this place of the circle. Its `offset` is 5 for red, 3 for green and 1 for blue.
    const auto part = [&](float offset) {
        float place = std::fmod(offset + hue, 6.0f);
        if (place < 0) place += 6;
        const float away = std::clamp(std::min(place, 4 - place), 0.0f, 1.0f);
        return static_cast<int>(std::lround(value - value * saturation * away));
    };
    return number_of(part(5), part(3), part(1));
}
Value color_get_value(Call& call) {
    const Colour of = colour(call, 0);
    return std::max({of.red, of.green, of.blue});
}
Value color_get_saturation(Call& call) {
    const Colour of = colour(call, 0);
    const int highest = std::max({of.red, of.green, of.blue}), lowest = std::min({of.red, of.green, of.blue});
    return highest == 0 ? 0.0f : static_cast<float>(highest - lowest) / static_cast<float>(highest) * 255;
}
Value color_get_hue(Call& call) {
    const Colour of = colour(call, 0);
    const int highest = std::max({of.red, of.green, of.blue}), lowest = std::min({of.red, of.green, of.blue});
    if (highest == lowest) return 0;
    const auto away = [&](int part, int other) { return static_cast<float>(part - other) / static_cast<float>(highest - lowest); };
    float degrees = 60 * (highest == of.red ? away(of.green, of.blue) : highest == of.green ? 2 + away(of.blue, of.red) : 4 + away(of.red, of.green));
    if (degrees < 0) degrees += 360;
    return degrees / 360 * 255;
}

Value merge_color(Call& call) {
    const Colour from = colour(call, 0), to = colour(call, 1);
    const double amount = call.real(2);
    const auto part = [amount](int a, int b) { return static_cast<int>(std::clamp(a + (b - a) * amount, 0.0, 255.0)); };
    return number_of(part(from.red, to.red), part(from.green, to.green), part(from.blue, to.blue));
}

const Function colour_functions[] = {
    {"make_color_rgb", 3, 3, make_color_rgb},
    {"make_color_hsv", 3, 3, make_color_hsv},
    {"color_get_red", 1, 1, color_get_red},
    {"color_get_green", 1, 1, color_get_green},
    {"color_get_blue", 1, 1, color_get_blue},
    {"color_get_hue", 1, 1, color_get_hue},
    {"color_get_saturation", 1, 1, color_get_saturation},
    {"color_get_value", 1, 1, color_get_value},
    {"merge_color", 3, 3, merge_color},
};

}  // namespace

void add_colour_functions(Scripts& scripts) { scripts.add(colour_functions); }

}  // namespace beyond
