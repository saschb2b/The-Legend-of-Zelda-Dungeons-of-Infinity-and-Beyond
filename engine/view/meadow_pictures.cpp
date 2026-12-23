#include "view/meadow_pictures.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
// Single blades that lean to the left, not at all and to the right. Tufts of 3 to 7 blades, each in a few forms. Ferns are bent like the blades.
constexpr int kBent = 3, kLeast = 3, kMost = 7, kForms = 3, kFronds = 5;
enum First {
    kBlade = 0,
    kTuft = kBlade + kBent,
    kFern = kTuft + (kMost - kLeast + 1) * kForms,
    kClover = kFern + kFronds,  // two, and one that blooms
    kMushroom = kClover + 3,    // a dark one and a light one
    kFallen = kMushroom + 2,    // leaves in three colours, and a twig
    kFlower = kFallen + 4,
    kWetFlower = kFlower + MeadowPictures::kFlowers,
};
static_assert(kWetFlower + MeadowPictures::kFlowers == MeadowPictures::kCount);

// From where on the shader of cards takes the next colour (kMeadowShape)
constexpr double kPink = 0.6, kBlue = 0.82, kBlooms = 0.91, kYellowLeaf = 0.4, kGreenLeaf = 0.7;
constexpr double kFarthestBlade = 1;  // that still counts as upright

int choose(double value, double first, double second) { return value < first ? 0 : value < second ? 1 : 2; }
}  // namespace

int MeadowPictures::find(const MeadowCard& card) {
    const auto one_of = [&](int count) { return std::clamp(static_cast<int>(card.number * count), 0, count - 1); };
    switch (card.kind) {
        case MeadowCard::kBlades:
            if (card.count == 1) return kBlade + choose(card.lean, -kFarthestBlade, kFarthestBlade);
            return kTuft + (std::clamp(card.count, kLeast, kMost) - kLeast) * kForms + one_of(kForms);
        case MeadowCard::kPetals: return kFlower + choose(card.hue, kPink, kBlue);
        case MeadowCard::kClover: return kClover + (card.hue > kBlooms ? 2 : one_of(2));
        case MeadowCard::kFrond: return kFern + std::clamp(static_cast<int>(std::lround((card.lean / MeadowCard::kFarthest + 1) / 2 * (kFronds - 1))), 0, kFronds - 1);
        case MeadowCard::kMushroom: return kMushroom + (card.hue > 0.5);
        case MeadowCard::kLying: return kFallen + (card.count > 1 ? 3 : choose(card.hue, kYellowLeaf, kGreenLeaf));
    }
    return 0;
}

// As large as most of those that show it, so that its blades are as thick as theirs.
MeadowCard MeadowPictures::card(int number) {
    MeadowCard card;
    card.hue = kHue;
    if (number < kTuft) {
        card.wide = 0.8;
        card.high = 6;
        card.lean = (number - kBlade - 1) * 2;
    } else if (number < kFern) {
        constexpr double kWide[] = {2.6, 2.8, 3.6, 3.8, 4.2};
        const int which = (number - kTuft) / kForms, form = (number - kTuft) % kForms;
        card.count = kLeast + which;
        card.wide = kWide[which];
        card.high = 6;
        card.number = (form + 0.5) / kForms;
    } else if (number < kClover) {
        card.kind = MeadowCard::kFrond;
        card.wide = 2.1;
        card.high = 8.7;
        card.lean = (2.0 * (number - kFern) / (kFronds - 1) - 1) * 7;
    } else if (number < kMushroom) {
        card.kind = MeadowCard::kClover;
        card.wide = 1.6;
        card.number = number == kClover ? 0.25 : 0.75;
        if (number - kClover == 2) card.hue = 1;
    } else if (number < kFallen) {
        card.kind = MeadowCard::kMushroom;
        card.wide = 1.7;
        card.high = 3.3;
        card.hue = number == kMushroom ? 0.2 : 0.8;
    } else if (number < kFlower) {
        const int which = number - kFallen;
        card.kind = MeadowCard::kLying;
        card.count = which == 3 ? 2 : 1;
        card.wide = 1.15 * card.count;
        card.high = 3 * card.count;
        card.hue = which * 0.3 + 0.2;
        card.number = 0.6;
    } else {
        const int colour = (number - kFlower) % kFlowers;
        card.kind = MeadowCard::kPetals;
        card.wide = 3;
        card.number = 0.4;
        card.hue = colour == 0 ? 0.3 : colour == 1 ? 0.7 : 0.9;
    }
    return card;
}

}  // namespace beyond
