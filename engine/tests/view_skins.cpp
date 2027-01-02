// What becomes of the game's drawings: their black lines go away (view/outlines.h), every stone gets a tone of its own (view/own_tones.h), and the
// painter of skins makes a surface of them (view/skin_painter.h), with the structure of its matter (view/fine_structures.h). Each of these surfaces is
// painted once (view/skin_store.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "system_checks.h"
#include "draw/tiles.h"
#include "view/fine_structures.h"
#include "view/made_pictures.h"
#include "view/outlines.h"
#include "view/own_tones.h"
#include "view/skin_hands.h"
#include "view/skin_painter.h"
#include "view/skin_store.h"
#include "view/skin_texture.h"
#include "view/thing_tiles.h"

using namespace beyond;

namespace {

constexpr int kSide = 48;
constexpr uint32_t kBlack = 0xff000000, kSand = 0xff60a0c0, kDust = 0xff406880, kSky = 0xffc08040, kRuby = 0xff2010c0, kBlood = 0xff000076, kDarkBlood = 0xff000059, kEye = 0xff1f1f97;

struct Drawing {
    std::vector<uint32_t> pixels = std::vector<uint32_t>(kSide * kSide, kSand);
    std::vector<uint8_t> hands = std::vector<uint8_t>(kSide * kSide, Matter::kStone), lines, seams, tones;
    Outlines outlines;

    static size_t at(int x, int y) { return static_cast<size_t>(y * kSide + x); }
    void fill(int left, int top, int right, int bottom, uint32_t colour) {
        for (int y = top; y < bottom; y++) {
            for (int x = left; x < right; x++) pixels[at(x, y)] = colour;
        }
    }
    void take() {
        outlines.take(pixels, hands, kSide, lines);
        outlines.find_seams(kSide, seams);
    }
};

void test_lines() {
    Drawing drawing;
    drawing.fill(10, 10, 30, 30, kBlack);
    drawing.fill(11, 11, 29, 29, kSky);
    drawing.fill(16, 34, 28, 44, kBlack);  // a hole
    drawing.fill(5, 5, 6, 40, kDust);
    drawing.fill(40, 5, 42, 8, kRuby);
    drawing.take();
    const auto has = [&](int x, int y, uint32_t colour) { return drawing.pixels[Drawing::at(x, y)] == colour; };
    check(drawing.lines[Drawing::at(20, 10)] > 150 && !has(20, 10, kBlack), "the black line around a thing goes away");
    check(has(20, 10, kSand) || has(20, 10, kSky), "and gets the colour of what is beside it");
    check(has(20, 20, kSky) && drawing.lines[Drawing::at(20, 20)] == 0, "the thing keeps its colour");
    check(has(20, 38, kBlack) && drawing.lines[Drawing::at(20, 38)] == 0, "a hole stays dark");
    check(has(5, 20, kDust) && drawing.lines[Drawing::at(5, 20)] == 0, "a thin stroke that is not dark stays");
    check(has(40, 6, kRuby) && has(41, 6, kRuby), "and so does a small red stone, which is full and not bright");
    int count = 0;
    bool all_right = true;
    drawing.outlines.each([&](size_t line, size_t owner) {
        count++;
        all_right = all_right && drawing.lines[line] > 0 && drawing.lines[owner] == 0 && drawing.pixels[line] == drawing.pixels[owner];
    });
    check(count == 4 * 19 && all_right, "every pixel of it knows to which one it belongs");

    Drawing spot;
    spot.fill(20, 20, 24, 21, kBlood);
    spot.fill(10, 20, 13, 21, kDarkBlood);
    spot.fill(20, 30, 23, 32, kEye);
    spot.fill(30, 20, 31, 24, 0xff10102a);
    spot.take();
    check(spot.pixels[Drawing::at(21, 20)] == kBlood && spot.lines[Drawing::at(21, 20)] == 0, "a drop of blood stays red");
    check(spot.pixels[Drawing::at(11, 20)] == kDarkBlood && spot.lines[Drawing::at(11, 20)] == 0, "and so does the darker red in it");
    check(spot.pixels[Drawing::at(21, 30)] == kEye && spot.lines[Drawing::at(21, 30)] == 0, "the dark half of a red eye stays");
    check(spot.lines[Drawing::at(30, 22)] > 0, "a line that is only a little red goes away");

    // A skull, with nothing around its outline
    Drawing skull;
    std::fill(skull.pixels.begin(), skull.pixels.end(), 0u);
    std::fill(skull.hands.begin(), skull.hands.end(), Matter::kBone);
    skull.fill(10, 10, 24, 24, kBlack);
    skull.fill(11, 11, 23, 23, kSand);
    skull.fill(13, 14, 16, 16, kBlack);
    skull.take();
    check(skull.lines[Drawing::at(10, 16)] > 0 && skull.pixels[Drawing::at(10, 16)] == kSand, "a skull loses the line around it");
    check(skull.lines[Drawing::at(14, 15)] == 0 && skull.pixels[Drawing::at(14, 15)] == kBlack, "and not its eyes");

    Drawing sign;
    sign.fill(10, 20, 30, 21, kBlack);
    std::fill(sign.hands.begin(), sign.hands.end(), Hand::kClear);
    sign.take();
    check(sign.pixels[Drawing::at(20, 20)] == kBlack && sign.lines[Drawing::at(20, 20)] == 0, "what one must be able to read keeps its lines");

    Drawing shelf;
    shelf.fill(20, 10, 21, 30, kBlack);
    std::fill(shelf.hands.begin(), shelf.hands.end(), Hand::kShelf);
    shelf.take();
    check(shelf.pixels[Drawing::at(20, 20)] == kBlack && shelf.lines[Drawing::at(20, 20)] == 0, "and between things on a shelf it stays dark");

    // A line pixel next to an identical-colour border pixel keeps lines == 0 when unchanged.
    Drawing edge;
    edge.fill(0, 8, 3, 12, kBlack);
    edge.fill(2, 20, 3, 24, kBlack);
    edge.take();
    check(edge.pixels[Drawing::at(2, 10)] == kBlack && edge.lines[Drawing::at(2, 10)] == 0, "an unchanged border-adjacent dark pixel leaves no line mark");
    check(edge.pixels[Drawing::at(2, 22)] == kSand && edge.lines[Drawing::at(2, 22)] > 150, "a border-adjacent black stroke still takes the brighter neighbour");
#if defined(__3DS__)
    {
        // ColourBands (32-row bands) + ByteBands (64-row bands) match flat Outlines bit-for-bit across band boundaries.
        Drawing ref;
        ref.fill(8, 28, 36, 36, kBlack);
        ref.fill(10, 30, 34, 34, kDust);
        ColourBands banded;
        ByteBands hands_b, lines_b, seams_b;
        banded.assign_rows(kSide, kSide, 0);
        hands_b.assign_rows(kSide, kSide, 0);
        for (int y = 0; y < kSide; ++y) {
            std::copy_n(&ref.pixels[static_cast<size_t>(y * kSide)], kSide, banded.row(static_cast<size_t>(y)));
            std::copy_n(&ref.hands[static_cast<size_t>(y * kSide)], kSide, hands_b.row(static_cast<size_t>(y)));
        }
        ref.take();
        Outlines banded_out;
        banded_out.look_at(banded, kSide);
        banded_out.find(hands_b, kSide);
        banded_out.take_found(banded, hands_b, kSide, lines_b);
        banded_out.find_seams(kSide, seams_b);
        bool same = lines_b.size() == ref.lines.size() && seams_b.size() == ref.seams.size();
        for (size_t i = 0; same && i < ref.pixels.size(); ++i) {
            same = same && banded[i] == ref.pixels[i] && lines_b[i] == ref.lines[i] && seams_b[i] == ref.seams[i];
        }
        check(same, "3DS ColourBands and ByteBands match flat Outlines bit-for-bit across band boundaries");
    }
#endif
}

// Four rows of stones with joints, which are only a little darker.
Drawing wall(uint8_t hand) {
    Drawing drawing;
    std::fill(drawing.hands.begin(), drawing.hands.end(), hand);
    for (int row = 0; row < 6; row++) {
        drawing.fill(0, row * 8, kSide, row * 8 + 1, kDust);
        for (int x = row % 2 * 6; x < kSide; x += 12) drawing.fill(x, row * 8, x + 1, row * 8 + 7, kDust);  // the joint ends a pixel above the next row
    }
    drawing.take();
    OwnTones().find(drawing.seams, drawing.hands, kSide, {3, 0, 0, nullptr}, drawing.tones);
    return drawing;
}

void test_tones() {
    const Drawing stones = wall(Matter::kStone), again = wall(Matter::kStone), cloth = wall(Matter::kCloth);
    std::vector<double> means;
    double most = 0;
    for (int row = 1; row < 5; row++) {
        for (int x = 12 + row % 2 * 6; x + 12 < kSide - 1; x += 12) {
            double sum = 0, least = 255, largest = 0;
            for (int i = 0; i < 6 * 10; i++) {
                const double tone = stones.tones[Drawing::at(x + 1 + i % 10, row * 8 + 1 + i / 10)];
                sum += tone;
                least = std::min(least, tone);
                largest = std::max(largest, tone);
            }
            means.push_back(sum / 60);
            most = std::max(most, largest - least);
        }
    }
    const auto [darkest, brightest] = std::minmax_element(means.begin(), means.end());
    check(means.size() >= 6 && *brightest - *darkest > 8, "stones beside each other have tones of their own, although their joints have gaps");
    check(*brightest < 128 * 1.4 && *darkest > 128 / 1.4, "and none of them looks like another colour");
    check(most > 1 && most < 60, "each of them is a little uneven");
    check(stones.tones == again.tones, "the same room always looks the same");
    check(std::all_of(cloth.tones.begin(), cloth.tones.end(), [](uint8_t tone) { return tone == OwnTones::kSame; }), "cloth has none");
}

// Two tables of two times two tiles stand in a picture, and beside them two tiles that have nothing to do with each other.
void test_things() {
    constexpr uint32_t kTable = 1000, kNext = Sheet::kColumns, kOther = 5000;
    constexpr int kColumns = kSide / kTile;
    ThingTiles things;
    things.clear(kColumns, kColumns);
    const auto put = [&](int column, int row, uint32_t first, int across) {
        for (int i = 0; i < 4; i++) things.put(column + i % 2, row + i / 2, first + static_cast<uint32_t>(i % 2 * across) + static_cast<uint32_t>(i / 2) * kNext);
    };
    put(0, 0, kTable, 1);
    put(2, 0, kTable, 1);
    things.put(4, 0, kOther);
    things.put(5, 0, kOther + 7);
    things.put(0, 3, kOther | kTileMirrored);
    things.put(1, 3, (kOther - 1) | kTileMirrored);
    things.put(3, 3, kOther | kTileTurned);
    things.put(4, 3, (kOther - kNext) | kTileTurned);
    things.find();
    check(things.first(1, 1) == 0 && things.first(3, 1) == 2, "a table is one thing, and the one beside it another");
    check(things.first(4, 0) == 4 && things.first(5, 0) == 5 && things.first(2, 4) == ThingTiles::kNone, "what does not go on with a drawing is another thing");
    check(things.first(1, 3) == 3 * kColumns && things.first(4, 3) == 3 * kColumns + 3, "and one goes on where it is mirrored or turned");

    // They have a board across the middle.
    Drawing drawing;
    std::fill(drawing.hands.begin(), drawing.hands.end(), Matter::kWood);
    for (const int left : {0, 16}) {
        drawing.fill(left, 0, left + 16, 16, kBlack);
        drawing.fill(left + 1, 1, left + 15, 7, kSky);
        drawing.fill(left + 1, 8, left + 15, 15, kSky);
    }
    drawing.outlines.look_at(drawing.pixels, kSide);
    drawing.outlines.find(drawing.hands, kSide);
    drawing.outlines.find_seams(kSide, drawing.seams);
    OwnTones().find(drawing.seams, drawing.hands, kSide, {3, 0, 0, &things}, drawing.tones);
    bool is_same = true, is_even = true;
    for (int i = 0; i < 12 * 4; i++) {
        const int x = 2 + i % 12, y = 2 + i / 12;
        is_same = is_same && drawing.tones[Drawing::at(x, y)] == drawing.tones[Drawing::at(x + 16, y)];
        is_even = is_even && std::abs(drawing.tones[Drawing::at(x, y)] - drawing.tones[Drawing::at(8, 4)]) < 12;
    }
    check(is_same && drawing.tones[Drawing::at(8, 4)] != drawing.tones[Drawing::at(8, 11)], "two tables that look the same have the same tones, and their boards different ones");
    check(is_even, "without stains");

    // A dot in a plate is no joint.
    Drawing plate;
    plate.fill(20, 20, 22, 22, kDust);
    plate.fill(8, 30, 40, 31, kDust);
    plate.take();
    check(plate.seams[Drawing::at(20, 20)] == Outlines::kNoSeam && plate.seams[Drawing::at(20, 30)] == Outlines::kDarkSeam, "a dot in a plate does not part it, and a joint does");
}

// Each matter has a structure of its own, none is lighter or darker as a whole than the drawing, and it goes on past the edges of its square.
void test_structures() {
    constexpr int kTexels = 96, kMore = 2;
    const FineStructures structures(kTexels, kMore);
    bool goes_on = true, is_even = true, differs = true;
    std::vector<double> most(FineStructures::kKinds);
    for (int number = 0; number < FineStructures::kKinds; number++) {
        const auto kind = static_cast<FineStructures::Kind>(number);
        double sum = 0, apart = 0;
        for (int i = 0; i < kTexels; i++) {
            for (int margin = 0; margin < kMore; margin++) {
                const FineStructures::Texel left = *structures.at(kind, -1 - margin, i), right = *structures.at(kind, kTexels - 1 - margin, i);
                const FineStructures::Texel above = *structures.at(kind, i, kTexels + margin), below = *structures.at(kind, i, margin);
                goes_on = goes_on && left.high == right.high && left.tone == right.tone && above.high == below.high && above.tone == below.tone;
            }
            for (int j = 0; j < kTexels; j++) {
                const FineStructures::Texel texel = *structures.at(kind, i, j), other = *structures.at(static_cast<FineStructures::Kind>((number + 1) % FineStructures::kKinds), i, j);
                sum += texel.tone;
                most[static_cast<size_t>(number)] = std::max(most[static_cast<size_t>(number)], std::fabs(texel.tone - 1.0));
                apart += std::fabs(texel.high - other.high) + 20 * std::fabs(texel.tone - other.tone);
            }
        }
        is_even = is_even && std::fabs(sum / (kTexels * kTexels) - (number == FineStructures::kFibres || number == FineStructures::kStaves ? 0.9 : 1)) < 0.06;
        differs = differs && apart / (kTexels * kTexels) > 0.5;
    }
    check(goes_on, "a structure goes on past the edges of its square");
    check(is_even, "and as a whole it is as bright as the drawing, wood a little darker");
    check(differs, "each matter has one of its own");
    check(*std::max_element(most.begin(), most.end()) < 0.75 && most[FineStructures::kUneven] == 0, "none hides what is drawn");
}

struct Texel {
    double across, down, high, tone;
};
Texel texel_of(uint32_t texel) {
    const auto way = [](uint32_t byte) { return (static_cast<double>(byte & 255) - 128) / 254 * 2 * SkinPainter::kReach; };
    return {way(texel), way(texel >> 8), static_cast<double>(texel >> 16 & 255), static_cast<double>(texel >> 24) / 128};
}

SkinPainter::Patch patch_of(const Drawing& drawing, int left, int top) {
    SkinPainter::Patch patch;
    for (int i = 0; i < SkinPainter::kPixels; i++) {
        const size_t from = Drawing::at(left - SkinPainter::kAround + i % SkinPainter::kSide, top - SkinPainter::kAround + i / SkinPainter::kSide);
        patch.colours[i] = drawing.pixels[from];
        patch.hands[i] = drawing.hands[from];
        patch.lines[i] = drawing.lines[from];
    }
    return patch;
}

void test_painter() {
    for (const int fine : {2, 3}) {
        const std::string name = std::to_string(fine) + " texels a pixel: ";
        SkinPainter painter(fine);
        const int side = painter.side();
        std::vector<uint32_t> cell(static_cast<size_t>(side * side));
        const auto at = [&](int x, int y) { return texel_of(cell[static_cast<size_t>(y * side + x)]); };

        Drawing plain;
        plain.take();
        painter.paint(patch_of(plain, 16, 16), 0, 0, cell.data(), side);
        double far = 0, uneven = 0;
        for (const uint32_t texel : cell) {
            const Texel there = texel_of(texel);
            far = std::max({far, std::fabs(there.across), std::fabs(there.down)});
            uneven = std::max(uneven, std::fabs(there.high - 128));
        }
        check(far < 0.02, name + "where there is one colour it is read where it is");
        check(uneven > 1 && uneven < 100, name + "and still it is not smooth");

        // Two colours meet in the middle of the cell, and nothing is read from between them.
        Drawing halves;
        halves.fill(20, 0, kSide, kSide, kSky);
        halves.take();
        painter.paint(patch_of(halves, 16, 16), 0, 0, cell.data(), side);
        bool is_clean = true;
        for (int i = 0; i < side * side; i++) {
            const double x = 16 + (i % side + 0.5) / fine, from = x + at(i % side, i / side).across;
            if (std::fabs(x - 20) > 1.0 / fine) is_clean = is_clean && (x < 20 ? from <= 19.55 : from >= 20.45);
        }
        check(is_clean, name + "an edge between two colours is clean");

        Drawing line;
        line.fill(0, 19, kSide, 20, kBlack);
        line.take();
        painter.paint(patch_of(line, 16, 16), 0, 0, cell.data(), side);
        double in = 0, beside = 0;
        for (int x = 0; x < side; x++) {
            in += at(x, 3 * fine + fine / 2).tone / side;
            beside += at(x, 6 * fine).tone / side;
        }
        check(in < 0.75 && beside > 0.97, name + "a line is a groove in a darker tone");
        check(at(side / 2, 3 * fine + fine / 2).high + 5 < at(side / 2, 6 * fine).high, name + "that lies deeper");

        std::vector<uint32_t> cracked = cell;
        SkinPainter::Patch patch = patch_of(plain, 16, 16);
        painter.paint(patch, 0, 0, cell.data(), side);
        patch.crack = 3;
        painter.paint(patch, 0, 0, cracked.data(), side);
        int darker = 0;
        for (size_t i = 0; i < cell.size(); i++) darker += texel_of(cracked[i]).tone < texel_of(cell[i]).tone - 0.1;
        check(darker > fine && darker < side * side / 5, name + "a crack is thin");

        // The fourth and the fifth row of pixels are iron, and the drawing shows nothing of it.
        patch.crack = 0;
        std::fill(std::begin(patch.hands), std::end(patch.hands), Hand::kStaves);
        std::fill_n(patch.hands + (SkinPainter::kAround + 3) * SkinPainter::kSide, 2 * SkinPainter::kSide, Hand::kBand);
        painter.paint(patch, 0, 0, cell.data(), side);
        double iron = 0, wood = 0, higher = 0;
        for (int x = 0; x < side; x++) {
            iron += at(x, 4 * fine).tone / side;
            wood += at(x, 7 * fine).tone / side;
            higher += (at(x, 4 * fine).high - at(x, 7 * fine).high) / side;
        }
        check(iron < 0.7 * wood && higher > 5, name + "iron bands are dark and stand out");

        std::fill(std::begin(patch.hands), std::end(patch.hands), Hand::kClear);
        painter.paint(patch, 0, 0, cell.data(), side);
        check(std::all_of(cell.begin(), cell.end(), [&](uint32_t texel) { return texel == cell[0]; }), name + "what one must be able to read gets no structure");

        painter.paint_squares(cell.data(), side);
        check(std::fabs(at(0, 0).across - (0.5 - 0.5 / fine)) < 0.02 && std::fabs(at(fine - 1, 0).across + (0.5 - 0.5 / fine)) < 0.02, name + "in a cell of squares all of a pixel is read in its middle");
    }
}

// The lighter qualities don't ask how high something is, so it has its light already. And two bytes are enough for them.
void test_light() {
    Drawing drawing;
    drawing.fill(18, 18, 22, 22, kDust);
    drawing.take();
    SkinPainter plain(2), lit(2, true);
    const int side = plain.side();
    std::vector<uint32_t> before(static_cast<size_t>(side * side)), after = before;
    plain.paint(patch_of(drawing, 16, 16), 0, 0, before.data(), side);
    lit.paint(patch_of(drawing, 16, 16), 0, 0, after.data(), side);
    const auto brighter = [&](int x, int y) {
        const size_t place = static_cast<size_t>(y * side + x);
        return texel_of(after[place]).tone / texel_of(before[place]).tone;
    };
    // The dark square lies deeper, so its sides at the top and left are in the shade and the others in the light.
    double shade = 0, light = 0;
    for (int i = 5; i < 11; i++) {
        shade += (brighter(i, 4) + brighter(4, i)) / 12;
        light += (brighter(i, 11) + brighter(11, i)) / 12;
    }
    check(shade < 0.95 && light > shade + 0.1, "light falls from the top left onto what lies deep");
    check(small_texel(SkinPainter::kLevel) == (16 << 11 | 32 << 5 | 16), "what changes nothing changes nothing in two bytes");
    bool is_square = true;
    for (int x = 0; x < SkinPainter::kMostFine; x++) {
        const int way = small_texel(SkinPainter::square(x, 0, SkinPainter::kMostFine)) >> 11;
        is_square &= std::fabs((x + 0.5) / SkinPainter::kMostFine + (way - 16) * 0.11667 - 0.5) < 0.06;
    }
    check(is_square, "and a pixel that stays as it is is read in its middle");
    bool is_close = true;
    for (uint32_t byte = 1; byte < 256; byte++) {
        const int small = small_texel(byte | byte << 8 | byte << 24), wide = small >> 11, down = small & 31, tone = small >> 5 & 63;
        is_close = is_close && wide == down && std::fabs((wide - 16) / 15.0 - (static_cast<double>(byte) - 128) / 127) < 0.04;
        const double wanted = std::clamp(byte / 128.0, 1 / 3.0, 1 + 31 / 48.0);
        is_close = is_close && std::fabs(1 + (tone - 32) / 48.0 - wanted) < 0.012;
    }
    check(is_close, "and everything else nearly the same");
    bool all_come_back = true;
    for (int tone = 0; tone < 64; tone++) {
        const uint16_t small = static_cast<uint16_t>(16 << 11 | tone << 5 | 16);
        all_come_back = all_come_back && small_texel(wide_texel(small)) == small;
    }
    check(all_come_back, "what is bright in two bytes is as bright in four");
}

// What is built of plain bodies shows the same structures (view/made_pictures.h).
void test_grain() {
    const Pixels grain = make_grain();
    const auto at = [&](int x, int y, int channel) { return static_cast<int>(grain.rgba[static_cast<size_t>((y * grain.width + x) * 4 + channel)]); };
    bool is_even = true, is_endless = true, is_seen = true;
    for (int channel = 0; channel < 4; channel++) {
        double sum = 0, spread = 0, edge = 0, inside = 0;
        for (int y = 0; y < kPatternSide; y++) {
            for (int x = 0; x < kPatternSide; x++) {
                sum += at(x, y, channel);
                spread += std::abs(at(x, y, channel) - 128);
            }
            edge += std::abs(at(kPatternSide - 1, y, channel) - at(0, y, channel));
            inside += std::abs(at(kPatternSide / 4, y, channel) - at(kPatternSide / 4 + 1, y, channel));
        }
        constexpr double kPixels = kPatternSide * kPatternSide;
        is_even = is_even && std::fabs(sum / kPixels - 127.5) < 1;
        is_seen = is_seen && spread / kPixels > 7 && spread / kPixels < 20;
        is_endless = is_endless && edge < inside * 2;
    }
    check(is_even, "the grain of plain bodies makes them neither lighter nor darker");
    check(is_seen, "every matter shows as much of it as the others");
    check(is_endless, "and it goes on past its edge");
}

void test_store() {
    constexpr uint64_t kStones = 1000, kBoards = 5000;
    SkinStore store;
    store.open(2, false);
    Drawing drawing;
    drawing.fill(18, 18, 22, 22, kDust);
    drawing.take();
    SkinPainter::Patch* patch = nullptr;
    const auto ask = [&](uint64_t what, int column, int row) {
        const int cell = store.find(what, column, row, patch);
        if (patch) *patch = patch_of(drawing, 16, 16);
        return cell;
    };
    const int one = ask(kStones, 0, 0), other = ask(kStones, 1, 0), boards = ask(kBoards, 0, 0);
    check(one != other && other != boards && patch, "every drawing has a cell for each place in the pattern");
    check(ask(kStones, SkinPainter::kPeriod, 0) == one && !patch, "which is asked for once");
    check(store.shown(one) == SkinStore::kSquares && !store.has_drawing(one), "before one is painted there are squares");
    store.paint(other);
    check(store.shown(other) == other && store.shown(one) == other && store.has_drawing(one), "one that is painted stands in for others with the same drawing");
    check(store.shown(boards) == SkinStore::kSquares, "but not for another drawing");
    store.paint(one);
    const int area = store.painter()->side() * store.painter()->side();
    check(store.shown(one) == one && store.shown(other) == other, "until they are painted, too");
    check(!std::equal(store.texels(one), store.texels(one) + area, store.texels(other)), "and no two of them are the same");
    uint32_t* texels = nullptr;
    const int ready = store.find_painted(77, texels);
    check(texels && store.is_painted(ready) && store.find_painted(77, texels) == ready && !texels, "it takes cells that somebody else has painted");

    // Without two of them
    const std::vector<uint32_t> was(store.texels(one), store.texels(one) + area);
    const int waits = ask(kBoards, 1, 0), last = ask(kStones, 2, 0);
    std::vector<bool> stays(static_cast<size_t>(store.count()), true);
    stays[static_cast<size_t>(other)] = stays[static_cast<size_t>(boards)] = false;
    const std::vector<int> now = store.keep(stays);
    const auto number = [&](int cell) { return now[static_cast<size_t>(cell)]; };
    check(store.count() == 5 && number(other) == SkinStore::kSquares && number(boards) == SkinStore::kSquares, "some of them can go");
    check(ask(kStones, 0, 0) == number(one) && !patch && std::equal(was.begin(), was.end(), store.texels(number(one))), "the others are still there");
    check(ask(kBoards, 1, 0) == number(waits) && !patch && !store.has_drawing(number(waits)) && store.shown(number(waits)) == SkinStore::kSquares, "also those that wait");
    check(store.shown(number(last)) == number(one) && store.find_painted(77, texels) == number(ready) && !texels, "and stand in for each other");
    store.paint(number(waits));
    check(ask(kBoards, 0, 0) == store.count() - 1 && patch && store.shown(store.count() - 1) == number(waits), "one that is gone comes back when somebody asks for it");
    store.forget();
    check(store.count() == 1 && store.is_painted(SkinStore::kSquares), "when it forgets them the squares are still there");
}

}  // namespace

int main() {
    test_lines();
    test_tones();
    test_things();
    test_structures();
    test_painter();
    test_light();
    test_grain();
    test_store();
    return result();
}
