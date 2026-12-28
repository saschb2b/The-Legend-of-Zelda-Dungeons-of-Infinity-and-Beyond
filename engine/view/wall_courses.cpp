#include "view/wall_courses.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/cut_faces.h"
#include "view/relief.h"

namespace beyond {

namespace {

using Run = WallCourses::Run;
using End = WallCourses::End;

constexpr double kGap = 1;      // pixels that the joint between two courses lies behind the wall
constexpr double kRaised = 1;   // so much thicker is what lies on the top of a wall than that top
constexpr double kBefore = 0.6;  // so far before the ridge of a wall between two floors does it end
constexpr double kSmall = 9;    // a shorter stone has a simpler net
constexpr double kWornEnd = 0.55, kWornHigh = 0.16;  // so wide is the worn edge of a cut block beside a joint, and at most such a part of its height the upper one
// Pixels of a stone's front, of its ledge and of a top that the shader spreads over them (kOnStone). What is narrow shows less of a stone.
constexpr double kLeastFront = 6, kLedgeShown = 4, kTopShown = 19;
constexpr int kSearch = 7;      // tiles to one that shows a tone
constexpr int kCornerWide = 4;  // tiles from the last stone of a wall over its corner to the next two straight ones
constexpr double kAway = 1.4, kAwayAside = 0.7;  // of its height: what stands out further is never seen from below, on a wall before us and at a side
constexpr double kDeepShade = 2.5;  // so far a ledge stands out below which it is as dark as it gets
constexpr double kFade = 8;     // pixels before a corner in which all courses get even, so that those of both walls meet
constexpr double kFormLeans = 0.3;  // of how a cut block leans: its row stays straight, and the light on its face shows the rest

double mix(double a, double b, double part) { return a + (b - a) * part; }
double ease(double part) {
    const double at = std::clamp(part, 0.0, 1.0);
    return at * at * (3 - 2 * at);
}
uint32_t byte(double part) { return static_cast<uint32_t>(std::clamp(part, 0.0, 255.0) + 0.5); }
int whole(double at) { return static_cast<int>(std::floor(at)); }

// Rises and falls along a wall, from -1 to 1.
double wave(double along, int which) {
    constexpr double kLong = 11;
    const double at = along / kLong;
    const int cell = whole(at);
    return mix(chance(cell, which, 51), chance(cell + 1, which, 51), ease(at - cell)) * 2 - 1;
}

bool looks_aside(const Run& run) { return run.way == WallCourses::kEast || run.way == WallCourses::kWest; }
// The way from the foot of a wall into it, along x or y.
int inward(const Run& run) { return run.way == WallCourses::kWest || run.way == WallCourses::kNorth ? 1 : -1; }

}  // namespace

WallCourses::WallCourses(const CellGrid& grid, bool in_stone) : grid_(grid), in_stone_(in_stone) {
    find_tones(CellGrid::kLower);
    find_tones(CellGrid::kUpper);
}

// --- The colours of the drawing --------------------------------------------------------------------------------------

void WallCourses::find_tones(CellGrid::Storey storey) {
    const bool lower = storey == CellGrid::kLower;
    const std::vector<uint8_t>& marks = grid_.walls[storey];
    for (int tone = 0; marks.empty() && tone < kTones; tone++) tones_[storey][tone].u = tone;
    if (marks.empty() || !count(lower ? WallPart::kLower : WallPart::kUpper)) return;
    for (int tone = 0; tone < kTones; tone++) {
        const TonePlace place = tone_place(grid_.wall_kind, lower, tone);
        for (size_t i = 0; i < marks.size() && !tones_[storey][tone].found; i++) {
            const int mark = marks[i] - WallMark::kStraight;
            if (mark < 0 || mark % 6 != place.down / kTile * 2 + place.along / kTile) continue;
            const int column = static_cast<int>(i) % grid_.width, row = static_cast<int>(i) / grid_.width;
            tones_[storey][tone] = {true, grid_.x + column * kTile + WallMark::across(mark / 6, place.along, place.down),
                                    grid_.y + row * kTile + WallMark::down(mark / 6, place.along, place.down)};
        }
    }
}

WallMark::Side WallCourses::side_of(Way way) {
    return way == kSouth ? WallMark::kNorth : way == kEast ? WallMark::kWest : way == kWest ? WallMark::kEast : WallMark::kSouth;
}

// The nearest pixel of that tone. In a dark room it is as light there as here.
WallCourses::Stone::Colour WallCourses::colour_of(const Run& run, double along, int tone) const {
    const TonePlace place = tone_place(grid_.wall_kind, run.storey == CellGrid::kLower, tone);
    const std::vector<uint8_t>& marks = grid_.walls[run.storey];
    const int piece = place.down / kTile * 2 + place.along / kTile, deep = run.deep + 2 - place.down / kTile;
    const bool aside = looks_aside(run);
    const int middle = whole((along - (aside ? grid_.y : grid_.x)) / kTile), foot = whole((run.line - (aside ? grid_.x : grid_.y)) / kTile);
    const int line = inward(run) > 0 ? foot + deep : foot - 1 - deep;
    const auto look_at = [&](int along_it, int into, Stone::Colour& found, bool own_wall = false) {
        const int column = aside ? line + into : middle + along_it, row = aside ? middle + along_it : line + into;
        const int mark = grid_.has(column, row) ? marks[grid_.at(column, row)] - WallMark::kStraight : -1;
        if (mark < 0 || mark % 6 != piece || (own_wall && mark / 6 != side_of(run.way))) return false;
        found = {grid_.x + column * kTile + WallMark::across(mark / 6, place.along, place.down), grid_.y + row * kTile + WallMark::down(mark / 6, place.along, place.down)};
        return true;
    };
    Stone::Colour found{tones_[run.storey][tone].u, tones_[run.storey][tone].v};
    // In a corner the other wall may be nearer, but a lamp may shine only on that one.
    for (int far = 0; far <= kCornerWide; far++) {
        for (const int side : {-far, far}) {
            if (look_at(side, 0, found, true)) return found;
        }
    }
    // Along the wall before anything else.
    for (int far = 0; far <= kSearch; far++) {
        for (const int side : {-far, far}) {
            if (look_at(side, 0, found)) return found;
            for (int at = 1 - far; at < far; at++) {
                if (look_at(at, side, found)) return found;
            }
            for (int into = 1; into <= far; into++) {
                if (look_at(side, into, found) || look_at(side, -into, found)) return found;
            }
        }
    }
    return found;
}

// Whether these marks have one of a kind on one tile along the wall, at any height of it.
bool WallCourses::has_mark(const Run& run, int tile, const std::vector<uint8_t>& marks, uint8_t kind) const {
    const bool aside = looks_aside(run);
    const int foot = whole((run.line - (aside ? grid_.x : grid_.y)) / kTile);
    for (int i = 0; i < 3; i++) {
        const int line = inward(run) > 0 ? foot + run.deep + i : foot - 1 - run.deep - i, column = aside ? line : tile, row = aside ? tile : line;
        if (grid_.has(column, row) && marks[grid_.at(column, row)] == kind) return true;
    }
    return false;
}

// Whether the drawing has nothing but the wall there.
bool WallCourses::is_plain(const Run& run, int tile) const {
    return run.undrawn || !has_mark(run, tile, grid_.walls[run.storey], WallMark::kElse);
}

// Whether a body hangs there which an eye that goes around the player sees from the side.
bool WallCourses::has_hung(const Run& run, double from, double to) const {
    const std::vector<uint8_t>& hung = grid_.hung[run.storey];
    const double grid_from = looks_aside(run) ? grid_.y : grid_.x;
    for (int tile = whole((from - grid_from) / kTile); !hung.empty() && tile <= whole((to - grid_from) / kTile); tile++) {
        if (has_mark(run, tile, hung, 1)) return true;
    }
    return false;
}

// --- Where stones lie ------------------------------------------------------------------------------------------------

WallCourses::Joints WallCourses::joints_of(const Run& run, const WallCourse& course, int number) {
    constexpr double kShortest = 5;
    const bool hanging = hangs(course.cut.shape), thorn = course.cut.shape == StoneCut::kThorn;
    // Beside a corner that stands out thorns hang straight down from the crown.
    const double middle = course.joined < 0 ? (course.low + course.high) / 2 : course.joined;
    const auto level = [&](const End& end) { return run.risen(thorn && end.kind == End::kOuter ? course.high : middle); };
    Joints joints{};
    joints.from = run.begins(run.other * level(run.first), run.high * level(run.first));
    joints.to = std::max(run.ends(run.other * level(run.last), run.high * level(run.last)), joints.from + 1);
    // Folds and scales have their lowest point at such a corner, so half of it is on either side. Lumps of rock have their middle there.
    const bool halved = (hanging && !thorn) || grows(course.cut.shape), first = halved && run.first.kind == End::kOuter, last = halved && run.last.kind == End::kOuter;
    const double halves = (first + last) * 0.5;
    // At a side one sees lumps from above, where as many of them would be as thin as ribs.
    constexpr double kLongerAside = 1.35;
    const double length = course.length * (grows(course.cut.shape) && looks_aside(run) ? kLongerAside : 1);
    const int whole_ones = std::max(static_cast<int>(std::lround((joints.to - joints.from) / length - halves)), 1);
    joints.length = (joints.to - joints.from) / (whole_ones + halves);
    joints.count = whole_ones + first + last;
    if (first) joints.shift = 0.5;
    if (!hanging && halves == 0 && course.shifted && joints.length / 2 > kShortest) {
        joints.shift = 0.5;
        joints.count++;
    }
    joints.differs = std::min(std::max(course.cut.uneven * 1.6, joints.length * course.cut.varied), joints.length * 0.6);
    // The pieces of one lump lie over each other, and a thorn hangs from the middle of its lobe.
    constexpr int kTogether = 15;
    joints.seed = (whole(run.line) * 4 + run.way) * 16 + (course.joined >= 0 && (grows(course.cut.shape) || hanging) ? kTogether : number);
    return joints;
}

double WallCourses::Joints::at(int number) const {
    if (number <= 0 || number >= count) return number <= 0 ? from : to;
    return from + (number - shift) * length + (chance(number, seed, 52) - 0.5) * differs;
}

// How high a border between two courses is, which rises and falls so much.
double WallCourses::border(const Run& run, double part, double uneven, double along) {
    const double high = run.high * run.risen(part);
    if (part <= 0 || part >= 1 || uneven <= 0) return high;
    const double behind = run.other * run.risen(part), far = std::min(along - run.begins(behind, high), run.ends(behind, high) - along);
    return high + wave(along, whole(part * 1000) + whole(run.line)) * uneven * std::clamp(far / kFade - 0.3, 0.0, 1.0);
}

void WallCourses::add_part(const Run& run, int part, int parts, double from, double to, std::vector<Corner>& corners) const {
    const WallStyle style = style_of(run);
    if (part == 0) add_hollows(run, from, to, corners);
    for (int number = 0; number < style.count; number++) {
        if (std::min(whole(style.courses[number].high * parts - 0.01), parts - 1) == part) add(run, number, from, to, corners);
    }
}

void WallCourses::build(const Run& run, int number, bool on_top, double from, double to, std::vector<Corner>& corners) const {
    const WallStyle style = style_of(run);
    if (number >= style.count || (on_top && run.far <= 0)) return;
    const WallCourse& course = style.courses[number];
    if (course.cut.shape == StoneCut::kCrag) return add_crag(run, course, on_top, from, to, corners);
    // What looks to the north is never seen, only the edge of what lies on it.
    const bool over_rocks = number > 0 && style.courses[number - 1].cut.shape == StoneCut::kPeaked;
    if (!on_top && number + 1 == style.count && ((run.is_unseen() && run.far > 0) || over_rocks)) return;
    Joints joints = joints_of(run, course, number);
    if (!on_top) lay_by_hand(run, course, joints);
    else if (has_plain_tops(grid_.wall_kind)) joints.length = joints.to - joints.from, joints.shift = joints.differs = 0, joints.count = 1;
    // Where two courses meet they have the same border.
    const auto uneven_with = [&](int other) { return other < 0 || other >= style.count ? 0 : std::min(course.cut.uneven, style.courses[other].cut.uneven); };
    const double below = uneven_with(number - 1), above = uneven_with(number + 1);
    // What hangs over what hangs keeps all light from above from it.
    const WallCourse* const next = number + 1 < style.count ? &style.courses[number + 1] : nullptr;
    const double under = !next || (hangs(next->cut.shape) && !hangs(course.cut.shape)) ? 0 : hangs(next->cut.shape) ? kDeepShade : std::max(next->out - course.out, 0.0);
    double high = 1;
    for (int other = number; other < style.count && grows(style.courses[other].cut.shape); other++) high = style.courses[other].high;
    // The next course covers a ledge if it stands out further than any two stones differ. What lies level on the wall is there once more with its top.
    constexpr double kCovers = 0.4;
    const bool covered = hidden_ && !on_top && course.cut.shape == StoneCut::kHewn && (under > kCovers || (!next && course.cut.seamless && course.low >= 1 && run.far > 0));
    if (run.is_unseen() && !on_top) add_ends(run, course, from, to, corners);
    if (!on_top) add_wedges(run, course, joints, {0, joints.seed, 0, 0, false, false, below, above, under, high, {}}, from, to, corners);
    int first = std::clamp(whole((from - joints.from) / joints.length + joints.shift) - 1, 0, joints.count - 1);
    while (first > 0 && joints.at(first) > from) first--;
    for (int stone = first; stone < joints.count && (stone == 0 || joints.at(stone) < to); stone++) {
        Place place{stone, joints.seed, joints.at(stone) + joints.half(stone), joints.at(stone + 1) - joints.half(stone + 1), stone == 0, stone + 1 == joints.count, below, above, under, high, {}, false};
        // Where the wall ends in the open one looks in below what covers it.
        place.covered = covered && !(place.first && run.first.kind == End::kUpright) && !(place.last && run.last.kind == End::kUpright);
        if (!place.last && place.to <= from) continue;
        // In a corner between two walls there is no room for a thorn, only for the shade of both.
        if (course.cut.shape == StoneCut::kThorn && ((place.first && run.first.kind == End::kInner) || (place.last && run.last.kind == End::kInner))) continue;
        if (!on_top) place.lay = lay_of(run, joints, place);
        const double middle = (place.from + place.to) / 2;
        const StoneCut::Shape shape = course.cut.shape;
        // One that lies in two parts of a wall is in both, each its own piece of it: whole it would lie over the slabs above it that came with the part before.
        if (shape == StoneCut::kRinged && stands_plain(run, course, place)) {
            std::vector<Corner> whole;
            add_ringed(run, course, place, lit(course, place), whole);
            float Corner::*const along = looks_aside(run) ? &Corner::y : &Corner::x;
            const bool is_cut = place.from < from || place.to > to;
            for (size_t quad = 0; is_cut && quad < whole.size(); quad += 4) CutFace::of(&whole[quad]).cut(along, from, true).cut(along, to, false).add(corners);
            if (!is_cut) corners.insert(corners.end(), whole.begin(), whole.end());
            continue;
        }
        if ((shape == StoneCut::kEyed || shape == StoneCut::kPeaked) && stands_plain(run, course, place)) {
            if (middle < from || middle >= to) continue;
            if (shape == StoneCut::kEyed) add_eyed(run, course, place, lit(course, place), corners);
            else add_peaked(run, course, place, lit(course, place), corners);
            continue;
        }
        add_stone(run, course, place, on_top, from, to, corners);
    }
    if (on_top && over_rocks) add_heads(run, style.courses[number - 1], number - 1, from, to, corners);
}

// Whether one of the carved stones may be there: nothing else is drawn in its place. One looks over a wall in the south, and rocks that stand on it would hide a crack behind them.
// Nor has a rock its point in the middle of what hangs on that wall.
bool WallCourses::stands_plain(const Run& run, const WallCourse& course, const Place& place) const {
    constexpr double kBeside = 1;
    const double grid_from = looks_aside(run) ? grid_.y : grid_.x;
    if (!is_plain(run, whole(((place.from + place.to) / 2 - grid_from) / kTile))) return false;
    return course.cut.shape != StoneCut::kPeaked || (!has_hung(run, place.from + kBeside, place.to - kBeside) && !(run.way == kNorth && is_cracked(run, place.from + kBeside, place.to - kBeside)));
}

double WallCourses::light_in_stone(int kind) {
    constexpr int kFortress = 11;  // The stone of its tops is so dark that one within its pale ledge would be a shaft.
    return has_plain_tops(kind) || kind == kFortress ? kPlainInStone : kInStone;
}

// So much of the light has one of them. The shader knows by it which stone that is, and whether there is only one (stone_shaders.h).
double WallCourses::lit(const WallCourse& course, const Place& place) const {
    if (course.cut.seamless) return 1;
    return stone_variety(grid_.wall_kind).is_cut ? lit_beside(course, place) : lit(course, chance(place.number, place.seed, 53));
}

// `dice`: from 0 to 1
double WallCourses::lit(const WallCourse& course, double dice) const {
    // The lightest of rough stones would stand out of all others and look wet: it is round, and some side of it has all light from above.
    const double least = wall_roughness(grid_.wall_kind) > 0.9f ? 0.35 : 0, much = least + (1 - least) * dice;
    return course.cut.shape == StoneCut::kBrick ? mix(kMostOfBricks, kLeastOfBricks, much) : 0.985 - course.cut.mottled * much;
}

void WallCourses::add_stone(const Run& run, const WallCourse& course, const Place& place, bool on_top, double from, double to, std::vector<Corner>& corners) const {
    constexpr double kBehindRocks = 0.3;
    const double middle = (place.from + place.to) / 2, grid_from = looks_aside(run) ? grid_.y : grid_.x;
    Stone made = hangs(course.cut.shape) ? hang(run, course, place) : grows(course.cut.shape) ? grow(run, course, place) : shape(run, course, place, on_top, in_stone_);
    settle(made);
    bend(made, run, place);
    if (place.covered) made.hidden = course.high >= 1 ? kLedge : kBack;
    made.lit = lit(course, place);
    if (on_top && in_stone_ && run.part != WallPart::kLow) made.lit = kOnEdge + 0.3 * (made.lit - 0.855), made.shown = light_in_stone(grid_.wall_kind);
    // The drift above the sandstone roll shades its top along the side walls. Light from a gap can still fall on it.
    if (in_stone_ && grid_.wall_kind == 6 && looks_aside(run) && run.part == WallPart::kUpper && course.high >= 1) {
        if (on_top) made.shown *= 0.78;
        else made.lit *= 0.78;
    }
    const WallStyle style = style_of(run);
    const bool over_rocks = style.count > 1 && style.courses[style.count - 2].cut.shape == StoneCut::kPeaked, is_field = on_top && has_plain_tops(grid_.wall_kind);
    if (is_field && in_stone_) made.lit = kOnEdge;
    // Close to a lamp the narrow top behind rocks in the south would be a plank.
    const bool is_behind_rocks = on_top && over_rocks && run.part == WallPart::kLow;
    if (is_behind_rocks) made.lit = kBehindRocks;
    // A beam has all of the light, as whatever has no joints. By a crumb less the shader knows one whose fibres run from the north to the south.
    const bool is_beam = course.matter == Matter::kWood && course.cut.seamless;
    if (is_beam && !(on_top && in_stone_)) made.lit = looks_aside(run) ? (course.hewn ? kHewnAside : kTimberAside) : course.hewn ? kHewn : 1;
    const auto of_this = [&](Stone::Colour colour) {
        colour.matter = course.matter;
        return colour;
    };
    const Stone::Colour on_tops = of_this(on_top_of(is_behind_rocks ? WallStones::kOfSides : WallStones::kOfTops));
    made.has_line = has_outer_line(grid_.wall_kind);
    made.is_lip = !on_top && in_stone_ && run.part != WallPart::kLow && run.far > 0 && course.high >= 1;
    made.edge = made.has_line ? of_this(on_top_of(WallStones::kOfEdges)) : on_tops;
    for (int column = 0; column < kColumns && on_top; column++) {
        Node (&nodes)[kRows] = made.nodes[column];
        if (!made.has_line) nodes[kFar].up = nodes[kBack].up;
        for (Node& node : nodes) node.across = is_field ? 0.5 : node.across;  // There is no joint beside it.
        // Rocks end in it. A worn edge over them would be one that a mason has laid.
        if (over_rocks) nodes[kEdge].z = nodes[kLedge].z, nodes[kEdge].back = nodes[kLedge].back, nodes[kEdge].up = nodes[kLedge].up = nodes[kBack].up, nodes[kEdge].normal = nodes[kLedge].normal = {0, 0, 1};
    }
    // The lip of the mines is another rock than all below it. The drawing of the wall around a lower floor does not have it, but the tops do.
    const bool over_bricks = run.part == WallPart::kUpper && run.lower > 0;
    // Every stone of a drawing has a tone of its own (own_tones.h). In a house a beam and plaster are one piece, and so they take it from one place.
    const double whence = is_house_kind(grid_.wall_kind) && course.cut.seamless ? (run.from + run.to) / 2 : middle;
    const auto in_tone = [&](int tone) {
        const int own = own_tone(grid_.wall_kind, tone, over_bricks);
        return of_this(own == kTones - 1 && run.storey == CellGrid::kLower ? on_top_of(WallStones::kOfLedges) : colour_of(run, whence, own));
    };
    made.front = on_top ? on_tops : in_tone(course.front);
    // Of what leads down to the north one sees nothing but ledges, and their colour is that of the front.
    made.top = on_top ? on_tops : in_tone(run.is_unseen() ? course.front : course.top);
    // The dark of the joint at its foot, but not at the points of thorns
    made.below = on_top ? on_tops : course.cut.shape == StoneCut::kThorn ? made.front : of_this(colour_of(run, whence, 0));
    // Where the drawing has something else on the wall, that goes over the stones.
    const bool split = course.cut.shape == StoneCut::kSplit || course.cut.shape == StoneCut::kTooth;
    made.flat = split ? 0.65 : course.cut.firm ? 1 : 0;
    if (course.cut.firm) made.turned = place.lay.turned * (1 - kFormLeans), made.nods = place.lay.nods * (1 - kFormLeans);
    const double start = std::max(from, made.from), stop = std::min(to, made.to);
    const int first_tile = whole((start - grid_from) / kTile), last_tile = whole((stop - 1e-3 - grid_from) / kTile);
    bool plain = true;
    for (int tile = first_tile; tile <= last_tile && !on_top; tile++) plain = plain && is_plain(run, tile);
    if (plain) {
        put(run, made, start, stop, true, corners);
        if (!on_top) add_chips(run, course, place, made, start, stop, corners);
        return;
    }
    for (int tile = first_tile; tile <= last_tile; tile++) {
        const double begins = grid_from + tile * kTile;
        put(run, made, std::max(begins, start), std::min(begins + kTile, stop), is_plain(run, tile), corners);
    }
}

// Beside the way through a low wall one sees the ends of its steps. Their stones come after these, which lie below them otherwise.
void WallCourses::add_ends(const Run& run, const WallCourse& course, double from, double to, std::vector<Corner>& corners) const {
    constexpr double kRound = 2.4;
    const double front = run.lean * run.risen(course.low) - 0.3, back = run.lean * run.risen(course.high) + kGap, high = run.high * run.risen(course.high) - 0.1;
    for (const bool last : {false, true}) {
        const End& end = last ? run.last : run.first;
        const double along = last ? run.to : run.from;
        if (end.kind != End::kUpright || end.slant != 0 || end.goes_on || along < from || along > to) continue;
        const Vector normal{last ? 1.0 : -1.0, 0, 0};
        Stone stone;
        stone.front = colour_of(run, along + (last ? -1 : 1) * kTile / 2.0, own_tone(grid_.wall_kind, course.front));
        for (const Node& node : {Node{along, front, 0, normal, 0.4}, Node{along, back, 0, normal, 0.4}, Node{along, back, high, normal, 0.7}, Node{along, front + kRound, high, normal, 0.7}}) {
            corners.push_back(corner(run, stone.front, stone.lit, node, true));
        }
    }
}

// Two stones, a little thicker than what stands out of the wall. One sees them from above and from the south.
void WallCourses::add_profile(const Run& run, double low, std::vector<Corner>& corners) const {
    if (in_stone_) return;  // There its ledge goes down (edge_walls).
    constexpr int kStones = 2;
    constexpr double kOut = kStandsOut, kFirst = 0.15, kLit = 1, kOfTop = 0.93;
    const double top = run.high + kRaised * 1.5, slope = std::hypot(run.lean, run.high), ahead = run.high / slope, up = run.lean / slope, on_it = 0.5 * kPaleEdge / kTopShown;
    const Vector front{0, ahead, up}, south{0.96, 0, 0.28};
    const bool has_line = has_outer_line(grid_.wall_kind);
    const Stone::Colour colour = on_top_of(has_line ? WallStones::kOfEdges : WallStones::kOfTops);
    for (int stone = 0; stone < kStones; stone++) {
        const auto node = [&](int end, double along, double out, const Vector& normal, double open, double beside) {
            const double z = low + (top - low) * (stone + end) / kStones;
            return Node{along, run.lean * z / run.high - out * ahead, z + out * up, normal, open, static_cast<double>(end), 0.5 + kFirst + beside};
        };
        const Node nodes[] = {node(0, run.to - kPaleEdge, kOut, front, kLit, 0), node(0, run.to, kOut, front, kLit, on_it),
                              node(1, run.to, kOut, front, kLit, on_it), node(1, run.to - kPaleEdge, kOut, front, kLit, 0),
                              node(0, run.to, kOut, south, kToUs, on_it), node(0, run.to, 0, south, kToUs, on_it * 2),
                              node(1, run.to, 0, south, kToUs, on_it * 2), node(1, run.to, kOut, south, kToUs, on_it)};
        for (const Node& at : nodes) corners.push_back(corner(run, colour, has_line ? kOnEdge : kOfTop, at, true));
    }
}

// --- The form of a stone ---------------------------------------------------------------------------------------------

WallCourses::Stone WallCourses::shape(const Run& run, const WallCourse& course, const Place& place, bool on_top, bool in_hall) {
    const StoneCut& cut = course.cut;
    const bool split = cut.shape == StoneCut::kSplit, brick = cut.shape == StoneCut::kBrick, crowns = on_top || (run.far > 0 && course.high >= 1);
    const bool meets_first = place.first && run.first.kind != End::kUpright, meets_last = place.last && run.last.kind != End::kUpright;
    const auto any = [&](int which) { return chance(place.number, place.seed, which) * 2 - 1; };  // from -1 to 1
    const double wide = place.to - place.from, lower = run.risen(course.low), upper = run.risen(course.high);
    const bool small = wide < kSmall;
    // Of what looks to the north one sees nothing but its ledge, and the dark below that where a corner has broken off.
    const bool has_front = course.high > course.low && !run.is_unseen(), begins = lower <= 0;
    Stone stone;
    stone.rows[kGroove] = !on_top && has_front && !brick;
    stone.rows[kFoot] = !on_top || (run.is_unseen() && course.high > course.low);
    stone.rows[kMiddle] = !on_top && has_front && !small && (split || cut.bulge > 0);
    stone.rows[kEdge] = true;
    stone.rows[kLedge] = !brick;
    stone.rows[kBack] = on_top || (!crowns && (!brick || course.high >= 1));  // over the last row of bricks the corners of another wall may have broken off
    stone.rows[kFar] = on_top && !run.meets;
    for (int column = 0; column < kColumns; column++) stone.columns[column] = column == 0 || column + 1 == kColumns || (!brick && (column != 2 || split || (cut.bulge > 0 && !small)));
    // So much of each corner is gone: at the left and at the right end, below and above. The joint beside it belongs to both stones.
    double broken[2][2] = {}, beside[2][2] = {};
    const auto gone_of = [&](int number, int right, int above) {
        const int which = number * 4 + right * 2 + above;
        return chance(which, place.seed, 58) < cut.broken ? 1.8 + 1.4 * chance(which, place.seed, 59) : 0;
    };
    for (int i = 0; i < 4; i++) {
        const int right = i / 2, above = i % 2;
        if (right ? meets_last : meets_first) continue;
        broken[right][above] = gone_of(place.number, right, above);
        beside[right][above] = (right ? place.last : place.first) ? broken[right][above] : std::max(broken[right][above], gone_of(place.number + (right ? 1 : -1), !right, above));
    }
    const double differs = meets_first || meets_last ? 0 : cut.uneven;
    const double edge = std::min(cut.firm ? kWornEnd : cut.round + cut.corner * 0.4, wide * 0.36), form = cut.firm ? kFormLeans : 1;
    const double middle = (place.from + place.to) / 2 + (split ? any(56) * wide * 0.16 : 0), inside = cut.seamless ? kInside : 0;
    const double places[kColumns] = {place.from, place.from + edge, middle, place.to - edge, place.to};
    for (int column = 0; column < kColumns; column++) {
        const double along = places[column];
        const bool ends = column == 0 || column + 1 == kColumns, right = column > 2;
        const bool folds = (column == 0 && place.first && run.first.kind == End::kOuter) || (ends && right && place.last && run.last.kind == End::kOuter);
        const bool sunk = ends && !folds;
        // Most of them lie about where they should, and a few do not.
        const double stands = differs > 0 ? any(54) * std::fabs(any(54)) * cut.stands : 0;
        const double out = course.out + (ends ? 0 : stands + place.lay.stands + form * place.lay.turned * (along - middle)), nods = ends || !has_front ? 0 : form * place.lay.nods * std::max((upper - lower) * run.high / 2 - cut.round, 0.0), raised = crowns ? kRaised + (ends || cut.seamless ? 0 : any(60) * std::min(differs, 1.0) * 0.5) : 0;
        const double bulge = cut.bulge * (column == 2 ? 1 : ends ? 0 : cut.full), joint = sunk ? cut.joint : 0;
        const double foot = border(run, course.low, place.below, along), head = border(run, course.high, place.above, along);
        // One would not see the outer edge of a wall before us if it fell away as much as those that we look down on. In a corner both meet.
        const double falls = run.way == kSouth || run.around || (column == 0 && meets_first) || (column + 1 == kColumns && meets_last) ? 0.6 : 1.6;
        const double round = has_front ? std::min(cut.round, (head - foot) * (cut.firm ? kWornHigh : 0.4)) : cut.round;
        for (int row = 0; row < kRows; row++) {
            const bool above = row >= kEdge;
            const double gone = sunk ? beside[right][above] : column != 2 ? broken[right][above] : 0, inset = sunk ? cut.corner + (has_front ? gone : 0) : 0;
            const bool inner = !ends && row > kGroove && row < kBack;
            const double rough = split && inner ? cut.uneven * (chance(place.number * 8 + column, place.seed * 8 + row, 57) * 2 - 1) * 0.6 : 0;
            // On a wall that leans back so far
            const auto behind = [&](double lean) {
                const double level = course.ledge * (upper - lower) * lean, front = lean * upper - level - out - nods + joint - rough + (has_front || !sunk ? 0 : gone);
                switch (row) {
                    case kGroove: return lean * lower + (begins ? -0.3 : kGap - 0.4);
                    case kFoot: return lean * lower - out + nods + (has_front ? joint - bulge * 0.4 - rough : -0.3);
                    case kMiddle: return mix(lean * lower, lean * upper - level, 0.5) - out + joint - bulge - rough;
                    case kEdge: return front - bulge * 0.4;
                    // Below what lies on the wall's top it reaches further, because that may end a little behind it.
                    case kLedge: return crowns ? (on_top ? front - bulge * 0.4 + round * 0.9 : std::max(front - bulge * 0.4 + 3, lean * upper + 1.6)) : std::min(front - bulge * 0.4 + round * 0.9, lean * upper);
                    case kBack: return crowns ? run.far - (run.meets ? kBefore : kPaleEdge) : lean * upper + kGap;
                    default: return run.far + 0.3 + (ends ? 0 : (any(61) + 1) * std::min(differs, 1.0) * 0.3);
                }
            };
            const double top = head + raised, most = has_front ? (top - foot) * 0.45 : 9, sinks = sunk && crowns ? cut.joint * 0.8 : 0;
            // Where two courses rise and fall between other places, the upper one goes on a little below the lower one's ledge.
            // An eye that goes around sees through every gap between the two, also where a corner has broken off.
            const double heights[kRows] = {begins ? foot : foot - cut.uneven * 0.6 - (run.around ? 1.5 : 0), foot + (has_front ? std::min(round * 0.8 + inset, most) : 0), (foot + top) / 2 + rough * 0.7, top - std::min(round + inset, most),
                                           top - sinks - inset * 0.5, top - sinks, top - sinks - falls};
            // Little light from above gets below a ledge. That at the top of a wall ends in a dark joint, but not in a hall, where the light falls from the windows over it.
            const double kept = has_front && !on_top ? 1 - 0.75 * std::min(place.under / kDeepShade, 1.0) : 1;
            const double open[kRows] = {0.30, has_front ? (cut.firm ? 0.94 : 0.78) * (0.4 + 0.6 * kept) : 0.35, 0.94 * (0.2 + 0.8 * kept), kept, crowns && !on_top && !in_hall ? 0.4 : kept, crowns ? 1 : 0.58 * kept, 1};
            Node& node = stone.nodes[column][row];
            node.back = behind(run.lean);
            node.z = heights[row];
            node.across = inside + (1 - 2 * inside) * (along - place.from) / wide;
            node.up = brick ? above : above ? 0.5 : 0.5 - 0.5 * (top - node.z) / std::max(top - foot, kLeastFront);
            // Its joints lean to a side from its foot to its head.
            const double high_on_it = std::clamp((node.z - foot) / std::max(head - foot, 1.0), 0.0, 1.0) - 0.5, leans = column < 2 ? place.lay.first : right ? place.lay.last : (place.lay.first + place.lay.last) / 2;
            node.along = along + (ends ? 0 : (right ? -1 : 1) * gone * 0.7) + leans * high_on_it;
            // At its ends it goes along with what it meets there, and so does the place next to them.
            const double shifts_first = place.first ? run.begins(behind(run.other), node.z) - place.from : 0;
            const double shifts_last = place.last ? run.ends(behind(run.other), node.z) - place.to : 0;
            if (column < 2) node.along += shifts_first;
            if (column > 2) node.along += shifts_last;
            // The crown of the other wall begins behind a corner that stands out, also beside a stone that is not the last.
            if (on_top && run.first.kind == End::kOuter) node.along = std::max(node.along, run.begins(behind(run.other), node.z));
            if (on_top && run.last.kind == End::kOuter) node.along = std::min(node.along, run.ends(behind(run.other), node.z));
            const double risen = std::clamp(node.z / run.high, 0.0, 1.0);
            node.open = (run.part == WallPart::kAbove ? 1 : run.part == WallPart::kLow ? 0.35 + 0.65 * risen : 0.50 + 0.50 * std::sqrt(risen)) * open[row] * (sunk && !cut.seamless ? 0.5 : 1) * (1 - mix(course.shaded_below < 0 ? course.shaded : course.shaded_below, course.shaded, above ? 1 : row == kMiddle ? 0.5 : 0));
        }
        // Where it lies so far back under a ledge that its upper edge looks down, that ends where its front does. A crumb of the dark there would lie on the other wall's ledge.
        Node (&nodes)[kRows] = stone.nodes[column];
        if (folds && nodes[kEdge].back - nodes[kLedge].back > kAwayAside * (nodes[kLedge].z - nodes[kEdge].z)) {
            for (const int row : {kLedge, kBack}) nodes[row].along = right ? std::min(nodes[row].along, nodes[kEdge].along) : std::max(nodes[row].along, nodes[kEdge].along);
        }
        if (brick) continue;
        // Tops have no joint at their outer edge.
        for (const int row : {kLedge, kBack}) {
            stone.nodes[column][row].up += 0.5 * std::clamp((stone.nodes[column][row].back - stone.nodes[column][kEdge].back) / (on_top ? kTopShown : kLedgeShown), 0.0, on_top ? 0.92 : 1.0);
        }
        stone.nodes[column][kFar].up = stone.nodes[column][kBack].up - 0.5 * (kPaleEdge + falls * 0.5) / kTopShown;
    }
    return stone;
}

// None of its columns lies over the next one, also where it was cut off in a corner.
void WallCourses::settle(Stone& stone) {
    stone.from = 1e9;
    stone.to = -1e9;
    for (int row = 0; row < kRows; row++) {
        for (int column = 0; column < kColumns; column++) {
            double& along = stone.nodes[column][row].along;
            if (column > 0) along = std::max(along, stone.nodes[column - 1][row].along);
            if (!stone.rows[row]) continue;
            stone.from = std::min(stone.from, along);
            stone.to = std::max(stone.to, along);
        }
    }
}

// The way that every corner of the net faces: that of the faces around it, and of large ones more.
void WallCourses::bend(Stone& stone, const Run& run, const Place& place) {
    const auto at = [&](int column, int row) {
        const Node& node = stone.nodes[column][row];
        return Vector{node.along, -node.back, node.z};
    };
    for (int left = 0, column = 1; column < kColumns; column++) {
        if (!stone.columns[column]) continue;
        for (int below = kRows, row = 0; row < kRows; row++) {
            if (!stone.rows[row]) continue;
            if (below < kRows) {
                const Vector faces = cross(at(column, row) - at(left, below), at(left, row) - at(column, below)) * -1.0;
                for (Node* const node : {&stone.nodes[left][below], &stone.nodes[column][below], &stone.nodes[left][row], &stone.nodes[column][row]}) node->normal = node->normal + faces;
            }
            below = row;
        }
        left = column;
    }
    for (int column = 0; column < kColumns; column++) {
        for (Node& node : stone.nodes[column]) {
            Vector& normal = node.normal;
            // Around a corner that stands out the other wall faces the other way.
            if (column == 0 && place.first && run.first.kind == End::kOuter) normal = normal + Vector{-normal.y, normal.x, normal.z};
            if (column + 1 == kColumns && place.last && run.last.kind == End::kOuter) normal = normal + Vector{normal.y, -normal.x, normal.z};
            normal = unit(normal);
            // A brick is one flat face. How it lies says only the way it faces.
            if (!stone.columns[1]) normal = unit(normal + Vector{-place.lay.turned, 0, -place.lay.nods});
        }
    }
}

// --- Its faces -------------------------------------------------------------------------------------------------------

// What of it lies between two places along the wall.
void WallCourses::put(const Run& run, const Stone& stone, double from, double to, bool plain, std::vector<Corner>& corners) const {
    // From its foot on: what hangs over goes over what is below that, also beside it.
    for (int below = kRows, row = 0; row < kRows; row++) {
        if (!stone.rows[row]) continue;
        const int lines[2] = {below, row};
        below = row;
        std::vector<Corner>& those = hidden_ && row == stone.hidden ? *hidden_ : corners;
        for (int left = 0, column = 1; column < kColumns && lines[0] < kRows; column++) {
            if (!stone.columns[column]) continue;
            const Node (&first)[kRows] = stone.nodes[left], (&second)[kRows] = stone.nodes[column];
            left = column;
            // What looks down below a ledge is behind its front, and would be drawn over that of the stone beside it.
            const auto looks_away = [&](const Node (&nodes)[kRows]) {
                return !run.around && nodes[kGroove].back - nodes[row].back > (looks_aside(run) ? kAwayAside : kAway) * (nodes[row].z - nodes[kGroove].z);
            };
            if (lines[0] == kGroove && looks_away(first) && looks_away(second)) continue;
            // The part of its lower and of its upper edge that lies there
            double parts[2][2];
            for (int i = 0; i < 2; i++) {
                const double start = first[lines[i]].along, wide = std::max(second[lines[i]].along - start, 1e-6);
                parts[i][0] = std::clamp((from - start) / wide, 0.0, 1.0);
                parts[i][1] = std::clamp((to - start) / wide, 0.0, 1.0);
            }
            if (parts[0][1] - parts[0][0] < 1e-4 && parts[1][1] - parts[1][0] < 1e-4) continue;
            const auto between = [&](int line, double part) {
                const Node &a = first[line], &b = second[line];
                return Node{mix(a.along, b.along, part), mix(a.back, b.back, part), mix(a.z, b.z, part), a.normal * (1 - part) + b.normal * part, mix(a.open, b.open, part),
                            mix(a.across, b.across, part), mix(a.up, b.up, part)};
            };
            Node around[4] = {between(lines[0], parts[0][0]), between(lines[0], parts[0][1]), between(row, parts[1][1]), between(row, parts[1][0])};
            if (stone.flat > 0) {
                const auto place = [](const Node& node) { return Vector{node.along, -node.back, node.z}; };
                const Vector faces = cross(place(second[row]) - place(first[lines[0]]), place(first[row]) - place(second[lines[0]])) * -1.0;
                if (length(faces) < 1e-6) continue;
                const Vector face = unit(faces) + Vector{-stone.turned, 0, -stone.nods};
                for (Node& node : around) node.normal = node.normal * (1 - stone.flat) + face * stone.flat;
            }
            const bool is_edge = row == kFar || (row == kLedge && stone.is_lip);
            const Stone::Colour& colour = is_edge ? stone.edge : row > kEdge ? stone.top : lines[0] == kGroove ? stone.below : stone.front;
            for (Node& node : around) {
                const bool is_line = is_edge && stone.has_line;
                if (!is_line) node.open *= stone.shown;
                else if (run.part == WallPart::kLow) node.open *= kToUs;
                those.push_back(corner(run, colour, is_line ? kOnEdge : stone.lit, node, plain));
            }
        }
    }
}

// A cut block has lost splinters along its worn upper edge. Where one has come off its front that edge reaches further down, and is as light there. Where one has come off
// the edge itself, the front reaches into it.
void WallCourses::add_chips(const Run& run, const WallCourse& course, const Place& place, const Stone& stone, double from, double to, std::vector<Corner>& corners) const {
    constexpr double kNear = 3.4, kHalf = 1.2, kWider = 1.6, kDown = 0.35, kDeeper = 0.65;  // so far from the edge of a tile its middle is at least, and how large it is
    constexpr double kOffEdge = 0.4, kLeast = 0.45, kMore = 0.4;                             // so many come off the edge, and so much of that is gone there
    if (course.cut.chips <= 0 || !stone.rows[kFoot] || !stone.rows[kLedge] || !stone.columns[1]) return;
    const double grid_from = looks_aside(run) ? grid_.y : grid_.x;
    const Node (&first)[kRows] = stone.nodes[1], (&last)[kRows] = stone.nodes[kColumns - 2];
    const double tall = first[kEdge].z - first[kFoot].z;
    const auto place_of = [](const Node& node) { return Vector{node.along, -node.back, node.z}; };
    // The way that the piece of the stone between two of its rows faces
    const auto facing = [&](Row below, Row above) { return unit(cross(place_of(last[above]) - place_of(first[below]), place_of(first[above]) - place_of(last[below])) * -1.0); };
    for (int tile = whole((from - grid_from) / kTile); grid_from + tile * kTile < to; tile++) {
        const auto dice = [&](int which) { return chance(tile * 8 + which, place.seed, 74); };
        if (dice(0) >= course.cut.chips / 2) continue;
        const double middle = grid_from + (tile + 0.5) * kTile + (dice(1) * 2 - 1) * (kTile / 2.0 - kNear), half = kHalf + kWider * dice(2), left = middle - half, right = middle + half;
        if (left < std::max(from, first[kEdge].along + 0.2) || right > std::min(to, last[kEdge].along - 0.2)) continue;
        const bool off_edge = dice(3) < kOffEdge;
        const Row there = off_edge ? kLedge : kFoot;
        const double most = off_edge ? kLeast + kMore * dice(4) : std::min((kDown + kDeeper * dice(4)) / std::max(tall, 1e-6), 0.3);
        const Vector normal = off_edge ? facing(kFoot, kEdge) : facing(kEdge, kLedge);
        // On the stone, so much of the way from its edge to that row
        const auto at = [&](double along, double part) {
            const double across = (along - first[kEdge].along) / std::max(last[kEdge].along - first[kEdge].along, 1e-6);
            const auto of = [&](double Node::*what) { return mix(mix(first[kEdge].*what, last[kEdge].*what, across), mix(first[there].*what, last[there].*what, across), part); };
            Node node;
            node.along = along;
            node.back = of(&Node::back);
            node.z = of(&Node::z);
            node.normal = normal;
            node.open = mix(first[kEdge].open, last[kEdge].open, across);
            return node;
        };
        Node around[4] = {at(left, 0), at(middle - half * (0.2 + 0.6 * dice(5)), most * (0.6 + 0.4 * dice(6))), at(middle + half * (0.2 + 0.6 * dice(7)), most), at(right, 0)};
        if (off_edge) std::swap(around[0], around[3]), std::swap(around[1], around[2]);
        for (const Node& node : around) corners.push_back(corner(run, stone.front, stone.lit, node, true));
    }
}

WallCourses::Stone::Colour WallCourses::on_top_of(WallStones::Colour which) {
    const WallStones::Spot pixel = WallStones::colour(which);
    return {pixel.x + 0.5 + static_cast<double>(kRoof), pixel.y + 0.5};
}

Vector WallCourses::told(const Vector& normal) {
    if (normal.z >= 0 || !AllAround::is_on()) return normal;
    const double level = std::hypot(normal.x, normal.y);
    return level > 0.001 ? Vector{normal.x / level, normal.y / level, 0} : Vector{0, 1, 0};
}

Corner WallCourses::corner(const Run& run, const Stone::Colour& colour, double lit, const Node& node, bool plain) {
    const Vector normal = told(unit(node.normal));
    const bool aside = looks_aside(run);
    const int ahead = inward(run);
    const double line = run.line + ahead * node.back, x = aside ? line : node.along, y = aside ? node.along : line;
    const double nx = aside ? -ahead * normal.y : normal.x, ny = aside ? normal.x : -ahead * normal.y;
    const auto within = [](double pixel, double part) { return std::floor(pixel) + 0.04 + 0.92 * std::clamp(part, 0.0, 1.0); };
    double u = within(colour.u, node.across) + static_cast<double>(kPlain), v = within(colour.v, node.up);
    if (!plain) {
        // What the drawing has at this height
        const double part = std::clamp((node.z / run.high - run.lower) / (run.upper - run.lower), 0.0, 1.0), far = run.line + ahead * (run.deep + part * 2.98) * kTile;
        u = aside ? far : x;
        v = aside ? y : far;
    }
    const uint32_t shade = byte(128 + 127 * nx) | byte(128 + 127 * ny) << 8 | byte(255 * node.open) << 16 | byte(255 * (plain ? lit : 1)) << 24;
    const float matter = plain ? static_cast<float>(colour.matter) * Relief::kMatter : 0;
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(run.base + node.z), shade, static_cast<float>(u) + run.more, static_cast<float>(v) + matter};
}

}  // namespace beyond
