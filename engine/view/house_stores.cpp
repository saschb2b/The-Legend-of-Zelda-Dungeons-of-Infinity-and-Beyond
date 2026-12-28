#include "view/house_stores.h"

#include <cmath>

#include "view/chance.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kPi = 3.14159265358979;

class Stores {
public:
    Stores(Modeller model, const Vector& peg, double dice, bool fine) : to_(model), peg_(peg), seed_(static_cast<int>(dice * 9973)), fine_(fine) {}

    void herbs(PaintBox::Colour leaves, PaintBox::Colour tips, double wide, double tall) {
        const Paint stem = painted(PaintBox::kStraw, Matter::kCloth, 0.9, 1), leaf = painted(leaves, Matter::kLeaves, 0.95, 0.8);
        cord(4.2);
        // The stalks go together at the string and spread below it, the far ones first.
        const int count = fine_ ? 15 : 7;
        for (int i = 0; i < count; i++) {
            const double way = kPi * (i + 0.5) / count * 2.399963 * 7, part = 0.35 + 0.65 * dice(i, 1), x = std::cos(way) * wide * part, y = std::sin(way) * wide * 0.45 * part + 0.3;
            const double low = -5 - tall * (0.72 + 0.28 * dice(i, 2));
            to_.rod({{at(x * 0.12, y * 0.2, -4), 0.28}, {at(x * 0.55, y * 0.6, (low - 5) / 2), 0.26}, {at(x, y, low), 0.18}}, stem);
            const Paint own = dice(i, 3) < 0.3 ? painted(tips, Matter::kLeaves, 0.95, 0.8) : leaf;
            for (int j = 0; j < (fine_ ? 3 : 2); j++) {
                const double t = 0.5 + 0.25 * j;
                to_.ball(at(x * t + (dice(i * 4 + j, 4) - 0.5), y * t, -5 + (low + 5) * t), {0.75 + 0.5 * dice(i * 4 + j, 5), 0.6, 1.5 + 0.6 * dice(i * 4 + j, 6)}, own);
            }
        }
        to_.ball(at(0, 0.5, -4.4), {1.15, 1.0, 0.8}, painted(PaintBox::kTan, Matter::kCloth, 0.95, 1));
    }

    // Bulbs on a braid, two and two beside each other
    void braid(PaintBox::Colour bulb, PaintBox::Colour neck, double size, int rows) {
        const Paint straw = painted(PaintBox::kStraw, Matter::kCloth, 0.95, 1), skin = painted(bulb, Matter::kClay, 0.95, 0.7), dry = painted(neck, Matter::kCloth, 0.95, 0.9);
        cord(3);
        const double step = size * 1.55, low = -3.5 - step * rows;
        to_.rod({{at(0, 0, -2.4), 0.55}, {at(0.3, 0, low * 0.5), 0.75}, {at(0, 0, low + 0.5), 0.6}}, straw);
        for (int row = rows - 1; row >= 0; row--) {
            for (const int side : {-1, 1}) {
                const double much = size * (0.85 + 0.3 * dice(row * 2 + side, 11)), x = side * (much * 0.86) + 0.3 * (dice(row, 12) - 0.5), z = -4 - step * (row + (side > 0 ? 0.45 : 0));
                to_.rod({{at(x * 0.3, 0.5, z + much * 1.6), 0.3}, {at(x, 0.7, z + much * 0.7), 0.42}}, dry);
                to_.ball(at(x, 0.8, z), {much, much * 0.92, much * 0.96}, skin);
            }
        }
        to_.ball(at(0, 1.1, low + 0.4), {size, size * 0.9, size * 0.95}, skin);
    }

    // For flour: a hoop of split wood with linen in it, and a wooden spoon beside that
    void sieve() {
        constexpr double kWide = 4.6;
        constexpr int kStaves = 18;
        cord(2.6);
        const Paint hoop = painted(PaintBox::kHoney, Matter::kWood, 0.72, 1), dark = painted(PaintBox::kUmber, Matter::kWood, 1, 1);
        const Vector middle = at(0, 0.8, -2.6 - kWide);
        dish(0, middle.z - peg_.z, kWide - 0.4, 0.25, painted(PaintBox::kLinen, Matter::kCloth, 0.56, 1));
        const int staves = fine_ ? kStaves : 10;
        const auto rim = [&](int i, double out) {
            const double angle = 2 * kPi * i / staves;
            return Vector{middle.x + kWide * std::sin(angle), middle.y + out, middle.z + kWide * std::cos(angle)};
        };
        for (int i = 0; i < staves; i++) to_.rod({{rim(i, 0.6), 0.62}, {rim(i + 1, 0.6), 0.62}}, i == staves / 3 ? dark : hoop);
        to_.rod({{at(kWide + 2.4, 0.6, 0.4), 0.4}, {at(kWide + 2.7, 0.5, -7), 0.36}}, dark);
        to_.ball(at(kWide + 2.7, 0.8, -8.6), {1.15, 0.7, 1.9}, dark);
    }

    // On a rail with hooks: a ladle, a skimmer and a small pan of copper
    void ladles() {
        const Paint iron = painted(PaintBox::kDarkIron, Matter::kIron, 1, 0.9), copper = painted(PaintBox::kCopper, Matter::kGold, 0.75, 0.8), wood = painted(PaintBox::kBrown, Matter::kWood, 0.95, 1);
        to_.block(at(-8, -0.6, -3.4), at(8, 1.0, -1.4), 0.5, wood);
        const auto hook = [&](double x) { to_.rod({{at(x, 0.8, -2.4), 0.3}, {at(x, 1.7, -3.2), 0.3}, {at(x, 1.6, -4.2), 0.26}}, iron); };
        for (const double x : {-5.4, 0.0, 5.4}) hook(x);
        // The ladle
        to_.rod({{at(-5.4, 1.5, -4), 0.42}, {at(-5.5, 1.3, -11), 0.36}, {at(-5.4, 1.4, -14.4), 0.42}}, iron);
        to_.ball(at(-5.4, 1.9, -15.6), {2.0, 1.5, 1.5}, copper);
        // The skimmer: a flat dish
        to_.rod({{at(0, 1.5, -4), 0.4}, {at(0.1, 1.3, -10), 0.34}}, iron);
        dish(0.1, -12.4, 2.3, 0.5, copper);
        // The pan hangs with its bottom to us.
        to_.rod({{at(5.4, 1.5, -4), 0.5}, {at(5.3, 1.3, -8.6), 0.56}}, iron);
        dish(5.3, -12.4, 3.7, 1.3, copper);
        dish(5.3, -12.4, 2.9, 1.75, painted(PaintBox::kCopper, Matter::kGold, 0.86, 0.8));
    }

    // A ham with its bone, and what is left of a string of sausages
    void hams() {
        const Paint rind = painted(PaintBox::kRust, Matter::kClay, 0.66, 0.8), smoked = painted(PaintBox::kSpice, Matter::kClay, 0.80, 0.8), string = painted(PaintBox::kStraw, Matter::kCloth, 0.95, 1);
        cord(3.2);
        to_.rod({{at(0.2, 0.6, -2.6), 0.62}, {at(0.3, 0.7, -4.6), 0.55}}, painted(PaintBox::kPaper, Matter::kBone, 0.9, 1));
        to_.ball(at(0.3, 0.8, -5.4), {1.45, 1.3, 1.7}, smoked);
        to_.ball(at(0, 1.0, -9), {2.9, 2.2, 3.7}, smoked);
        to_.ball(at(-0.7, 2.2, -9.8), {1.7, 1.1, 2.2}, rind);
        to_.rod({{at(-2.7, 1.6, -7.8), 0.2}, {at(0.1, 3.3, -8.3), 0.2}, {at(2.7, 1.6, -7.6), 0.2}}, string);
        const int links = 5;
        const auto on = [&](double part) { return at(4.4 + 4.6 * part, 0.8, -0.6 - 8.4 * std::sin(kPi * part)); };
        for (int i = 0; i < links; i++) to_.rod({{on((i + 0.06) / links), 0.4}, {on((i + 0.3) / links), 0.86}, {on((i + 0.7) / links), 0.86}, {on((i + 0.94) / links), 0.4}}, i % 2 ? rind : smoked);
        for (const double part : {0.0, 1.0}) to_.ball(on(part), {0.6, 0.8, 0.6}, painted(PaintBox::kUmber, Matter::kWood, 1, 1));
    }

    // Cobs that dry, tied together by their husks
    void maize() {
        cord(3);
        const Paint husk = painted(PaintBox::kStraw, Matter::kCloth, 0.95, 1);
        const int count = 5;
        for (int i = 0; i < count; i++) {
            const double x = (i - (count - 1) / 2.0) * 1.75, y = 0.7 + 0.9 * (i % 2), low = -7.4 - 1.6 * dice(i, 21);
            to_.rod({{at(x * 0.15, 0.6, -2.4), 0.42}, {at(x * 0.7, y, low + 3.4), 0.72}}, husk);
            to_.ball(at(x, y, low), {0.95, 0.95, 2.9}, painted(dice(i, 22) < 0.25 ? PaintBox::kRust : i % 2 ? PaintBox::kAmber : PaintBox::kYolk, Matter::kClay, 0.84, 0.7));
            if (fine_) to_.rod({{at(x * 0.4, y - 0.5, -3), 0.3}, {at(x + (x < 0 ? -1.3 : 1.3), y, -5.6 - dice(i, 23)), 0.16}}, husk);
        }
        to_.ball(at(0, 0.7, -2.6), {1.2, 1.0, 0.7}, painted(PaintBox::kTan, Matter::kCloth, 0.95, 1));
    }

    // On a rail with hooks: tongs, a hammer and a file
    void tongs() {
        const Paint iron = painted(PaintBox::kDarkIron, Matter::kIron, 1, 0.9), bright = painted(PaintBox::kSteel, Matter::kIron, 0.72, 0.9), ash = painted(PaintBox::kHoney, Matter::kWood, 0.62, 1);
        to_.block(at(-8, -0.6, -3.4), at(8, 1.0, -1.4), 0.5, painted(PaintBox::kUmber, Matter::kWood, 0.95, 1));
        for (const double x : {-5.4, 0.2, 5.6}) to_.rod({{at(x, 0.8, -2.4), 0.32}, {at(x, 1.9, -3.2), 0.32}, {at(x, 1.8, -4.2), 0.28}}, iron);
        for (const int side : {-1, 1}) to_.rod({{at(-5.4 + side * 1.0, 1.6, -3.9), 0.42}, {at(-5.4, 1.6, -11.2), 0.5}, {at(-5.4 - side * 1.3, 1.6, -13.2), 0.46}, {at(-5.4 - side * 0.3, 1.6, -15.4), 0.4}}, iron);
        to_.block(at(-1.9, 0.6, -6.4), at(2.3, 2.6, -4.2), 0.4, bright);
        to_.rod({{at(0.2, 1.6, -6), 0.55}, {at(0.3, 1.5, -14.6), 0.66}}, ash);
        to_.rod({{at(5.6, 1.6, -4), 0.62}, {at(5.6, 1.6, -7), 0.72}}, ash);
        to_.rod({{at(5.6, 1.6, -7), 0.5}, {at(5.6, 1.6, -14.2), 0.34}}, bright);
    }

    // Three on a stick, tails up, as sailors dry them
    void fish() {
        const Paint string = painted(PaintBox::kStraw, Matter::kCloth, 0.95, 1);
        for (const double x : {-4.4, 4.4}) to_.rod({{at(x * 0.2, 0.4, 0), 0.2}, {at(x, 0.8, -3), 0.2}}, string);
        to_.ball(at(0, 0.3, 0), {0.7, 0.9, 0.7}, painted(PaintBox::kUmber, Matter::kWood, 1, 1));
        to_.rod({{at(-5.4, 0.8, -3), 0.46}, {at(5.4, 0.8, -3.1), 0.46}}, painted(PaintBox::kUmber, Matter::kWood, 1.05, 1));
        for (int i = 0; i < 3; i++) {
            const double x = (i - 1) * 3.4, long_way = 2.9 + 0.5 * dice(i, 31), low = -5.0 - long_way;
            const Paint scales = painted(i == 1 ? PaintBox::kSandStone : PaintBox::kDullSteel, Matter::kClay, 0.80, 0.9);
            for (const int side : {-1, 1}) to_.rod({{at(x + side * 0.95, 1.2, -3.5), 0.22}, {at(x, 1.2, -5.2), 0.42}}, scales);
            to_.ball(at(x, 1.2, low), {1.15, 0.7, long_way}, scales);
            to_.ball(at(x, 1.7, low + 0.2), {0.7, 0.4, long_way * 0.72}, painted(PaintBox::kPaper, Matter::kClay, 0.8, 0.9));
            to_.ball(at(x + 0.35, 1.8, low - long_way * 0.68), {0.24, 0.2, 0.24}, painted(PaintBox::kBlack, Matter::kClay, 1, 1));
        }
    }

private:
    Vector at(double x, double y, double z) const { return {peg_.x + x, peg_.y + y, peg_.z + z}; }
    double dice(int which, int more) const { return chance(which, seed_, more); }
    void cord(double down) {
        to_.ball(at(0, 0.3, 0), {0.7, 0.9, 0.7}, painted(PaintBox::kUmber, Matter::kWood, 1, 1));
        to_.rod({{at(-0.2, 0.6, 0.2), 0.24}, {at(0, 0.3, -down), 0.24}}, painted(PaintBox::kTan, Matter::kCloth, 0.9, 1));
    }
    // A round plate that hangs flat before the wall and stands so far out in its middle
    void dish(double x, double z, double wide, double deep, const Paint& paint) {
        const int around = fine_ ? 16 : 10;
        const Vector middle = at(x, 0.6, z);
        for (const auto& [from, to] : {std::pair{1.0, 0.86}, {0.86, 0.0}}) {
            to_.surface(around, 1, paint, [&, outer = from, inner = to](double across, double below) {
                const double angle = 2 * kPi * across, part = below < 0.5 ? inner : outer;
                return Vector{middle.x - wide * part * std::sin(angle), middle.y + (part > 0.9 ? 0 : deep), middle.z + wide * part * std::cos(angle)};
            });
        }
    }

    Modeller to_;
    const Vector peg_;
    const int seed_;
    const bool fine_;
};

}  // namespace

void hang_stores(Modeller model, HouseStores::Kind kind, const Vector& peg, double dice, bool fine) {
    Stores stores(model, peg, dice, fine);
    switch (kind) {
        case HouseStores::kHerbs: return stores.herbs(PaintBox::kOlive, PaintBox::kMossyStone, 3.6, 10);
        case HouseStores::kFlowers: return stores.herbs(PaintBox::kOlive, PaintBox::kMauve, 3.0, 8.5);
        case HouseStores::kOnions: return stores.braid(PaintBox::kOchre, PaintBox::kStraw, 1.7, 4);
        case HouseStores::kGarlic: return stores.braid(PaintBox::kPaper, PaintBox::kStraw, 1.3, 5);
        case HouseStores::kLadles: return stores.ladles();
        case HouseStores::kSieve: return stores.sieve();
        case HouseStores::kLavender: return stores.herbs(PaintBox::kAmethyst, PaintBox::kOlive, 2.4, 8);
        case HouseStores::kDesertHerbs: return stores.herbs(PaintBox::kReed, PaintBox::kRust, 3.3, 9.5);
        case HouseStores::kHams: return stores.hams();
        case HouseStores::kMaize: return stores.maize();
        case HouseStores::kTongs: return stores.tongs();
        case HouseStores::kFish: return stores.fish();
        case HouseStores::kKinds: break;
    }
}

}  // namespace beyond
