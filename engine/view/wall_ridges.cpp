#include "view/wall_ridges.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/wall_styles.h"

namespace beyond {

// In pixels. The sides of a bar rise from the crowns beside it to its top, and that a little more to its middle.
struct WallRidges::Form {
    double side = 2, high = 2.8;            // so far from its edge the top begins, and so high it lies over the wall's
    int stone = 4;                          // tiles from one joint to the next: 1, 2 or 4
    double notch = 0, bulge = 0;            // how much lower and narrower a stone is at its ends, and how far the middle of a tile stands out
    double zigzag = 0, thorns = 0;          // how far its crest goes to both sides, and what grows out of it
};

namespace {

using Form = WallRidges::Form;
using Face = WallRidges::Face;
using Spot = WallRidges::Spot;

constexpr int kPieces = WallRidges::kPieces;
constexpr double kLines[kPieces] = {0, 3, 5};
static_assert(Walls::kReach * kTile - Walls::kCut == 2 * kTile + kLines[1] && Walls::kCut == kLines[2]);
constexpr double kWide = kLines[2];        // of what lies along a northern edge
constexpr int kOfCrown = 7;                // pieces of a crown behind its foot
constexpr double kOuterLine = 1.7;         // so wide is the pale edge around the room

constexpr double kLine = 3, kMiddle = 5, kNotch = 1.5;  // the first: where the pale line of a thick one ends
constexpr Form kSmooth{}, kRound{2.4, 3.2, 2, 1}, kNarrow{3.3, 3.4, 2}, kScaled{2, 2.6, 1, 0, 2}, kPeaked{kMiddle, 5, 1, 0, 0, 2.4}, kThorny{3, 3, 4, 0, 0, 0, 8};
// Of the castle, the basement, the prison, the catacombs, the sewers, the caves, the lair in the desert, the ruins, the temple in the water, the
// mines, the lair in the rock, the fortress, and the castle's last floor
constexpr Form kForms[] = {kSmooth, kSmooth, kSmooth, kRound, kNarrow, kRound, kRound, kNarrow, kScaled, kRound, kPeaked, kThorny, kSmooth};

constexpr double kSame = 0.01;
constexpr double kShownBelow = 20, kShownBehind = 38;  // Of an edge the shader draws ten pixels below it and nineteen above.

double between(double from, double to, double part) { return from + (to - from) * std::clamp(part, 0.0, 1.0); }

// Over the top of the wall, so far from its edge
double rise_at(const Form& form, double far) {
    constexpr double kFoot = 0.4, kMore = 1.2;
    return far < form.side ? between(kFoot, form.high, far / form.side) : form.high + (form.side < kMiddle ? between(0, kMore, (far - form.side) / (kMiddle - form.side)) : 0);
}

int whole(int number, int by) { return number >= 0 ? number / by : (number + 1) / by - 1; }

// Where a place of a tile is on its stone. A long one shows the same marks twice, because the shader takes all of them for as long as two tiles.
double along_stone(int tile, double place, int stone) {
    constexpr double kLong[4][2] = {{0, 0.5}, {0.5, 0.9}, {0.9, 0.5}, {0.5, 1}};
    const int within = tile - whole(tile, stone) * stone;
    const double part = place / kTile;
    return stone == 4 ? between(kLong[within][0], kLong[within][1], part) : (within + part) / stone;
}

// The same on one of a ledge, so many of its stones from its first end. One that has no joints shows its marks there and back.
double on_ledge(bool seamless, double far, int stone) {
    if (!seamless) return far - stone;
    const double turn = far - 2 * whole(stone, 2);
    return between(0.1, 0.9, turn < 1 ? turn : 2 - turn);
}

// How close the nearest joint is there: 1 on it, 0 from where the stone is whole.
double ends_there(int tile, double place, int stone) {
    const double at = (tile - whole(tile, stone) * stone) * kTile + place;
    return std::clamp(1 - std::min(at, stone * kTile - at) / kNotch, 0.0, 1.0);
}

// Lines through a tile in their order, with its edges and each only once
void sort_lines(std::vector<double>& lines) {
    lines.push_back(0);
    lines.push_back(kTile);
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](double at) { return at < 0 || at > kTile; }), lines.end());
    std::sort(lines.begin(), lines.end());
    lines.erase(std::unique(lines.begin(), lines.end(), [](double a, double b) { return b - a < kSame; }), lines.end());
}

// What is as level as the crowns beside it and has their colour, far from the light edge of a stone
Face filling(double left, double upper, double right, double lower) {
    constexpr double kLevel = 0.4, kPlain = 0.9;
    return {WallRidges::kFilling, {{left, upper, kLevel, 0.5, kPlain}, {right, upper, kLevel, 0.5, kPlain}, {left, lower, kLevel, 0.5, kPlain}, {right, lower, kLevel, 0.5, kPlain}}, 0};
}

// A thorn from its root on a bar to its tip. Each of its two sides is a triangle, whose corners go around like those of the other faces.
void grow_thorn(double root_x, double root_y, double way_x, double way_y, double reach, std::vector<Face>& faces) {
    constexpr double kThick = 3, kInside = 2.4, kRoot = 3.2, kFoot = 1.15, kTip = 1.3;
    const Spot root{root_x - way_x * kInside, root_y - way_y * kInside, kRoot, 0.5, 0.5}, tip{root_x + way_x * reach, root_y + way_y * reach, kTip, 0.8, 0.5};
    for (const int side : {-1, 1}) {
        // To the left of its way, seen from above, and to the right
        const Spot foot{root_x - way_y * kThick * -side, root_y + way_x * kThick * -side, kFoot, 0.5, 0.3};
        faces.push_back({WallRidges::kSide, {side < 0 ? root : tip, tip, side < 0 ? root : foot, side < 0 ? foot : root}, 0.5});
    }
}

}  // namespace

double WallRidges::line_of(int piece) {
    const int tile = whole(piece, kPieces);
    return tile * kTile + kLines[piece - tile * kPieces];
}

int WallRidges::piece_at(double place) {
    const int tile = static_cast<int>(std::floor(place / kTile));
    const double rest = place - tile * kTile;
    return tile * kPieces + (rest >= kLines[2] ? 2 : rest >= kLines[1] ? 1 : 0);
}

// --- Where they are --------------------------------------------------------------------------------------------------

// They lie on high walls, behind the crowns of all sides and within the outer edge of the top.
WallRidges::Piece WallRidges::find_piece(const Walls& walls, int across, int down) const {
    const int column = across / kPieces, row = down / kPieces, right = across % kPieces, lower = down % kPieces;
    const Walls::Tile& tile = walls.tile(column, row);
    if (tile.kind == Walls::kLow) return kLow;
    if (tile.kind != Walls::kHigh || tile.height < walls.high() || tile.way) return kNone;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            const Walls::Tile& beside = walls.tile(column + x, row + y);
            const bool is_near = (x < 0 ? right < 2 : x == 0 || right > 0) && (y < 0 ? lower < 2 : y == 0 || lower > 0);
            if (beside.way || (is_near && (beside.kind == Walls::kEmpty || beside.kind == Walls::kBeyond))) return kNone;
        }
    }
    // What looks to the north has no crown.
    for (int y = 0; y <= 2 + (lower == 2); y++) {
        for (int x = -2 - (right == 0); x <= 2 + (right == 2); x++) {
            if (walls.lies(column + x, row + y)) return kCrown;
        }
    }
    return kRidge;
}

void WallRidges::find(const Walls& walls, int kind) {
    width_ = walls.width();
    height_ = walls.height();
    kind_ = std::clamp(kind, 0, static_cast<int>(std::size(kForms)) - 1);
    pieces_.clear();
    for (int down = 0; down < height_ * kPieces; down++) {
        for (int across = 0; across < width_ * kPieces; across++) pieces_.push_back(find_piece(walls, across, down));
    }
    find_rims(walls);
}

WallRidges::Piece WallRidges::piece(int across, int down) const {
    const int width = width_ * kPieces;
    return across >= 0 && down >= 0 && across < width && down < height_ * kPieces ? pieces_[static_cast<size_t>(down * width + across)] : kNone;
}

// Edges behind which the wall is low, from one corner to the other. They are the two northern rows of pieces of their tiles.
void WallRidges::find_rims(const Walls& walls) {
    rims_.clear();
    for (int row = 0; row < height_; row++) {
        const auto has = [&](int column, Piece which) {
            for (int i = 0; i < 2 * kPieces; i++) {
                if (piece(column * kPieces + i % kPieces, row * kPieces + i / kPieces) == which) return true;
            }
            return false;
        };
        for (int column = 0; column < width_; column++) {
            bool is_open = false;  // otherwise crowns lie on all of it
            const int first = column;
            for (; walls.kind(column, row) == Walls::kHigh && walls.kind(column, row - 1) == Walls::kLow && !has(column, kNone); column++) is_open = is_open || has(column, kRidge);
            if (!is_open) continue;
            for (int i = 0; i < 2; i++) std::fill_n(pieces_.begin() + ((row * kPieces + i) * width_ + first) * kPieces, (column - first) * kPieces, kBrink);
            rims_.push_back({row, end_rim(walls, first, row, -1), end_rim(walls, column - 1, row, 1)});
        }
    }
}

// Where one ends, whose last tile on that side this is
WallRidges::Rim::End WallRidges::end_rim(const Walls& walls, int column, int row, int side) {
    const WallLedge ledge = wall_ledge(kind_, Walls::kAside);
    const double edge = (side > 0 ? column + 1 : column) * kTile;
    if (walls.lies(column + side, row)) return {edge - side * ledge.from, edge - side * ledge.to, false};
    // Or another wall comes from the north. Between its crown and the one south of here there is a gap.
    int pieces = 0;
    if (walls.kind(column + side, row - 1) == Walls::kHigh) {
        for (int across = side > 0 ? (column + 1) * kPieces : column * kPieces - 1; pieces < kOfCrown && piece(across, row * kPieces) == kRidge; pieces++, across += side) {
            for (int i = 0; i < 2; i++) pieces_[static_cast<size_t>((row * kPieces + i) * width_ * kPieces + across)] = kGap;
        }
    }
    if (pieces < kOfCrown) return {edge, edge, false};
    return {edge + side * ledge.from, edge + side * ledge.to, ledge.to > ledge.from};
}

bool WallRidges::has(int column, int row) const {
    for (int i = 0; i < kPieces * kPieces; i++) {
        if (is_there(column * kPieces + i % kPieces, row * kPieces + i / kPieces)) return true;
    }
    return false;
}

bool WallRidges::has_ridge(int column, int row) const {
    for (int i = 0; i < kPieces * kPieces; i++) {
        if (piece(column * kPieces + i % kPieces, row * kPieces + i / kPieces) == kRidge) return true;
    }
    return false;
}

// Whether a tile has a part of a thick one, which is no bar.
bool WallRidges::is_thick(int column, int row) const {
    constexpr int kAll = 3;
    for (int first = 0; first < kAll * kAll; first++) {
        bool all = true;
        for (int i = 0; i < kAll * kAll && all; i++) all = has_ridge(column - first % kAll + i % kAll, row - first / kAll + i / kAll);
        if (all) return true;
    }
    return false;
}

WallRidges::Bar WallRidges::bar_of(int column, int row) const {
    constexpr int kFar = 6;
    const auto run = [&](int x, int y) {
        int tiles = 0;
        while (tiles < kFar && has_ridge(column + x * (tiles + 1), row + y * (tiles + 1))) tiles++;
        return tiles;
    };
    Bar bar{&kForms[kind_]};
    bar.level = run(-1, 0) + run(1, 0) > run(0, -1) + run(0, 1);
    int on = 0;
    while (on < kPieces * kPieces && piece(column * kPieces + on % kPieces, row * kPieces + on / kPieces) != kRidge) on++;
    const int across = column * kPieces + on % kPieces, down = row * kPieces + on / kPieces, at = bar.level ? down : across;
    const auto beside = [&](int to) { return bar.level ? piece(across, to) : piece(to, down); };
    int first = at, last = at;
    while (at - first <= kFar && beside(first - 1) == kRidge) first--;
    while (last - at <= kFar && beside(last + 1) == kRidge) last++;
    bar.tiles = 1 + (bar.level ? run(-1, 0) + run(1, 0) : run(0, -1) + run(0, 1));
    const double origin = (bar.level ? row : column) * kTile;
    bar.straight = last - first < kFar;
    bar.from = line_of(first) - origin;
    bar.to = line_of(last + 1) - origin;
    bar.middle = (bar.from + bar.to) / 2;
    return bar;
}

// --- Their faces -----------------------------------------------------------------------------------------------------

std::vector<WallRidges::Face> WallRidges::faces(int column, int row) const {
    std::vector<Face> faces;
    if (has_ridge(column, row)) add_bar(column, row, faces);
    add_level(column, row, kGap, faces);
    for (const Rim& rim : rims_) {
        if (rim.row == row) add_rim(rim, column, faces);
    }
    return faces;
}

// What closes a gap between crowns. The pale edge around the room goes on next to it.
void WallRidges::add_level(int column, int row, Piece which, std::vector<Face>& faces) const {
    for (int i = 0; i < kPieces * kPieces; i++) {
        const int across = column * kPieces + i % kPieces, down = row * kPieces + i / kPieces;
        if (piece(across, down) != which) continue;
        double left = line_of(across) - column * kTile + (piece(across - 1, down) == kNone ? kOuterLine : 0), right = line_of(across + 1) - column * kTile - (piece(across + 1, down) == kNone ? kOuterLine : 0);
        // Below what lies along a northern edge there is none. It would show in the joints of that.
        for (const Rim& rim : rims_) {
            const double from = std::max(rim.first.edge, rim.first.inner) - column * kTile, to = std::min(rim.last.edge, rim.last.inner) - column * kTile;
            if (rim.row != row || which != kGap) continue;
            if (left >= from && left < to) left = to;
            if (right > from && right <= to) right = from;
        }
        if (right - left > kSame) faces.push_back(filling(left, line_of(down) - row * kTile, right, line_of(down + 1) - row * kTile));
    }
}

void WallRidges::add_bar(int column, int row, std::vector<Face>& faces) const {
    constexpr int kFirst = -2, kAround = 7;  // pieces around the first one of the tile, for what is that near
    constexpr double kOutside = 99;
    constexpr int kShort = 4;  // tiles: what is not as long would lie there like a lump, so the gap has only stones that are level with the crowns
    const bool thick = is_thick(column, row);
    const Bar bar = thick ? Bar{&kSmooth, false, false, true} : bar_of(column, row);
    if (bar.straight && bar.tiles < kShort) return add_level(column, row, kRidge, faces);
    bool is_end[kAround][kAround];  // the edge over a low wall is none, and a thick one goes on up to its northern edge
    for (int i = 0; i < kAround * kAround; i++) {
        const Piece there = piece(column * kPieces + kFirst + i % kAround, row * kPieces + kFirst + i / kAround);
        is_end[i / kAround][i % kAround] = there != kRidge && there != (thick ? kBrink : kLow);
    }
    const auto far_at = [&](double x, double y) {
        double far = kOutside;
        for (int down = 0; down < kAround; down++) {
            for (int across = 0; across < kAround; across++) {
                if (!is_end[down][across]) continue;
                const double beside = std::max(line_of(kFirst + across) - x, x - line_of(kFirst + across + 1)), ahead = std::max(line_of(kFirst + down) - y, y - line_of(kFirst + down + 1));
                far = std::min(far, std::max({beside, ahead, 0.0}));
            }
        }
        return far;
    };
    // Where its faces meet, from west to east or from north to south
    const auto lines_of = [&](bool down) {
        std::vector<double> lines;
        for (int line = 1; line < kAround; line++) {
            bool ends = false;
            for (int i = 0; i < kAround && !ends; i++) ends = down ? is_end[line - 1][i] != is_end[line][i] : is_end[i][line - 1] != is_end[i][line];
            for (const double far : {0.0, bar.form->side, thick ? kLine : 0.0}) {
                if (ends) lines.push_back(line_of(kFirst + line) - far), lines.push_back(line_of(kFirst + line) + far);
            }
        }
        return lines;
    };
    lay(column, row, bar, lines_of(false), lines_of(true), far_at, faces);
    if (bar.straight && bar.form->thorns > 0) add_thorns(column, row, bar, faces);
}

// Everything between these lines of a tile that is not at its edges. `far_at` says how far a place is from those, along which its sides rise.
template <typename Far>
void WallRidges::lay(int column, int row, const Bar& bar, std::vector<double> across, std::vector<double> down, const Far& far_at, std::vector<Face>& faces) {
    const Form& form = *bar.form;
    // `level`: the stones there lie from west to east. `turned`: they show their marks from the other end on, so that both halves of one differ.
    const auto spot_at = [&](double x, double y, bool level, bool turned) {
        const double far = far_at(x, y);
        Spot spot{x, y, rise_at(form, far), 0, 0.5 + (far - form.side) / (far < form.side ? kShownBelow : kShownBehind)};
        const int tile = level ? column : row;
        // The end of a bar is a single stone.
        spot.along = bar.straight && level != bar.level ? 0.5 + ((level ? x : y) - bar.middle) / (2 * kTile) : along_stone(tile, level ? x : y, form.stone);
        if (turned) spot.along = 1 - spot.along;
        if (!bar.straight) return spot;
        const int number = bar.level ? column : row;
        const double place = bar.level ? x : y, half = bar.to - bar.middle;
        double& aside = bar.level ? spot.y : spot.x;
        const double off = (aside - bar.middle) / half, notch = ends_there(number, place, form.stone), up = std::min(far / form.side, 1.0);
        spot.rise -= form.notch * notch * up;
        aside += form.bulge * std::sin(place / kTile * std::acos(-1.0)) * off - 0.5 * form.notch * notch * off;
        aside += form.zigzag * (number % 2 ? 1 : -1) * (1 - 2 * place / kTile) * std::max(1 - std::abs(off), 0.0) * up;
        return spot;
    };
    if (bar.straight) {
        std::vector<double>& lines = bar.level ? across : down;
        if (form.notch > 0) lines.insert(lines.end(), {kNotch, kTile - kNotch});
        if (form.bulge > 0) lines.insert(lines.end(), {0.25 * kTile, 0.5 * kTile, 0.75 * kTile});
    }
    sort_lines(across);
    sort_lines(down);
    for (size_t y = 0; y + 1 < down.size(); y++) {
        for (size_t x = 0; x + 1 < across.size(); x++) {
            const double middle_x = (across[x] + across[x + 1]) / 2, middle_y = (down[y] + down[y + 1]) / 2, far = far_at(middle_x, middle_y);
            if (far <= 0) continue;
            constexpr double kStep = 0.05;
            const double falls_x = std::abs(far_at(middle_x + kStep, middle_y) - far_at(middle_x - kStep, middle_y)), falls_y = std::abs(far_at(middle_x, middle_y + kStep) - far_at(middle_x, middle_y - kStep));
            const bool level = falls_x + falls_y > 0 ? falls_y >= falls_x : bar.level;
            Face face{bar.thick && far > kLine ? kRoofing : far < form.side ? kSide : kTop, {}, 0};
            for (size_t i = 0; i < 4; i++) {
                face.at[i] = spot_at(across[x + i % 2], down[y + i / 2], level, bar.straight && (bar.level ? middle_y : middle_x) > bar.middle);
                if (face.sort == kRoofing) face.at[i].rise = rise_at(form, kLine);
            }
            face.chance = chance(whole(level ? column : row, form.stone), level ? row / 2 : column / 2, 47);
            faces.push_back(face);
        }
    }
}

// One thorn grows out of either side of a tile and lies on the crown there, and two out of the end.
void WallRidges::add_thorns(int column, int row, const Bar& bar, std::vector<Face>& faces) const {
    constexpr double kRootAside = 2.2, kStraight = 0.85, kAslant = 0.5, kBeyond = 0.5, kHalf = kTile / 2.0;
    const double reach = bar.form->thorns;
    const auto ends_at = [&](double x, double y, int way_x, int way_y) {
        const int across = column * kPieces, down = row * kPieces;
        return piece(across + piece_at(x - way_x * kBeyond), down + piece_at(y - way_y * kBeyond)) == kRidge && piece(across + piece_at(x + way_x * kBeyond), down + piece_at(y + way_y * kBeyond)) == kCrown;
    };
    // To which side of the middle this tile lies
    const double side = kHalf < bar.middle ? -1 : 1, beside = bar.middle + side * kRootAside;
    for (const int way : {-1, 1}) {
        const double edge = way > 0 ? bar.to : bar.from;
        if (edge >= 0 && edge <= kTile && ends_at(bar.level ? kHalf : edge, bar.level ? edge : kHalf, bar.level ? 0 : way, bar.level ? way : 0)) {
            if (bar.level) grow_thorn(kHalf, edge, 0, way, reach, faces);
            else grow_thorn(edge, kHalf, way, 0, reach, faces);
        }
        for (const double end : kLines) {
            const double at = way > 0 && end == 0 ? kTile : end;
            if (bar.level ? !ends_at(at, beside, way, 0) : !ends_at(beside, at, 0, way)) continue;
            if (bar.level) grow_thorn(at, beside, way * kStraight, side * kAslant, reach, faces);
            else grow_thorn(beside, at, side * kAslant, way * kStraight, reach, faces);
        }
    }
}

// What a tile has of the edge behind which its wall is low: the ledge, as wide as the one before it with its front and level with it. Without one it
// is a line like that around the room, and the rest is like the stones of the top.
void WallRidges::add_rim(const Rim& rim, int column, std::vector<Face>& faces) const {
    constexpr double kLevel = 1, kOne = 0.5;  // the latter: the chance of what is one stone
    const WallLedge ledge = wall_ledge(kind_, Walls::kAside);
    const bool seamless = !ledge.course || ledge.course->cut.seamless;
    const double wide = ledge.course ? kWide : kOuterLine, inside = ledge.course ? 1 : 0.5 + wide / kShownBehind;
    const Sort sort = ledge.course ? kLedge : kTop;
    const double left = column * kTile, right = left + kTile;
    const double from = std::min(rim.first.edge, rim.first.inner), to = std::max(rim.last.edge, rim.last.inner);
    const int count = std::max(static_cast<int>(std::lround((to - from) / (ledge.course ? ledge.course->length : 2 * kTile))), 1);
    const double length = (to - from) / count, start_of_rest = std::max(from, left), end_of_rest = std::min(to, right);
    if (wide < kWide && end_of_rest - start_of_rest > kSame) faces.push_back(filling(start_of_rest - left, wide, end_of_rest - left, kWide));
    for (int stone = std::max(static_cast<int>((left - from) / length), 0); stone < count && from + stone * length < right; stone++) {
        const double start = std::max(from + stone * length, left), stop = std::min(from + (stone + 1) * length, right);
        if (stop - start < kSame) continue;
        Face face{sort, {}, seamless ? kOne : chance(stone, rim.row, 47)};
        for (int i = 0; i < 4; i++) {
            const bool is_inner = i / 2;
            const double x = std::clamp(i % 2 ? stop : start, is_inner ? rim.first.inner : rim.first.edge, is_inner ? rim.last.inner : rim.last.edge);
            face.at[i] = {x - left, is_inner ? wide : 0, kLevel, on_ledge(seamless, (x - from) / length, stone), is_inner ? inside : 0.5};
        }
        faces.push_back(face);
    }
    // Where it goes on to the north, the other half of the corner belongs to that.
    for (const Rim::End& end : {rim.first, rim.last}) {
        if (!end.turns || end.edge < left || end.edge >= right) continue;
        const Spot outer{end.edge - left, 0, kLevel, 0.5, 0.5}, beside{end.inner - left, 0, kLevel, 0.5, inside}, corner{end.inner - left, wide, kLevel, 0.5, inside};
        faces.push_back(end.inner > end.edge ? Face{sort, {outer, beside, outer, corner}, kOne} : Face{sort, {beside, outer, corner, outer}, kOne});
    }
}

}  // namespace beyond
