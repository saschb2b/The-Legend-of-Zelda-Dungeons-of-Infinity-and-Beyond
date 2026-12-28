#include "view/pot_paint.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/mood.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kBallWide = 6;             // half the pot, where the slip runs down
constexpr double kTexels = 4;               // of the fine ones for a pixel on its outside
constexpr double kPieceLong = PotPaint::kAround / kTexels;

double softly(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
double mix(double from, double to, double part) { return from + (to - from) * part; }
Colour mixed(const Colour& from, const Colour& to, double part) { return from + (to - from) * static_cast<float>(std::clamp(part, 0.0, 1.0)); }
Colour of(int red, int green, int blue) { return {static_cast<float>(red) / 255, static_cast<float>(green) / 255, static_cast<float>(blue) / 255}; }
// From 1 inside of an edge to 0 outside, where `past` is so far outside
double within(double past, double soft) { return 1 - softly(past / soft + 0.5); }
double apart(double angle, double from) {
    const double way = angle - from;
    return way - std::floor(way + 0.5);
}

// The three colours of the game's drawing, each darker than the one above it, and what one sees where the clay is bare.
const Colour gold_glaze() { return of(203, 149, 44); }
const Colour pale_slip() { return of(170, 120, 78); }
const Colour glazed_clay() { return of(121, 73, 63); }  // browner than in the drawing: in the cool shade of a dungeon that would look like wine
const Colour raw_clay() { return of(122, 78, 72); }
const Colour groove() { return of(70, 44, 42); }  // dark glaze has run together there
const Colour bare_clay() { return of(139, 92, 78); }
const Colour inner_clay() { return of(126, 86, 70); }
const Colour opened_clay() { return of(118, 80, 64); }  // the same in the light
const Colour broken_clay() { return of(140, 104, 82); }  // the palest of a piece, but darker than what one can pick up

}  // namespace

// What one texel shows. Glazed clay has a smooth surface, and raw clay lies below that.
struct PotPaint::Clay {
    Colour colour;
    double glazed = 0;  // how much of the glaze is there
    double thick = 0;   // The same, but it gets thinner towards its end, and never has a wall there.
    double high = 0;    // of its structure, from -1 to 1
};

// What is the pot's own, the same for all of its picture. Its numbers go on where that closes around the pot.
struct PotPaint::Own {
    Own(int floor, int number)
        : kind(PotKind::of(floor, number)), streaks(12, 97, 900 + floor * 16 + number), patches(9, 23, 1200 + floor * 16 + number), grains(128, 101, 1500 + floor * 16 + number), wide(5, 11, 1800 + floor * 16 + number) {
        const auto own = [&](int which) { return chance(floor * 16 + number, which, 2100); };
        const double from = own(0);
        for (int i = 0; i < kind.tongues; i++) {
            const double half = mix(0.50, 0.78, own(30 + i));
            tongues[i] = {(i + 0.36 * (own(10 + i) - 0.5)) / kind.tongues + from, half, mix(0.8, 2.2, own(50 + i)), own(70 + i) < 0.34 ? mix(0.10, 0.22, own(90 + i)) : 0};
        }
        phase = own(1);
        waves = 6 + static_cast<int>(own(2) * 4);
        carved = mix(4.05, 4.55, own(3));
        const auto fired = [&](const Colour& colour, int which, double bright, double warm) {
            const double much = 1 + bright * (2 * own(which) - 1), redder = warm * (2 * own(which + 1) - 1);
            return Colour{static_cast<float>(colour.red * much * (1 + redder)), static_cast<float>(colour.green * much), static_cast<float>(colour.blue * much * (1 - 1.6 * redder))};
        };
        slip = fired(pale_slip(), 110, 0.07, 0.035);
        raw = fired(raw_clay(), 112, 0.10, 0.035);
        red = fired(glazed_clay(), 112, 0.10, 0.035);
        gold = fired(gold_glaze(), 114, 0.045, 0.020);
    }
    static constexpr int kMostTongues = 10;
    struct Tongue {
        double at = 0, half = 0, long_ = 0, drop = 0;
    } tongues[kMostTongues];
    const PotKind kind;
    Colour slip, raw, red, gold;  // No two came out of the kiln in quite the same colours.
    double phase = 0, carved = 0;
    int waves = 8;
    const NoiseField streaks, patches, grains, wide;
    // From -1 to 1. `rows` are cells for a pixel of the way.
    static double at(const NoiseField& field, int around, double angle, double way, double rows) { return 2 * field.at((angle - std::floor(angle)) * around, (way + 2) * rows) - 1; }
    double streak(double angle, double way) const { return at(streaks, 12, angle, way, 2.6); }  // brushed and turned: long around it, and narrow
    double patch(double angle, double way) const { return at(patches, 9, angle, way, 0.45); }
    double grain(double angle, double way) const { return at(grains, 128, angle, way, 4); }
    double broad(double angle, double way) const { return at(wide, 5, angle, way, 0.22); }
};

// What is the same from its foot to its lip at one place around it
struct PotPaint::Column {
    Column(const Own& own, double at) : angle(at) {
        const PotKind& kind = own.kind;
        edge = PotLine::kEdge + kind.edge + 0.07 * std::sin(2 * kPi * (3 * angle + own.phase)) + 0.05 * own.broad(angle, 7);
        belt_top = 9.55 + 0.10 * own.broad(angle, 11);
        gold_from = PotLine::kGold - 0.10 * own.broad(angle, 1);
        gold_to = PotLine::kMouth + 0.42 + 0.14 * own.broad(angle, 5);
        low = own.broad(angle, 2);
        const double hand = own.carved + 0.10 * own.broad(angle, 3);
        constexpr double kLinesApart = 0.62;
        if (kind.carving == PotKind::kWave) lines[0] = lines[1] = hand + 0.42 * std::sin(2 * kPi * (own.waves * angle + own.phase));
        if (kind.carving == PotKind::kTwoLines) lines[0] = hand - kLinesApart / 2, lines[1] = hand + kLinesApart / 2;
        constexpr double kNear = 2.2;  // Further away none of them is felt.
        for (int i = 0; i < kind.tongues && count < kMostNear; i++) {
            const double aside = apart(angle, own.tongues[i].at) * 2 * kPi * kBallWide;
            if (std::fabs(aside) < kNear) near[count++] = {aside, &own.tongues[i]};
        }
    }
    double angle, edge, belt_top, gold_from, gold_to, low;
    double lines[2] = {-9, -9};
    static constexpr int kMostNear = 4;
    struct Near {
        double aside = 0;
        const Own::Tongue* tongue = nullptr;
    } near[kMostNear];
    int count = 0;
};

PotPaint::PotPaint(int floor, bool fine) : floor_(floor), coarse_(fine ? 1 : 2) {}

// --- The clay --------------------------------------------------------------------------------------------------------

// How far below the end of the slip a place lies. All of that ran down while the pot stood, so the clay between two tongues is round at its upper end.
double PotPaint::below_slip(const Column& column, double way) {
    constexpr double kRound = 0.55;
    const double down = column.edge - way;
    double past = down;
    if (past < -1.5 || past > 3.5) return past;
    for (int i = 0; i < column.count; i++) {
        const Own::Tongue& tongue = *column.near[i].tongue;
        const double aside = column.near[i].aside, reach = tongue.long_ - tongue.half, narrow = tongue.half * (1 - 0.16 * std::clamp(down / tongue.long_, 0.0, 1.0));
        const double one = std::min(std::hypot(aside, std::max(down - reach, 0.0)) - narrow, tongue.drop > 0 ? std::hypot(aside, down - reach + 0.05) - tongue.half - tongue.drop : 99.0);
        const double meets = std::max(kRound - std::fabs(past - one), 0.0) / kRound;
        past = std::min(past, one) - meets * meets * kRound / 4;
    }
    return past;
}

PotPaint::Clay PotPaint::clay_at(const Own& own, const Column& column, double way) const {
    const PotKind& kind = own.kind;
    const double angle = column.angle, soft = 0.5 * coarse_ / kTexels + 0.12;  // the edges between two of them
    const double grain = own.grain(angle, way), patch = own.patch(angle, way);
    // The fingers of the potter went up in a spiral while it turned.
    const double ring = std::sin(2 * kPi * (way * 0.95 + angle) + 1.1 * patch) * (0.62 + 0.38 * own.broad(angle + 0.3, way));
    Clay clay;
    if (way > kOutsideEnds - 0.001) {
        // It gets darker towards its bottom, which nobody sees from above. The coarse shape has that right there.
        const double deep = softly((way - kOutsideEnds) / (coarse_ == 1 ? 5.5 : 0.6));
        clay.colour = mixed(inner_clay(), of(20, 13, 13), 0.96 * deep) * static_cast<float>(1 + 0.05 * ring + 0.04 * grain);
        clay.high = 0.5 * ring;
        return clay;
    }
    const bool is_inside = way > PotLine::kMouth;
    const double past = is_inside ? way - column.gold_to : below_slip(column, way);
    clay.glazed = within(past, soft);
    clay.thick = is_inside ? within(past, 1) : within(past + 0.15, 1.1);
    double high = 0, smooth = 0;
    Colour raw, glaze;
    if (clay.glazed < 1) {
        raw = is_inside ? inner_clay() * static_cast<float>(1 + 0.04 * grain) : own.raw * static_cast<float>(1 + 0.045 * ring + 0.035 * grain + 0.05 * patch);
        high = 0.62 * ring + 0.12 * grain;
    }
    if (clay.glazed < 1 && !is_inside) {
        // Its foot stood in the fire.
        raw = raw * static_cast<float>(1 - 0.20 * within(way - 1.1 - 0.4 * patch, 1.6));
        constexpr double kHalf = 0.17;
        const double line = std::min(std::fabs(way - column.lines[0]), std::fabs(way - column.lines[1])), cut = within(line - kHalf, 0.20 + 0.10 * coarse_);
        raw = raw * static_cast<float>(1 - 0.24 * cut);
        high -= 1.1 * cut;
        if (kind.cloud >= 0) {
            // Smoke, as dark as the clay is in the shade
            const double far = std::hypot(apart(angle, kind.cloud) * 2 * kPi * kBallWide / 3.0, (way - 4.4) / 1.9) + 0.22 * patch;
            raw = mixed(raw, of(78, 56, 56), 0.72 * within(far - 0.62, 0.95));
        }
    }
    if (clay.glazed > 0) {
        // Brushed round the turning pot, thicker where it ended
        const double streak = own.streak(angle, way), brushed = 0.6 * streak + 0.4 * std::sin(2 * kPi * (way * 1.7 + 0.4 * streak));
        const double gold_from = column.gold_from - 0.16 * std::max(streak, 0.0), gilded = is_inside ? 1 : within(gold_from - way, soft), thick = within(-past - 0.55, 0.7) * (1 - gilded);
        if (gilded < 1) {
            // The clay over the belt, below the lip: glazed as well, and dark in the groove. That begins right over the belt, because from above the lip hides most of it.
            const Colour red = mixed(own.red * static_cast<float>(1 + 0.05 * patch + 0.03 * brushed), groove(), within(std::fabs(way - 11.0) - 0.95, 0.6));
            glaze = mixed(red, own.slip * static_cast<float>(1 + 0.040 * brushed + 0.030 * patch + 0.045 * thick), within(way - column.belt_top - 0.16 * streak, soft + 0.22));
        }
        // Gold covers the upper half of the lip, and a little of its inner side.
        if (gilded > 0) glaze = mixed(glaze, own.gold * static_cast<float>(1 + 0.035 * brushed + 0.045 * patch - 0.10 * within(way - gold_from - 0.25, 0.5)), gilded);
        // It has flowed over the rings, so little is left of them. At its end it stands a little higher.
        smooth = 0.10 * ring + 0.10 * brushed + 0.35 * thick;
    }
    const auto is_bare = [&](const Colour& colour, double gone, double left) {
        glaze = mixed(glaze, colour, gone);
        raw = mixed(raw, colour, gone);
        clay.glazed *= 1 - gone;
        clay.thick *= 1 - left * gone;
    };
    const bool is_lip = way > 12;
    if (is_lip && kind.bald >= 0) {
        const double far = std::hypot(apart(angle, kind.bald) * 2 * kPi * 3.5 / 0.85, (way - 13.85) / 0.55) + 0.45 * own.streak(angle, way * 0.5) + 0.30 * patch;
        is_bare(bare_clay(), within(far - 0.80, 0.55 + 0.15 * coarse_), 0.7);
    }
    if (is_lip && kind.chip >= 0) {
        const double far = std::hypot(apart(angle, kind.chip) / PotKind::kChipHalf, (way - 13.35) / 0.72) + 0.20 * grain;
        is_bare(broken_clay() * static_cast<float>(0.90 + 0.10 * grain), within(far - 0.95, 0.30 + 0.15 * coarse_), 0.8);
    }
    clay.colour = mixed(raw, glaze, clay.glazed);
    clay.high = mix(high, smooth, clay.glazed);
    if (kind.crack >= 0 && way < 13.7 && way > 9.75) {
        // It went its own way through the wall, and never forked.
        const double from = 13.7 - way, wanders = 0.30 * std::sin(from * 1.9 + own.phase * 6) + 0.16 * std::sin(from * 4.7 + own.phase * 11);
        const double aside = std::fabs(apart(angle, kind.crack) * 2 * kPi * PotLine::at(way).wide - wanders);
        const double open = within(aside - 0.09, 0.16 + 0.10 * coarse_) * within(9.95 + 1.4 * own.phase - way, 0.5);
        clay.colour = mixed(clay.colour, of(82, 50, 46), 0.75 * open);
        clay.high -= 0.8 * open;
    }
    touch(own, column, way, clay);
    return clay;
}

// What years on its floor have left on it, as another colour and another shine. On its raw half all of that is darker than the slip, or it had a second belt.
void PotPaint::touch(const Own& own, const Column& column, double way, Clay& clay) const {
    enum Floor { kBasement = 2, kPrison = 3, kSewers = 5, kVillage = 6, kRuins = 8, kTemple = 9 };
    if (floor_ == 1) return;
    const double angle = column.angle, patch = own.patch(angle + 0.37, way), broad = own.broad(angle + 0.61, way), grain = own.grain(angle, way), raw = 1 - clay.glazed;
    const auto lies = [&](const Colour& colour, double much) { clay.colour = mixed(clay.colour, colour, much); };
    const auto darker = [&](double much) { clay.colour = clay.colour * static_cast<float>(1 - much); };
    switch (floor_) {
        case kBasement: {
            const double line = 4.35 + 0.45 * column.low + 0.12 * patch;
            darker(0.20 * within(way - line, 0.7) * raw);
            lies(of(141, 112, 98), 0.55 * within(std::fabs(way - line - 0.1) - 0.12, 0.35) * raw * (0.75 + 0.25 * grain));
            break;
        }
        case kPrison: {
            // Rubbed by many hands, and greasy where it bulges
            const double held = within(std::fabs(way - 7.2) - 1.0, 1.8) * softly(0.75 + 0.6 * patch);
            lies(of(118, 84, 62), 0.26 * held * clay.glazed);
            darker(0.08 * raw);
            clay.thick *= 1 - 0.42 * held;
            break;
        }
        case kSewers: {
            const double line = 4.55 + 0.30 * column.low + 0.10 * patch;
            lies(of(84, 74, 56), 0.34 * within(way - line, 0.5) * raw);
            lies(of(72, 68, 46), 0.62 * within(std::fabs(way - line) - 0.13, 0.32) * raw * (0.8 + 0.2 * grain));
            break;
        }
        case kVillage: {
            darker(0.09 * raw);  // The sun there makes it bright enough.
            const double held = within(std::fabs(way - 7.4) - 0.8, 1.6) * softly(0.6 + 0.8 * broad);
            clay.thick *= 1 - 0.30 * held;
            break;
        }
        case kRuins:
            lies(of(52, 56, 34), 0.72 * within(std::fabs(way - 11.0) - 0.55, 0.8) * softly(0.62 + 0.9 * patch + 0.4 * grain));
            break;
        case kTemple: {
            // Wet clay is dark and shines a little. What the water has left lies in crusts where the glaze ends.
            const double crust = softly((0.75 * patch + 0.45 * grain + 0.35 * broad - 0.30) / 0.35) * within(std::fabs(way - 5.0) - 0.9, 1.0) * raw;
            darker(0.13 * raw);
            lies(of(146, 122, 106), 0.60 * crust);
            clay.thick = std::max(clay.thick, 0.34 * raw * (1 - crust));
            clay.high += 0.5 * crust;
            break;
        }
        default: break;
    }
}

// Its inner side in the light: paler than its outside, with the rings of the potter's fingers, and what has stood in it has left it darker near its bottom.
PotPaint::Clay PotPaint::inside_at(const Own& own, const Column& column, double way) const {
    const double angle = column.angle, grain = own.grain(angle, way), patch = own.patch(angle + 0.5, way);
    const double ring = std::sin(2 * kPi * (way * 0.80 + angle) + 1.1 * patch) * (0.7 + 0.3 * own.broad(angle, way)), glazed = within(way - column.gold_to, 1);
    Clay clay;
    clay.colour = mixed(opened_clay() * static_cast<float>(1.0 + 0.06 * ring + 0.05 * grain + 0.05 * patch - 0.12 * softly((way - 21) / 7)), own.gold, glazed);
    clay.glazed = clay.thick = glazed;
    clay.high = 0.7 * ring + 0.2 * grain;
    return clay;
}

PotPaint::Clay PotPaint::broken_at(const Own& own, double along, double deep) const {
    const double angle = along / kPieceLong, grain = own.grain(angle, 2 + deep * 1.5), other = own.grain(angle * 0.5 + 0.2, 9 + deep * 1.5);
    Clay clay;
    clay.colour = broken_clay() * static_cast<float>(1 + 0.10 * grain + 0.08 * other - 0.05 * within(std::fabs(deep - 0.55) - 0.12, 0.3));
    clay.high = 0.7 * grain + 0.4 * other;
    return clay;
}

// --- Its picture -----------------------------------------------------------------------------------------------------

PotPaint::Place PotPaint::wall(int number, double angle, double way, bool inside) {
    const double left = number % kColumns * kWide + kMargin, top = number / kColumns * kTall + kMargin;
    const double row = !inside ? std::min(way, kOutsideEnds) * kTexels : kOutside + 2 * kMargin + (std::max(way, kOutsideEnds) - kOutsideEnds) / (PotLine::kAll - kOutsideEnds) * kInside;
    return {(left + angle * kAround) / kUnit, (top + row) / kUnit};
}

PotPaint::Place PotPaint::broken(int number, double along, double deep) {
    const double left = number % kColumns * kWide + kMargin, top = number / kColumns * kTall + kOutside + 2 * kInside + 6 * kMargin;
    return {(left + along * kTexels) / kUnit, (top + 1 + deep * (kBroken - 2)) / kUnit};
}

void PotPaint::paint(int number, uint32_t* colours, uint32_t* skin, int stride) const {
    const Own own(floor_, number);
    const auto byte = [](double value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255)); };
    for (int side = 0; side < wide(); side++) {
        const Column column(own, ((side + 0.5) * coarse_ - kMargin) / kAround);
        for (int row = 0; row < tall(); row++) {
            const double down = (row + 0.5) * coarse_ - kMargin;
            Clay clay;
            constexpr int kNext = kInside + 2 * kMargin;  // from one strip to the next
            const auto inner = [&](double from) { return std::clamp(kOutsideEnds + (down - from) / kInside * (PotLine::kAll - kOutsideEnds), kOutsideEnds + 0.01, PotLine::kAll); };
            constexpr int kDark = kOutside + 2 * kMargin;
            if (down < kOutside + kMargin) clay = clay_at(own, column, std::clamp(down / kTexels, 0.0, kOutsideEnds - 0.01));
            else if (down < kDark + kInside + kMargin) clay = clay_at(own, column, inner(kDark));
            else if (down < kDark + kNext + kInside + kMargin) clay = inside_at(own, column, inner(kDark + kNext));
            else clay = broken_at(own, column.angle * kPieceLong, std::clamp((down - kDark - 2 * kNext - 1) / (kBroken - 2), 0.0, 1.0));
            // How high it lies says how much it shines (depth_there in skin_shaders.h).
            constexpr double kRaw = 0.10, kSmooth = 0.52, kRelief = 0.075;
            const double level = mix(kRaw, kSmooth, clay.thick), high = level + mix(kRelief, 0.6 * kRelief, clay.glazed) * clay.high;
            // Something deep has less light there, as if walls stood around it. Raw clay has all of it.
            constexpr double kDeep = 0.47, kDarker = 0.22 * 2.2;
            if (coarse_ == 1) clay.colour = clay.colour * static_cast<float>(1 / (1 - kDarker * std::max(kDeep - level, 0.0)));
            const int at = row * stride + side;
            colours[at] = 0xff000000 | byte(clay.colour.blue) << 16 | byte(clay.colour.green) << 8 | byte(clay.colour.red);
            skin[at] = 0x80000000 | byte(high) << 16 | 0x8080;
        }
    }
}

}  // namespace beyond
