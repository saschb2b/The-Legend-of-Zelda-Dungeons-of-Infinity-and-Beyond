#include "view/parapets.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/along.h"
#include "view/carvings.h"
#include "view/chance.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// The game has two of these walls. One is a row of polished drums that lie on a kerb, between pillars with a ball or a stud. The other has cushions
// of stone over a woven base, and its pillars end in low pyramids with an eye.
enum class Sort : uint8_t { kDrums, kStudded, kCushions };
struct Kind {
    Sort sort;
    Matter::Kind matter, pillars;  // a ball that mirrored its room like the drums would be striped
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Kind kKinds[kFloorKinds] = {
    {Sort::kDrums, Matter::kGold, Matter::kClay}, {Sort::kDrums, Matter::kClay, Matter::kClay}, {Sort::kDrums, Matter::kClay, Matter::kClay},
    {Sort::kCushions, Matter::kStone, Matter::kStone}, {Sort::kDrums, Matter::kClay, Matter::kClay}, {Sort::kCushions, Matter::kStone, Matter::kStone},
    {Sort::kStudded, Matter::kStone, Matter::kStone}, {Sort::kDrums, Matter::kClay, Matter::kClay}, {Sort::kCushions, Matter::kGlaze, Matter::kGlaze},
    {Sort::kStudded, Matter::kWood, Matter::kWood}, {Sort::kDrums, Matter::kStone, Matter::kStone}, {Sort::kCushions, Matter::kMarble, Matter::kMarble},
};

struct Tones {
    Paint dark, shade, mid, light, shine;
};
// Where its own drawing has them, for each of its forms
struct Pixel {
    uint8_t column, row;
};
struct Palette {
    Pixel dark, shade, mid, light, shine;
};
constexpr Palette kOfDrums[] = {{{3, 22}, {3, 16}, {3, 14}, {3, 12}, {3, 6}}, {{1, 3}, {2, 3}, {4, 3}, {5, 3}, {7, 3}}, {{7, 22}, {7, 16}, {7, 14}, {7, 7}, {7, 4}}},
                  kOfCushions[] = {{{4, 22}, {4, 19}, {4, 15}, {4, 14}, {4, 5}}, {{1, 6}, {1, 3}, {1, 3}, {2, 3}, {7, 3}}, {{3, 17}, {4, 16}, {7, 10}, {7, 12}, {5, 3}}};
// It lies in the middle of a room, where nothing keeps the light from it.
Tones tones_of(const Kind& kind, Parapet::Form form) {
    const Palette& palette = (kind.sort == Sort::kCushions ? kOfCushions : kOfDrums)[form - Parapet::kAcross];
    const Matter::Kind matter = form == Parapet::kPillar ? kind.pillars : kind.matter;
    const auto paint = [&](const Pixel& pixel, double light) { return Paint{static_cast<double>(pixel.column), static_cast<double>(pixel.row), matter, light}; };
    Paint dark = paint(palette.dark, 0.6);
    dark.matter = Matter::kStone;  // nothing shines in a groove
    return {dark, paint(palette.shade, 1), paint(palette.mid, 1), paint(palette.light, 1), paint(palette.shine, 1)};
}

constexpr double kTileLong = 8, kKerb = 2.1, kTop = 12;

// A row of them, each as long as a tile, which bulge a little and touch where they are thinnest. The light lies on them in one line, below their
// tops where one sees them from the front.
void add_drums(Along& piece, double half, const Tones& tones, int seed) {
    constexpr double kMiddle = 6.7, kWaist = 0.75;
    const double wide = half - 0.35, tall = kTop - kMiddle, turned = piece.is_across() ? 0.36 : 0;
    const bool is_fine = piece.to().is_fine();
    piece.block(0, piece.length(), half, 0, kKerb, 0.6, tones.mid);
    piece.block(0, piece.length(), half - 1, kKerb - 0.3, kKerb + 1.6, 0.2, tones.dark);
    // `around` is the angle from straight up to the side
    const auto place = [&](double from, double along, double around, double out) {
        const double end = std::min(along, kTileLong - along), waist = kWaist * std::pow(std::max(1 - end / 1.1, 0.0), 2) + 0.12 * std::pow(1 - end / (kTileLong / 2), 2);
        return piece.at(from + along, std::sin(around) * (wide - waist + out), kMiddle + std::cos(around) * (tall - waist + out));
    };
    constexpr double kGap = 0.28, kAlongFine[] = {kGap, 0.55, 1.2, kTileLong / 2, kTileLong - 1.2, kTileLong - 0.55, kTileLong - kGap}, kAlong[] = {kGap, 1.2, kTileLong - 1.2, kTileLong - kGap};
    const double* const steps = is_fine ? kAlongFine : kAlong;
    const int pieces = is_fine ? 6 : 3;
    const auto strip = [&](double from, double first, double last, int columns, double out, const Paint& paint) {
        if (piece.is_across()) {
            piece.to().surface(pieces, columns, paint, [&](double across, double below) {
                return place(from, steps[static_cast<int>(std::lround(across * pieces))], first + (last - first) * below, out);
            });
        } else {
            piece.to().surface(columns, pieces, paint, [&](double across, double below) {
                return place(from, steps[static_cast<int>(std::lround(below * pieces))], first + (last - first) * across, out);
            });
        }
    };
    // The groove between two of them, also where a picture is too coarse for its shade
    const auto groove = [&](double at) {
        const auto ring = [&](double along, double round) {
            const double around = -1.5 + 3.4 * round;
            return piece.at(at + kGap * (2 * along - 1), std::sin(around) * (wide - 0.8), kMiddle + std::cos(around) * (tall - 0.8));
        };
        const int columns = is_fine ? 6 : 4;
        if (piece.is_across()) piece.to().surface(1, columns, tones.shade, ring);
        else piece.to().surface(columns, 1, tones.shade, [&](double across, double below) { return ring(below, across); });
    };
    for (int number = 0; number * kTileLong < piece.length() - 0.5; number++) {
        const double from = number * kTileLong, much = 0.90 + 0.10 * chance(seed, number, 31);
        const auto lit = [&](Paint paint, double part) { return paint.light *= part * much, paint; };
        if (number > 0) groove(from);
        // The colours lie along it like on polished brass, palest where the light is.
        const auto band = [&](double first, double last, int columns, const Paint& tone) {
            Paint paint = lit(tone, 1);
            paint.foot = 0.42;
            strip(from, first, last, is_fine ? 2 * columns : columns, 0, paint);
        };
        const double pale = piece.is_across() ? 0.70 : 0.62;
        if (!piece.is_across()) band(-2.0, -1.5, 1, tones.shade);
        band(piece.is_across() ? -1.0 : -1.5, turned - pale, 1, tones.mid);
        band(turned - pale, turned + pale, 2, tones.light);
        band(turned + pale, 1.6, 1, tones.mid);
        band(1.6, 2.0, 1, tones.shade);
        strip(from, turned - 0.27, turned + 0.27, is_fine ? 2 : 1, 0.05, lit(tones.shine, 0.86));
        strip(from, turned - 0.13, turned + 0.13, 1, 0.09, lit(tones.shine, 1));
    }
}

// Soft stones, one on each tile, that hang over a base with two woven bands
void add_cushions(Along& piece, double half, const Tones& tones, int seed) {
    constexpr double kBase = 4.6, kBand = 0.5;
    const double long_ = piece.length();
    piece.block(0, long_, half - 0.9, 0, kBase + 0.6, 0.5, tones.shade);
    for (int band = 0; piece.is_across() && band < (piece.to().is_fine() ? 2 : 1); band++) {
        std::vector<Modeller::Knot> knots;
        for (double along = 0; along <= long_; along += kTileLong / 4) {
            const double from_joint = std::fabs(along - kTileLong * std::round(along / kTileLong)) / (kTileLong / 2);  // 1 in the middle of a stone
            knots.push_back({piece.at(std::clamp(along, kBand, long_ - kBand), half - 0.8, 1.2 + 1.7 * band + 1.4 * (1 - from_joint) * (1 - 0.3 * from_joint)), kBand});
        }
        piece.to().rod(knots, tones.mid);
    }
    for (int number = 0; number * kTileLong < long_ - 0.5; number++) {
        const double from = number * kTileLong;
        Paint body = tones.shine;
        body.light *= 0.77 + 0.09 * chance(seed, number, 33);
        body.foot = 0.5;
        piece.block(from + 0.12, from + kTileLong - 0.12, half, kBase, kTop - 0.4, 2.7, body, 0.3);
    }
}

// A square pillar. What it carries lies in a square or round hollow, or it ends in four slopes with pale edges between them.
void add_pillar(Modeller& to, Sort sort, const Tones& tones) {
    constexpr double kX = 8, kY = 16, kPlate = 11.4;
    const auto square = [&](double half, double low, double high, double round, const Paint& paint, double bulge = 0) {
        to.block({kX - half, kY - half, low}, {kX + half, kY + half, high}, round, paint, bulge);
    };
    const auto lit = [](Paint paint, double part) { return paint.light *= part, paint; };
    square(7.7, 0, kKerb, 0.7, tones.mid);
    square(6.7, kKerb - 0.3, kKerb + 1.2, 0.2, tones.dark);
    if (sort == Sort::kCushions) {
        constexpr double kFoot = 7.6, kPeak = 14.6, kEye = 2.3;
        square(7, kKerb + 0.8, 8.6, 0.6, tones.shade);
        // Its front hangs down in a point, over two woven bands.
        for (const double z : {3.2, 5.0}) {
            to.rod({{{kX - 6.6, kY + 7, z + 1.8}, 0.5}, {{kX - 2.6, kY + 7, z + 0.9}, 0.5}, {{kX, kY + 7, z - 0.4}, 0.5}, {{kX + 2.6, kY + 7, z + 0.9}, 0.5}, {{kX + 6.6, kY + 7, z + 1.8}, 0.5}}, tones.mid);
        }
        square(kFoot, 8, 10.2, 0.8, tones.light);
        to.tapered({kX - 7.1, kY - 7.1, kX + 7.1, kY + 7.1, 9.9}, {kX - kEye, kY - kEye, kX + kEye, kY + kEye, kPeak}, 0.3, tones.mid);
        for (const auto& [across, down] : {Dot{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}) {
            to.rod({{{kX + across * 6.9, kY + down * 6.9, 10.1}, 0.75}, {{kX + across * kEye, kY + down * kEye, kPeak - 0.1}, 0.6}}, lit(tones.shine, 0.95));
        }
        to.turned(kX, kY, {{2.9, kPeak - 0.6}, {2.9, kPeak + 0.5}, {2.3, kPeak + 0.9}, {1.5, kPeak + 0.7}, {1.4, kPeak}, {0.1, kPeak}}, lit(tones.shine, 0.95));
        to.turned(kX, kY, {{1.4, kPeak + 0.05}, {0.1, kPeak + 0.3}}, tones.shade);
        return;
    }
    square(7.3, kKerb + 0.8, kPlate - 1.2, 0.7, tones.mid);
    // The drawing of a stud has its palest colour only along the edge of the plate.
    Paint edge = lit(tones.shine, 0.92);
    if (sort == Sort::kStudded) edge = tones.shine, edge.row = 13, edge.light = 1.15;
    square(7.6, kPlate - 1.6, kPlate, 0.8, edge);
    square(6.9, kPlate - 0.4, kPlate + 0.15, 0.3, tones.light);
    if (sort == Sort::kStudded) {
        square(5.5, kPlate, kPlate + 0.3, 0.2, tones.dark);
        square(4.1, kPlate, kPlate + 3.6, 0.9, edge);
        square(3, kPlate + 3.4, kPlate + 3.8, 0.3, tones.light);
        return;
    }
    constexpr double kBall = 4.7, kMiddle = kPlate + 2.4;
    to.turned(kX, kY, {{5.8, kPlate + 0.1}, {5.7, kPlate + 0.3}, {0.2, kPlate + 0.32}}, tones.dark);
    Paint body = tones.light;
    body.foot = 0.5;
    to.ball({kX, kY, kMiddle}, {kBall, kBall, kBall}, body);
    // The light on it lies where one looks at it from.
    const auto shine = [&](double size, double out, double light) {
        const double far = kBall - size + out;
        to.ball({kX - 0.10 * far, kY + 0.30 * far, kMiddle + 0.95 * far}, {size, size, size}, lit(tones.shine, light));
    };
    shine(3.6, 0.09, 0.82);
    shine(2.6, 0.14, 1);
}

constexpr double kAcrossTop = 9.4, kAcrossBottom = 22.2, kAlongLeft = 1.2, kAlongRight = 14.8, kAlongTop = 8;

}  // namespace

ParapetFoot parapet_foot(const Parapet& parapet) {
    const double long_ = parapet.tiles * kTileLong;
    switch (parapet.form) {
        case Parapet::kAcross: return {0, kAcrossTop, long_, kAcrossBottom, kTop};
        case Parapet::kAlong: return {kAlongLeft, kAlongTop, kAlongRight, kAlongTop + long_, kTop};
        case Parapet::kPillar: return {0.3, 8.3, 15.7, 23.7, 20};
        default: return {0, 0, 0, 0, 0};
    }
}

void build_parapet(Modeller& to, const Parapet& parapet) {
    if (parapet.form == Parapet::kRest) return;
    const Kind& kind = kKinds[std::clamp(parapet.kind, 0, kFloorKinds - 1)];
    const Tones tones = tones_of(kind, parapet.form);
    if (parapet.form == Parapet::kPillar) return add_pillar(to, kind.sort, tones);
    const bool across = parapet.form == Parapet::kAcross;
    const ParapetFoot foot = parapet_foot(parapet);
    const double low = across ? foot.top : foot.left, high = across ? foot.bottom : foot.right, middle = (low + high) / 2;
    Along piece(to, across ? Vector{0, middle, 0} : Vector{middle, foot.top, 0}, across, across ? foot.right : foot.bottom - foot.top);
    if (kind.sort == Sort::kCushions) add_cushions(piece, (high - low) / 2, tones, parapet.seed);
    else add_drums(piece, (high - low) / 2, tones, parapet.seed);
}

}  // namespace beyond
