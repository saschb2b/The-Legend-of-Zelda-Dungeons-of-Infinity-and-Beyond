#include "view/meadow_pictures.h"

#include <algorithm>
#include <cmath>

#include "view/planter.h"

namespace beyond {

namespace {
// Single blades that lean to the left, not at all and to the right. Tufts of 3 to 7 blades, each in a few forms. Ferns are bent like the blades.
constexpr int kBent = 3, kLeast = 3, kMost = 7, kForms = 3, kFronds = 5, kIvies = 2, kLowForms = 2;
enum First {
    kBlade = 0,
    kTuft = kBlade + kBent,
    kFern = kTuft + (kMost - kLeast + 1) * kForms,
    kIvy = kFern + kFronds,
    kClover = kIvy + kIvies,    // two, and one that blooms
    kMushroom = kClover + 3,    // a dark brown one and a light one, and those of the mines
    kFallen = kMushroom + 6,    // leaves in three colours, a twig, a leaf of a bush, a violet petal and a rosy one
    kPebble = kFallen + 7,      // stones in every tone
    kMoss = kPebble + Planter::kTones,  // and moss as well
    kLow = kMoss + MeadowCard::kMossTones,  // two of broad leaves and two of small round ones
    kStump = kLow + 2 * kLowForms,
    kFlower = kStump + 1,
    kWetFlower = kFlower + MeadowPictures::kFlowers,
    kOfSeason = kWetFlower + MeadowPictures::kFlowers,  // MeadowCard::Bloom
};
static_assert(kWetFlower == MeadowPictures::kWet && int{kOfSeason} + int{MeadowCard::kPrimrose} - int{MeadowCard::kEveryDay} == MeadowPictures::kCount);

// From where on the shader of cards takes the next colour (kMeadowShape)
constexpr double kPink = 0.6, kBlue = 0.82, kBlooms = 0.91, kYellowLeaf = 0.4, kGreenLeaf = 0.7;
constexpr double kFarthestBlade = 1;  // that still counts as upright

int choose(double value, double first, double second) { return value < first ? 0 : value < second ? 1 : 2; }
int tone_of(double hue, int tones) { return std::clamp(static_cast<int>(hue * tones), 0, tones - 1); }
}  // namespace

int MeadowPictures::find(const MeadowCard& card) {
    const auto one_of = [&](int count) { return std::clamp(static_cast<int>(card.number * count), 0, count - 1); };
    switch (card.kind) {
        case MeadowCard::kBlades:
        case MeadowCard::kStraw:
            if (card.count == 1) return kBlade + choose(card.lean, -kFarthestBlade, kFarthestBlade);
            return kTuft + (std::clamp(card.count, kLeast, kMost) - kLeast) * kForms + one_of(kForms);
        case MeadowCard::kPetals: return card.count > MeadowCard::kEveryDay ? kOfSeason + std::min(card.count, int{MeadowCard::kPrimrose}) - MeadowCard::kPoppy : kFlower + choose(card.hue, kPink, kBlue);
        case MeadowCard::kClover: return kClover + (card.hue > kBlooms ? 2 : one_of(2));
        case MeadowCard::kFrond:
            if (card.count == MeadowCard::kIvy) return kIvy + one_of(kIvies);
            return kFern + std::clamp(static_cast<int>(std::lround((card.lean / MeadowCard::kFarthest + 1) / 2 * (kFronds - 1))), 0, kFronds - 1);
        case MeadowCard::kMushroom: return kMushroom + (card.count > MeadowCard::kBrown ? card.count : card.hue > 0.5 ? 1 : 0);
        case MeadowCard::kLying:
            if (card.count == MeadowCard::kMoss) return kMoss + tone_of(card.hue, MeadowCard::kMossTones);
            if (card.count >= MeadowCard::kRosette) return kLow + (card.count - MeadowCard::kRosette) * kLowForms + one_of(kLowForms);
            if (card.count == MeadowCard::kPebble) return kPebble + tone_of(card.hue, Planter::kTones);
            if (card.count == MeadowCard::kLeaf) return kFallen + choose(card.hue, kYellowLeaf, kGreenLeaf);
            return kFallen + card.count + 1 + (card.count == MeadowCard::kPetal && card.hue >= MeadowCard::kRosyPetal ? 1 : 0);
        case MeadowCard::kStump: return kStump;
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
    } else if (number >= kIvy && number < kClover) {
        card.kind = MeadowCard::kFrond;
        card.count = MeadowCard::kIvy;
        card.wide = 2.8;
        card.high = 13;
        card.number = (number - kIvy + 0.5) / kIvies;
    } else if (number < kIvy) {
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
        const int which = number - kMushroom;
        card.kind = MeadowCard::kMushroom;
        card.count = std::max(which, 1);
        card.wide = which < 2 ? 1.7 : 3.6;
        card.high = which < 2 ? 3.3 : 8.2;
        card.hue = which == 0 ? 0.2 : 0.8;
    } else if (number >= kLow && number < kStump) {
        card.kind = MeadowCard::kLying;
        card.count = MeadowCard::kRosette + (number - kLow) / kLowForms;
        card.wide = 4.2;
        card.high = 7.8;
        card.number = ((number - kLow) % kLowForms + 0.5) / kLowForms;
    } else if (number >= kPebble && number < kLow) {
        const bool moss = number >= kMoss;
        card.kind = MeadowCard::kLying;
        card.count = moss ? MeadowCard::kMoss : MeadowCard::kPebble;
        card.wide = moss ? 2.4 : 1.6;
        card.high = card.wide * 1.6;
        card.hue = moss ? (number - kMoss + 0.5) / MeadowCard::kMossTones : (number - kPebble + 0.5) / Planter::kTones;
        card.number = 0.3;
    } else if (number < kStump) {
        const int which = number - kFallen;
        const bool twig = which == 3;
        card.kind = MeadowCard::kLying;
        card.count = which < 3 ? int{MeadowCard::kLeaf} : std::min(which - 1, int{MeadowCard::kPetal});
        card.wide = twig ? 2.3 : 1.15;
        card.high = twig ? 6 : 3;
        card.hue = which < 4 ? which * 0.3 + 0.2 : which < 6 ? 0.4 : 0.7;
        card.number = 0.6;
    } else if (number == kStump) {
        card.kind = MeadowCard::kStump;
        card.wide = 3.9;
        card.high = 7;
    } else {
        const int colour = (number - kFlower) % kFlowers;
        card.kind = MeadowCard::kPetals;
        if (number >= kOfSeason) card.count = MeadowCard::kPoppy + number - kOfSeason;
        card.wide = 3;
        card.number = 0.4;
        card.hue = colour == 0 ? 0.3 : colour == 1 ? 0.7 : 0.9;
    }
    return card;
}

}  // namespace beyond
