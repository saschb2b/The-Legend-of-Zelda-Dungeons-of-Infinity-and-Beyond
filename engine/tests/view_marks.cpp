// What is left of soot, ice, bushes and pieces on a painted floor (view/ground_marks.h): where nothing lies every texel stays as it was, and every mark stays
// within its own area, in both kinds of skins. And which walls get soot beside a fire.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/grit.h"
#include "view/ground_age.h"
#include "view/ground_marks.h"
#include "view/relief_builder.h"
#include "view/skin_painter.h"
#include "view/skin_texture.h"
#include "view/wall_soot.h"

using namespace beyond;

namespace {

constexpr int kWide = 96, kHigh = 64;

struct Ground {
    Pixels picture{kWide, kHigh, std::vector<uint8_t>(kWide * kHigh * 4)};
    GroundSkin skin;
};

// Slabs of 16 pixels with dark joints. The last 16 columns show something else.
Ground ground(int fine, bool is_small) {
    Ground made;
    for (int y = 0; y < kHigh; y++) {
        for (int x = 0; x < kWide; x++) {
            uint8_t* const pixel = &made.picture.rgba[static_cast<size_t>(y * kWide + x) * 4];
            const int bright = x % 16 == 0 || y % 16 == 0 ? 60 : 120 + (x * 7 + y * 13) % 9;
            pixel[0] = static_cast<uint8_t>(bright), pixel[1] = static_cast<uint8_t>(bright - 8), pixel[2] = static_cast<uint8_t>(bright - 20);
            pixel[3] = x >= kWide - 16 ? 255 : 0;
        }
    }
    made.skin.width = kWide * fine, made.skin.height = kHigh * fine;
    const size_t texels = static_cast<size_t>(made.skin.width * made.skin.height);
    if (is_small) {
        for (size_t i = 0; i < texels; i++) made.skin.small.push_back(small_texel((SkinPainter::kLevel & 0xffffff) | static_cast<uint32_t>(120 + i % 17) << 24));
    } else {
        for (size_t i = 0; i < texels; i++) {
            for (const size_t part : {170 + i % 5, 153 + i % 3, 120 + i % 11, 122 + i % 13}) made.skin.rgba.push_back(static_cast<uint8_t>(part));
        }
    }
    return made;
}

MarkPainter::Result painted(const Ground& ground, const std::vector<GroundMark>& marks, const GroundArea& area, int step) {
    static const Grit grit;
    MarkPainter painter(grit);
    MarkPainter::Result result;
    painter.begin(area, ground.skin.width / kWide, !ground.skin.small.empty(), result);
    for (int row = 0; row < area.height(); row += step) painter.paint(ground.picture, ground.skin, marks, row, std::min(row + step, area.height()), result);
    return result;
}

GroundMark mark(GroundMark::Kind kind, float x, float y, float size) {
    GroundMark made;
    made.kind = kind;
    made.x = x, made.y = y, made.size = size;
    made.seed = 7;
    made.colour = 0xc0a080, made.other = 0x406030;
    return made;
}

struct Changes {
    int pixels = 0, texels = 0, astray = 0;
    int uncovered = 0;    // pixels that the ground covers more or less than before
    double brighter = 0;  // all of them together
};
Changes changes(const Ground& ground, const MarkPainter::Result& result, const GroundArea& own) {
    Changes found;
    const int fine = ground.skin.width / kWide;
    for (int y = result.area.top; y < result.area.bottom; y++) {
        for (int x = result.area.left; x < result.area.right; x++) {
            const size_t from = static_cast<size_t>(y * kWide + x) * 4, to = static_cast<size_t>((y - result.area.top) * result.area.width() + x - result.area.left) * 4;
            bool is_other = false;
            for (size_t i = 0; i < 3; i++) {
                is_other = is_other || ground.picture.rgba[from + i] != result.picture[to + i];
                found.brighter += (static_cast<double>(result.picture[to + i]) - ground.picture.rgba[from + i]) / 3;
            }
            found.uncovered += result.picture[to + 3] != 255 - ground.picture.rgba[from + 3];
            found.pixels += is_other;
            for (int i = 0; i < fine * fine; i++) {
                const size_t was = static_cast<size_t>((y * fine + i / fine) * ground.skin.width + x * fine + i % fine);
                const size_t now = static_cast<size_t>(((y - result.area.top) * fine + i / fine) * result.area.width() * fine + (x - result.area.left) * fine + i % fine);
                const bool differs = ground.skin.small.empty() ? std::memcmp(&ground.skin.rgba[was * 4], &result.skin[now * 4], 4) != 0 : ground.skin.small[was] != result.small[now];
                found.texels += differs;
                is_other = is_other || differs;
            }
            if (is_other && (x < own.left || x >= own.right || y < own.top || y >= own.bottom || x >= kWide - 15)) found.astray++;
        }
    }
    return found;
}

// A hall of 20 by 16 tiles with six of wall on each side
constexpr int kColumns = 32, kRows = 28, kSide = 6;
CellGrid hall() {
    CellGrid grid;
    grid.width = kColumns + 2 * kRim, grid.height = kRows + 2 * kRim;
    for (int at = 0; at < grid.width * grid.height; at++) {
        const int column = at % grid.width - kRim, row = at / grid.width - kRim;
        const int into = std::min({column - kSide, row - kSide, kColumns - kSide - 1 - column, kRows - kSide - 1 - row});
        const unsigned roof = into < -3 ? kCellRoof | kCellAbove : 0, inner = column >= 0 && row >= 0 && column < kColumns && row < kRows ? kCellInner : 0;
        grid.cells.push_back(static_cast<uint16_t>(inner | roof | (into < 0 ? kCellWall | kCellCover | kCellUnder : kCellCover)));
    }
    return grid;
}

struct Faces {
    std::vector<Corner> corners;
    double most = 0;              // of what is away from the fire, in parts of its size
    float high = 0, wide = 0;     // as far as there is any of it, in pixels
    unsigned much = 0;            // how black the blackest of them gets
    int count() const { return static_cast<int>(corners.size() / 4); }
    bool has(double x, double y, double z) const {
        return std::any_of(corners.begin(), corners.end(), [&](const Corner& at) { return std::fabs(at.x - x) + std::fabs(at.y - y) + std::fabs(at.z - z) < 0.01; });
    }
};
Faces faces_at(const Relief& relief, double column, double row, float size, bool is_thrown = true) {
    Faces found;
    GroundMark blast = mark(GroundMark::kSoot, 0, 0, size);
    blast.is_thrown = is_thrown;
    const float x = static_cast<float>(relief.x + (column + kRim) * kTile), y = static_cast<float>(relief.y + (row + kRim) * kTile);
    WallSoot::add_faces(*relief.walls_of(false), blast, x, y, 0, Walls::kDeep, found.corners);
    for (const Corner& at : found.corners) {
        found.most = std::max(found.most, static_cast<double>(std::hypot(at.u, at.v)));
        found.much = std::max(found.much, at.colour & 0xff);
        const double far = std::hypot(at.x - x, at.y - y) / size, counts = static_cast<double>(std::hypot(at.u, at.v));
        if (counts < 1) found.high = std::max(found.high, at.z), found.wide = std::max(found.wide, std::fabs(at.x - x));
        if (is_thrown && at.z < 0.01f) check(counts > 0.21 * far && counts < far + 0.01, "a wall in the way of a blast gets more than a floor as far away");
    }
    return found;
}

// Soot on the walls beside a fire (view/wall_soot.h)
void check_walls() {
    const Relief relief = build_relief(hall(), {}, false);
    const double left = relief.x + (kSide + kRim) * kTile, top = relief.y + (kSide + kRim) * kTile, right = left + 20 * kTile;
    check(faces_at(relief, 16, 14, 19).count() == 0, "a blast in the middle of a hall reaches no wall");
    const Faces north = faces_at(relief, 16, 6.5, 12), east = faces_at(relief, 25.5, 14, 12), west = faces_at(relief, 6.5, 14, 12), south = faces_at(relief, 16, 21.5, 12);
    check(north.count() >= 12 && north.count() <= 24, "one at the wall blackens that beside it");
    check(east.count() == west.count() && east.count() >= 9 && std::fabs(east.most - west.most) < 0.01, "in the east as in the west");
    check(south.count() == 0, "what the camera sees from behind stays as it is");
    const Faces flames = faces_at(relief, 16, 6.5, 12, false);
    check(flames.high > north.high && flames.wide >= north.wide && flames.count() > north.count() && flames.count() <= 36, "flames lick up a wall, higher than a blast throws its soot");
    const Faces weak = faces_at(relief, 16, 8.2, 12), corner = faces_at(relief, 25, 7, 19);
    check(weak.much < north.much && weak.much > 0, "further away it gets less");
    constexpr double kOut = 1.8;  // so far stands the lowest course of a wall
    check(corner.has(right + Walls::kAside, top - kTile, kWallHeight), "in a corner both walls have it as far as the other one");
    check(corner.has(right, top + kOut, 0) && corner.has(right - kOut, top, 0), "it begins at the front of their lowest stones");
    check(!corner.has(right + Walls::kAside + 1, top - kTile, kWallHeight), "and no further");
}

// For an eye that goes around the player (view/all_around.h) a face hides by its depth what is behind it, and is there only from before.
void check_walls_around() {
    AllAround::set(true);
    const Relief relief = build_relief(hall(), {}, false);
    constexpr double kStones = 3;  // so far the stones of a wall stand out
    const double left = relief.x + (kSide + kRim) * kTile, top = relief.y + (kSide + kRim) * kTile, right = left + 20 * kTile;
    struct Wall {
        double column, row, across, down;  // where the fire was, and the way from the wall to it
        double foot;                       // of the wall, counted that way
    };
    for (const Wall& wall : {Wall{16, 7, 0, 1, top}, Wall{25, 14, -1, 0, -right}, Wall{7, 14, 1, 0, left}}) {
        const Faces found = faces_at(relief, wall.column, wall.row, 12);
        int hidden = 0, behind = 0;
        for (size_t i = 0; i + 4 <= found.corners.size(); i += 4) {
            const Corner &a = found.corners[i], &b = found.corners[i + 1], &c = found.corners[i + 2];
            const float across = (b.y - a.y) * (c.z - b.z) - (b.z - a.z) * (c.y - b.y), down = (b.z - a.z) * (c.x - b.x) - (b.x - a.x) * (c.z - b.z);
            hidden += across * wall.across + down * wall.down >= 0;
            for (const Corner& at : {a, b, c}) behind += at.z < 0.01f && at.x * wall.across + at.y * wall.down < wall.foot + kStones;
        }
        check(found.count() >= 9 && hidden == 0, "an eye among the walls sees soot on each from before it");
        check(behind == 0, "and no stone of the wall stands before it");
    }
    AllAround::set(false);
}

// A step wipes away the film of dust that lies there (lay_film), and one sees the colour of the stone again, darker. Whoever goes there again finds no more of it.
void check_dust() {
    constexpr GroundArea kWhole{0, 0, kWide, kHigh};
    constexpr float kLies = 0.5f;
    constexpr uint32_t kDust = 0x8f8f8f;
    const float stone[3] = {62, 58, 32};
    float film[3] = {stone[0], stone[1], stone[2]};
    lay_film(kLies, kDust, 1, film);
    Ground floor = ground(3, false);
    for (size_t i = 0; i < floor.picture.rgba.size(); i++) {
        if (i % 4 < 3) floor.picture.rgba[i] = static_cast<uint8_t>(std::lround(film[i % 4]));
    }
    GroundMark step = mark(GroundMark::kStep, 40, 30, 8);
    step.much = kLies, step.dust.colour = kDust;
    const auto at = [&](const MarkPainter::Result& result, int x, int y, int part) { return static_cast<int>(result.picture[static_cast<size_t>((y * kWide + x) * 4 + part)]); };
    const MarkPainter::Result once = painted(floor, {step}, kWhole, 9), often = painted(floor, {step, step, step, step}, kWhole, 9);
    for (int part = 0; part < 3; part++) {
        const float is = static_cast<float>(at(once, 43, 30, part)), was = stone[part];
        check(is > was * 0.58f && is < was * 0.70f, "below the dust is the stone, darker where he has trodden on it, " + std::to_string(is) + " for " + std::to_string(was));
        check(at(often, 43, 30, part) == at(once, 43, 30, part), "and no second step makes it darker");
    }
    int brighter = 0, darker = 0;
    for (int y = 18; y < 42; y++) {
        for (int x = 28; x < 54; x++) {
            const int by = at(once, x, y, 1) - floor.picture.rgba[static_cast<size_t>((y * kWide + x) * 4 + 1)];
            brighter += by > 0, darker += by < -12;
        }
    }
    check(darker > 70 && darker < 130, "the sole of a boot: " + std::to_string(darker));
    check(brighter > 30, "and a little dust lies around it: " + std::to_string(brighter));

    // On something carved the film has made what is deep less deep and lighter (lay_dust). Below a sole it is as somebody has cut it, only darker.
    GroundStyle::Dust kind;
    kind.colour = kDust, kind.dry = 1, kind.veil = 0.3f;
    constexpr float kDeep = -0.8f;
    GroundPlace place;
    place.near = 30, place.dust = 0.09f, place.fire = -99;  // so little that there is only the film
    GroundTexel carved;
    carved.red = stone[0] / 255, carved.green = stone[1] / 255, carved.blue = stone[2] / 255, carved.high = kDeep;
    lay_dust(place, kind, false, carved);
    check(carved.high > 0.9f * kDeep && carved.green > 1.02f * stone[1] / 255, "a film of dust softens what is carved: " + std::to_string(carved.high));
    float channels[3] = {carved.red, carved.green, carved.blue};
    lay_film(place.dust, kDust, 1, channels);
    Ground deep = ground(3, false);
    const float high = 3 / 2.2f / GroundPainter::kBump;
    for (size_t i = 0; i < deep.picture.rgba.size(); i++) {
        if (i % 4 < 3) deep.picture.rgba[i] = static_cast<uint8_t>(std::lround(channels[i % 4] * 255));
    }
    for (size_t i = 2; i < deep.skin.rgba.size(); i += 4) deep.skin.rgba[i] = static_cast<uint8_t>(std::lround((0.5f + carved.high * high) * 255)), deep.skin.rgba[i + 1] = 128;
    step.much = place.dust, step.dust = kind;
    const MarkPainter::Result cut = painted(deep, {step}, kWhole, 9), again = painted(deep, {step, step}, kWhole, 9);
    const auto high_at = [&](const MarkPainter::Result& result, int x, int y) {
        return (static_cast<float>(result.skin[static_cast<size_t>(((y * 3 + 1) * kWide * 3 + x * 3 + 1) * 4 + 2)]) / 255 - 0.5f) / high;
    };
    const float much = film_of(place.dust), dark = 1 - 0.36f * 2.4f * much;
    check(std::fabs(high_at(cut, 43, 30) - kDeep) < 0.16f * much + 0.03f, "below a sole it is as deep as before: " + std::to_string(high_at(cut, 43, 30)));
    for (int part = 0; part < 3; part++) {
        const float is = static_cast<float>(at(cut, 43, 30, part)), was = stone[part] * dark;
        check(std::fabs(is - was) < 2.5f, "and has the colour of its stone, " + std::to_string(is) + " for " + std::to_string(was));
        check(at(again, 43, 30, part) == at(cut, 43, 30, part) && high_at(again, 43, 30) == high_at(cut, 43, 30), "also where he has gone twice");
    }

    // Where there is hardly any dust one still sees where he went, if all of that floor is dusty: as clean stone with a pale edge. It is hardly darker, for a dark spot would be wet.
    const Ground bare = ground(3, false);
    const auto was_at = [&](int x, int y, int part) { return static_cast<int>(bare.picture.rgba[static_cast<size_t>((y * kWide + x) * 4 + part)]); };
    step.much = 0.02f;
    check(at(painted(bare, {step}, kWhole, 9), 43, 30, 1) > 0.95 * was_at(43, 30, 1), "beside a wall of a clean floor he leaves no step");
    step.dust.open = 0.2f;
    const MarkPainter::Result clean = painted(bare, {step}, kWhole, 9);
    const double light = static_cast<double>(at(clean, 43, 30, 1)) / was_at(43, 30, 1), spread = static_cast<double>(at(clean, 43, 30, 0) - at(clean, 43, 30, 2)) / (was_at(43, 30, 0) - was_at(43, 30, 2));
    check(light > 0.84 && light < 0.95, "on a dusty one it is not much darker where it is bare: " + std::to_string(light));
    check(spread > 1.2 && spread < 1.6, "and the stone has a clearer colour: " + std::to_string(spread));
    int pale = 0;
    for (int y = 18; y < 42; y++) {
        for (int x = 28; x < 54; x++) pale += at(clean, x, y, 1) > was_at(x, y, 1) + 6;
    }
    check(pale > 25 && pale < 130, "with a thin pale edge around it: " + std::to_string(pale));
}

}  // namespace

int main() {
    check_walls();
    check_walls_around();
    check_dust();
    constexpr GroundArea kWhole{0, 0, kWide, kHigh};
    for (const bool is_small : {false, true}) {
        const std::string name = is_small ? "two bytes: " : "four bytes: ";
        const Ground floor = ground(is_small ? 2 : 3, is_small);
        const Changes none = changes(floor, painted(floor, {}, kWhole, 9), kWhole);
        check(none.pixels == 0 && none.texels == 0 && none.uncovered == 0, name + "without a mark nothing changes");
        for (const GroundMark::Kind kind : {GroundMark::kStep, GroundMark::kSoot, GroundMark::kPrint, GroundMark::kFrost, GroundMark::kStubble}) {
            const GroundMark one = mark(kind, 36, 30, 12);
            const Changes found = changes(floor, painted(floor, {one}, kWhole, 9), one.area());
            check(found.pixels > 60 && found.texels > 200 && found.astray == 0 && found.uncovered == 0, name + "a stain lies where it should, and nowhere else");
            check(kind == GroundMark::kFrost ? found.brighter > 500 : found.brighter < -300, name + "ice is white, the others are dark");
        }
        for (const GroundMark::What what : {GroundMark::kPlate, GroundMark::kChip, GroundMark::kLeaf, GroundMark::kStick, GroundMark::kPoint, GroundMark::kFeathers}) {
            GroundMark one = mark(GroundMark::kPiece, 50.3f, 21.6f, 2.6f);
            one.what = what, one.turn = 0.7f;
            const Changes found = changes(floor, painted(floor, {one}, kWhole, 64), one.area());
            check(found.pixels > 4 && found.pixels < 60 && found.astray == 0, name + "a piece is small");
        }
        // Crumbs lie where their numbers say, bright on a dark floor, and all of them within the mark.
        Ground dark = floor;
        for (size_t i = 0; i < dark.picture.rgba.size(); i++) dark.picture.rgba[i] = i % 4 == 3 ? dark.picture.rgba[i] : static_cast<uint8_t>(dark.picture.rgba[i] / 3);
        for (const int number : {3, 77, 200}) {
            GroundMark crumbs = mark(GroundMark::kCrumbs, 40.4f, 31.7f, 12);
            const auto seed = crumbs.seed = static_cast<uint8_t>(number);
            const MarkPainter::Result with = painted(dark, {crumbs}, kWhole, 9);
            const Changes found = changes(dark, with, crumbs.area());
            check(found.pixels > 10 && found.pixels < 160 && found.astray == 0 && found.uncovered == 0, name + "crumbs change " + std::to_string(found.pixels) + " pixels, all of them near");
            const int count = Crumb::count(seed);
            int brighter = 0;
            bool is_near = true;
            for (int i = 0; i < count; i++) {
                const Crumb crumb = Crumb::of(seed, i);
                is_near = is_near && std::hypot(crumb.x, crumb.y) <= 1 && crumb.size > 0.2f && crumb.size < 0.7f;
                const size_t at = static_cast<size_t>(static_cast<int>(crumbs.y + crumb.y * crumbs.size) * kWide + static_cast<int>(crumbs.x + crumb.x * crumbs.size)) * 4;
                brighter += with.picture[at] > dark.picture.rgba[at];
            }
            check(count >= Crumb::kLeast && count <= Crumb::kMost && is_near, name + "there are 10 to 20 of them, and they are small");
            check(brighter >= count - 3, name + std::to_string(brighter) + " of " + std::to_string(count) + " are to be seen at their places");
        }
        // In portions and in parts it is the same picture.
        const std::vector<GroundMark> many{mark(GroundMark::kSoot, 30, 30, 17), mark(GroundMark::kFrost, 60, 20, 11), mark(GroundMark::kPiece, 40, 40, 3), mark(GroundMark::kCrumbs, 44, 30, 10)};
        const MarkPainter::Result whole = painted(floor, many, kWhole, 64), parts = painted(floor, many, kWhole, 1), window = painted(floor, many, {20, 12, 52, 44}, 5);
        check(whole.picture == parts.picture && whole.skin == parts.skin && whole.small == parts.small, name + "row by row it is the same");
        bool is_same = true;
        for (int y = 12; y < 44; y++) is_same = is_same && std::memcmp(&whole.picture[static_cast<size_t>(y * kWide + 20) * 4], &window.picture[static_cast<size_t>((y - 12) * 32) * 4], 32 * 4) == 0;
        check(is_same, name + "and so is a part of it");
        GroundMark gone = mark(GroundMark::kFrost, 36, 30, 12);
        gone.melted = 2;
        const Changes dry = changes(floor, painted(floor, {gone}, kWhole, 9), kWhole);
        check(dry.pixels == 0 && dry.texels == 0, name + "ice that has melted and dried leaves nothing");
        gone.melted = 1;
        check(changes(floor, painted(floor, {gone}, kWhole, 9), kWhole).brighter < -100, name + "before that the floor is wet and dark");
        // Soot is dark, but nobody would take it for a hole: what lay there is still to be seen.
        GroundMark thrown = mark(GroundMark::kSoot, 40, 32, 17);
        thrown.is_thrown = true;
        const MarkPainter::Result burned = painted(floor, {thrown, mark(GroundMark::kSoot, 44, 34, 12)}, kWhole, 9);
        double least = 1;
        for (size_t i = 0; i < burned.picture.size(); i += 4) {
            if (floor.picture.rgba[i + 3] == 0) least = std::min(least, static_cast<double>(burned.picture[i + 1]) / floor.picture.rgba[i + 1]);
        }
        check(least > 0.16 && least < 0.6, name + "two fires on one place leave " + std::to_string(least) + " of the light at least");
        GroundMark beside = mark(GroundMark::kSoot, kWide - 10, 30, 12);
        check(changes(floor, painted(floor, {beside}, kWhole, 9), kWhole).astray == 0, name + "what is no ground of ours stays as it is");
    }
    return result();
}
