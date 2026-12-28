#include "view/planter.h"

#include <algorithm>
#include <cmath>

#include "view/own_chance.h"
#include "view/season_meadow.h"

namespace beyond {

Planter::Planter(double top, double height, bool snows, const Season& season)
    : broad_(11), top_(top), rows_(static_cast<int>(std::ceil(height / Meadow::kRow)) + 8), snows_(snows), season_(season) {}

void Planter::go_to(Meadow::Layer layer, double z, bool mirrored) {
    layer_ = layer;
    z_ = z;
    mirrored_ = mirrored;
}

// The shader of floors colours the ground in the same broad patches.
double Planter::hue_at(double x, double y) const {
    constexpr double kWide = 300;
    const auto part = [](double at) { return (at / kWide - std::floor(at / kWide)) * 256; };
    return std::clamp(broad_.at(part(x), part(y)) + hue_ - 0.5, 0.0, 1.0);
}

// Flowers, clover, moss and leaves sleep below it, and so does every other tuft. What somebody has cut lies on it.
bool Planter::looks_out(const MeadowCard& card) {
    constexpr double kLargeStone = 1.9 * MeadowCard::kAroundPebble;
    const double own = Own(card.x, card.y)(195);
    switch (card.kind) {
        case MeadowCard::kBlades: return own < 0.40;
        case MeadowCard::kStraw: return own < 0.75;
        case MeadowCard::kLying: return card.count == MeadowCard::kGreenLeaf || card.count == MeadowCard::kPetal || (card.count == MeadowCard::kPebble && card.wide > kLargeStone);
        case MeadowCard::kStump: return true;
        default: return false;
    }
}

void Planter::add(MeadowCard card) {
    if (snows_ && !looks_out(card)) return;
    if (snows_ && card.kind == MeadowCard::kBlades && card.number < 0.7) card.kind = MeadowCard::kStraw;
    if (season_.kind != Season::kNone) turn_with(season_, card, layer_ == Meadow::kOnWalls);
    // What lies flat begins at its northern edge, so all that stands on it comes later.
    const double north = card.kind == MeadowCard::kLying && card.count >= MeadowCard::kRosette ? card.high / 2 : 0;
    const int row = static_cast<int>(std::ceil((card.y - north - top_) / Meadow::kRow));
    card.z = z_ + (land_ && layer_ == Meadow::kOnUpper ? static_cast<double>(land_->at(card.x - left_, card.y - top_).high) : 0);
    card.mirrored = mirrored_;
    cards_.push_back({layer_ * rows_ + std::clamp(row, 0, rows_ - 1), card});
}

void Planter::add_blades(double x, double y, double high, double light) {
    const Own own(x, y);
    MeadowCard card;
    card.x = x;
    card.y = y;
    card.count = 5 + static_cast<int>(own(160) * 2);
    card.wide = own.between(161, 3.4, 4.2);
    card.high = high;
    card.lean = (own(162) - 0.5) * high * 0.7;
    card.number = own(163);
    card.hue = hue_at(x, y) + (own(164) - 0.5) * 0.25;
    card.light = light;
    add(card);
}

void Planter::add_blade(double x, double y, double high, double lean, double wide, Grass grass, double light) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = grass == kStraw ? MeadowCard::kStraw : MeadowCard::kBlades;
    card.x = x;
    card.y = y;
    card.wide = wide;
    card.high = high;
    card.lean = lean;
    card.number = own(130);
    card.hue = hue_at(x, y) + (own(131) - 0.3) * 0.5;
    card.light = light;
    add(card);
}

// Blades that come from one place, the longest in its middle: some behind and some before.
void Planter::add_tuft(double x, double y, double wide, int count, double high, Grass grass) {
    for (int i = 0; i < 2; i++) {
        const Own own(x + i, y);
        MeadowCard card;
        card.kind = grass == kStraw ? MeadowCard::kStraw : MeadowCard::kBlades;
        card.x = x + (own(140) - 0.5);
        card.y = y - 1 + i * 1.8;
        card.wide = wide * (1 - 0.15 * i);
        card.high = high * (1 - 0.28 * i);
        card.lean = (own(141) - 0.5) * 3;
        card.count = count - i;
        card.number = own(142);
        card.hue = hue_at(x, y) + 0.15 + 0.2 * own(143);
        add(card);
    }
}

// A card with all of them would be one solid leaf at that size.
void Planter::add_sprout(double x, double y, int count, double high, Grass grass) {
    const Own own(x, y);
    for (int i = 0; i < count; i++) {
        const double side = count > 1 ? 2.0 * i / (count - 1) - 1 : 0, much = own(170 + i), long_as = high * (0.5 + 0.5 * much) * (1 - 0.3 * side * side);
        add_blade(x + 0.45 * side + 0.35 * (much - 0.5), y + 0.7 * (own(180 + i) - 0.5), long_as, long_as * (0.55 * side + 0.5 * (own(190 + i) - 0.5)), own.between(200 + i, 0.17, 0.27), grass);
    }
}

void Planter::add_flower(double x, double y, double high, double kind, double wide) {
    add_blade(x, y, high, 0, wide / 6);
    MeadowCard card;
    card.kind = MeadowCard::kPetals;
    card.x = x;
    card.y = y + 0.1;
    card.wide = wide;
    card.high = high;
    // The same stem moves in the same way.
    card.number = Own(x, y)(130);
    card.hue = kind;
    add(card);
}

void Planter::add_bloom(double x, double y, double high, MeadowCard::Bloom bloom, double wide) {
    add_blade(x, y, high, 0, 0.42);
    MeadowCard card;
    card.kind = MeadowCard::kPetals;
    card.count = bloom;
    card.x = x;
    card.y = y + 0.1;
    card.wide = wide;
    card.high = high;
    card.number = Own(x, y)(130);  // as that of its stem
    add(card);
}

void Planter::add_clover(double x, double y) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kClover;
    card.x = x;
    card.y = y;
    card.wide = own.between(150, 1.3, 1.9);
    card.high = own.between(151, 1.6, 2.8);
    card.number = own(152);
    // A few of them bloom.
    card.hue = own(153);
    add(card);
}

void Planter::add_fern(double x, double y, double size) {
    constexpr int kFronds = 6;
    for (int i = 0; i < kFronds; i++) {
        const Own own(x + i, y);
        // Those behind first
        const double part = (i % 2 ? kFronds - 1 - i / 2 : i / 2) / (kFronds - 1.0) * 2 - 1;
        MeadowCard card;
        card.kind = MeadowCard::kFrond;
        card.x = x + part * 0.8;
        card.y = y + i * 0.45;
        card.wide = size * 0.24;
        card.high = size * own.between(160, 0.85, 1.1);
        card.lean = std::clamp(part * size * 0.85, -MeadowCard::kFarthest, MeadowCard::kFarthest);
        card.number = own(161);
        card.hue = hue_at(x, y) * 0.6;
        card.light = 0.8;
        add(card);
    }
}

void Planter::add_mushroom(double x, double y) {
    const Own own(x, y);
    const double wide = own.between(170, 1.3, 2.1);
    add_mushroom(x, y, wide, wide * own.between(171, 1.7, 2.2), MeadowCard::kBrown);
}

void Planter::add_mushroom(double x, double y, double wide, double high, MeadowCard::Cap cap, double light) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kMushroom;
    card.count = cap;
    card.light = light;
    card.x = x;
    card.y = y;
    card.wide = wide;
    card.high = high;
    card.number = own(172);
    card.hue = own(173);
    add(card);
}

void Planter::add_fallen(double x, double y, bool only_leaves) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.x = x;
    card.y = y;
    card.count = own(180) < 0.25 && !only_leaves ? MeadowCard::kTwig : MeadowCard::kLeaf;
    card.wide = own.between(181, 0.9, 1.4) * card.count;
    card.high = card.wide * (card.count == MeadowCard::kTwig ? 3 : 2.6);
    card.number = own(182);
    card.hue = own(183);
    add(card);
}

void Planter::add_leaf(double x, double y, double hue) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.x = x;
    card.y = y;
    card.count = MeadowCard::kLeaf;
    card.wide = own.between(181, 0.9, 1.4);
    card.high = card.wide * 2.6;
    card.number = own(182);
    card.hue = hue;
    add(card);
}

void Planter::add_petal(double x, double y, double wide, Petal kind) {
    constexpr double kHues[] = {0, MeadowCard::kRosyPetal, MeadowCard::kGoldenPetal, 1};
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.count = MeadowCard::kPetal;
    card.x = x;
    card.y = y;
    card.wide = wide;
    card.high = wide * 2;
    card.number = own(176);
    card.hue = kHues[kind] + (kHues[kind + 1] - kHues[kind]) * own.between(177, 0.02, 0.98);
    add(card);
}

// The shader reads its tone from the colour, and how light it is from what is left of it.
void Planter::add_pebble(double x, double y, double wide, Tone tone) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.count = MeadowCard::kPebble;
    card.x = x;
    card.y = y;
    card.wide = wide * MeadowCard::kAroundPebble;
    card.high = card.wide * own.between(184, 1.45, 1.85);
    card.number = own(185);
    card.hue = (static_cast<int>(tone) + own.between(186, 0.1, 0.9)) / kTones;
    add(card);
}

void Planter::add_moss(double x, double y, double wide, MeadowCard::Moss tone) {
    const Own own(x, y);
    MeadowCard card;
    card.kind = MeadowCard::kLying;
    card.count = MeadowCard::kMoss;
    card.x = x;
    card.y = y;
    card.wide = wide * 1.3;
    card.high = card.wide * own.between(187, 1.3, 1.8);
    card.number = own(188);
    card.hue = (static_cast<int>(tone) + own.between(189, 0.1, 0.9)) / MeadowCard::kMossTones;
    add(card);
}

void Planter::add_stump(double x, double y, bool petals, bool has_wood) {
    constexpr int kLying = 9;
    const Own own(x, y);
    for (int i = 0; i < kLying; i++) {
        const double turn = (i + 0.7 * own(190 + i)) * 2 * 3.14159265358979 / kLying, far = own.between(200 + i, 4.6, 7.6);
        const double leaf_x = x + std::cos(turn) * far, leaf_y = y - 2 + std::sin(turn) * far * 0.85;
        if (petals) {
            add_petal(leaf_x, leaf_y, own.between(210 + i, 0.8, 1.1), kViolet);
            continue;
        }
        MeadowCard card;
        card.kind = MeadowCard::kLying;
        card.x = leaf_x;
        card.y = leaf_y;
        card.count = MeadowCard::kGreenLeaf;
        card.wide = own.between(210 + i, 1.1, 1.6);
        card.high = card.wide * 2.7;
        card.number = own(220 + i);
        card.hue = own(230 + i);
        add(card);
    }
    if (!has_wood) return;
    MeadowCard card;
    card.kind = MeadowCard::kStump;
    card.x = x;
    card.y = y + 0.5 - MeadowCard::kBelow;
    card.wide = 3.9;
    card.high = 7;
    card.number = own(189);
    add(card);
}

bool Planter::has_body(const MeadowCard& card) {
    return card.kind == MeadowCard::kLying && card.count == MeadowCard::kPebble && card.wide >= static_cast<double>(GroundForm::Pebble::kLeast) * MeadowCard::kAroundPebble;
}

std::vector<GroundForm::Pebble> Planter::pebbles(Meadow::Layer layer, double left) const {
    std::vector<GroundForm::Pebble> all;
    for (const Placed& placed : cards_) {
        const MeadowCard& card = placed.card;
        if (placed.slot / rows_ != layer || !has_body(card)) continue;
        all.push_back({static_cast<float>(card.x - left), static_cast<float>(card.y - top_), static_cast<float>(card.wide / MeadowCard::kAroundPebble)});
    }
    return all;
}

void Planter::raise(Meadow::Layer layer, const GroundForm::Near& near, double left) {
    constexpr double kEdge = 0.7, kCorner = 0.6;  // of half its width
    for (Placed& placed : cards_) {
        MeadowCard& card = placed.card;
        if (placed.slot / rows_ != layer || has_body(card)) continue;
        const double x = card.x - left, y = card.y - top_;
        float high = near.at(x, y);
        // A leaf or a mat lies on the edge of a stone and not half in it. Only a pebble lies beside that. Below a timber it goes on.
        for (int way = 0; way < 9 && card.kind == MeadowCard::kLying && card.count != MeadowCard::kPebble; way++) {
            const int right = way % 3 - 1, down = way / 3 - 1;
            const double off = (right && down ? kCorner : kEdge) * card.wide;
            high = std::max(high, near.beside_timbers(x + right * off, y + down * off));
        }
        card.z += static_cast<double>(high);
    }
}

// --- In order --------------------------------------------------------------------------------------------------------

Meadow Planter::take() {
    Meadow meadow;
    meadow.top = top_;
    meadow.rows = rows_;
    meadow.starts.assign(static_cast<size_t>(Meadow::kLayers * rows_ + 1), 0);
    if (cards_.empty()) {
        meadow.starts.clear();
        return meadow;
    }
    std::sort(cards_.begin(), cards_.end(), [](const Placed& a, const Placed& b) {
        return a.slot != b.slot ? a.slot < b.slot : a.card.y != b.card.y ? a.card.y < b.card.y : a.card.x < b.card.x;
    });
    meadow.corners.reserve(cards_.size() * 4);
    for (const Placed& placed : cards_) {
        meadow.starts[static_cast<size_t>(placed.slot + 1)]++;
        placed.card.add_to(meadow.corners);
    }
    for (size_t i = 1; i < meadow.starts.size(); i++) meadow.starts[i] += meadow.starts[i - 1];
    cards_ = {};
    return meadow;
}

}  // namespace beyond
