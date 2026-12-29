#include "view/ice_game.h"

#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

IceGame::IceGame(const Game& game)
    : furniture_(find_object(game, "oNovaIceTable")), game_(find_object(game, "oNovaIce")), picture_(find_sprite(game, "sNovaIce_Slab")), hero_(find_object(game, "oLink")) {}

void IceGame::follow(World& world, const Drawing& drawing) {
    table = 0;
    const Instance* const body = furniture_ < 0 ? nullptr : world.first(furniture_);
    if (!body) return;
    const Drawing::Sprite* const sheet = drawing.find_sprite(picture_);
    if (!sheet) return;
    slab = Drawing::picture_of(*sheet, 0);
    table = body->id;
    middle = {body->x, body->y, 0};
    disc = {0, 0, 15};
    left = right = 0;
    blocks.clear();
    track.clear();
    Vector aim = disc;
    Instance* const game = game_ < 0 ? nullptr : world.first(game_);
    if (game && read_length(game->find("Players"))) {
        const auto value = [&](const char* name) { return read_number(game->find(name), 0); };
        const auto field = [&](const Value* item, const char* name) { return read_number(read_member(item, game->memory.names.number(name)), 0); };
        disc = {value("DiscX"), value("DiscY"), 15 + value("Lift")};
        left = read_whole(game->find("West"), 0);
        right = read_whole(game->find("East"), 0);
        aim = value("Watch") != 0 ? Vector{value("Watch") * 50, 4, 0} : disc;
        const Value* const poles = game->find("Blocks");
        for (int i = 0; i < read_length(poles); i++) {
            const Value* const b = read_item(poles, i);
            if (field(b, "Ready") == 0) continue;
            blocks.push_back({{field(b, "X"), field(b, "Y"), 15.6}, {45 * field(b, "Side"), field(b, "Hand"), 17.8}, static_cast<int>(field(b, "Colour"))});
        }
        const Value* const path = game->find("Track");
        for (int i = 0; i < read_length(path); i++) {
            const Value* const p = read_item(path, i);
            track.push_back({read_number(read_item(p, 0), 0), read_number(read_item(p, 1), 0), 13.7});
        }
    } else if (const Instance* const hero = world.first(hero_)) {
        aim = {hero->x - middle.x, hero->y - middle.y, 0};
    }
    const double dx = aim.x - 0.7, dy = aim.y - 4.7, scale = 0.62 / std::max(1.0, std::sqrt(dx * dx + dy * dy));
    pupil = {0.7 + scale * dx, 4.7 + scale * dy, 0};
}

}  // namespace beyond
