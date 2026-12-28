#include "view/season_meadow.h"

#include <algorithm>
#include <cmath>

#include "view/own_chance.h"
#include "view/season_leaves.h"

namespace beyond {

namespace {

constexpr double kTurn = 6.28318530717959;

// Flowers of one kind stand together, no two of them as high.
struct Kind {
    int bloom;              // MeadowCard::Bloom
    double hue;             // of those that also grow elsewhere (Planter::add_flower)
    double least, most;     // how high they get
    double wide;
};
constexpr Kind kOfSpring[] = {{MeadowCard::kPrimrose, 0, 2.2, 3.6, 1.7}, {MeadowCard::kEveryDay, 0.3, 2.4, 4.2, 1.5}, {MeadowCard::kPrimrose, 0, 1.8, 3.0, 1.5}, {MeadowCard::kEveryDay, 0.95, 2.6, 4.4, 1.3},
                              {MeadowCard::kEveryDay, 0.7, 2.2, 3.8, 1.4}};
constexpr Kind kOfSummer[] = {{MeadowCard::kPoppy, 0, 6.0, 9.4, 1.80}, {MeadowCard::kCornflower, 0, 5.4, 8.8, 1.45}, {MeadowCard::kPoppy, 0, 5.0, 8.0, 1.60}};

// `part` is how high they get there, beside others of their kind.
void add_group(Planter& planter, const Kind& kind, double x, double y, int count, double far, double part = 1) {
    const Own own(x, y);
    for (int i = 0; i < count; i++) {
        const double turn = 2.4 * i + kTurn * own(300), away = far * std::sqrt(i / std::max(count - 1.0, 1.0));
        const double there_x = x + std::cos(turn) * away, there_y = y + std::sin(turn) * away * 0.7, high = part * own.between(301 + i, kind.least, kind.most), wide = kind.wide * own.between(310 + i, 0.82, 1.12);
        if (kind.bloom == MeadowCard::kEveryDay) planter.add_flower(there_x, there_y, high, kind.hue, wide);
        else planter.add_bloom(there_x, there_y, high, static_cast<MeadowCard::Bloom>(kind.bloom), wide);
    }
}

void add_mushrooms(Planter& planter, double x, double y) {
    const Own own(x, y);
    const int count = 2 + static_cast<int>(4 * own(320));
    for (int i = 0; i < count; i++) {
        const double turn = 2.4 * i + kTurn * own(321), away = 1.9 * std::sqrt(static_cast<double>(i)), wide = own.between(322 + i, 0.8, 1.35) * (i ? 1 : 1.35);
        planter.add_mushroom(x + std::cos(turn) * away, y + std::sin(turn) * away * 0.7, wide, wide * own.between(330 + i, 1.6, 2.3), MeadowCard::kBrown);
    }
}

// From 0 to 1, and softly from place to place: where the wind has left more of them on the turf, and where hardly any
double drift_at(double x, double y) {
    constexpr double kWide = 44, kDeep = 30;  // pixels
    const auto softly = [](double part) { return part * part * (3 - 2 * part); };
    const double across = std::floor(x / kWide), down = std::floor(y / kDeep), right = softly(x / kWide - across), below = softly(y / kDeep - down);
    const auto at = [&](int column, int row) { return chance(static_cast<int>(across) + column, static_cast<int>(down) + row, 281); };
    const double upper = at(0, 0) * (1 - right) + at(1, 0) * right, lower = at(0, 1) * (1 - right) + at(1, 1) * right;
    return softly(std::clamp((upper * (1 - below) + lower * below - 0.34) / 0.38, 0.0, 1.0));
}

}  // namespace

Flora::Wayside wayside_in(const Season& season, Flora::Wayside wayside) {
    if (season.kind == Season::kNone || wayside.much <= 0) return wayside;
    if (season.kind == Season::kSummer) {
        wayside.much *= 1.35, wayside.straw *= 0.4, wayside.green *= 2.2;
        return wayside;
    }
    // The ground shows what has fallen.
    wayside.leaves = false;
    if (season.kind == Season::kSpring) wayside.much *= 1.2, wayside.straw *= 0.25, wayside.green *= 2;
    else wayside.straw *= 1.3, wayside.green *= 0.4;
    return wayside;
}

void turn_with(const Season& season, MeadowCard& card, bool on_cliff) {
    constexpr double kOnTurf = 0.55;
    if (on_cliff) card.light = std::min(card.light, kOnTurf);
    const double own = Own(card.x, card.y)(196);
    if (season.is(Season::kAutumn) && card.kind == MeadowCard::kBlades) {
        if (own < 0.25 + 0.50 * turned_by(season)) card.kind = MeadowCard::kStraw;
        else card.hue = 1;
    }
    if (!season.is(Season::kSpring)) return;
    if (card.kind == MeadowCard::kStraw && own < 0.75) card.kind = MeadowCard::kBlades;
    if (card.kind == MeadowCard::kBlades) card.hue = std::min(card.hue + 0.30, 1.0), card.light = std::min(card.light * 1.25, 1.0);
}

bool grow_in(const Season& season, Planter& planter, double x, double y, bool soft, bool sheltered) {
    const Own own(x, y);
    const double which = own(340);
    switch (season.kind) {
        case Season::kSpring:
            if (which > (soft ? 0.62 : 0.34)) return false;
            planter.add_tuft(x + 0.6, y - 0.8, own.between(341, 1.4, 2.2), 4, own.between(342, 2.2, 3.4));
            add_group(planter, kOfSpring[static_cast<size_t>(own(343) * 4.99)], x, y, 2 + static_cast<int>(3.4 * own(344)), 2.2);
            return true;
        case Season::kSummer: {
            // High along hedges, fences and walls, and low where somebody walks
            if (which > (sheltered ? 0.72 : 0.22)) return false;
            const double part = (sheltered ? 1 : 0.55) * (soft ? 1 : 0.75), high = part * own.between(341, 7.6, 11.5);
            planter.add_tuft(x - 1.4, y - 0.9, own.between(342, 2.8, 4.2), 6 + static_cast<int>(5 * own(345)), high);
            if (sheltered) planter.add_tuft(x + 2.6, y - 0.4, own.between(349, 2.2, 3.4), 5 + static_cast<int>(4 * own(360)), high * own.between(361, 0.6, 0.9));
            if (own(346) < 0.62) add_group(planter, kOfSummer[static_cast<size_t>(own(343) * 2.99)], x + 0.4, y + 0.3, 1 + static_cast<int>(2.6 * own(344)), 2.6, part);
            if (own(347) < 0.20) add_group(planter, kOfSummer[1], x - 1.2, y + 0.5, 1 + static_cast<int>(2 * own(348)), 2.0, part);
            return true;
        }
        case Season::kAutumn:
            if (!soft || which > (sheltered ? 0.26 : 0.16)) return false;
            add_mushrooms(planter, x, y);
            return true;
        default: return false;
    }
}

void grow_on_turf(const Season& season, Planter& planter, double x, double y) {
    const Own own(x, y);
    const double which = own(350), there_x = x + (own(351) - 0.5) * 7, there_y = y + (own(352) - 0.5) * 7;
    if (season.is(Season::kAutumn)) {
        // Brown and golden ones
        const double much = turned_by(season) * (0.10 + 1.60 * drift_at(x, y));
        if (which < 0.55 * much) planter.add_leaf(there_x, there_y, 0.7 * own(353));
        if (which < 0.30 * much) planter.add_leaf(there_x + own.between(354, -3, 3), there_y + own.between(355, 1, 3), 0.7 * own(356));
        if (own(362) < 0.22 * (much - 0.5)) planter.add_leaf(there_x + own.between(363, -4, 4), there_y - own.between(364, 1, 3), 0.7 * own(365));
    } else if (season.is(Season::kSpring) && which < 0.035) {
        add_group(planter, kOfSpring[static_cast<size_t>(own(357) * 4.99)], there_x, there_y, 3 + static_cast<int>(3 * own(358)), 3);
    } else if (season.is(Season::kSummer) && which < 0.030) {
        planter.add_tuft(there_x, there_y - 0.5, 3.2, 6, own.between(359, 5, 7.5));
        add_group(planter, kOfSummer[static_cast<size_t>(own(357) * 2.99)], there_x, there_y, 1 + static_cast<int>(3 * own(358)), 2.8);
    }
}

}  // namespace beyond
