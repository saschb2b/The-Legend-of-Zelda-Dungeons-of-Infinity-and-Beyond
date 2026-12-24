// What the game's scripts ask of the place behind the title and the main menu: NovaVista_*. As with NovaHD_*, the game has scripts with
// these names, and these functions take their places.
#include <algorithm>

#include "library/draw.h"
#include "library/library.h"
#include "view/read.h"

namespace beyond {

namespace {

Vista& place(Call& call) { return call.engine().vista; }

// As large as the window, in the quality that the player has chosen for the view of the rooms, or else in the one that suits the computer.
// The argument says whether nobody sees the place now. Gives whether there is something to see.
Value open(Call& call) {
    Engine& engine = call.engine();
    const auto global = [&](std::string_view name) { return read_number(engine.world.scripts.globals().find(engine.memory.names.number(name)), 0); };
    const Size window{std::max(engine.picture.window_width(), 1), std::max(engine.picture.window_height(), 1)};
    return place(call).open(window, std::clamp(static_cast<int>(global("NovaHDQuality")), 0, kQualities), call.yes(0));
}

Value close(Call& call) {
    place(call).close();
    return {};
}

Value begin(Call& call) {
    place(call).begin_hero();
    return {};
}

Value hero(Call& call) {
    place(call).end_hero(call.real(0), call.real(1), call.real(2), call.real(3));
    return {};
}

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
    take("storm", view.storm);
    take("open", view.open);
    take("moon", view.moon);
    take("flash", view.flash);
    take("bolt", view.bolt);
    take("bolt_at", view.bolt_at);
    take("strike", view.strike);
    take("lamps", view.lamps);
    take("first", view.first);
    take("last", view.last);
    take("blur", view.blur);
    take("time", view.time);
    place(call).draw(view);
    return {};
}

Value show(Call& call) {
    const float left = static_cast<float>(call.real(0)), top = static_cast<float>(call.real(1));
    place(call).show({left, top, left + static_cast<float>(call.real(2)), top + static_cast<float>(call.real(3))});
    return {};
}

const Function place_functions[] = {
    {"NovaVista_Open", 1, 1, open},
    {"NovaVista_Close", 0, 0, close},
    {"NovaVista_Begin", 0, 0, begin},
    {"NovaVista_Hero", 4, 4, hero},
    {"NovaVista_Draw", 1, 1, draw},
    {"NovaVista_Show", 4, 4, show},
};

}  // namespace

void add_vista_functions(Scripts& scripts) { scripts.add(place_functions); }

}  // namespace beyond
