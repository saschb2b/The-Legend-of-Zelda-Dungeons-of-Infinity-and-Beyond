// The pool table of the pub (NovaPool.gml). When somebody takes a cue the picture goes down to it: the table lies in its middle, a lamp of its own comes up over it, and the pub around it gets
// dark and soft. Whoever has won is worth a look, too. When he puts his cue away all of that goes back.
#include <algorithm>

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

bool Staging::has_cue(Instance& game) const {
    const Instance* const link = find(kLink);
    const Value* const players = game.find("Players");
    for (int i = 0; link && i < read_length(players); i++) {
        if (read_whole(read_member(read_item(players, i), world_.memory.names.number("Hero")), 0) == link->id) return true;
    }
    return false;
}

void Staging::play_pool() {
    constexpr float kIn = 42, kOut = 36, kCheers = 56, kTimes = 3.15f, kLess = 2.7f;
    Instance* const game = find(kPoolGame);
    // Of two in one picture both have to play there.
    bool plays = game != nullptr;
    world_.party.each_shown([&](int) { plays = plays && has_cue(*game); });
    goes_down_.go(plays, kIn, kOut);
    if (goes_down_.part <= 0) {
        cheers_ = {};
        return;
    }
    if (game) {
        const float left = game->x + static_cast<float>(PoolGame::kAcross), top = game->y + static_cast<float>(PoolGame::kDown);
        table_ = {left + static_cast<float>(PoolGame::kWide / 2), top + static_cast<float>(PoolGame::kLong / 2), static_cast<float>(PoolGame::kCloth)};
        const bool has_winner = read(game, "Winner", -1) >= 0;
        cheers_.go(plays && has_winner, kCheers, kCheers / 2);
        const Value *const xs = game->find("BallX"), *const ys = game->find("BallY");
        constexpr int kGold = 1;  // He holds it up.
        if (has_winner) winner_ = {left + static_cast<float>(read_number(read_item(xs, kGold), 0)), top + static_cast<float>(read_number(read_item(ys, kGold), 0)), table_.z};
    }
    const float there = goes_down_.soft(), cheers = 0.42f * cheers_.soft();
    const Place at{mix(table_.x, winner_.x, cheers), mix(table_.y, winner_.y - 8, cheers), table_.z};
    stage_.close = {at, mix(kTimes, kLess, cheers_.soft()), there};
    stage_.light = both(stage_.light, mix(kWhite, {0.46f, 0.42f, 0.43f}, there));
    stage_.lamps *= 1 - 0.62f * there;
    Spotlight spot;
    spot.at = at;
    spot.reach = mix(430, mix(84, 96, cheers_.soft()), there);
    spot.high = 0.92f;
    spot.edge = 0.75f;
    spot.outside = mix(kWhite, {0.38f, 0.32f, 0.33f}, there);
    spot.blur = 0.85f * there;
    spot.warm = 0.2f * there;
    stage_.show(spot);
    stage_.add(kTableLight, {table_.x, table_.y, 0}, 36, 120, kLamp * (1.8f * there), 0, Stage::kShadesOfThings);
}

}  // namespace beyond
