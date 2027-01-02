// What the game's scripts ask of the place behind the title and the main menu: NovaVista_*. As with NovaHD_*, the game has scripts with
// these names, and these functions take their places.
#include <algorithm>

#include "core/archive.h"
#include "core/stopwatch.h"
#include "library/draw.h"
#include "library/library.h"
#include "view/read.h"

namespace beyond {

namespace {

Vista& place(Call& call) { return call.engine().vista; }

// Two of the arguments
Size shown_size(Call& call, int first) {
    return {std::max(static_cast<int>(call.whole(first)), 1), std::max(static_cast<int>(call.whole(first + 1)), 1)};
}

// As large as the window, in the quality that the player has chosen for the view of the rooms, or else in the one that suits the computer.
// Says how large the game will show its rooms. Gives whether there is something to see.
Value open(Call& call) {
#if defined(BEYOND_SDL_FLAT)
    // Keep the first page's still picture until the player enters a room.
    Engine& game = call.engine();
    if (game.menu_scene < 0) {
        Archive archive;
        std::string error;
        std::vector<uint8_t> file;
        Pixels picture;
        const bool opened = game.menu_pack_read ? archive.open(game.menu_pack_size, game.menu_pack_read, error)
                                                : archive.open(game.menu_pack, error);
        const auto* entry = opened ? archive.find("setup/scene.png") : nullptr;
        if (entry && archive.read(*entry, file, error) && read_png({file.data(), file.size()}, picture)) {
            game.menu_scene = drawing(call).add_sprite(picture, 1, 0, 0);
        }
    }
    return true;
#else
    Engine& engine = call.engine();
    const auto global = [&](std::string_view name) { return read_number(engine.world.scripts.globals().find(engine.memory.names.number(name)), 0); };
    const Size window{std::max(engine.picture.window_width(), 1), std::max(engine.picture.window_height(), 1)};
#ifdef __APPLE__
    if (engine.options.driver.slow() && global("NovaHDView") < 0.5) return place(call).open_sky(window);
#endif
    return place(call).open(window, shown_size(call, 0), std::clamp(static_cast<int>(global("NovaHDQuality")), 0, kQualities));
#endif
}

Value close(Call& call) {
#if defined(BEYOND_SDL_FLAT)
    int& scene = call.engine().menu_scene;
    if (scene >= 0) drawing(call).remove_sprite(scene);
    scene = -1;
#else
    place(call).close();
#endif
    call.engine().input.fill(false, call.engine().window);
    return {};
}

// As much for the game's first picture as fits into the time that this one leaves, in milliseconds. In a test that is always the same. Its corner may be somewhere
// else than one would think, above the buttons of a phone. After that comes what lies below its water: no flight has to wait for it.
Value expect(Call& call) {
    constexpr double kPortion = 1;  // so long does each take there
    constexpr float kBeds = 250;    // thousandths of a millisecond on a PC
    Engine& engine = call.engine();
    const Vista& vista = place(call);
    if (!vista.is_ready()) return Value(true);
    const double longest = call.real(2);
    double begun = Stopwatch::now(), took = 0;
    const auto count = [&](double portion, double least) {
        const double now = Stopwatch::now();
        took += engine.hd_view.choice.on() ? std::max((now - begun) * 1000, least) : portion;
        begun = now;
    };
    // A weak graphics chip draws a portion long after the processor has asked for it, so the clock does not see it. There none counts for less than in a test.
    const double least = is_full(vista.quality()) ? 0 : kPortion;
    bool goes_on = true;
    while (goes_on && took < longest) {
        goes_on = engine.hd_view.expect(vista.kept(), vista.rooms(), vista.scene(), shown_size(call, 0), call.whole(3), call.whole(4));
        count(kPortion, least);
    }
    ShaderSet& shaders = engine.hd_view.shaders();
    while (shaders.lacks_beds() && took < longest) {
        shaders.paint_beds(kBeds);
        count(kBeds / 1000, 0);  // the processor paints those
    }
    return Value(goes_on);
}

Value begin(Call& call) {
    place(call).begin_hero();
    return {};
}

Value hero(Call& call) {
    place(call).end_hero(call.real(0), call.real(1), call[2]);
    return {};
}

Value lantern(Call& call) { return Value(static_cast<double>(place(call).lantern())); }

Value wall(Call& call) {
    place(call).open_wall(call.yes(0));
    return {};
}

Value is_wall_open(Call& call) { return Value(place(call).kept().is_wall_open()); }
#if defined(BEYOND_SDL_FLAT)
Value has_picture(Call&) { return true; }
#else
Value has_picture(Call& call) { return Value(place(call).has_picture()); }
#endif

// How the place looks now, in a struct. What it leaves out is as at the end of the title.
#if defined(BEYOND_SDL_FLAT)
Value draw(Call&) { return {}; }

Value show(Call& call) {
    const int scene = call.engine().menu_scene;
    if (const auto* picture = drawing(call).find_sprite(scene)) {
        const double w = call.real(2), h = call.real(3);
        const double scale = std::max(w / picture->width, h / picture->height);
        const double width = picture->width * scale, height = picture->height * scale;
        drawing(call).sprite_stretched(scene, 0, call.real(0) + (w - width) / 2, call.real(1) + (h - height) / 2, width, height);
    }
    return {};
}
#else
Value draw(Call& call) {
    const Value given = call[0];
    Vista::View view;
    const auto take = [&](std::string_view name, double& to) { to = read_number(read_member(&given, call.memory().names.number(name)), to); };
    take("x", view.x);
    take("y", view.y);
    take("z", view.z);
    take("tilt", view.tilt);
    take("away", view.away);
    take("width", view.width);
    take("height", view.height);
    take("up", view.up);
    take("play", view.play);
    take("play_x", view.play_x);
    take("play_y", view.play_y);
    take("play_left", view.play_left);
    take("play_top", view.play_top);
    take("play_wide", view.play_wide);
    take("play_high", view.play_high);
    if (view.play > 0) view.full_view = call.engine().hd_view.is_full_view() && call.engine().hd_view.goes_on();
    take("storm", view.storm);
    take("wait", view.wait);
    take("strikes", view.strikes);
    take("clouds", view.clouds);
    take("veil", view.veil);
    take("first", view.first);
    take("last", view.last);
    take("blur", view.blur);
    take("swift", view.swift);
    take("time", view.time);
    take("name_x", view.name_x);
    take("name_y", view.name_y);
    take("name_wide", view.name_wide);
    take("name_high", view.name_high);
    place(call).draw(view);
    // It is about to become the game's first room.
    if (view.play > 0) call.engine().hd_view.go_on_at(static_cast<int64_t>(view.time));
    return {};
}

Value show(Call& call) {
    const float left = static_cast<float>(call.real(0)), top = static_cast<float>(call.real(1));
    place(call).show({left, top, left + static_cast<float>(call.real(2)), top + static_cast<float>(call.real(3))});
    return {};
}

#endif

// A picture as large as the glass over all of it. While buttons lie on that, scripts have only a part of it to draw on.
Value cover(Call& call) {
    Graphics& graphics = drawing(call).graphics;
    const Picture::Whole& whole = call.engine().picture.whole();
    const Graphics::Settings before = graphics.settings();
    graphics.set_view(0, 0, static_cast<float>(whole.width), static_cast<float>(whole.height), {-whole.left, -whole.top, whole.width, whole.height});
    drawing(call).surface_stretched_ext(call.whole(0), 0, 0, whole.width, whole.height, 0xffffff, call.real(1));
    graphics.set_settings(before);
    return {};
}

const Function place_functions[] = {
    {"NovaVista_OpenFor", 2, 2, open},
    {"NovaVista_Close", 0, 0, close},
    {"NovaVista_Expect", 5, 5, expect},
    {"NovaVista_Begin", 0, 0, begin},
    {"NovaVista_Hero", 3, 3, hero},
    {"NovaVista_Lantern", 0, 0, lantern},
    {"NovaVista_OpenWall", 1, 1, wall},
    {"NovaVista_IsWallOpen", 0, 0, is_wall_open},
    {"NovaVista_HasPicture", 0, 0, has_picture},
    {"NovaVista_Draw", 1, 1, draw},
    {"NovaVista_Show", 4, 4, show},
    {"NovaVista_Cover", 2, 2, cover},
};

}  // namespace

void add_vista_functions(Scripts& scripts) { scripts.add(place_functions); }

}  // namespace beyond
