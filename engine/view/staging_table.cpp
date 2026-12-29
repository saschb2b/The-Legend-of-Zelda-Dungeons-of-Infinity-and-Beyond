// The pool table of the pub (NovaPool.gml). When somebody takes a cue the picture goes down to it: the table lies in its middle, a lamp of its own comes up over it, and the pub around it gets
// dark and soft. Whoever has won is worth a look, too. When he puts his cue away all of that goes back.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/pool_game.h"
#include "view/read.h"
#include "view/staging.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr int kTableLight = 100;  // see Stage::add
constexpr Colour kWhite{1, 1, 1}, kLamp{1.00f, 0.80f, 0.52f};
}  // namespace

bool Staging::has_place(Instance& game) const {
    const Instance* const link = find(kLink);
    const Value* const players = game.find("Players");
    for (int i = 0; link && i < read_length(players); i++) {
        if (read_whole(read_member(read_item(players, i), world_.memory.names.number("Hero")), 0) == link->id) return true;
    }
    return false;
}

// Whether he stands so near that he is in the picture of whoever plays (NovaPlay_Sees says from where on)
bool Staging::is_at_table(Instance& game) const {
    const Instance* const link = find(kLink);
    return link && std::abs(link->x - static_cast<float>(PoolGame::kAcross + PoolGame::kWide / 2) - game.x) < 44 && std::abs(link->y - static_cast<float>(PoolGame::kDown + PoolGame::kLong / 2) - game.y) < 42;
}

// So far that one sees whoever stands in the south from his cap to his boots, but only half as far if another one stands in the north, whose cap would be cut off then
float Staging::leans_at_table(Instance& game) const {
    constexpr float kBoots = 8.6f, kCap = 23.5f, kBelow = 36.4f, kAbove = 49.4f;  // from what the game calls his place, and from the middle of the table to the edges of the picture
    float south = 0, room = kAbove;
    const Value* const players = game.find("Players");
    for (int i = 0; i < read_length(players); i++) {
        const float down = static_cast<float>(read_number(read_member(read_item(players, i), world_.memory.names.number("ShownY")), table_.y)) - table_.y;
        south = std::max(south, down + kBoots - kBelow);
        room = std::min(room, down - kCap + kAbove);
    }
    return std::min(south, (south + std::max(room, 0.0f)) / 2);
}

void Staging::play_pool() {
    constexpr float kIn = 42, kOut = 36, kCheers = 56, kTimes = 3.15f, kNearer = 3.3f, kBefore = 10, kFollows = 0.04f;
    Instance* const game = find(kPoolGame);
    // Of two in one picture somebody has to play there, and the other one to stand at it.
    bool plays = false, are_there = game != nullptr;
    world_.party.each_shown([&](int) {
        const bool has = game && has_place(*game);
        plays = plays || has;
        are_there = are_there && (has || is_at_table(*game));
    });
    plays = plays && are_there;
    goes_down_.go(plays, kIn, kOut);
    if (goes_down_.part <= 0) {
        cheers_ = {};
        leans_ = 0;
        return;
    }
    if (game) {
        const float left = game->x + static_cast<float>(PoolGame::kAcross), top = game->y + static_cast<float>(PoolGame::kDown);
        table_ = {left + static_cast<float>(PoolGame::kWide / 2), top + static_cast<float>(PoolGame::kLong / 2), static_cast<float>(PoolGame::kCloth)};
        cheers_.go(plays && read(game, "Winner", -1) >= 0, kCheers, kCheers / 2);  // He comes before the table.
        leans_ += (leans_at_table(*game) - leans_) * kFollows;
    }
    const float there = goes_down_.soft(), cheers = cheers_.soft();
    const Place at{table_.x, table_.y + mix(leans_, kBefore, cheers), table_.z};
    stage_.close = {at, mix(kTimes, kNearer, cheers), there};
    stage_.light = both(stage_.light, mix(kWhite, {0.46f, 0.42f, 0.43f}, there));
    stage_.lamps *= 1 - 0.62f * there;
    Spotlight spot;
    spot.at = at;
    spot.reach = mix(430, 84, there);
    spot.high = 0.92f;
    spot.edge = 0.75f;
    spot.outside = mix(kWhite, {0.38f, 0.32f, 0.33f}, there);
    spot.blur = 0.85f * there;
    spot.warm = 0.2f * there;
    stage_.show(spot);
    stage_.add(kTableLight, {table_.x, table_.y, 0}, 36, 120, kLamp * (1.8f * there), 0, Stage::kShadesOfThings);
}

void Staging::play_ice() {
    Instance* const game = find(kIceGame);
    bool plays = false, nearby = game != nullptr;
    world_.party.each_shown([&](int) {
        const Instance* const hero = find(kLink);
        const bool holds = game && has_place(*game);
        plays = plays || holds;
        nearby = nearby && (holds || (hero && std::abs(hero->x - game->x) < 64 && std::abs(hero->y - game->y + 14) < 52));
    });
    at_ice_.go(plays && nearby, 42, 36);
    if (at_ice_.part <= 0) return;
    if (game) ice_centre_ = {game->x, game->y - 14, 0};
    const float part = at_ice_.soft();
    stage_.close = {ice_centre_, 2, part, 40};
    Spotlight spot;
    spot.at = ice_centre_;
    spot.at.y -= 9;
    spot.reach = mix(420, 105, part);
    spot.high = 0.49f;
    spot.edge = 0.24f;
    spot.outside = mix(kWhite, {0.31f, 0.29f, 0.40f}, part);
    spot.blur = 0.85f * part;
    stage_.show(spot);
}

// Come close only when everybody in this picture is playing or standing beside the pads.
void Staging::play_dance() {
    Instance* const game = dance();
    bool plays = false, near = true;
    if (game) {
        pads_ = {game->x - 0.5f, game->y + 20, 0};
        world_.party.each_shown([&](int) {
            if (has_place(*game)) plays = true;
            else if (const Instance* link = find(kLink)) near = near && std::abs(link->x - pads_.x) < 52 && std::abs(link->y - pads_.y) < 33;
        });
    }
    dancing_.go(plays && near, 42, 36);
    if (dancing_.part <= 0) return;
    const float there = dancing_.soft();
    // Between the plates and the top of the sign. Low rounds down to the nearest whole scale.
    stage_.close = {{pads_.x, pads_.y - (lets_haze ? 20 : 24), 0}, lets_haze ? 1.8f : 2.0f, there};
    if (!lets_haze || !game) return;
    const Value* const players = game->find("Players");
    for (int i = 0; i < read_length(players); i++) {
        const auto member = [&](const char* name) { return read_member(read_item(players, i), world_.memory.names.number(name)); };
        const int pad = read_whole(member("Pad"), 2);
        if (pad >= 2) continue;
        const float x = static_cast<float>(read_number(member("ShownX"), pads_.x)), y = static_cast<float>(read_number(member("ShownY"), pads_.y));
        const int colour = read_whole(read_item(game->find("Colours"), pad), 0xFFFFFF);
        const auto channel = [&](int shift) { return static_cast<float>(colour >> shift & 255) / 255; };
        const Colour lamp{channel(0), channel(8), channel(16)};
        stage_.add(kTableLight + pad, {x, y - 3, 0}, 16, 29, lamp * (0.95f * there), 0, Stage::kShadesOfThings);
    }
}

}  // namespace beyond
