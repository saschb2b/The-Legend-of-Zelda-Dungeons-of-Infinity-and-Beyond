// What the game's scripts ask of the HD-2D view: NovaHD_*. The game has scripts with these names, which describe the flat view.
// These functions take their places.
#include "library/view.h"

#include <algorithm>
#include <cstdio>

#include "core/log.h"
#include "library/draw.h"
#include "library/ini.h"
#include "library/library.h"
#include "system/device.h"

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
Value shines(Call& call) { return view(call).shines(); }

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

// Around what is written beside something in the rooms: whose it is, which one of them, and its box in the window.
Value tie(Call& call) {
    call.engine().hd_view.tie(call.whole(0), call.whole(1), {call.real(2), call.real(3), call.real(4), call.real(5)});
    return {};
}
Value untie(Call& call) {
    call.engine().hd_view.untie();
    return {};
}

// Where such a picture beside the player shows a point.
Value beside(Call& call) {
    const TiltedCamera::Point at = view(call).beside(call.real(0), call.real(1));
    return list(call, {at.x, at.y});
}

// How far the player has walked on the stair between two floors.
Value stair(Call& call) { return view(call).stair(); }
// How large the flame is in the lantern at his belt.
Value lantern(Call& call) { return view(call).lantern(); }
// Whether the game waits after this picture, because the view shows a moment for longer.
Value lingers(Call& call) { return view(call).linger().goes_on(); }
// How much of the light at the edges of the picture goes on beside it, or above and below it.
Value light_beside(Call& call) { return view(call).light_beside(call.yes(0)); }

// What has come over the forest of the fireworks: the number of a sound, how loud and how high it is.
Value heard(Call& call) {
    HdView& view = call.engine().hd_view;
    Fireworks::Sound sound;
    if (!(call[0].is_undefined() ? view.hear(sound) : view.hear(static_cast<int64_t>(call.real(0)), sound))) return {};
    return list(call, {static_cast<double>(sound.which), sound.loud, sound.pitch});
}

// In this picture a page covers the rooms, or it is all dark.
Value rest(Call& call) {
    call.engine().hd_view.rest(call.count() > 0 && call.yes(0));
    return {};
}

// A surface for the finished picture gets the pixels that this has in the window.
Value fit(Call& call) {
    call.engine().hd_view.fit(call.whole(0));
    return {};
}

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
    {"NovaHD_Shines", 0, 0, shines},
    {"NovaHD_Point", 2, 2, point},
    {"NovaHD_Follow", 2, 2, follow},
    {"NovaHD_Shift", 2, 2, shift},
    {"NovaHD_Unshift", 0, 0, unshift},
    {"NovaHD_Tie", 6, 6, tie},
    {"NovaHD_Untie", 0, 0, untie},
    {"NovaHD_Beside", 2, 2, beside},
    {"NovaHD_Stair", 0, 0, stair},
    {"NovaHD_Lantern", 0, 0, lantern},
    {"NovaHD_Lingers", 0, 0, lingers},
    {"NovaHD_LightBeside", 1, 1, light_beside},
    {"NovaHD_Heard", 1, 1, heard},
    {"NovaHD_Rest", 0, 1, rest},
    {"NovaHD_Fit", 1, 1, fit},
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

// For the rooms that nobody sees, in bytes. On most devices the pictures of the graphics chip lie in the same memory as all else, and where there is a
// copy of everything, only half as much fits in.
size_t memory_for_rooms(bool keeps_copies) {
    constexpr int kPart = 32, kLeast = 16, kMost = 128, kUnknown = 32;  // one of so many, and megabytes
    const int all = memory_of_device();
    return static_cast<size_t>(all > 0 ? std::clamp(all / kPart, kLeast, kMost) : kUnknown) << (keeps_copies ? 19 : 20);
}
}  // namespace

void recall_quality(Engine& engine) {
    const Ini settings = read_settings(engine);
    const std::string* const text = settings.find(kSection, kKey);
    QualityChoice::Found found;
    int quality = 0;
    if (text && std::sscanf(text->c_str(), "%d %d %d %d", &quality, &found.scale, &found.fine, &found.rests) >= 2 && quality >= 1 && quality <= kQualities) {
        found.quality = static_cast<Quality>(quality - 1);
    } else {
        found = {};
    }
    if (!has_graphics_chip(engine.about.chip)) engine.hd_view.choice.do_without_chip();
    engine.hd_view.choice.switch_on(found);
    engine.hd_view.workshop().keep(memory_for_rooms(engine.drawing.graphics.keeps_copies()));
}

void tell_quality(Engine& engine) {
    HdView& view = engine.hd_view;
    const bool reports = engine.options.reports();
    const long long step = engine.world.steps_taken;
    const auto tell = [&](const std::vector<std::string>& lines) {
        for (const std::string& line : lines) {
            if (reports) log_line("Step %lld, %s", step, line.c_str());
        }
    };
    if (view.shaders().take_change() && reports) {
        log_line("Step %lld, now drawn in quality %s%s", step, HdView::name_of(view.shaders().quality()), view.shaders().are_bright() ? ", for HDR" : "");
    }
    Size scene;
    if (view.take_size(scene) && reports) {
        log_line("Step %lld, now the rooms have %d x %d pixels%s", step, scene.width, scene.height, view.is_coarse() ? ", one for each of the game" : "");
    }
    tell(view.workshop().take_news());
    tell(engine.vista.take_news());
    if (view.choice.take_change() && reports) {
        const int scale = view.choice.scale();
        log_line("Step %lld, %s. Chosen: %s, at most %d pixel%s for one of the game", step, view.report().c_str(), view.looks().c_str(), scale, scale == 1 ? "" : "s");
    }
}

void keep_quality(Engine& engine) {
    QualityChoice::Found found;
    if (!engine.hd_view.choice.take_news(found)) return;
    Ini settings = read_settings(engine);
    char measured[60];
    std::snprintf(measured, sizeof measured, "%d %d %d %d", static_cast<int>(found.quality) + 1, found.scale, found.fine, found.rests);
    settings.set(kSection, kKey, measured);
    const std::string text = settings.text();
    std::string error;
    if (!engine.files.write(kSettings, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) log_line("%s", error.c_str());
}

}  // namespace beyond
