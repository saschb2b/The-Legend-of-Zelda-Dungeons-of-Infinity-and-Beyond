// Present the game's companion sheet, or just Map_UpdateExploredRooms in the lightweight view.
#include "welcome.h"

#include "library/engine.h"
#include "script/instance.h"
#include "view/read.h"

namespace beyond::ctr {

void update_panel(Engine& engine) {
    static const int hud_object = find_object(engine.game, "oHUD"), hero_object = find_object(engine.game, "oLink"),
                     intro_object = find_object(engine.game, "oIntro"), title_object = find_object(engine.game, "oTitle");
    auto& globals = engine.scripts.globals();
    Instance* hud = hud_object >= 0 ? engine.world.first(hud_object) : nullptr;
    Instance* hero = hero_object >= 0 ? engine.world.first(hero_object) : nullptr;
    Instance* title = !hud && title_object >= 0 ? engine.world.first(title_object) : nullptr;
    if (cover == Cover::Waiting) {
        const auto room = static_cast<size_t>(engine.world.room.number);
        const auto name = room < engine.game.rooms.size() ? engine.game.rooms[room].name : std::string_view{};
        // Read the title's own fade endpoint. Leaving early for a menu or an adventure always uncovers it.
        const auto* course = globals.find("NovaTitle_Course");
        const auto* light = read_member(course, engine.memory.names.number("light"));
        const double lit = read_number(read_item(light, 1), 0);
        if (behind_cover(name, title ? read_number(title->find("Time"), lit) : lit, lit)) return;
        cover = Cover::None;
    }
    static PanelClock clock;
    static int loaded = 0;
    const auto hide = [] {
        clock.advance(-1);
        loaded = 0;
        hide_panel();
    };
    const bool wanted = read_whole(globals.find("NovaCompanionWanted"), 0) != 0;
    if (title) {
        clock.advance(-1);
        loaded = 0;
        return show_legend(wanted);
    }
    const auto member = [&](const Value* owner, const char* name) { return read_member(owner, engine.memory.names.number(name)); };
    const Value* level = globals.find("Level");
    const int floor = read_whole(member(level, "Index"), -1);
    // oHUD delays MainAlpha during the HD-2D opening fade-in; keep the lower-screen map parity with the opening curtain.
    Instance* intro = floor == 0 && intro_object >= 0 ? engine.world.first(intro_object) : nullptr;
    const bool shown = intro ? read_number(intro->find("DarkScreenAlpha"), 1) < 1 : read_number(hud ? hud->find("MainAlpha") : nullptr, 0) > 0;
    if (!hud || !hud->visible || !hero || !shown) return hide();
    if (wanted) {
        const auto* companion = globals.find("NovaCompanion");
        const int surface = read_whole(member(companion, "picture"), -1);
        auto& graphics = engine.drawing.graphics;
        if (!read_whole(member(companion, "visible"), 0) || surface < 0 || !graphics.is_surface(surface) ||
            graphics.width(surface) != kBottom || graphics.height(surface) != kHeight) return hide();
        auto& lower = engine.window.companion;
        if (!lower.texture || lower.texture != graphics.open_gl_texture(surface)) return;
        lower.texture = 0;
        clock.advance(-1);
        loaded = 0;
        graphics.read(surface, {0, 0, kBottom, kHeight}, reinterpret_cast<uint8_t*>(companion_pixels().data()));
        return show_companion();
    }
    if (read_whole(globals.find("MapHidden"), 1)) return hide();
    const int sprite = read_whole(member(level, "Map_Sprite_Explored"), -1);
    auto& draw = engine.drawing;
    const Drawing::Sprite* sheet = draw.find_sprite(sprite);
    if (!sheet || !sheet->made || sheet->width != kMap || sheet->height != kMap || sheet->pictures.size() != 1) return hide();
    const int texture = sheet->pictures[0].texture;
    if (draw.graphics.width(texture) != kMap || draw.graphics.height(texture) != kMap) return hide();
    switch (clock.advance(read_whole(member(level, "Index"), -1))) {
        case PanelClock::kHide:
            loaded = 0;
            return hide_panel();
        case PanelClock::kKeep: return;
        case PanelClock::kUpdate: break;
    }
    static Explored explored;
    // Map_UpdateExploredRooms replaces its sprite in full. Removing a texture retires its number even if SDL reuses its storage.
    if (loaded != texture) {
        explored.fill(0);
        draw.graphics.read(texture, {0, 0, kMap, kMap}, explored.data());
        loaded = texture;
    }
    const bool inside = read_whole(hero->find("House_Inside"), 0) != 0;
    const auto position = [&](float location, const char* outside) {
        const double coordinate = inside ? read_number(hero->find(outside), -1) : location;
        return coordinate >= 0 && coordinate < kMap * 8 ? static_cast<int>(coordinate / 8) : -1;
    };
    const Value* items = member(globals.find("Inventory"), "ItemData");
    const auto amount = [&](int item) { return read_whole(member(read_item(items, item), "Amount"), -1); };
    constexpr int kKeys = 20, kRupees = 40;  // ItemClass in __Items.gml
    show_panel(explored, {position(hero->x, "House_OldX"), position(hero->y, "House_OldY"),
                          read_whole(member(level, "RoomsVisted"), -1), amount(kKeys), amount(kRupees), texture});
}

}  // namespace beyond::ctr
