#include "view/pool_game.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "data/game.h"
#include "script/instance.h"
#include "view/read.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
enum State : int { kRacks, kPlaces, kAims, kStrikes, kRolls, kWon, kEnds };  // the first of those in NovaPool.gml
constexpr double kTaken = 1.0 / 24, kPutBack = 1.0 / 30;  // in a step: so fast what lies on the table goes into play, and back
constexpr int kNobody = -1, kGold = 1;        // NovaPoolGold

double mix(double a, double b, double part) { return a + (b - a) * part; }
double number_of(Instance& of, std::string_view name, double otherwise = 0) { return read_number(of.find(name), otherwise); }
// The colours of the first two places change with each other at the end of the year (NovaPartyLook_Colour).
int looks_of(int place, bool is_xmas) { return 2 + (is_xmas && place < 2 ? 1 - place : place); }

}  // namespace

PoolGame::PoolGame(const Game& game) : pool_(find_object(game, "oNovaPool")), table_object_(find_object(game, "oPoolTable")) {}

// The field with its stones looks at the eye, a little to one side.
Turn PoolGame::first_turn(int ball) {
    constexpr double kTilt = 0.593;  // of that eye, from right above
    const double aside = kPi * 0.76 * ball;
    return turned(turn_around({std::cos(aside), std::sin(aside), 0}, ball % 3 ? 0.34 : 0.12), turn_around({-1, 0, 0}, kTilt));
}

PoolGame::Moment PoolGame::read(Instance& pool, double xmas) const {
    constexpr double kOverWood = 0.72, kRises = 10, kKnock = 18, kMeets = 8, kTakes = 10;  // NovaPoolRises, NovaPoolKnock, and when a cue meets the floor again
    Moment moment;
    const bool is_xmas = xmas > 0.5;
    const int state = static_cast<int>(number_of(pool, "State")), turn = static_cast<int>(number_of(pool, "Turn")), winner = static_cast<int>(number_of(pool, "Winner", kNobody));
    const Value* const players = pool.find("Players");
    Memory& memory = pool.memory;
    const auto of_player = [&](const Value* one, std::string_view name) { return read_number(read_member(one, memory.names.number(name)), 0); };
    int whose = kNobody;
    for (int i = 0; i < read_length(players); i++) {
        const Value* const one = read_item(players, i);
        Player& player = moment.players.emplace_back();
        player.hero = static_cast<int>(of_player(one, "Hero"));
        player.place = static_cast<int>(of_player(one, "Place"));
        player.looks = looks_of(player.place, is_xmas);
        player.aims = of_player(one, "Cue");
        player.there = std::clamp(of_player(one, "Since") / kTakes, 0.0, 1.0);
        const double knock = of_player(one, "Knock");
        if (knock > kMeets) player.lifts = std::sin(kPi * (kKnock - knock) / (kKnock - kMeets));
        if (i == turn) whose = player.place, moment.looks = player.looks;
        if (player.place == winner) moment.winner = player.hero;
    }
    moment.is_over = state == kEnds;
    moment.cheers = number_of(pool, "Cheers");
    // Whoever goes while others play on puts his away.
    const Value* const leaving = pool.find("Leaving");
    for (int i = 0; !moment.is_over && i < read_length(leaving); i++) {
        const Value* const one = read_item(leaving, i);
        Player player;
        player.hero = static_cast<int>(of_player(one, "Hero"));
        player.place = static_cast<int>(of_player(one, "Place"));
        player.looks = looks_of(player.place, is_xmas);
        player.there = std::clamp(1 - of_player(one, "Leaves") / kTakes, 0.0, 1.0);
        if (player.there > 0) moment.players.push_back(player);
    }
    const Value *const xs = pool.find("BallX"), *const ys = pool.find("BallY"), *const ups = pool.find("BallUp"), *const owners = pool.find("BallOf"), *const are = pool.find("BallIs"),
                *const times = pool.find("BallTime");
    const int count = read_length(xs);
    bool has_left = false;  // whether some of his own are still there
    for (int i = kGold + 1; i < count; i++) has_left = has_left || (read_number(read_item(owners, i), kNobody) == whose && static_cast<int>(read_number(read_item(are, i), kGone)) < static_cast<int>(kFalls));
    for (int i = 0; i < count; i++) {
        Ball& ball = moment.balls.emplace_back();
        const double up = read_number(read_item(ups, i), 0);
        const int owns = static_cast<int>(read_number(read_item(owners, i), kNobody)), owner = owns < kNobody ? -2 - owns : owns;  // NovaPool_Sweep
        ball.is = up > 100 ? kGone : static_cast<Is>(static_cast<int>(read_number(read_item(are, i), kGone)));
        ball.looks = i <= kGold ? i : looks_of(std::max(owner, 0), is_xmas);
        ball.at = {read_number(read_item(xs, i), 0), read_number(read_item(ys, i), 0), kHalf + up};
        ball.is_wanted = ball.is == kRests && i > 0 && (has_left ? owner == whose : i == kGold);
        if (ball.is == kOnRail) ball.at.z = kRail - kCloth + kOverWood, ball.size = std::clamp(read_number(read_item(times, i), kRises) / kRises, 0.0, 1.0);
        ball.turn = first_turn(i);
    }
    moment.ball_x = number_of(pool, "CueX"), moment.ball_y = number_of(pool, "CueY");
    moment.way_x = number_of(pool, "AimX"), moment.way_y = number_of(pool, "AimY", -1);
    moment.tip = number_of(pool, "Tip", 2);
    moment.line_x = number_of(pool, "LineX"), moment.line_y = number_of(pool, "LineY");
    const bool is_first = static_cast<int>(number_of(pool, "Rounds")) == 1;
    const double time = number_of(pool, "Time");
    moment.lies = moment.is_over ? std::clamp(time * kPutBack, 0.0, 1.0) : state == kRacks && is_first ? std::clamp(1 - time * kTaken, 0.0, 1.0) : 0;
    const double comes = is_first ? 14 : 0;                                                  // NovaPool_RackComes
    if (state == kRacks) moment.rack = std::clamp(time / std::max(6.0 + 4 * count + 34 + comes, 1.0), 0.0, 1.0);  // NovaPool_RackTime
    moment.marks = state == kAims ? 1 : 0;
    if (read_length(players) == 1) moment.strokes = number_of(pool, "Struck"), moment.best = number_of(pool, "Best");
    return moment;
}

// One stroke of chalk after the other. What is wiped away goes faster.
double written(double now, double all, int steps) {
    constexpr double kWrites = 1.0 / 9, kWipes = 1.0 / 3;
    return all > now ? std::min(now + steps * kWrites, all) : std::max(now - steps * kWipes, all);
}

// A ball that has gone further than any stroke drives it has been put there.
void PoolGame::roll(const Moment& from, Moment& to) {
    constexpr double kMost = 4;  // pixels, for the two steps that a slow picture may take
    for (size_t i = 0; i < to.balls.size() && i < from.balls.size(); i++) {
        const Ball& old = from.balls[i];
        Ball& ball = to.balls[i];
        const double dx = ball.at.x - old.at.x, dy = ball.at.y - old.at.y, far = std::hypot(dx, dy);
        const bool rolls = (ball.is == kRests || ball.is == kFalls || ball.is == kCarried) && old.is == ball.is;
        if (old.is == kGone || old.looks != ball.looks || ball.is == kOnRail || far > kMost) continue;
        ball.turn = rolls && far > 0 ? turned(old.turn, turn_around({-dy / far, dx / far, 0}, far / kHalf)) : old.turn;
    }
}

void PoolGame::follow(World& world, int steps, std::vector<Stand>& stands) {
    constexpr double kComes = 1.0 / 14, kGoes = 1.0 / 7;
    Instance* const pool = pool_ < 0 ? nullptr : world.first(pool_);
    table_ = 0;
    if (!pool) {
        is_there_ = false;
        now_ = before_ = shown_ = {};
        marks_ = strokes_ = best_ = 0;
        return;
    }
    Moment next = read(*pool, read_number(world.scripts.globals().find("Xmas"), 0));
    marks_ = std::clamp(marks_ + steps * (next.marks > 0 ? kComes : -kGoes), 0.0, 1.0);
    next.marks = marks_;
    lies_ = is_there_ ? std::clamp(lies_ + steps * (next.is_over ? kPutBack : -kTaken), 0.0, 1.0) : next.lies;
    next.lies = lies_;
    if (!is_there_) best_ = next.best;  // It has been there since then.
    next.strokes = strokes_ = written(strokes_, next.strokes, steps);
    next.best = best_ = written(best_, next.best, steps);
    if (is_there_) roll(now_, next);
    if (!is_there_) before_ = next;
    else if (steps > 0) before_ = now_;
    now_ = shown_ = next;
    is_there_ = true;
    corner_ = {pool->x + kAcross, pool->y + kDown, kCloth};
    for (Stand& stand : stands) {
        if (stand.object != table_object_ || !stand.form) continue;
        played_ = *stand.form;
        played_.shape = ThingShape::kPoolTablePlayed;
        stand.form = &played_;
        table_ = stand.instance;
    }
}

void PoolGame::look_back(float early) {
    shown_ = now_;
    if (!is_there_ || early <= 0) return;
    constexpr double kFar = 4;  // Something that has been put elsewhere does not fly there.
    const double part = static_cast<double>(early);
    for (size_t i = 0; i < shown_.balls.size() && i < before_.balls.size(); i++) {
        const Ball& old = before_.balls[i];
        Ball& ball = shown_.balls[i];
        if (old.is == kGone || ball.is == kGone || length(old.at - ball.at) > kFar) continue;
        ball.at = ball.at + (old.at - ball.at) * part;
        ball.turn = mix(ball.turn, old.turn, part);
        ball.size = mix(ball.size, old.size, part);
    }
    for (size_t i = 0; i < shown_.players.size() && i < before_.players.size(); i++) {
        if (before_.players[i].hero != shown_.players[i].hero) continue;
        shown_.players[i].aims = mix(shown_.players[i].aims, before_.players[i].aims, part);
        shown_.players[i].lifts = mix(shown_.players[i].lifts, before_.players[i].lifts, part);
    }
    shown_.lies = mix(shown_.lies, before_.lies, part);
    if (std::hypot(before_.ball_x - now_.ball_x, before_.ball_y - now_.ball_y) > kFar) return;
    shown_.ball_x = mix(now_.ball_x, before_.ball_x, part), shown_.ball_y = mix(now_.ball_y, before_.ball_y, part);
    shown_.tip = mix(now_.tip, before_.tip, part);
    const double x = mix(now_.way_x, before_.way_x, part), y = mix(now_.way_y, before_.way_y, part), size = std::hypot(x, y);
    if (size > 0.5) shown_.way_x = x / size, shown_.way_y = y / size;
}

PoolGame::Line PoolGame::cue(const Moment& moment) {
    constexpr double kOver = 1.25, kLeast = 0.06, kMost = 0.13;  // So much higher than the ball's middle is the wood, with half of a cue. Nobody sees that a flat one would touch it
    // How far it is back to the cushion
    const double x = -moment.way_x, y = -moment.way_y;
    const auto until = [](double from, double way, double end) { return way > 0.001 ? (end - from) / way : way < -0.001 ? -from / way : 1000.0; };
    const double far = std::max(std::min(until(moment.ball_x, x, kWide), until(moment.ball_y, y, kLong)), 0.5);
    const double rises = std::clamp(kOver / far, kLeast, kMost), along = kCue / std::sqrt(1 + rises * rises);
    const Vector tip{moment.ball_x + x * moment.tip, moment.ball_y + y * moment.tip, kHalf + 0.12 + rises * moment.tip * 0.5};
    return {tip, tip + Vector{x, y, rises} * along};
}

}  // namespace beyond
