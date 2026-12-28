// The title and menu prepare the first room while the camera is still on its way. Split takes up that view's shaders
// as soon as somebody joins, possibly before the room has drawn even once. No game or scripts are needed here.
#include <memory>
#include <string>

#include "draw_context.h"
#include "system_checks.h"
#include "view/hd_view.h"
#include "view/vista.h"
#include "world/world.h"

using namespace beyond;

namespace beyond {
struct Engine {};  // No calls to the library.
}  // namespace beyond

namespace {

void enter(Drawing& drawing, Quality quality, bool menu) {
    Game game;
    game.objects.emplace_back().name = "oCamera";
    game.objects.emplace_back().name = "oLink";
    Memory memory;
    Engine engine;
    Scripts scripts(memory, engine);
    World world(game, memory, scripts, drawing);
    scripts.load(game);
    scripts.set_instances(world);
    scripts.globals().set("NovaHDView", 1);
    scripts.globals().set("NovaHDQuality", static_cast<int>(quality) + 1);
    Picture picture(world, scripts, drawing);
    picture.start(640, 480);
    auto view = std::make_unique<HdView>(world, drawing, picture);
    ShaderSet& shaders = view->shaders();
    Vista title(world, drawing, shaders, view->choice);
    const auto prepare = [&](Quality wanted) {
        shaders.choose(wanted);
        check(view->expect(title.kept(), title.rooms(), title.scene(), {640, 480}, 0, 0), "the first room opens");
    };
    if (menu) prepare(quality == Quality::kFull ? Quality::kSmallest : Quality::kFull);  // a change in the options
    prepare(quality);
    const int alone = shaders.chosen();
    view->take_up_shaders();
    const int early = shaders.chosen();
    shaders.take_up(alone);
    world.create(0, 0, 0, 0);
    scripts.globals().set("CurrentRoomIndex", 0);
    picture.other.begin(picture.other.self);
    check(view->on() && view->quality() == quality, "the first picture uses the chosen quality");
    view->take_up_shaders();
    check_same(early, shaders.chosen(), std::string(menu ? "from the menu, " : "first start, ") + HdView::name_of(quality) + ": same shaders whether a friend joins during the flight or later");
    picture.stop();
}

}  // namespace

int main() {
    if (!test::open_context(640, 480)) return 1;
    Drawing drawing;
    std::string error;
    if (!drawing.graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    for (const Quality quality : {Quality::kSmallest, Quality::kFull}) {
        for (const bool menu : {false, true}) enter(drawing, quality, menu);
    }
    drawing.graphics.stop();
    test::close_context();
    return result();
}
