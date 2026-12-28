#include "view/rocking.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr double kLong[] = {12, 10, 8};           // steps of its swings. The sum is kLasts.
constexpr double kFar[] = {1, 0.56, 0.28};        // and how far each of them goes

double long_of(double x, double y) { return std::hypot(x, y); }

}  // namespace

// A body on the edge of its foot falls back as a stone falls that somebody has thrown up.
double Rocking::swing(double step, int swings) {
    for (int i = 0; i < std::min(swings, kSwings); i++) {
        if (step < 0) return 0;
        if (step < kLong[i]) return (i % 2 ? -4 : 4) * kFar[i] * (step / kLong[i]) * (1 - step / kLong[i]);
        step -= kLong[i];
    }
    return 0;
}

void Rocking::push(Pot& pot, const Vector& way, double much, int swings, double waits) {
    constexpr double kLeast = 0.45;
    if (!pot.stands || pot.since < kEvery) return;
    const double far = long_of(way.x, way.y);
    pot.way = far > 0 ? Vector{way.x / far, way.y / far, 0} : Vector{0, 1, 0};
    pot.much = std::clamp(much, kLeast, 1.0);
    pot.swings = swings;
    pot.since = -waits;
}

// He is a box, and so is the tile of a pot, for he cannot walk into that.
void Rocking::touch(const std::vector<Feet>& feet, int passed) {
    constexpr double kNear = 17.5, kHisMiddle = -6;                      // from the middle of one box to that of the other when they nearly touch, and where his is
    constexpr double kWalks = 0.3, kJumps = 12, kRuns = 2.4;             // pixels in a step
    constexpr int kStill = 30;                                           // Who has stood beside it so long and goes on brushes it again.
    heroes_.resize(std::max(feet.size(), heroes_.size()));
    for (size_t i = 0; i < feet.size() && i < 32; i++) {
        const Feet& now = feet[i];
        Hero& hero = heroes_[i];
        const Vector went{now.x - hero.x, now.y - hero.y, 0};
        const double far = long_of(went.x, went.y);
        const bool jumped = far > kJumps * std::max(passed, 1) || now.low != hero.low, goes = !jumped && far > kWalks * passed;
        const bool was_still = hero.still > kStill;
        hero = {now.x, now.y, goes ? 0 : hero.still + passed, now.low};
        const uint32_t bit = uint32_t{1} << i;
        for (Pot& pot : pots_) {
            const Vector to{pot.middle.x - now.x, pot.middle.y - now.y - kHisMiddle, 0};
            const bool is_at = pot.low == now.low && std::fabs(to.x) < kNear && std::fabs(to.y) < kNear, was_at = pot.touches & bit;
            pot.touches = is_at ? pot.touches | bit : pot.touches & ~bit;
            if (!is_at || !goes || (was_at && !was_still) || dot(went, to) < -0.2 * far * length(to)) continue;
            push(pot, unit(to) + unit(went) * 0.6, 0.6 + 0.4 * std::min(far / (kRuns * std::max(passed, 1)), 1.0), kSwings);
        }
    }
}

void Rocking::step(std::vector<Stand>& stands, const std::vector<Feet>& feet, const std::vector<Happening>& happenings, const std::vector<Fall>& falls, int passed) {
    constexpr int kJustCome = 40;                    // steps
    constexpr double kFast = 12;                     // So far a blow goes through the floor in a step.
    constexpr double kBeside = 17.5, kNods = 0.45;   // pixels to the pot on the next tile, and so far it tips when that is lifted
    constexpr double kBlade = 15, kBlast = 80;       // so far a blade is felt, and a bomb
    const int room = feet.empty() ? -1 : feet[0].room;
    quiet_ += passed;
    here_ = room == room_ ? std::min(here_ + passed, kJustCome) : 0;
    room_ = room;
    for (Pot& pot : pots_) pot.seen = false, pot.since = std::min(pot.since + passed, static_cast<double>(kEvery));
    std::vector<Vector> lifted;
    for (const Stand& stand : stands) {
        if (!stand.pot) continue;
        auto known = std::find_if(pots_.begin(), pots_.end(), [&](const Pot& pot) { return pot.instance == stand.instance; });
        if (known == pots_.end()) pots_.emplace_back().instance = stand.instance, known = pots_.end() - 1;
        const bool stands_there = !stand.borne && stand.turn.is_none() && stand.touch.air <= 0;
        if (known->stands && stand.borne) lifted.push_back(known->middle);
        known->seen = true, known->stands = stands_there, known->low = stand.low;
        constexpr double kHalf = 8;  // of a tile
        known->middle = {static_cast<double>(stand.left) + kHalf, static_cast<double>(stand.top) + kHalf, 0};
    }
    pots_.erase(std::remove_if(pots_.begin(), pots_.end(), [](const Pot& pot) { return !pot.seen; }), pots_.end());
    touch(feet, passed);
    if (here_ < kJustCome) {
        for (Pot& pot : pots_) pot.since = kEvery;
        heard_ = {};
        return;
    }
    const auto shake = [&](double x, double y, bool low, double reach) {
        for (Pot& pot : pots_) {
            const Vector from{pot.middle.x - x, pot.middle.y - y, 0};
            const double far = length(from);
            if (pot.low == low && far < reach) push(pot, from, 1 - 0.6 * far / reach, kSwings, far / kFast);
        }
    };
    for (const Fall& fall : falls) shake(fall.x, fall.y, fall.low, fall.reach);
    for (const Happening& one : happenings) {
        const double x = static_cast<double>(one.x), y = static_cast<double>(one.y);
        if (one.kind == Happening::kBlast) shake(x, y, one.low, kBlast);
        if (one.kind != Happening::kStroke) continue;
        for (Pot& pot : pots_) {
            const Vector from{pot.middle.x - x, pot.middle.y - y, 0}, goes{static_cast<double>(one.across), static_cast<double>(one.down), 0};
            if (pot.low == one.low && length(from) < kBlade) push(pot, unit(from) + unit(goes), 0.8, kSwings);
        }
    }
    for (const Vector& place : lifted) {
        for (Pot& pot : pots_) {
            const Vector to = place - pot.middle;
            if (length(to) < kBeside) push(pot, to, kNods, 1);
        }
    }
    // Then each of them is as it is now.
    for (Pot& pot : pots_) {
        double end = 0;
        for (int i = 0; i < pot.swings; i++) {
            end += kLong[i];
            const double hard = pot.much * kFar[i];
            if (pot.since >= end && pot.since - passed < end && hard > heard_.hard) heard_ = {hard, 0.94 + 0.12 * chance(pot.instance, 0, 4400)};
        }
    }
    for (Stand& stand : stands) {
        if (!stand.pot || !stand.turn.is_none()) continue;
        const auto pot = std::find_if(pots_.begin(), pots_.end(), [&](const Pot& one) { return one.instance == stand.instance; });
        const double tips = pot == pots_.end() || !pot->stands ? 0 : kMost * pot->much * swing(pot->since, pot->swings);
        if (tips == 0) continue;
        stand.turn = turn_around({-pot->way.y, pot->way.x, 0}, tips);
        stand.rocks = true;
    }
}

Rocking::Knock Rocking::heard() {
    constexpr int kApart = 5;  // steps. So no more than two of them sound at the same time.
    const Knock knock = std::exchange(heard_, {});
    if (knock.hard <= 0 || quiet_ < kApart) return {};
    quiet_ = 0;
    return knock;
}

}  // namespace beyond
