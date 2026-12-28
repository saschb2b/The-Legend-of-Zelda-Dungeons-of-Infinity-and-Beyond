#include "system/touch_layout.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>
#include <vector>

namespace beyond {

namespace {

constexpr std::string_view kNames[TouchLayout::kButtons] = {"A", "B", "X", "Y", "L", "R", "Pause", "Bag", "Status", "Pad"};
constexpr float kMost = 9999;

std::string tenths(float number) {
    const long all = std::lround(10 * number);
    return std::to_string(all / 10) + (all % 10 ? "." + std::to_string(all % 10) : "");
}

// Digits, and more of them after a point. No other sign, and nothing that is too large.
bool read_number(std::string_view text, float& number) {
    double value = 0, part = 0;
    for (const char sign : text) {
        if (sign == '.' && part == 0) {
            part = 1;
        } else if (sign < '0' || sign > '9') {
            return false;
        } else if (part == 0) {
            value = 10 * value + (sign - '0');
        } else {
            value += (part /= 10) * (sign - '0');
        }
        if (value > static_cast<double>(kMost)) return false;
    }
    number = static_cast<float>(value);
    return !text.empty();
}

std::vector<std::string_view> split(std::string_view text, char at) {
    std::vector<std::string_view> parts;
    while (!text.empty()) {
        const size_t end = std::min(text.find(at), text.size());
        if (end > 0) parts.push_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return parts;
}

}  // namespace

bool TouchLayout::Place::operator==(const Place& other) const {
    const auto all = [](const Place& one) { return std::tie(one.is_own, one.is_right, one.is_lower, one.across, one.down, one.wide); };
    return all(*this) == all(other);
}

bool TouchLayout::operator==(const TouchLayout& other) const {
    return is_swapped == other.is_swapped && std::equal(std::begin(places), std::end(places), std::begin(other.places));
}

float TouchLayout::round(float number) { return static_cast<float>(std::lround(10 * std::clamp(number, 0.0f, kMost))) / 10; }

std::string TouchLayout::text() const {
    std::string text = is_swapped ? "swapped" : "";
    for (int i = 0; i < kButtons; i++) {
        const Place& place = places[i];
        if (!place.is_own) continue;
        text += (text.empty() ? "" : "; ") + std::string(kNames[i]) + (place.is_right ? " right" : " left") + (place.is_lower ? " lower " : " upper ") +
                tenths(place.across) + " " + tenths(place.down) + (place.wide > 0 ? " " + tenths(place.wide) : "");
    }
    return text;
}

TouchLayout TouchLayout::read(std::string_view text) {
    TouchLayout layout;
    for (const std::string_view part : split(text, ';')) {
        const std::vector<std::string_view> words = split(part, ' ');
        if (words.size() == 1 && words[0] == "swapped") layout.is_swapped = true;
        if (words.size() != 5 && words.size() != 6) continue;
        const auto name = std::find(std::begin(kNames), std::end(kNames), words[0]);
        Place place{true, words[1] == "right", words[2] == "lower", 0, 0, 0};
        if (name == std::end(kNames) || (!place.is_right && words[1] != "left") || (!place.is_lower && words[2] != "upper")) continue;
        if (!read_number(words[3], place.across) || !read_number(words[4], place.down)) continue;
        if (words.size() == 6 && !read_number(words[5], place.wide)) continue;
        place.across = round(place.across);
        place.down = round(place.down);
        place.wide = round(place.wide);
        layout.places[name - std::begin(kNames)] = place;
    }
    return layout;
}

}  // namespace beyond
