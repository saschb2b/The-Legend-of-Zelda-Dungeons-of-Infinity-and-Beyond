// A player's chosen pixels outlive the local game, but no shared copy may contain them or their sprite numbers.
#include "core/png.h"
#include "library/whole_state.h"
#include "tests/draw_context.h"
#include "tests/net_room.h"

using namespace beyond;

namespace {

// Exercise the same calls as the game's pose builder without needing the game or any of its pictures.
Value construct(Call& call) {
    auto& engine = call.engine();
    if (call.whole(1) >= 0 && !call.instance()) return call.fail("a personal sheet needs an actor");
    auto& draw = engine.drawing;
    auto& chip = draw.graphics;
    const auto run = [&](const char* name, std::initializer_list<Value> arguments) {
        return call.run(Value::reference(Thing::kScript, call.scripts().find_function(name)), arguments);
    };
    const int surface = chip.add_surface(2, 2);
    chip.set_target(surface);
    draw.clear(0);
    if (call.whole(1) >= 0) draw.sprite_part(call.whole(1), 0, 0, 0, 2, 2, 0, 0);
    for (int i = 0; i < 80; ++i) {
        // Stand in for the map marker with a swatch from the dye the builder was given.
        if (i == 79 && call.whole(2, kNoone) >= 0) draw.sprite_part(call.whole(2), 0, 0, 0, 2, 2, 0, 0);
        const auto sprite = run("sprite_create_from_surface", {surface, 0, 0, 2, 2, false, false, 1, 1});
        call.scripts().globals().set(i == 0 ? "LinkSpr_Stand_Down" : i == 79 ? "LinkSpr_MapIcon" : "LinkSpr_Test" + std::to_string(i), sprite);
        run("sprite_add_from_surface", {sprite, surface, 0, 0, 2, 2, false, false});
        run("sprite_collision_mask", {sprite, false, 2, 0, 0, 1, 1, 1, 0});
        run("sprite_set_speed", {sprite, 12, 0});
        check(run("sprite_get_number", {sprite}).real() == 2, "both frames are available to the builder");
    }
    chip.reset_target();
    chip.remove_texture(surface);
    engine.random.draw();
    return {};
}

const Function builder[] = {{"LinkSprites_Construct", 2, 3, construct}};

void guests(Engine& engine, Packets& guest, Pixels& sheet, int first, int pose) {
    auto& draw = engine.drawing;
    auto& looks = engine.outfits;
    const auto dice = engine.random.state();
    std::string error;
    Pixels pixels;
    // Like a couch guest, choose from the sheets already loaded here. No offer or connection.
    sheet.rgba[0] = 171;
    const int second = draw.add_sprite(sheet, 1, 0, 0);
    const auto choices = engine.memory.make_array(), sheets = engine.memory.make_array();
    sheets->values = {first, second};
    for (int i = 1; i < Party::kMost; ++i) check(engine.world.party.join() == i, "the guest has a place");
    choices->values = {0, 1, 0, 42};
    engine.scripts.globals().set("LinkCharacterSpr", sheets);
    engine.scripts.globals().set("NovaGuestLooks", choices);
    const auto dyes = engine.memory.make_array();
    dyes->values = {kNoone, first, second, kNoone};
    engine.scripts.globals().set("NovaGuestDyes", dyes);
    const int marker = engine.scripts.globals().get("LinkSpr_MapIcon").reference().number;
    const auto chosen = WholeState::pack(engine, error);
    looks.prepare(engine, nullptr);
    check(!looks.wearing(0) && !looks.wearing(3), "host and missing choices use the usual poses");
    check(looks.wearing(1) && draw.read_picture(looks.pose(1, pose), 0, pixels) && pixels.rgba[0] == 171, "first guest has the second sheet");
    check(looks.wearing(2) && draw.read_picture(looks.pose(2, pose), 0, pixels) && pixels.rgba[0] == 51, "second guest has the first sheet");
    check(draw.read_picture(looks.pose(1, marker), 0, pixels) && pixels.rgba[0] == 51, "first guest has the first dye on the map");
    check(draw.read_picture(looks.pose(2, marker), 0, pixels) && pixels.rgba[0] == 171, "second guest has the second dye on the map");
    looks.finish();
    check(!chosen.empty() && WholeState::pack(engine, error) == chosen && engine.random.state() == dice, "only the drawing changed");
    choices->values[1] = -1;
    looks.prepare(engine, nullptr);
    check(!draw.has_local(1) && looks.wearing(2), "one departure leaves the other guest dressed");
    looks.finish();
    looks.prepare(engine, &guest);
    check(!looks.wearing(2) && !draw.has_local(2) && !guest.outfit(2), "a local custom sheet never follows an invitation");
    looks.finish();
}

void outfits() {
    TestEngine game;
    Engine& engine = net_room(game);
    engine.shared_time = {};
    engine.game.objects.front().name = "oLink";
    add_sprite_functions(engine.scripts);
    engine.scripts.add(builder);
    std::string error;
    auto& draw = engine.drawing;
    if (!draw.start(engine.game, test::find, error)) return check(false, error);
    game.call("LinkSprites_Construct", {0, kNoone});
    const auto base = engine.scripts.globals().get("LinkSpr_Stand_Down");
    Packets visit(nullptr, true, 0);
    auto& looks = engine.outfits;
    looks.connect(&visit);
    check(!visit.outfit(0) && !looks.wearing(0), "sharing starts off");
    Pixels sheet{128, 448, Packets::Block(Packets::kOutfitSheet, 255)};
    Pixels palette{4, 15, Packets::Block(Packets::kOutfitPalette, 255)};
    sheet.rgba[0] = 51;
    sheet.rgba[7] = palette.rgba[3] = 0;
    const int source = draw.add_sprite(sheet, 1, 0, 0), colours = draw.add_sprite(palette, 1, 0, 0);
    game.call("NovaCustom_Offer", {true, source, colours});
    draw.remove_sprite(source);
    draw.remove_sprite(colours);
    looks.connect(&visit);
    const auto offer = visit.outfit(0);
    const auto boundary = Packets::kOutfitSheet;
    check(offer && offer->size() == boundary + Packets::kOutfitPalette && (*offer)[0] == 51 && (*offer)[4] == 0 &&
          (*offer)[boundary + 2] == 0, "sheet then palette without transparent colour");

    const auto before = WholeState::pack(engine, error);
    check(!before.empty(), "pack before wearing " + error);
    const auto dice = engine.random.state();
    looks.prepare(engine, &visit);
    const auto worn = game.call("NovaCustom_Pose", {0, base});
    const auto tint = game.call("NovaCustom_Palette", {0});
    check(game.call("NovaCustom_Wearing", {0}).real() == 1 && !looks.wearing(1), "only this player wears the sheet");
    check(tint.is_reference() && game.call("sprite_get_height", {tint}).real() == 15, "private palette");
    Pixels pixels;
    check(worn.is_reference() && !engine.world.sprites.find(worn.reference().number) &&
          draw.read_picture(worn.reference().number, 1, pixels) && pixels.rgba[0] == 51, "private pose has the offered pixels and no collision data");
    looks.finish();
    check(dice == engine.random.state() && WholeState::pack(engine, error) == before, "identical snapshot and random state");
    looks.prepare(engine, nullptr);
    check(!looks.wearing(0) && !draw.has_local(0), "leave releases poses");
    Packets guest(nullptr, false, 0);
    looks.connect(&guest);
    looks.prepare(engine, &guest);
    check(looks.wearing(1) && !looks.wearing(0) && WholeState::pack(engine, error) == before, "the same choice as guest on the next visit");
    looks.finish();
    guest.share_outfit(true, sheet.rgba);
    looks.prepare(engine, &guest);
    check(looks.wearing(1) && game.call("NovaCustom_Palette", {1}).real() == kNoone, "a replacement without colours loses the old palette");
    looks.finish();
    guest.share_outfit(true, Packets::Block(Packets::kOutfitSheet, 0));
    looks.prepare(engine, &guest);
    check(!looks.wearing(1) && !draw.has_local(1) && game.call("NovaCustom_Pose", {1, base}).real() == kNoone,
          "an empty sheet falls back to the original and releases the previous outfit");
    looks.finish();
    guest.share_outfit(true, sheet.rgba);
    looks.prepare(engine, &guest);
    check(looks.wearing(1), "a new picture can take the same seat");
    looks.finish();
    game.call("NovaCustom_Offer", {false, kNoone, kNoone});
    looks.prepare(engine, &guest);
    check(!looks.wearing(1) && !draw.has_local(1), "turning sharing off releases poses");
    const int first = draw.add_sprite(sheet, 1, 0, 0);
    check(first == colours + 1, "no game sprite numbers spent");

    guests(engine, guest, sheet, first, base.reference().number);
    game.engine.reset();
    draw.stop();
}

}  // namespace

int main() {
    if (!test::open_context(64, 64)) return 1;
    outfits();
    test::close_context();
    return result();
}
