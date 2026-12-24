// What the game's scripts ask of the HD-2D view: NovaHD_*. The game has scripts with these names, which describe the flat view.
// These functions take their places.
#include "library/view.h"

#include <cstdio>

#include "core/log.h"
#include "library/draw.h"
#include "library/ini.h"
#include "library/library.h"

namespace beyond {

namespace {

const HdView& view(Call& call) { return call.engine().hd_view; }

template <size_t kCount>
Value list(Call& call, const double (&numbers)[kCount]) {
    Ref<Array> array = call.memory().make_array();
    array->values.assign(numbers, numbers + kCount);
    return array;
}

Value native(Call& call) { return view(call).ready(); }
Value on(Call& call) { return view(call).on(); }

// Where the picture shows a point of the room, in pixels of the flat picture.
Value point(Call& call) {
    const TiltedCamera::Point at = view(call).point(call.real(0), call.real(1));
    return list(call, {at.x, at.y});
}

// A matrix that moves the player's picture in an effect of the whole screen to where the view shows the player. That screen has four
// pixels for each one of the flat picture.
Value follow(Call& call) {
    constexpr double kScale = 4;
    const TiltedCamera::Point by = view(call).follow(call.real(0), call.real(1));
    return list(call, {by.size, 0, 0, 0, 0, by.size, 0, 0, 0, 0, 1, 0, by.x * kScale, by.y * kScale, 0, 1});
}

// Around something that is drawn over the finished picture beside a point of the room.
Value shift(Call& call) {
    if (view(call).on()) graphics(call).set_matrix(Graphics::kWorld, view(call).shift(call.real(0), call.real(1)));
    return {};
}
Value unshift(Call& call) {
    if (view(call).on()) graphics(call).set_matrix(Graphics::kWorld, {});
    return {};
}

// Where such a picture beside the player shows a point.
Value beside(Call& call) {
    const TiltedCamera::Point at = view(call).beside(call.real(0), call.real(1));
    return list(call, {at.x, at.y});
}

// How far the player has walked on the stair between two floors.
Value stair(Call& call) { return view(call).stair(); }

// Around something that covers the whole picture.
Value cover(Call& call) {
    call.engine().hd_view.cover();
    return {};
}
Value uncover(Call& call) {
    call.engine().hd_view.uncover();
    return {};
}

const Function view_functions[] = {
    {"NovaHD_Native", 0, 0, native},
    {"NovaHD_On", 0, 0, on},
    {"NovaHD_Point", 2, 2, point},
    {"NovaHD_Follow", 2, 2, follow},
    {"NovaHD_Shift", 2, 2, shift},
    {"NovaHD_Unshift", 0, 0, unshift},
    {"NovaHD_Beside", 2, 2, beside},
    {"NovaHD_Stair", 0, 0, stair},
    {"NovaHD_Cover", 0, 0, cover},
    {"NovaHD_Uncover", 0, 0, uncover},
};

}  // namespace

void add_view_functions(Scripts& scripts) { scripts.add(view_functions); }

// --- The settings ----------------------------------------------------------------------------------------------------

namespace {
constexpr const char *kSettings = "options.ini", *kSection = "Display", *kKey = "HD2DMeasured";

Ini read_settings(const Engine& engine) {
    std::vector<uint8_t> file;
    Ini settings;
    if (engine.files.read(kSettings, file)) settings.read({reinterpret_cast<const char*>(file.data()), file.size()});
    return settings;
}
}  // namespace

void recall_quality(Engine& engine) {
    const Ini settings = read_settings(engine);
    const std::string* const text = settings.find(kSection, kKey);
    QualityChoice::Found found;
    int quality = 0;
    if (text && std::sscanf(text->c_str(), "%d %d %d", &quality, &found.scale, &found.fine) >= 2 && quality >= 1 && quality <= kQualities) {
        found.quality = static_cast<Quality>(quality - 1);
    } else {
        found = {};
    }
    engine.hd_view.choice.switch_on(found);
}

void keep_quality(Engine& engine) {
    QualityChoice::Found found;
    if (!engine.hd_view.choice.take_news(found)) return;
    Ini settings = read_settings(engine);
    const std::string quality = std::to_string(static_cast<int>(found.quality) + 1);
    settings.set(kSection, kKey, quality + " " + std::to_string(found.scale) + " " + std::to_string(found.fine));
    const std::string text = settings.text();
    std::string error;
    if (!engine.files.write(kSettings, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) log_line("%s", error.c_str());
}

}  // namespace beyond
