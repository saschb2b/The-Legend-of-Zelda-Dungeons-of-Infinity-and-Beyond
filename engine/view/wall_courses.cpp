#include "view/wall_courses.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

using Run = WallCourses::Run;
using End = WallCourses::End;

constexpr double kGap = 1;      // pixels that the joint between two courses lies behind the wall
constexpr double kRaised = 1;   // so much thicker is what lies on the top of a wall than that top
constexpr double kBefore = 0.6;  // so far before the ridge of a wall between two floors does it end
constexpr double kSmall = 9;    // a shorter stone has a simpler net
// Pixels of a stone's front, of its ledge and of a top that the shader spreads over them (kOnStone). What is narrow shows less of a stone.
constexpr double kLeastFront = 6, kLedgeShown = 4, kTopShown = 19;
constexpr int kSearch = 7;      // tiles to one that shows a tone
constexpr int kCornerWide = 4;  // tiles from the last stone of a wall over its corner to the next two straight ones
constexpr double kAway = 1.4, kAwayAside = 0.7;  // of its height: what stands out further is never seen from below, on a wall before us and at a side
constexpr double kFade = 8;     // pixels before a corner in which all courses get even, so that those of both walls meet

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

// Whether the drawing has nothing but the wall on one tile along it.
bool WallCourses::is_plain(const Run& run, int tile) const {
    const bool aside = looks_aside(run);
    const int foot = whole((run.line - (aside ? grid_.x : grid_.y)) / kTile);
    for (int i = 0; i < 3; i++) {
        const int line = inward(run) > 0 ? foot + run.deep + i : foot - 1 - run.deep - i, column = aside ? line : tile, row = aside ? tile : line;
        if (grid_.has(column, row) && grid_.walls[run.storey][grid_.at(column, row)] == WallMark::kElse) return false;
    }
    return true;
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
    // Folds and scales have their lowest point at such a corner, so half of it is on either side.
    const bool halved = hanging && !thorn, first = halved && run.first.kind == End::kOuter, last = halved && run.last.kind == End::kOuter;
    const double halves = (first + last) * 0.5;
    const int whole_ones = std::max(static_cast<int>(std::lround((joints.to - joints.from) / course.length - halves)), 1);
    joints.length = (joints.to - joints.from) / (whole_ones + halves);
    joints.count = whole_ones + first + last;
    if (first) joints.shift = 0.5;
    if (!hanging && course.shifted && joints.length / 2 > kShortest) {
        joints.shift = 0.5;
        joints.count++;
    }
    joints.differs = std::min(std::max(course.cut.uneven * 1.6, joints.length * course.cut.varied), joints.length * 0.6);
    joints.seed = (whole(run.line) * 4 + run.way) * 16 + number;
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
    const WallStyle style = wall_style(grid_.wall_kind, run.part);
    for (int number = 0; number < style.count; number++) {
        if (std::min(whole(style.courses[number].high * parts - 0.01), parts - 1) == part) add(run, number, from, to, corners);
    }
}

void WallCourses::build(const Run& run, int number, bool on_top, double from, double to, std::vector<Corner>& corners) const {
    const WallStyle style = wall_style(grid_.wall_kind, run.part);
    if (number >= style.count || (on_top && run.far <= 0)) return;
    const WallCourse& course = style.courses[number];
    if (course.cut.shape == StoneCut::kCrag) return add_crag(run, course, on_top, from, to, corners);
    // What looks to the north is never seen, only the edge of what lies on it.
    if (run.way == kNorth && !on_top && run.far > 0 && number + 1 == style.count) return;
    const Joints joints = joints_of(run, course, number);
    // Where two courses meet they have the same border.
    const auto uneven_with = [&](int other) { return other < 0 || other >= style.count ? 0 : std::min(course.cut.uneven, style.courses[other].cut.uneven); };
    const double below = uneven_with(number - 1), above = uneven_with(number + 1);
    const double grid_from = looks_aside(run) ? grid_.y : grid_.x;
    if (run.way == kNorth && !on_top) add_ends(run, course, from, to, corners);
    int first = std::clamp(whole((from - joints.from) / joints.length + joints.shift) - 1, 0, joints.count - 1);
    while (first > 0 && joints.at(first) > from) first--;
    for (int stone = first; stone < joints.count && (stone == 0 || joints.at(stone) < to); stone++) {
        const Place place{stone, joints.seed, joints.at(stone), joints.at(stone + 1), stone == 0, stone + 1 == joints.count, below, above};
        if (!place.last && place.to <= from) continue;
        const double middle = (place.from + place.to) / 2, mottled = 0.985 - course.cut.mottled * chance(stone, joints.seed, 53);
        if ((course.cut.shape == StoneCut::kEyed || course.cut.shape == StoneCut::kPeaked) && is_plain(run, whole((middle - grid_from) / kTile))) {
            if (middle < from || middle >= to) continue;
            if (course.cut.shape == StoneCut::kEyed) add_eyed(run, course, place, mottled, corners);
            else add_peaked(run, course, place, mottled, corners);
            continue;
        }
        Stone made = hangs(course.cut.shape) ? hang(run, course, place) : shape(run, course, place, on_top);
        settle(made);
        bend(made, run, place);
        // The shader knows by it which stone that is, and whether there is only one (stone_shaders.h).
        made.lit = course.cut.seamless ? 1 : mottled;
        if (on_top && in_stone_ && run.part != WallPart::kLow) made.lit = kOnEdge + 0.3 * (mottled - 0.855), made.shown = kInStone;
        const Stone::Colour on_tops = on_top_of(WallStones::kOfTops);
        made.edge = on_top_of(WallStones::kOfEdges);
        made.front = on_top ? on_tops : colour_of(run, middle, course.front);
        // Of what leads down to the north one sees nothing but ledges, and their colour is that of the front.
        made.top = on_top ? on_tops : colour_of(run, middle, run.way == kNorth ? course.front : course.top);
        // The dark of the joint at its foot, but not at the points of thorns
        made.below = on_top ? on_tops : course.cut.shape == StoneCut::kThorn ? made.front : colour_of(run, middle, 0);
        // Where the drawing has something else on the wall, that goes over the stones.
        const bool split = course.cut.shape == StoneCut::kSplit;
        const double start = std::max(from, made.from), stop = std::min(to, made.to);
        const int first_tile = whole((start - grid_from) / kTile), last_tile = whole((stop - 1e-3 - grid_from) / kTile);
        bool plain = true;
        for (int tile = first_tile; tile <= last_tile && !on_top; tile++) plain = plain && is_plain(run, tile);
        if (made.loose) add_shade(run, course, place, made.below, from, to, corners);
        if (plain) {
            put(run, made, split, start, stop, true, corners);
            continue;
        }
        for (int tile = first_tile; tile <= last_tile; tile++) {
            const double begins = grid_from + tile * kTile;
            put(run, made, split, std::max(begins, start), std::min(begins + kTile, stop), is_plain(run, tile), corners);
        }
    }
}

// What one sees between pebbles, which do not fill their course.
void WallCourses::add_shade(const Run& run, const WallCourse& course, const Place& place, const Stone::Colour& colour, double from, double to, std::vector<Corner>& corners) {
    constexpr double kBehind = 0.3, kOpen = 0.25, kMore = 0.03;  // the last: of the wall's height that it goes on behind the next course
    const auto node = [&](bool right, bool above) {
        const double part = run.risen(above ? std::min(course.high + kMore, 1.0) : course.low), z = run.high * part, back = part > 0 ? kBehind : -kBehind, behind = run.other * part + back;
        const double along = right ? (place.last ? run.ends(behind, z) : place.to) : place.first ? run.begins(behind, z) : place.from;
        return Node{std::clamp(along, from, to), run.lean * part + back, z, {0, run.high, run.lean}, kOpen, 0.5, 0.25};
    };
    for (const Node& at : {node(false, false), node(true, false), node(true, true), node(false, true)}) corners.push_back(corner(run, colour, 1, at, true));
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
        stone.front = colour_of(run, along + (last ? -1 : 1) * kTile / 2.0, course.front);
        for (const Node& node : {Node{along, front, 0, normal, 0.4}, Node{along, back, 0, normal, 0.4}, Node{along, back, high, normal, 0.7}, Node{along, front + kRound, high, normal, 0.7}}) {
            corners.push_back(corner(run, stone.front, stone.lit, node, true));
        }
    }
}

// Two stones, a little thicker than what stands out of the wall. One sees them from above and from the south.
void WallCourses::add_profile(const Run& run, double low, std::vector<Corner>& corners) const {
    if (in_stone_) return;  // There its ledge goes down (edge_walls).
    constexpr int kStones = 2;
    constexpr double kOut = kStandsOut, kFirst = 0.15, kLit = 1;
    const double top = run.high + kRaised * 1.5, slope = std::hypot(run.lean, run.high), ahead = run.high / slope, up = run.lean / slope, on_it = 0.5 * kPaleEdge / kTopShown;
    const Vector front{0, ahead, up}, south{0.96, 0, 0.28};
    const Stone::Colour colour = on_top_of(WallStones::kOfEdges);
    for (int stone = 0; stone < kStones; stone++) {
        const auto node = [&](int end, double along, double out, const Vector& normal, double open, double beside) {
            const double z = low + (top - low) * (stone + end) / kStones;
            return Node{along, run.lean * z / run.high - out * ahead, z + out * up, normal, open, static_cast<double>(end), 0.5 + kFirst + beside};
        };
        const Node nodes[] = {node(0, run.to - kPaleEdge, kOut, front, kLit, 0), node(0, run.to, kOut, front, kLit, on_it),
                              node(1, run.to, kOut, front, kLit, on_it), node(1, run.to - kPaleEdge, kOut, front, kLit, 0),
                              node(0, run.to, kOut, south, kToUs, on_it), node(0, run.to, 0, south, kToUs, on_it * 2),
                              node(1, run.to, 0, south, kToUs, on_it * 2), node(1, run.to, kOut, south, kToUs, on_it)};
        for (const Node& at : nodes) corners.push_back(corner(run, colour, kOnEdge, at, true));
    }
}

// --- The form of a stone ---------------------------------------------------------------------------------------------

WallCourses::Stone WallCourses::shape(const Run& run, const WallCourse& course, const Place& place, bool on_top) {
    const StoneCut& cut = course.cut;
    const bool split = cut.shape == StoneCut::kSplit, brick = cut.shape == StoneCut::kBrick, crowns = on_top || (run.far > 0 && course.high >= 1);
    const bool meets_first = place.first && run.first.kind != End::kUpright, meets_last = place.last && run.last.kind != End::kUpright;
    const auto any = [&](int which) { return chance(place.number, place.seed, which) * 2 - 1; };  // from -1 to 1
    const double wide = place.to - place.from, lower = run.risen(course.low), upper = run.risen(course.high);
    const bool small = wide < kSmall;
    // Of what looks to the north one sees nothing but its ledge, and the dark below that where a corner has broken off.
    const bool has_front = course.high > course.low && run.way != kNorth, begins = lower <= 0;
    Stone stone;
    stone.loose = cut.loose && has_front && !crowns;
    stone.rows[kGroove] = !on_top && has_front && !brick && !stone.loose;
    stone.rows[kFoot] = !on_top || (run.way == kNorth && course.high > course.low);
    stone.rows[kMiddle] = !on_top && has_front && !small && (split || cut.bulge > 0);
    stone.rows[kEdge] = true;
    stone.rows[kLedge] = !brick;
    stone.rows[kBack] = on_top || !crowns;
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
    const double edge = std::min(cut.round + cut.corner * 0.4, wide * 0.36);
    const double middle = (place.from + place.to) / 2 + (split ? any(56) * wide * 0.16 : 0), inside = cut.seamless ? kInside : 0;
    const double places[kColumns] = {place.from, place.from + edge, middle, place.to - edge, place.to};
    for (int column = 0; column < kColumns; column++) {
        const double along = places[column];
        const bool ends = column == 0 || column + 1 == kColumns, right = column > 2;
        const bool folds = (column == 0 && place.first && run.first.kind == End::kOuter) || (ends && right && place.last && run.last.kind == End::kOuter);
        const bool sunk = ends && !folds, rounds = sunk && stone.loose;
        // Most of them lie about where they should, and a few do not.
        const double stands = differs > 0 ? any(54) * std::fabs(any(54)) * cut.stands : 0;
        const double out = course.out + (ends ? 0 : stands), raised = crowns ? kRaised + (ends ? 0 : any(60) * std::min(differs, 1.0) * 0.5) : 0;
        const double bulge = cut.bulge * (column == 2 ? 1 : ends ? 0 : cut.full), joint = sunk ? cut.joint : 0;
        const double foot = border(run, course.low, place.below, along), head = border(run, course.high, place.above, along);
        // One would not see the outer edge of a wall before us if it fell away as much as those that we look down on. In a corner both meet.
        const double falls = run.way == kSouth || (column == 0 && meets_first) || (column + 1 == kColumns && meets_last) ? 0.6 : 1.6;
        const double round = has_front ? std::min(cut.round, (head - foot) * 0.4) : cut.round;
        for (int row = 0; row < kRows; row++) {
            const bool above = row >= kEdge;
            const double gone = sunk ? beside[right][above] : column != 2 ? broken[right][above] : 0, inset = sunk ? cut.corner + (has_front ? gone : 0) : 0;
            const bool inner = !ends && row > kGroove && row < kBack;
            const double rough = split && inner ? cut.uneven * (chance(place.number * 8 + column, place.seed * 8 + row, 57) * 2 - 1) * 0.6 : 0;
            // On a wall that leans back so far
            const auto behind = [&](double lean) {
                if (rounds) return lean * (lower + upper) / 2;
                const double level = course.ledge * (upper - lower) * lean, front = lean * upper - level - out + joint - rough + (has_front || !sunk ? 0 : gone);
                switch (row) {
                    case kGroove: return lean * lower + (begins ? -0.3 : kGap - 0.4);
                    case kFoot: return lean * lower - out + (has_front ? joint - bulge * 0.4 - rough : -0.3);
                    case kMiddle: return mix(lean * lower, lean * upper - level, 0.5) - out + joint - bulge - rough;
                    case kEdge: return front - bulge * 0.4;
                    // Below what lies on the wall's top it reaches further, because that may end a little behind it.
                    case kLedge: return crowns ? (on_top ? front - bulge * 0.4 + round * 0.9 : std::max(front - bulge * 0.4 + 3, lean * upper + 1.6)) : std::min(front - bulge * 0.4 + round * 0.9, lean * upper);
                    case kBack: return crowns ? run.far - (run.meets ? kBefore : kPaleEdge) : lean * upper + kGap;
                    default: return run.far + 0.3 + (ends ? 0 : (any(61) + 1) * std::min(differs, 1.0) * 0.3);
                }
            };
            const double top = head + raised, most = has_front ? (top - foot) * 0.45 : 9, sinks = sunk && crowns ? cut.joint * 0.8 : rounds ? std::min(inset, most) * 0.8 : 0;
            // Where two courses rise and fall between other places, the upper one goes on a little below the lower one's ledge.
            const double heights[kRows] = {begins ? foot : foot - cut.uneven * 0.6, foot + (has_front ? std::min(round * 0.8 + inset, most) : 0), (foot + top) / 2 + rough * 0.7, top - std::min(round + inset, most),
                                           top - sinks - (rounds ? 0.1 : inset * 0.5), top - sinks, top - sinks - falls};
            const double open[kRows] = {0.30, has_front ? 0.78 : 0.35, 0.94, 1, crowns && !on_top ? 0.4 : 1, crowns ? 1 : 0.58, 1};
            Node& node = stone.nodes[column][row];
            node.back = behind(run.lean);
            node.z = heights[row];
            node.across = inside + (1 - 2 * inside) * (along - place.from) / wide;
            node.up = above ? 0.5 : 0.5 - 0.5 * (top - node.z) / std::max(top - foot, kLeastFront);
            node.along = along + (ends ? 0 : (right ? -1 : 1) * gone * 0.7);
            // At its ends it goes along with what it meets there, and so does the place next to them.
            const double shifts_first = place.first ? run.begins(behind(run.other), node.z) - place.from : 0;
            const double shifts_last = place.last ? run.ends(behind(run.other), node.z) - place.to : 0;
            if (column < 2) node.along += shifts_first;
            if (column > 2) node.along += shifts_last;
            // The crown of the other wall begins behind a corner that stands out, also beside a stone that is not the last.
            if (on_top && run.first.kind == End::kOuter) node.along = std::max(node.along, run.begins(behind(run.other), node.z));
            if (on_top && run.last.kind == End::kOuter) node.along = std::min(node.along, run.ends(behind(run.other), node.z));
            const double risen = std::clamp(node.z / run.high, 0.0, 1.0);
            node.open = (run.part == WallPart::kLow ? 0.62 + 0.38 * risen : 0.50 + 0.50 * std::sqrt(risen)) * open[row] * (sunk && !cut.seamless ? 0.5 : 1);
        }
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
        }
    }
}

// --- Its faces -------------------------------------------------------------------------------------------------------

// What of it lies between two places along the wall.
void WallCourses::put(const Run& run, const Stone& stone, bool split, double from, double to, bool plain, std::vector<Corner>& corners) const {
    for (int left = 0, column = 1; column < kColumns; column++) {
        if (!stone.columns[column]) continue;
        const Node (&first)[kRows] = stone.nodes[left], (&second)[kRows] = stone.nodes[column];
        left = column;
        for (int below = kRows, row = 0; row < kRows; row++) {
            if (!stone.rows[row]) continue;
            const int lines[2] = {below, row};
            below = row;
            if (lines[0] == kRows) continue;
            // What looks down below a ledge is behind its front, and would be drawn over that of the stone beside it.
            const auto looks_away = [&](const Node (&nodes)[kRows]) {
                return nodes[kGroove].back - nodes[row].back > (looks_aside(run) ? kAwayAside : kAway) * (nodes[row].z - nodes[kGroove].z);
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
            if (split) {
                const auto place = [](const Node& node) { return Vector{node.along, -node.back, node.z}; };
                const Vector faces = cross(place(second[row]) - place(first[lines[0]]), place(first[row]) - place(second[lines[0]])) * -1.0;
                if (length(faces) < 1e-6) continue;
                for (Node& node : around) node.normal = node.normal * 0.35 + unit(faces) * 0.65;
            }
            const Stone::Colour& colour = row == kFar ? stone.edge : row > kEdge ? stone.top : lines[0] == kGroove ? stone.below : stone.front;
            for (Node& node : around) {
                if (row != kFar) node.open *= stone.shown;
                else if (run.part == WallPart::kLow) node.open *= kToUs;
                corners.push_back(corner(run, colour, row == kFar ? kOnEdge : stone.lit, node, plain));
            }
        }
    }
}

WallCourses::Stone::Colour WallCourses::on_top_of(WallStones::Colour which) {
    const WallStones::Spot pixel = WallStones::colour(which);
    return {pixel.x + 0.5 + static_cast<double>(kRoof), pixel.y + 0.5};
}

Corner WallCourses::corner(const Run& run, const Stone::Colour& colour, double lit, const Node& node, bool plain) {
    const Vector normal = unit(node.normal);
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
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(run.base + node.z), shade, static_cast<float>(u) + run.more, static_cast<float>(v)};
}

}  // namespace beyond
