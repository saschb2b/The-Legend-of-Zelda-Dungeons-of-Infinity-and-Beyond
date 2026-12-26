// What the game's scripts ask of the place behind the title and the main menu: NovaVista_*. As with NovaHD_*, the game has scripts with
// these names, and these functions take their places.
#include <algorithm>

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
    Engine& engine = call.engine();
    const auto global = [&](std::string_view name) { return read_number(engine.world.scripts.globals().find(engine.memory.names.number(name)), 0); };
    const Size window{std::max(engine.picture.window_width(), 1), std::max(engine.picture.window_height(), 1)};
    return place(call).open(window, shown_size(call, 0), std::clamp(static_cast<int>(global("NovaHDQuality")), 0, kQualities));
}

Value close(Call& call) {
    place(call).close();
    call.engine().input.fill(false, call.engine().window);
    return {};
}

// As much for the game's first picture as fits into the time that this one leaves, in milliseconds. In a test that is always the same. After that comes what lies
// below its water: no flight has to wait for it.
Value expect(Call& call) {
    constexpr double kPortion = 1;  // so long does each take there
    constexpr float kBeds = 250;    // thousandths of a millisecond on a PC
    Engine& engine = call.engine();
    const Vista& vista = place(call);
    if (!vista.is_ready()) return Value(true);
    const double begun = Stopwatch::now(), longest = call.real(2);
    double took = 0;
    const auto count = [&](double portion) { took = engine.hd_view.choice.on() ? (Stopwatch::now() - begun) * 1000 : took + portion; };
    bool goes_on = true;
    while (goes_on && took < longest) {
        goes_on = engine.hd_view.expect(vista.kept(), vista.rooms(), vista.scene(), shown_size(call, 0));
        count(kPortion);
    }
    ShaderSet& shaders = engine.hd_view.shaders();
    while (shaders.lacks_beds() && took < longest) {
        shaders.paint_beds(kBeds);
        count(kBeds / 1000);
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
Value has_picture(Call& call) { return Value(place(call).has_picture()); }

// How the place looks now, in a struct. What it leaves out is as at the end of the title.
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
    take("play", view.play);
    take("play_x", view.play_x);
    take("play_y", view.play_y);
    take("play_wide", view.play_wide);
    take("play_high", view.play_high);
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

const Function place_functions[] = {
    {"NovaVista_OpenFor", 2, 2, open},
    {"NovaVista_Close", 0, 0, close},
    {"NovaVista_Expect", 3, 3, expect},
    {"NovaVista_Begin", 0, 0, begin},
    {"NovaVista_Hero", 3, 3, hero},
    {"NovaVista_Lantern", 0, 0, lantern},
    {"NovaVista_OpenWall", 1, 1, wall},
    {"NovaVista_IsWallOpen", 0, 0, is_wall_open},
    {"NovaVista_HasPicture", 0, 0, has_picture},
    {"NovaVista_Draw", 1, 1, draw},
    {"NovaVista_Show", 4, 4, show},
};

}  // namespace

void add_vista_functions(Scripts& scripts) { scripts.add(place_functions); }

}  // namespace beyond
