// What the game's scripts ask of the HD-2D view: NovaHD_*. The game has scripts with these names, which describe the flat view.
// These functions take their places.
#include "library/view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/log.h"
#include "language/keys.h"
#include "library/draw.h"
#include "library/ini.h"
#include "library/library.h"
#include "library/said.h"
#include "system/device.h"

namespace beyond {

HdView* shown_view = nullptr;

namespace {

HdView& drawn(Call& call) { return shown_view ? *shown_view : call.engine().hd_view; }
const HdView& view(Call& call) { return drawn(call); }

template <size_t kCount>
Value list(Call& call, const double (&numbers)[kCount]) {
    Ref<Array> array = call.memory().make_array();
    array->values.assign(numbers, numbers + kCount);
    return array;
}

Value native(Call& call) { return view(call).ready(); }
Value on(Call& call) { return view(call).on(); }
Value shines(Call& call) { return view(call).shines(); }
Value follows(Call& call) { return view(call).follows(); }
Value strains(Call& call) { return view(call).strains(); }

// Where the picture shows a point of the room, in pixels of the flat picture, and how large something is there.
Value point(Call& call) {
    const TiltedCamera::Point at = view(call).point(call.real(0), call.real(1));
    return list(call, {at.x, at.y, at.size});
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
    drawn(call).tie(call.whole(0), call.whole(1), {call.real(2), call.real(3), call.real(4), call.real(5)});
    return {};
}
Value untie(Call& call) {
    drawn(call).untie();
    return {};
}

// Where such a picture beside the player shows a point.
Value beside(Call& call) {
    const TiltedCamera::Point at = view(call).beside(call.real(0), call.real(1));
    return list(call, {at.x, at.y});
}

// How far the player has walked on the stair between two floors.
Value stair(Call& call) { return view(call).stair(); }
// From which side somebody at a place is seen, in quarters of a turn to the right of the north.
Value quarter(Call& call) {
    const Instance* const self = call.instance();
    return call.engine().hd_view.quarter_of(self ? self->id : 0, call.real(0), call.real(1));
}
// So many degrees the eye behind the player should turn to the right, or to the left below 0, because something hides him from there or will soon do so.
Value dodge(Call& call) { return view(call).dodges(); }
// Whether a wall of the room stands before a place, for the eye behind the player.
Value hides(Call& call) { return view(call).hides(call.real(0), call.real(1)); }
// How much one sees of a place on the floor, from 0 to 1.
Value shown(Call& call) { return view(call).shown_at(call.real(0), call.real(1)); }
// Who comes at the player from there, how near that is from 0 to 1, and whether it burns.
Value strikes(Call& call) {
    call.engine().hd_view.strike(call.whole(0), call.real(1), call.real(2), call.real(3), call.yes(4));
    return {};
}
// How large the flame is in the lantern at his belt.
Value lantern(Call& call) { return view(call).lantern(call.engine().world.party.now()); }
// Whether the game waits after this picture, because the view shows a moment for longer.
Value lingers(Call& call) { return view(call).linger().goes_on(); }
// How much of the light at the edges of the picture goes on beside it, or above and below it.
Value light_beside(Call& call) { return view(call).light_beside(call.yes(0)); }

// What the window shows around the game's picture, over the whole of it.
Value draw_around(Call& call) {
    const float left = static_cast<float>(call.real(0)), top = static_cast<float>(call.real(1));
    return drawn(call).draw_around({left, top, left + static_cast<float>(call.real(2)), top + static_cast<float>(call.real(3))});
}

Value goes_on(Call& call) { return view(call).goes_on(); }

// From now on a script draws on all of the window, also behind the buttons of a touch screen, or only on its own part again. A script may be in the middle
// of a page, so its place and size stay. Answers how many pixels lie above and below that part.
Value go_beyond(Call& call) {
    Picture& picture = call.engine().picture;
    const Picture::Whole& whole = picture.whole();
    const Matrix place = graphics(call).matrix(Graphics::kWorld);
    picture.view_gui(call.yes(0));
    graphics(call).set_matrix(Graphics::kWorld, place);
    return list(call, {static_cast<double>(whole.top), static_cast<double>(whole.height - whole.top - picture.window_height())});
}

// What has come over the forest of the fireworks: the number of a sound, how loud and how high it is.
Value heard(Call& call) {
    HdView& view = drawn(call);
    Fireworks::Sound sound;
    if (!(call[0].is_undefined() ? view.hear(sound) : view.hear(static_cast<int64_t>(call.real(0)), sound))) return {};
    return list(call, {static_cast<double>(sound.which), sound.loud, sound.pitch});
}

// A piece of a broken pot has met the floor: the number of a sound, how loud and how high it is.
Value lands(Call& call) {
    BrokenThings::Clink clink;
    if (!call.engine().hd_view.hear(clink)) return {};
    return list(call, {static_cast<double>(clink.which), clink.loud, clink.pitch});
}

// How much one hears of a shower in the village, from 0 to 1.
Value rain(Call& call) { return view(call).heard_rain(); }

// The title has its own storm and clock, even while the game prepares the first room.
Value rain_mix(Call& call) {
    Storm::Sound sound;
    if (call[0].is_undefined()) sound = view(call).rain_sound();
    else {
        const Rain& weather = call.engine().vista.rain();
        if (!weather.bodies().empty() && weather.bodies().front().x != 0) {
            const Rain::Body& hero = weather.bodies().front();
            sound = Storm::listen(weather, hero.x, hero.y, static_cast<float>(std::fmod(call.real(0), 100000)));
        }
    }
    return list(call, {sound.trees, sound.leaves, sound.grass, sound.ground});
}

// Whether the water of the storm begins to come down into the sewers, or nothing where nobody hears it.
Value roars(Call& call) {
    HdView& view = call.engine().hd_view;
    return view.hears_storm() ? Value(view.roars()) : Value();
}

// In this picture a page covers the rooms, or it is all dark.
Value rest(Call& call) {
    drawn(call).rest(call.count() > 0 && call.yes(0));
    return {};
}

// A surface for the finished picture gets the pixels that this has in the window.
Value fit(Call& call) {
    drawn(call).fit(call.whole(0));
    return {};
}

// Around something that covers the whole picture.
Value cover(Call& call) {
    drawn(call).cover();
    return {};
}
Value uncover(Call& call) {
    drawn(call).uncover();
    return {};
}

const Function view_functions[] = {
    {"NovaHD_Native", 0, 0, native},
    {"NovaHD_On", 0, 0, on},
    {"NovaHD_Shines", 0, 0, shines},
    {"NovaHD_Follows", 0, 0, follows},
    {"NovaHD_Strains", 0, 0, strains},
    {"NovaHD_Point", 2, 2, point},
    {"NovaHD_Follow", 2, 2, follow},
    {"NovaHD_Shift", 2, 2, shift},
    {"NovaHD_Unshift", 0, 0, unshift},
    {"NovaHD_Tie", 6, 6, tie},
    {"NovaHD_Untie", 0, 0, untie},
    {"NovaHD_Beside", 2, 2, beside},
    {"NovaHD_Stair", 0, 0, stair},
    {"NovaHD_Quarter", 2, 2, quarter},
    {"NovaHD_Dodge", 0, 0, dodge},
    {"NovaHD_Hides", 2, 2, hides},
    {"NovaHD_Shown", 2, 2, shown},
    {"NovaHD_Strikes", 5, 5, strikes},
    {"NovaHD_Lantern", 0, 0, lantern},
    {"NovaHD_Lingers", 0, 0, lingers},
    {"NovaHD_LightBeside", 1, 1, light_beside},
    {"NovaHD_DrawAround", 4, 4, draw_around},
    {"NovaHD_GoesOn", 0, 0, goes_on},
    {"NovaHD_GoBeyond", 1, 1, go_beyond},
    {"NovaHD_Heard", 1, 1, heard},
    {"NovaHD_Lands", 0, 0, lands},
    {"NovaHD_Rain", 0, 0, rain},
    {"NovaHD_RainMix", 1, 1, rain_mix},
    {"NovaHD_Roars", 0, 0, roars},
    {"NovaHD_Rest", 0, 1, rest},
    {"NovaHD_Fit", 1, 1, fit},
    {"NovaHD_Cover", 0, 0, cover},
    {"NovaHD_Uncover", 0, 0, uncover},
};

}  // namespace

void add_view_functions(Scripts& scripts) { scripts.add(view_functions); }

Value quality_name(Engine& engine, Quality quality) {
    constexpr int kNames[kQualities] = {text::options_hd2d_quality_2, text::options_hd2d_quality_3, text::options_hd2d_quality_4, text::options_hd2d_quality_5};
    return say(engine, kNames[static_cast<int>(quality)]);
}

// --- The settings ----------------------------------------------------------------------------------------------------

namespace {
constexpr const char *kSettings = "options.ini", *kSection = "Display", *kKey = "HD2DMeasured";

// How it was measured. In the first way, up to 3.0.0-beta.4, the title counted, which fills a phone that is held upright, and a slow driver was taken for a slow
// chip. So the fastest phones were given the smallest quality, and that rested for six starts. What is less than the full one from there is found out anew.
constexpr int kFirstWay = 1, kWay = 2;
bool is_doubtful(int way, Quality quality) { return way < kWay && !is_full(quality); }

// Whether the player has said it: no HD-2D view, or the quality (NovaOptions.gml). Then nothing is measured, and nothing has to be found out for the title.
bool is_chosen_by_player(const Ini& settings) {
    const auto number = [&settings](const char* key, double otherwise) {
        const std::string* const text = settings.find(kSection, key);
        return text ? std::atof(text->c_str()) : otherwise;
    };
    return number("HD2D", 1) != 1 || number("HD2DQuality", 0) > 0;
}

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

QualityChoice::Found measured_quality(const Ini& settings) {
    const std::string* const text = settings.find(kSection, kKey);
    QualityChoice::Found found;
    int quality = 0, alone = 0, way = kFirstWay;
    const int numbers = text ? std::sscanf(text->c_str(), "%d %d %d %d %d %d", &quality, &found.scale, &found.fine, &found.rests, &alone, &way) : 0;
    const bool is_whole = numbers >= 2 && quality >= 1 && quality <= kQualities;
    if (is_whole && !is_doubtful(way, static_cast<Quality>(quality - 1))) {
        found.quality = static_cast<Quality>(quality - 1);
        found.alone = alone > 0;
    } else {
        found = {};
    }
    return found;
}

bool recall_quality(Engine& engine) {
    const Ini settings = read_settings(engine);
    const auto found = measured_quality(settings);
    if (!has_graphics_chip(engine.about.chip)) engine.hd_view.choice.do_without_chip();
    engine.hd_view.choice.switch_on(found);
    engine.hd_view.workshop().keep(memory_for_rooms(engine.drawing.graphics.keeps_copies()));
    return found.scale > 0 || is_chosen_by_player(settings);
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
        log_line("Step %lld, %s. Chosen: %s, at most %d pixel%s for one of the game%s", step, view.report().c_str(), view.looks().c_str(), scale, scale == 1 ? "" : "s",
                 view.has_time_around() ? "" : ", and nothing around the game's picture");
    }
}

void keep_quality(Engine& engine, bool leaves) {
    QualityChoice::Found found;
    if (!engine.hd_view.choice.take_news(found, leaves)) return;
    Ini settings = read_settings(engine);
    char measured[80];
    std::snprintf(measured, sizeof measured, "%d %d %d %d %d %d", static_cast<int>(found.quality) + 1, found.scale, found.fine, found.rests, found.alone ? 1 : 0, kWay);
    settings.set(kSection, kKey, measured);
    const std::string text = settings.text();
    std::string error;
    if (!engine.files.write(kSettings, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) log_line("%s", error.c_str());
}

}  // namespace beyond
