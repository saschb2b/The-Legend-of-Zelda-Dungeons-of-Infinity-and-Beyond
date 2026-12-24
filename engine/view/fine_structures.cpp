#include "view/fine_structures.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/skin_hands.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

double smooth(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// Noise with so many cells on the square, around 0
class Soft {
public:
    Soft(int across, int down, int which) : field_(across, down, which), across_(across), down_(down) {}
    double at(double x, double y) const { return field_.at((x + 1) * across_, (y + 1) * down_) - 0.5; }  // places are parts of the square

private:
    const NoiseField field_;
    const int across_, down_;
};

// A surface that a tool has cut, a shallow hollow beside the other. Where two of them meet, a sharp ridge stays.
class Cuts {
public:
    struct Cut {
        double high, ridge, chance;  // above the middle of a hollow, 1 on a ridge, and a number of this hollow
    };
    // `lean`: how much some of them are deeper on one side
    Cuts(int across, int down, int which, double lean) : across_(across), down_(down), which_(which), lean_(lean) {}
    Cut at(double x, double y) const {
        x = (x + 1) * across_;
        y = (y + 1) * down_;
        const int column = static_cast<int>(x), row = static_cast<int>(y);
        double first = 9, second = 9, number = 0;
        for (int below = -1; below <= 1; below++) {
            for (int right = -1; right <= 1; right++) {
                const int own_x = (column + right) % across_, own_y = (row + below) % down_;
                const double over = x - (column + right + 0.5 + 0.7 * (chance(own_x, own_y, which_) - 0.5)), under = y - (row + below + 0.5 + 0.7 * (chance(own_x, own_y, which_ + 1) - 0.5));
                const double high = over * over + under * under + lean_ * (over * (chance(own_x, own_y, which_ + 2) - 0.5) + under * (chance(own_x, own_y, which_ + 3) - 0.5));
                if (high < first) {
                    second = first;
                    first = high;
                    number = chance(own_x, own_y, which_ + 4);
                } else {
                    second = std::min(second, high);
                }
            }
        }
        return {first, 1 - smooth(0, 0.28, second - first), number};
    }

private:
    const int across_, down_, which_;
    const double lean_;
};

// Small round holes, some larger than others
class Pits {
public:
    Pits(int cells, int which) : cells_(cells), which_(which) {}
    // 1 in the middle of one. `much`: how many cells have any, `wide`: how much of a cell the widest takes
    double at(double x, double y, double much, double wide) const {
        x = (x + 1) * cells_;
        y = (y + 1) * cells_;
        const int column = static_cast<int>(x), row = static_cast<int>(y), own_x = column % cells_, own_y = row % cells_;
        if (chance(own_x, own_y, which_) >= much) return 0;
        const double size = wide * (0.35 + 0.65 * chance(own_x, own_y, which_ + 1)), room = 1 - 2 * size;
        const double over = x - column - size - room * chance(own_x, own_y, which_ + 2), under = y - row - size - room * chance(own_x, own_y, which_ + 3);
        return 1 - smooth(size * 0.35, size, std::hypot(over, under));
    }

private:
    const int cells_, which_;
};

}  // namespace

FineStructures::Kind FineStructures::of(uint8_t hand) {
    switch (hand) {
        case Matter::kStone:
        case Matter::kWet:
        case Matter::kBone: return kHewn;
        case Matter::kRough:
        case Hand::kRocks: return kBroken;
        case Matter::kPlaster: return kSpread;
        case Matter::kMarble: return kVeined;
        case Matter::kGlaze: return kCrackled;
        case Matter::kClay: return kTurned;
        case Matter::kIron:
        case Matter::kLamp:
        case Hand::kBand: return kHammered;
        case Matter::kRoof: return kStained;
        case Matter::kWood:
        case Matter::kVarnish: return kFibres;
        case Hand::kStaves: return kStaves;
        case Matter::kCloth: return kWoven;
        default: return kUneven;
    }
}

template <typename Make>
void FineStructures::fill(Kind kind, Make&& make) {
    if (!only_.empty() && std::find(only_.begin(), only_.end(), kind) == only_.end()) return;
    std::vector<Texel>& to = texels_[kind];
    to.reserve(static_cast<size_t>(stride() * stride()));
    for (int column = -margin_; column < side_ + margin_; column++) {
        for (int row = -margin_; row < side_ + margin_; row++) {
            double high = 0, tone = 0;
            make(((column + side_) % side_ + 0.5) / side_, ((row + side_) % side_ + 0.5) / side_, high, tone);
            to.push_back({static_cast<float>(high), static_cast<float>(1 + tone)});
        }
    }
}

FineStructures::FineStructures(int side, int margin, std::initializer_list<Kind> only) : side_(side), margin_(margin), only_(only) {
    const Soft wide(46, 46, 305), middle(93, 93, 306), narrow(128, 128, 307), other(88, 88, 308), patches(9, 9, 331), soft(17, 17, 332);
    const auto uneven = [&](double x, double y) { return 3.5 * wide.at(x, y) + 2.1 * middle.at(x, y) + 1.4 * narrow.at(x, y) + 2.2 * other.at(x, y); };
    fill(kUneven, [&](double x, double y, double& high, double&) { high = uneven(x, y); });

    const Cuts hewn(11, 14, 340, 0.8), broken(8, 9, 346, 1.6), dents(19, 19, 352, 0.3);
    const Pits pits(29, 360), holes(13, 364), specks(47, 368);
    fill(kHewn, [&](double x, double y, double& high, double& tone) {
        // More of it here, less there
        const double much = smooth(-0.35, 0.30, patches.at(x, y)), pit = pits.at(x, y, 0.10 + 0.45 * much, 0.42), hole = holes.at(x, y, 0.14, 0.26);
        const Cuts::Cut cut = hewn.at(x + 0.016 * wide.at(x, y), y + 0.016 * wide.at(y, x));
        high = uneven(x, y) + (10 + 18 * much) * cut.high - 10 * pit - 14 * hole;
        tone = 0.05 * cut.ridge + 0.13 * (cut.chance - 0.5) + 0.10 * narrow.at(x, y) + 0.12 * middle.at(x, y) + 0.12 * soft.at(x, y) - 0.20 * pit - 0.26 * hole;
    });
    fill(kBroken, [&](double x, double y, double& high, double& tone) {
        const Cuts::Cut cut = broken.at(x + 0.020 * wide.at(x, y), y + 0.020 * wide.at(y, x));
        const double pit = pits.at(x, y, 0.20, 0.42);
        high = uneven(x, y) * 1.2 + 44 * cut.high - 9 * pit;
        tone = 0.08 * cut.ridge + 0.28 * (cut.chance - 0.5) + 0.12 * narrow.at(x, y) + 0.12 * middle.at(x, y) - 0.18 * pit;
    });

    const Soft strokes(6, 40, 372), others(13, 93, 373);
    fill(kSpread, [&](double x, double y, double& high, double& tone) {
        const double bent = y + 0.05 * patches.at(x, y);
        const double stroke = strokes.at(x, bent), thin = others.at(x, bent), speck = specks.at(x, y, 0.05, 0.42);
        high = uneven(x, y) * 0.5 + 6 * stroke + 3 * thin - 7 * speck;
        tone = 0.10 * stroke + 0.06 * thin + 0.10 * soft.at(x, y) - 0.18 * speck;
    });
    // Veins run aslant, thin and faint. Where noise goes through its middle there is one, and other noise breaks it off.
    const Soft bends(3, 8, 376), bend(17, 17, 377), breaks(7, 7, 378);
    fill(kVeined, [&](double x, double y, double& high, double& tone) {
        const double vein = 1 - smooth(0.004, 0.055, std::fabs(bends.at(x + y, x - y + 1) + 0.16 * bend.at(x, y)));
        high = 0.3 * uneven(x, y);
        tone = -0.10 * vein * smooth(-0.10, 0.20, breaks.at(x, y)) + 0.13 * soft.at(x, y) + 0.05 * narrow.at(x, y);
    });
    const Cuts crackle(9, 9, 380, 0.4);
    fill(kCrackled, [&](double x, double y, double& high, double& tone) {
        const double line = smooth(0.80, 1.0, crackle.at(x, y).ridge);
        high = 0.4 * uneven(x, y) - 2 * line;
        tone = -0.10 * line + 0.14 * soft.at(x, y);
    });
    const Soft rings(3, 53, 384);
    fill(kTurned, [&](double x, double y, double& high, double& tone) {
        const double ring = rings.at(x, y), speck = specks.at(x, y, 0.07, 0.40);
        high = 0.3 * uneven(x, y) + 5 * ring - 4 * speck;
        tone = 0.10 * ring + 0.10 * soft.at(x, y) - 0.20 * speck;
    });
    fill(kHammered, [&](double x, double y, double& high, double& tone) {
        const Cuts::Cut dent = dents.at(x, y);
        const double rust = smooth(0.05, 0.45, soft.at(x, y) + 0.12 * wide.at(x, y));
        high = 11 * dent.high + 0.4 * uneven(x, y) + 2 * rust;
        tone = 0.07 * dent.ridge + 0.12 * (dent.chance - 0.5) - rust * (0.16 - 0.10 * wide.at(x, y));
    });
    const Soft runs(40, 5, 388), thin_runs(93, 11, 389);
    fill(kStained, [&](double x, double y, double& high, double& tone) {
        const double pit = pits.at(x, y, 0.28, 0.40);
        high = uneven(x, y) - 6 * pit;
        tone = 0.22 * runs.at(x, y) + 0.14 * thin_runs.at(x, y) + 0.16 * soft.at(x, y) + 0.16 * narrow.at(x, y) - 0.14 * pit;
    });

    // Long thin fibres that bend a little, some lighter than others, and a few dark pores between them
    const Soft bent(5, 7, 311), fibres[] = {{7, 48, 312}, {11, 93, 313}, {2, 13, 314}, {13, 71, 315}};
    const auto wood = [&](double along, double across, double& high, double& tone) {
        const double place = across + 0.05 * bent.at(along, across);
        const double fibre = 0.55 * fibres[0].at(along, place) + 0.30 * fibres[1].at(along, place) + 0.35 * fibres[2].at(along, place), pore = smooth(0.20, 0.36, fibres[3].at(along, place));
        high = 7 * fibre - 6 * pore + uneven(along, across);
        tone = 0.90 * (1 + 0.44 * fibre - 0.18 * pore) - 1;
    };
    fill(kFibres, [&](double x, double y, double& high, double& tone) { wood(x, y, high, tone); });
    fill(kStaves, [&](double x, double y, double& high, double& tone) { wood(y, x, high, tone); });

    // Threads go over and under each other, two pixels from one to the next, and cloth never lies quite flat.
    const Soft folds(4, 6, 392), thick(7, 61, 393);
    fill(kWoven, [&](double x, double y, double& high, double& tone) {
        constexpr double kThreads = 16 * 2 * 3.14159265358979;
        const double fold = folds.at(x + 0.06 * patches.at(x, y), y), thread = std::sin(x * kThreads) * std::sin(y * kThreads), uneven_thread = 0.5 * (thick.at(x, y) + thick.at(y, x));
        high = 13 * fold + 1.6 * thread + 3 * uneven_thread;
        tone = 0.10 * fold + 0.035 * thread + 0.10 * uneven_thread;
    });
}

}  // namespace beyond
