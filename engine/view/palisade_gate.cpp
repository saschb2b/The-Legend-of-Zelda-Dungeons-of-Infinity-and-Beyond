// The head of the gate in the village's palisade, as carpenters make one: a small bowed roof of boards that slopes towards us, a board with an inscription below it, and
// under that a beam with notches in its edge. Roof and beam are straight in the middle and fall like shoulders towards the stakes. All of it is one skin from line to
// line around it.
//
// It stands upright. Its measures are rows of the drawing down its front, and pixels to both sides and out of it.

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/village_models.h"
#include "view/wood_grain.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Skin = Modeller::Skin;
using Box = PaintBox;

constexpr double kHalf = 24.6, kShoulder = 20.9, kStraight = 17.3, kBehind = -1.9;  // how far it reaches to both sides, the middle of a shoulder, where that begins, and its back

// How far it has come down there, of 1
double fallen(double x) {
    const double part = std::clamp((std::fabs(x) - kStraight) / 6.1, 0.0, 1.0);
    return part * (1.4 - 0.4 * part);
}

// How long a piece is that goes so many rows down and so far out
double length(double down, double out) { return std::hypot(down * kSolidRise, out); }

// The way from its middle along a line that comes down by so many rows
double along(double x, double rows) {
    const double far = std::fabs(x), falls = rows * kSolidRise;
    if (far <= kStraight) return x;
    const double first = std::hypot(kShoulder - kStraight, falls * fallen(kShoulder)), second = std::hypot(kHalf - kShoulder, falls * (1 - fallen(kShoulder)));
    return std::copysign(kStraight + first * std::min((far - kStraight) / (kShoulder - kStraight), 1.0) + second * std::max((far - kShoulder) / (kHalf - kShoulder), 0.0), x);
}

// Rows of the drawing down its front, and pixels to both sides and out of it. It hangs so high that Link's cap gets through below the plank, and as much nearer to us as
// that needs to look from above as it is drawn.
constexpr double kRaised = 1.5;
Modeller upright(const Modeller& to) { return to.set({24, 36 + kRaised * kTowardsY / kTowardsZ, 40 + kRaised}, {1, 0, 0}, {0, 0, -kSolidRise}, {0, 1, 0}); }

struct Line {
    double down, out, falls, light;
    bool is_edge = false;  // From here to the next one it is a worn edge: it looks round, because its light goes from that of one side to that of the other.
};
// The upper side of the roof, the cut ends of its boards, and those from below
constexpr double kRoofFalls = 3.8, kBeamFalls = 5.3;
constexpr Line kRoof[] = {{-7.6, kBehind, kRoofFalls, 1}, {-6.85, 2.3, kRoofFalls, 1}, {-6.05, 2.5, kRoofFalls, 0.95}, {-4, 1.3, kRoofFalls, 0.6}, {-3.45, 0, kRoofFalls, 0.4}};
constexpr Line kBoard[] = {{-3.45, 0, kRoofFalls, 0.1}, {-1.35, 0, 4.2, 0.55}, {2.85, 0, kBeamFalls, 0.85}};  // Below the roof it is dark.
constexpr Line kBeam[] = {{2.8, 0, kBeamFalls, 0.6}, {2.8, 0.95, kBeamFalls, 1, true}, {3, 1.4, kBeamFalls, 1}, {4.5, 1.4, kBeamFalls, 0.7}, {4.6, kBehind, kBeamFalls, 0.5}};
constexpr Line kBeamFar[] = {kBeam[0], {2.85, 1.3, kBeamFalls, 1}, kBeam[3], kBeam[4]};
constexpr Line kBack[] = {{4.6, kBehind, kBeamFalls, 0.7}, {-7.6, kBehind, kRoofFalls, 0.7}};
constexpr Line kHanging[] = {{6.9, -0.6, 0, 0.9}, {6.9, 1.2, 0, 1}, {7.5, 1.2, 0, 0.8}, {7.5, -0.6, 0, 0.3}, {6.9, -0.6, 0, 0.5}};
constexpr Line kPlank[] = {{7.5, 0.6, 0, 0.55}, {10.35, 0.6, 0, 0.95}, {10.35, -0.4, 0, 0.5}, {7.5, -0.4, 0, 0.5}};
constexpr double kJoints[] = {-kHalf, -kShoulder, -kStraight, -14.5, -10.5, -6.5, -2.5, 2.5, 6.5, 10.5, 14.5, kStraight, kShoulder, kHalf};  // where one board of the roof ends and the next one begins
bool is_ridge(size_t joint) { return std::fabs(kJoints[joint]) == kStraight; }  // Here the roof turns down to its shoulders.
constexpr double kNotches[] = {-14.5, -10.5, -4.5, -1.5, 1.5, 4.5, 9.5, 13.5};                                          // in the lower edge of the beam, as drawn

// The same from the middle outwards, and cut so long ago that nobody reads them any more: strokes through places that are pixels of the drawing, from the upper left
// corner of the sign. The later ones may begin and end at the side of a piece of the first one.
struct Stroke {
    int count;
    Dot at[4];
    int from = -1, till = -1;
};
struct Sign {
    double left;
    bool is_twice;  // The other one is its mirror image on the other side.
    int count;
    Stroke strokes[3];
};
constexpr Sign kSigns[] = {
    {-15.9, true, 1, {{3, {{0.3, 4}, {0.3, 0.3}, {2, 0.3}}}}},
    {-13.1, true, 1, {{4, {{1.9, 0.3}, {0.3, 0.3}, {0.3, 3.8}, {1.9, 3.8}}}}},
    {-10, true, 2, {{3, {{0, 4}, {1.3, 0.3}, {3.4, 0.3}}}, {3, {{0.6, 2.3}, {2.5, 2.3}, {2.9, 4}}, 0}}},
    {-5.1, true, 1, {{4, {{1.9, 0.3}, {0.3, 0.3}, {0.3, 3.8}, {1.9, 3.8}}}}},
    {-2, false, 3, {{4, {{0.2, 4}, {1.2, 0.3}, {2.8, 0.3}, {3.8, 4}}}, {2, {{0.8, 2.5}, {3.2, 2.5}}, 0, 2}, {2, {{2, 0.3}, {2, 2.2}}, 1}}},  // Its head is solid.
};

// The strokes stand out of a board that was cut away around them.
class SignCutter {
public:
    SignCutter(Modeller& board, const Paint& paint, double grown) : board_(board), paint_(paint), grown_(grown) {}
    void add(const Sign& sign, bool mirrored) {
        for (int i = 0; i < sign.count; i++) add(sign.strokes[i], sign, mirrored);
    }

private:
    static constexpr double kTall = 0.9, kTop = -1.77;  // of a pixel of the drawing on that board, and the first row
    static Dot way(const Stroke& stroke, int from) {
        const double x = stroke.at[from + 1].x - stroke.at[from].x, y = stroke.at[from + 1].y - stroke.at[from].y, size = std::hypot(x, y);
        return {x / size, y / size};
    }
    // The place beside a stroke, so far to its left as one goes along it: at a corner both sides are as wide, and at the side of another one it ends there.
    static Dot beside(const Stroke& stroke, int i, double wide, const Stroke& first, double its_side) {
        const Dot before = way(stroke, i ? i - 1 : 0), after = way(stroke, i + 1 < stroke.count ? i : i - 1);
        const double x = before.y + after.y, y = -before.x - after.x, size = (x * x + y * y) / 2;
        Dot at{stroke.at[i].x + x / size * wide, stroke.at[i].y + y / size * wide};
        const int on = i == 0 ? stroke.from : i + 1 == stroke.count ? stroke.till : -1;
        if (on < 0) return at;
        const Dot along = way(first, on), there{first.at[on].x - along.y * its_side, first.at[on].y + along.x * its_side};
        const double turn = after.x * along.y - after.y * along.x, much = ((there.x - at.x) * along.y - (there.y - at.y) * along.x) / turn;
        return {at.x + after.x * much, at.y + after.y * much};
    }
    void add(const Stroke& stroke, const Sign& sign, bool mirrored) {
        // Close by it is a ridge, one side of which catches the light. Far away it is flat.
        const bool fine = board_.is_fine();
        const auto strip = [&](double from, double till) {
            std::vector<Modeller::Skin> lines[2];
            for (int i = 0; i < stroke.count; i++) {
                for (const bool second : {false, true}) {
                    const double wide = second ? till : from;
                    const Dot at = beside(stroke, i, wide, sign.strokes[0], std::fabs(wide)), foot = beside(stroke, i, wide != 0 ? wide : from + till, sign.strokes[0], std::fabs(from + till)), middle = beside(stroke, i, 0, sign.strokes[0], 0);
                    const double side = mirrored ? -1 : 1, aside = std::hypot(foot.x - middle.x, foot.y - middle.y) * 1.6, y = kTop + at.y * kTall;
                    const Vector facing = fine ? unit({(foot.x - middle.x) / aside * side, (foot.y - middle.y) / aside, 1}) : Vector{0, 0, 1};
                    lines[second].push_back({{(sign.left + at.x) * side, y, fine ? (wide != 0 ? 0 : 0.45) : 0.15}, facing, std::clamp((y + 2.45) / 1.86, 0.3, 1.0), {sign.left + at.x + 64, y * kSolidRise + grown_}});
                }
            }
            board_.row(lines[mirrored ? 1 : 0], lines[mirrored ? 0 : 1], paint_);
        };
        if (!fine) return strip(0.58, -0.58);
        strip(kWide, 0);
        strip(0, -kWide);
    }

    static constexpr double kWide = 0.72;
    Modeller& board_;
    const Paint& paint_;
    double grown_;
};

}  // namespace

void add_gate_board(Modeller& to, int seed) {
    const bool fine = to.is_fine();
    Modeller board = upright(to);
    const double grown = 7.3 * (seed % 8);  // no two pieces of wood are the same
    const auto of = [&](PaintBox::Colour colour, double light) {
        Paint paint = painted(colour, Matter::kWood, light, 0.85);
        paint.foot = 1;
        return paint;
    };

    // Which way a skin looks between two of its lines, down and out
    const auto way = [](const Line& one, const Line& other) {
        const double down = other.down - one.down, out = other.out - one.out, size = std::hypot(down, out);
        return Dot{-out / size, down / size};
    };
    const auto place = [&](double x, const Line& at, const Dot& looks, double light, const WoodPlace& grows) {
        const double slope = at.falls * (fallen(x + 0.05) - fallen(x - 0.05)) / 0.1;
        return Skin{{x, at.down + at.falls * fallen(x), at.out}, unit({-looks.x * slope, looks.x, looks.y}), at.light * light, grows};
    };
    // All faces between some lines, from the left to the right
    const auto skin = [&](const std::vector<double>& columns, const Line* lines, size_t count, const Paint& paint) {
        // How far one has come around it there. Where a line falls by more than the one above it, that is a longer way.
        std::vector<double> around(columns.size(), lines[0].down * kSolidRise + grown + 32);
        for (size_t i = 0; i + 1 < count; i++) {
            std::vector<Skin> rows[2];
            for (const size_t k : {i, i + 1}) {
                const size_t from = lines[i].is_edge ? (k == i ? i - 1 : i + 1) : i;
                for (size_t c = 0; c < columns.size(); c++) {
                    if (k > i) around[c] += length(lines[k].down - lines[i].down + (lines[k].falls - lines[i].falls) * fallen(columns[c]), lines[k].out - lines[i].out);
                    rows[k - i].push_back(place(columns[c], lines[k], way(lines[from], lines[from + 1]), 1, {along(columns[c], lines[k].falls) + 64, around[c]}));
                }
            }
            board.row(rows[0], rows[1], paint);
        }
    };
    // One end, whose corners go around it one way or the other. They are those of the lines that end there.
    const auto end = [&](double x, std::initializer_list<Line> corners, const Paint& paint) {
        const Line* const at = corners.begin();
        const size_t count = corners.size();
        for (size_t i = 1; i + 1 < count; i += 2) {
            Skin around[4];
            const size_t which[] = {0, i, i + 1, std::min(i + 2, count - 1)};
            for (size_t k = 0; k < 4; k++) {
                const Line& corner = at[which[x > 0 ? 3 - k : k]];
                const double down = corner.down + corner.falls * fallen(x);
                around[k] = {{x, down, corner.out}, {x > 0 ? 1.0 : -1.0, 0, 0}, 0.9, {corner.out, down * kSolidRise}};
            }
            board.face(around, paint);
        }
    };

    const bool whole = AllAround::is_on();
    const std::vector<double> columns{-kHalf, -kShoulder, -kStraight, kStraight, kShoulder, kHalf};
    const Paint pale = of(Box::kTan, 1.04), dark = of(Box::kDark, 0.94), brown = of(Box::kBrown, 1);
    if (whole) skin(columns, kBack, std::size(kBack), dark);
    skin(columns, kBoard, std::size(kBoard), dark);
    SignCutter signs(board, pale, grown);
    for (const Sign& sign : kSigns) {
        signs.add(sign, false);
        if (sign.is_twice) signs.add(sign, true);
    }

    // The roof, board by board. They lie from the back to the front, all of one wood. A dark line parts them, close by a gap. Only its two ridges are worn pale.
    const Paint gap = of(Box::kBrown, 0.95), worn = of(Box::kCream, 1);
    for (size_t i = 0; i + 1 < std::size(kJoints); i++) {
        constexpr double kGap = 0.5, kDeep = 0.3, kStroke = 0.4;
        const double left = kJoints[i], right = kJoints[i + 1], own = 9.1 * static_cast<double>(i) + grown;
        const Paint paint = of(Box::kTan, 0.94 + 0.08 * chance(seed, static_cast<int>(i), 58));
        const bool is_first = i == 0, is_last = i + 2 == std::size(kJoints);  // There is nothing beside those.
        const auto beside = [&](double x) { return along(x, kRoofFalls) - along(left, kRoofFalls); };
        const double middle = beside(right) / 2;
        // At the back they are closer together.
        const auto on = [&](double x, size_t line, size_t looks_from, double deep) {
            const Dot looks = way(kRoof[looks_from], kRoof[looks_from + 1]);
            Line at = kRoof[line];
            at.down -= looks.x * deep, at.out -= looks.y * deep;
            if (line == 0) at.down += looks.y * looks.y / -looks.x * deep, at.out = kBehind;  // It ends where the back of the gate is.
            const double inside = line == 0 && std::fabs(x) < 17 ? 1 - 0.12 * (1 - x * x / 289) : 1, far = line == 0 ? 0 : line == 1 ? 4.4 : 5.4;
            return place(x * inside, at, looks, deep > 0 ? 0.3 : 1, looks_from == 1 ? WoodPlace{beside(x) - middle, (at.down + 7) * kSolidRise} : WoodPlace{far + own, beside(x) + own});
        };
        const auto strip = [&](double from, double till, const Paint& of_it) { board.row({on(from, 0, 0, 0), on(till, 0, 0, 0)}, {on(from, 1, 0, 0), on(till, 1, 0, 0)}, of_it); };
        if (!fine) {
            const double from = left + (is_first ? 0 : kStroke), till = right - (is_last ? 0 : kStroke);
            strip(from, till, paint);
            if (!is_last) strip(till, right + kStroke, is_ridge(i + 1) ? worn : gap);
            continue;
        }
        const double before = is_first || is_ridge(i) ? 0 : kDeep, after = is_last || is_ridge(i + 1) ? 0 : kDeep;
        const Skin back[] = {on(left, 0, 0, before), on(left + kGap, 0, 0, 0), on(right - kGap, 0, 0, 0), on(right, 0, 0, after)};
        const Skin front[] = {on(left, 1, 0, before), on(left + kGap, 1, 0, 0), on(right - kGap, 1, 0, 0), on(right, 1, 0, after)};
        for (size_t k = 0; k < 3; k++) board.row({back[k], back[k + 1]}, {front[k], front[k + 1]}, (k == 0 && !is_first && is_ridge(i)) || (k == 2 && !is_last && is_ridge(i + 1)) ? worn : paint);
        // Its cut end reaches down into those gaps, and is the palest part of it.
        Paint cut = worn;
        cut.fibres = Modeller::kCutEnd;
        Skin around[] = {front[0], front[1], front[2], front[3]};
        const Dot looks = way(kRoof[1], kRoof[2]);
        for (Skin& one : around) one.facing = {0, looks.x, looks.y}, one.wood = {beside(one.at.x) - middle, 0}, one.light = std::max(one.light, 0.7);
        const Skin below[] = {on(left, 2, 1, 0), on(right, 2, 1, 0)};
        board.face({around[0], around[1], below[1], below[0]}, cut);
        board.face({around[1], around[2], around[3], below[1]}, cut);
    }
    if (!fine) skin(columns, kRoof + 1, 2, worn);
    skin(columns, kRoof + 2, 3, pale);

    // The beam. Between two notches its front is one piece.
    const Paint beam = of(Box::kBrown, 0.88);
    const auto front_at = [&](double x, double down) { return place(x, {down, 1.4, kBeamFalls, down < 4 ? 1.0 : 0.7}, {0, 1}, 1, {x + 64, down * kSolidRise + grown + 34}); };
    constexpr double kFrom = 3, kTill = 4.5, kNotch = 3.15, kWide = 1, kShade = 0.3;
    if (fine) {
        skin(columns, kBeam, 3, beam);
        constexpr size_t kAll = std::size(kNotches);
        for (size_t i = 0; i <= kAll; i++) {
            const double left = i ? kNotches[i - 1] : -kStraight, right = i < kAll ? kNotches[i] : kStraight, from = left + (i ? kWide : 0), till = right - (i < kAll ? kWide : 0);
            board.face({front_at(left, kFrom), front_at(till, kTill), front_at(from, kTill), front_at(left, i ? kNotch : kTill)}, beam);
            board.face({front_at(left, kFrom), front_at(right, kFrom), front_at(right, i < kAll ? kNotch : kTill), front_at(till, kTill)}, beam);
        }
        const Line front[] = {kBeam[2], kBeam[3]};
        for (const double side : {-1.0, 1.0}) {
            std::vector<double> shoulder{side * kStraight, side * kShoulder, side * kHalf};
            if (side < 0) std::reverse(shoulder.begin(), shoulder.end());
            skin(shoulder, front, 2, beam);
        }
        if (whole) skin(columns, kBeam + 3, 2, beam);
    } else {
        skin(columns, kBeamFar, std::size(kBeamFar), beam);
    }
    // Two cuts with a knife make a notch, and it is dark in there. Far away it is only that dark.
    for (const double x : kNotches) {
        Skin above = front_at(x, kNotch), left = front_at(x - kWide, kTill), right = front_at(x + kWide, kTill), deep = front_at(x, kTill);
        if (fine) {
            deep.at.y += 0.08, deep.at.z = 0.3, deep.light = above.light = left.light = right.light = kShade;
            board.face({above, deep, left, left}, beam);
            board.face({above, right, deep, deep}, beam);
        } else {
            for (Skin* one : {&above, &left, &right}) one->at.z += 0.06, one->light = kShade;
            board.face({above, right, left, left}, beam);
        }
    }
    Paint rings = of(Box::kTan, 0.96);
    rings.fibres = Modeller::kCutEnd;
    for (const double x : {-kHalf, kHalf}) {
        const Line below{kRoof[4].down, kBehind, kRoofFalls, 1}, above{kBeam[0].down, kBehind, kBeamFalls, 1};
        end(x, {kRoof[0], kRoof[1], kRoof[2], kRoof[3], kRoof[4], below}, pale);
        end(x, {below, kBoard[0], kBoard[1], kBeam[0], above}, dark);
        if (fine) end(x, {above, kBeam[0], kBeam[1], kBeam[2], kBeam[3], kBeam[4]}, rings);
        else end(x, {above, kBeamFar[0], kBeamFar[1], kBeam[3], kBeam[4]}, rings);
    }

    // A plank hangs below in the shade. Its two ropes go around the beam and hold it.
    struct Turn {
        double down, out, light;
    };
    const Turn sling[] = {{2.7, 0, 0.5}, {2.7, 1.02, 0.9}, {2.97, 1.54, 1}, {4.57, 1.54, 0.8}, {6.9, 0.2, 0.7}, {6.9, 0, 0.5}, {4.7, kBehind - 0.14, 0.5}, {2.8, kBehind - 0.14, 0.5}};
    const Paint rope = of(Box::kDark, 0.8);
    for (const double x : {-8.0, 8.0}) {
        double far = 0;
        for (size_t i = 0; i + 1 < std::size(sling); i++) {
            const Turn &from = sling[i], &till = sling[i + 1];
            const double before = far;
            far += length(till.down - from.down, till.out - from.out);
            if (i == 4 || (i < 2 && !fine) || (i > 3 && !whole)) continue;  // From above the beam hides them there.
            const Dot looks = way({from.down, from.out, 0, 1}, {till.down, till.out, 0, 1});
            const auto on = [&](const Turn& at, double aside, double along) { return Skin{{x + 0.45 * aside, at.down, at.out}, unit({aside * 0.9, looks.x * 0.5, looks.y * 0.5}), at.light, {along, 0.45 * aside}}; };
            board.row({on(from, -1, before), on(from, 1, before)}, {on(till, -1, far), on(till, 1, far)}, rope);
        }
    }
    const std::vector<double> wide{-8.7, 8.7}, narrow{-7.3, 7.3};
    // Only its upper side has light.
    const Paint shaded = of(Box::kDark, 0.8);
    skin(wide, kHanging, 2, brown);
    skin(wide, kHanging + 1, whole ? 4 : 2, shaded);
    skin(narrow, kPlank, whole ? 4 : 3, shaded);
    for (const double side : {-1.0, 1.0}) {
        end(side * 8.7, {kHanging[4], kHanging[1], kHanging[2], kHanging[3]}, shaded);
        end(side * 7.3, {kPlank[3], kPlank[0], kPlank[1], kPlank[2]}, shaded);
    }
}

// The wind has laid the snow on it in one piece, over its shoulders as well: thick on its back half, and thin and uneven where the ends of the boards begin.
void add_snowed_gate_board(Modeller& to, int seed) {
    add_gate_board(to, seed);
    const bool fine = to.is_fine();
    Modeller board = upright(to);
    // Its corners stand where the roof has its bends, and between them close enough for the wind.
    std::vector<double> columns{-kHalf, -kShoulder, -kStraight, -8.7, 0, 8.7, kStraight, kShoulder, kHalf};
    if (fine) columns = {-kHalf, -23.8, -22.4, -kShoulder, -19.1, -kStraight, -14.8, -12.3, -9.9, -7.4, -4.9, -2.5, 0, 2.5, 4.9, 7.4, 9.9, 12.3, 14.8, kStraight, 19.1, kShoulder, 22.4, 23.8, kHalf};
    struct Line {
        double part, high;  // so far from the back of the roof to where its snow ends, and so high over it, in pixels
    };
    static constexpr Line kLines[] = {{0, 0.2}, {0.18, 1.35}, {0.58, 1.65}, {0.9, 1.1}, {1, 0}}, kFew[] = {{0, 0.6}, {0.6, 1.6}, {1, 0}};
    const Line* const lines = fine ? kLines : kFew;
    const size_t rows = fine ? std::size(kLines) : std::size(kFew);
    const double own = 6.3 * chance(seed, 0, 59);
    board.surface(static_cast<int>(columns.size() - 1), static_cast<int>(rows - 1), painted(Box::kSnow, Matter::kSand, 1, 1), [&](double across, double below) {
        const auto of = [](double part, size_t count) { return static_cast<size_t>(std::lround(part * static_cast<double>(count - 1))); };
        const double x = columns[of(across, columns.size())];
        const Line& line = lines[of(below, rows)];
        const double ends = 1.7 + 0.45 * std::sin(0.42 * x + own) + (fine ? 0.3 : 0) * std::sin(1.1 * x + 2 * own), out = kBehind + line.part * (ends - kBehind);
        const double thick = (std::fabs(x) == kHalf ? 0 : 1) * (1 + 0.14 * std::sin(0.6 * x + 3 * own));  // It gets thin where the stakes stand.
        const double roof = kRoof[0].down + (kRoof[1].down - kRoof[0].down) * (out - kBehind) / (kRoof[1].out - kBehind);
        return Vector{x, roof + kRoofFalls * fallen(x) - line.high * thick / kSolidRise, out};
    });
}

}  // namespace beyond
