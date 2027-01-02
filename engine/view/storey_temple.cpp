#include "view/storey_temple.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/corner_light.h"
#include "view/hall.h"
#include "view/hall_dressing.h"
#include "view/lake_drawing.h"
#include "view/lake_life.h"
#include "view/lake_panes.h"
#include "view/paint_box.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/storey_mason.h"
#include "view/wall_faces.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

// What is on this face in the upper picture (room_picture.cpp). Where it looks onto another floor keep even the half pixel
// of the tile beside it that the filter takes. Over a shaft the broken edge is on the last tile itself.
bool has_picture(const RoomTiles& tiles, const Corner* quad, float margin) {
    if (quad->u > WallFaces::kRoof / 2) return true;  // the stones have their own picture
    const float offset = std::floor((quad->v + Relief::kMatter / 8) / Relief::kMatter) * Relief::kMatter;
    const auto column = [&](float u) { return static_cast<int>(std::floor((u - tiles.x) / kTile)); };
    const auto row = [&](float v) { return static_cast<int>(std::floor((v - offset - tiles.y) / kTile)); };
    const auto [left, right] = std::minmax({quad[0].u, quad[1].u, quad[2].u, quad[3].u});
    const auto [top, bottom] = std::minmax({quad[0].v, quad[1].v, quad[2].v, quad[3].v});
    using Map = RoomTiles::Map;
    for (int y = row(top - margin); y <= row(bottom + margin); y++) {
        for (int x = column(left - margin); x <= column(right + margin); x++) {
            for (const Map map : {Map::kFloor, Map::kWater, Map::kStairs, Map::kStairsDecor, Map::kWalls, Map::kDecor, Map::kHighest}) {
                if (tiles.at(map, x, y)) return true;
            }
        }
    }
    return false;
}

using Run = UpperStorey::Run;
using Bay = UpperStorey::Bay;
using Mark = UpperStorey::Mark;

constexpr double kPi = 3.14159265358979;
constexpr double kPier = TempleArch::kPier, kSill = TempleArch::kSill, kSprings = TempleArch::kSprings, kRise = TempleArch::kRise, kGlass = TempleArch::kGlass;
constexpr UpperStorey::Rhythm kRhythm{43, 33, 43, 17, 17, kPier, false};
constexpr double kStep = 1.8;                       // so far the step at the foot of it all stands out
constexpr double kLip = 96, kCornice = kLip + 6;    // the waves that go along the top of the wall, and the end of them
constexpr double kWave = 8;                         // wide is one of them, as below
constexpr double kDim = 0.66;                       // Less light gets up here than to the wall below, so that only the glass shines.
constexpr StoreyMason::Dusk kDusk{0.0040, 0.030, 0.05};

class TempleWall : public StoreyMason {
public:
    TempleWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, kDusk), crown_(site.walls.base() + site.walls.high()) {}
    void behind(const std::vector<Bay>& bays) const;
    void before(const std::vector<Bay>& bays) const;

private:
    // Of an arch, as one sees that wall
    struct Opening {
        double left, right, middle, half;
    };
    Opening opening_of(const Bay& bay) const {
        const double left = std::min(right_of(bay.from), right_of(bay.to)) + kPier, right = std::max(right_of(bay.from), right_of(bay.to)) - kPier;
        return {left, right, (left + right) / 2, (right - left) / 2};
    }
    Paint blue(int tone, double light) const { return stone(tone, light * kDim); }
    Paint lead() const { return painted(PaintBox::kDarkIron, Matter::kIron, 0.30, 1); }
    // Nobody looks up to the arches of the north but through a window that is higher than wide.
    bool is_near() const { return site_.fine && !is_north(); }

    // How round a wave is: from so many pieces side by side, and near by it turns under at its edge as well.
    enum Round { kFlat = 2, kPlain = 3, kSmooth = 4 };
    void wave(double middle, double wide, double low, double high, double out, const Paint& paint, Round pieces, bool turns) const;
    void waves(double from, double to, const std::vector<Bay>& bays) const;
    void ring(const Bay& bay) const;
    void bars(const Bay& bay) const;
    void shaft(double place) const;
    void lip() const;
    void below() const;
    void vault(const std::vector<double>& places) const;

    const double crown_;
};

// One that hangs down: round below, and there it stands out and turns under. The one over it leaves its shade on it.
void TempleWall::wave(double middle, double wide, double low, double high, double out, const Paint& paint, Round pieces, bool turns) const {
    const double rises = wide * 0.42, bulge = 1.1, tall = high - low;
    const size_t first = to_.size();
    at(0.82).surface(site_.fine ? pieces : kFlat, turns ? 3 : 1, paint, [&](double a, double b) {
        const double across = -std::cos(kPi * a), round = std::sqrt(std::max(1 - across * across, 0.0)), edge = low + (1 - round) * rises;
        if (!turns) return Vector{middle + across * wide / 2, out + 1.3 * bulge * round * b, b < 0.5 ? high : edge};
        if (b < 0.2) return Vector{middle + across * wide / 2, out, high};
        if (b < 0.5) return Vector{middle + across * wide / 2, out + 0.6 * bulge * round, edge + 0.42 * (high - edge)};
        if (b < 0.8) return Vector{middle + across * wide / 2, out + bulge * round, edge + 0.7};
        return Vector{middle + across * wide / 2, out + 0.2, edge};
    });
    darken(to_, first, [&](const Corner& corner) { return 0.42 + 0.58 * eased((high - (corner.z - crown_)) / (0.5 * tall)); });
}

// The wall over the arches. A row hangs over the one below it, moved by half of one.
void TempleWall::waves(double from, double to, const std::vector<Bay>& bays) const {
    constexpr double kApart = 6.4, kLong = 9.6, kLowest = kSprings - 3;
    const int rows = static_cast<int>(std::ceil((kLip - kLowest) / kApart)), across = std::max(static_cast<int>(std::lround((to - from) / kWave)), 1);
    const double wide = (to - from) / across;
    // The dark between them, around the arches
    const auto dark = [&](double begin, double end, const Opening* arch) {
        const double left = std::min(right_of(begin), right_of(end)), right = std::max(right_of(begin), right_of(end));
        at(0.82).surface(arch ? 12 : 1, 1, blue(0, 0.8), [&](double a, double b) {
            const double x = left + (right - left) * a, part = arch ? std::min(std::fabs(x - arch->middle) / (arch->half + 1), 1.0) : 1;
            return Vector{x, -0.6, b < 0.5 ? kLip + 1 : part < 1 ? kSprings + (kRise + 1) * std::sqrt(1 - part * part) : kLowest};
        });
    };
    if (bays.empty()) dark(from, to, nullptr);
    else if (from < bays.front().from) dark(from, bays.front().from, nullptr);
    if (!bays.empty() && bays.back().to < to) dark(bays.back().to, to, nullptr);
    for (const Bay& bay : bays) {
        const Opening arch = opening_of(bay);
        dark(bay.from, bay.to, &arch);
    }
    const auto is_open = [&](double place, double low, double high) {  // Nothing hangs before the glass but what belongs to the arch.
        for (const Bay& bay : bays) {
            const double half = (bay.to - bay.from) / 2 - kPier, part = std::fabs(place - bay.middle) / (half + 2);
            if (part < 1 && (low + high) / 2 < kSprings + (kRise + 2) * std::sqrt(1 - part * part)) return true;
        }
        return false;
    };
    for (int row = 0; row < rows; row++) {
        const double low = kLowest + row * kApart, high = low + kLong;
        const bool moved = row % 2;
        for (int i = 0; i < across + moved; i++) {
            const double place = from + wide * (i + (moved ? 0 : 0.5));
            if (is_open(place, low, high)) continue;
            const double tone = 0.90 + 0.18 * std::fabs(std::fmod(std::sin((place + 7.3 * row) * 12.9898) * 43.7585, 1));
            // Half of one at each end
            const double begin = std::max(place - wide / 2, from), end = std::min(place + wide / 2, to);
            wave(right_of((begin + end) / 2), end - begin, low, high, 0.2, blue(2, tone), is_near() && row < 3 ? kSmooth : kPlain, false);
        }
    }
}

// The edge of an arch: a band of stone, and seven waves that hang from it into the opening.
void TempleWall::ring(const Bay& bay) const {
    constexpr int kWaves = 7;
    constexpr double kBand = 6.2, kInner = 2.4, kHangs = 3.6;
    const Opening at = opening_of(bay);
    const bool fine = is_near();
    Modeller model = this->at(0.82);
    const auto place = [&](double part, double far, double out) {
        const double angle = kPi * (1 - part);
        // The inner curve meets the two jambs without a step.
        const double aside = (far + kHangs) * 0.62;
        return Vector{at.middle + (at.half + aside) * std::cos(angle), out, kSprings + (kRise + far) * std::sin(angle)};
    };
    // The opening itself is round. The waves are carved in the face of the stone above it.
    const int arc = fine ? 24 : 18;
    model.surface(arc, 1, blue(1, 0.8), [&](double a, double b) { return place(a, -kHangs, b < 0.5 ? 0.6 : kGlass); });
    model.surface(arc, 1, blue(1, 0.86), [&](double a, double b) { return place(a, b < 0.5 ? kInner : -kHangs, 0.6); });
    for (int i = 0; i < kWaves; i++) {
        const auto part = [&](double a) { return (i + a) / kWaves; };
        // The scallops overlap. Keep only the arc between the two crossings, or the lake shows in points between them.
        model.surface(kSmooth, fine ? 2 : 1, blue(2, 1.06), [&](double a, double b) {
            const double across = (2 * a - 1) * 0.88, round = std::sqrt(1 - across * across), edge = 0.8 - kHangs * round, x = part(a);
            if (!fine) return place(x, b < 0.5 ? kInner : edge, 1.0 + 0.35 * round * b);
            if (b < 0.3) return place(x, kInner, 1.0);
            return b < 0.8 ? place(x, edge + 0.6, 1.0 + 1.2 * round) : place(x, edge, 0.7);
        });
    }
    const int pieces = fine ? 12 : 8;
    model.surface(pieces, 1, blue(4, 0.72), [&](double a, double b) { return place(a, b < 0.5 ? kBand : kInner - 0.4, 1.9); });
    if (fine) {
        model.surface(pieces, 1, blue(4, 0.80), [&](double a, double b) { return place(a, kBand + 0.1, b < 0.5 ? 0.4 : 1.9); });
        model.surface(pieces, 1, blue(1, 0.55), [&](double a, double b) { return place(a, kInner - 0.4, b < 0.5 ? 1.9 : 0.9); });
    }
}

// Its lead: three upright and two across
void TempleWall::bars(const Bay& bay) const {
    constexpr double kThin = 0.29, kThick = 0.34, out = kGlass + 0.9;
    const Opening at = opening_of(bay);
    Modeller model = this->at(0.8);
    const auto high_at = [&](double x) {
        const double part = std::min(std::fabs(x - at.middle) / at.half, 1.0);
        return kSprings + kRise * std::sqrt(1 - part * part);
    };
    for (const double part : {-0.5, 0.0, 0.5}) {
        const double x = at.middle + part * at.half, half = part == 0 ? kThick : kThin;
        model.surface(1, 1, lead(), [&](double a, double b) { return Vector{x + half * (2 * a - 1), out, b < 0.5 ? high_at(x) : kSill}; });
    }
    for (const double high : {kSill + 22, kSill + 44}) {
        model.block({at.left, out - 0.25, high - kThin}, {at.right, out + 0.2, high + kThin}, 0.1, lead());
    }
}

// Over a pilaster of the wall below it goes on as that is: round, with a drum for a head
void TempleWall::shaft(double place) const {
    constexpr double kThick = 3.5, kDeep = 3.9;
    const int pieces = site_.fine ? 6 : 4;
    Outline round;
    for (int i = 0; i <= pieces; i++) round.push_back({-std::cos(kPi * i / pieces), std::sin(kPi * i / pieces)});
    const Outline square{{-1, 0}, {-1, 1}, {1, 1}, {1, 0}};
    const double x = right_of(place);
    Modeller model = at(0.9);
    // The pier behind it, of four stones
    model.surface(1, 1, blue(0, 0.8), [&](double a, double b) { return Vector{x + kPier * (2 * a - 1), -0.3, kSprings * (1 - b)}; });
    constexpr int kStones = 4;
    constexpr double kTall = (kSprings - kSill) / kStones, kJoint = 0.35;
    for (int i = 0; i < kStones; i++) {
        const double low = kSill + i * kTall + kJoint, high = low + kTall - 2 * kJoint, tone = 0.92 + 0.16 * std::fabs(std::fmod(std::sin((place + 5.1 * i) * 12.9898) * 43.7585, 1));
        model.surface(1, 1, blue(2, tone), [&](double a, double b) { return Vector{x + kPier * (2 * a - 1), 0, high + (low - high) * b}; });
    }
    const auto at_height = [&](double high, double more) { return Modeller::Slice{high, kThick + more, kDeep + more}; };
    model.pillar(x, 0, square, {at_height(0, 1.0), at_height(kSill - 0.5, 1.0), at_height(kSill, 0.5), at_height(kSill, 0.2)}, blue(3, 1));
    model.pillar(x, 0, round, {at_height(kSill, 0.7), at_height(kSill + 1.3, 0.9), at_height(kSill + 2.3, 0.2), at_height(kSprings - 1.8, 0)}, blue(3, 0.95));
    model.pillar(x, 0, round, {at_height(kSprings - 1.8, 0.8), at_height(kSprings + 0.6, 1.0), at_height(kSprings + 1.4, 0.1), at_height(kLip - 9, 0)}, blue(3, 0.95));
    model.pillar(x, 0, round, {at_height(kLip - 9, 0.7), at_height(kLip - 7.6, 0.7), at_height(kLip - 7.4, 0.2), at_height(kLip - 1, 1.3), at_height(kLip + 1, 1.5)}, blue(3, 1));
}

// As below: two rows of waves, the upper one pale and further out, and a flat top
void TempleWall::lip() const {
    const double from = run_.from + run_.begins * 1.5, to = run_.to - run_.ends * 1.5;
    const int across = std::max(static_cast<int>(std::lround((to - from) / kWave)), 1);
    const double wide = (to - from) / across;
    for (int i = 0; i <= across; i++) {
        const double begin = std::max(from + wide * (i - 0.5), from), end = std::min(from + wide * (i + 0.5), to);
        wave(right_of((begin + end) / 2), end - begin, kLip - 4, kLip + 3, 2.6, blue(2, 1), kPlain, false);
    }
    for (int i = 0; i < across; i++) wave(right_of(from + wide * (i + 0.5)), wide, kLip, kCornice, 4.2, blue(4, 0.9), kPlain, is_near());
    const bool mirrored = right_of(run_.from) > right_of(run_.to);
    at(0.82).surface(1, 1, blue(4, 0.7), [&](double a, double b) {
        const bool first = (a < 0.5) != mirrored;
        const double out = b < 0.5 ? -1.2 : 4.3;
        return Vector{right_of(first ? run_.from + run_.begins * out : run_.to - run_.ends * out), out, kCornice};
    });
}

// Where the wall below ends this one goes down to the stone around the room, and there the waves of that wall hang on it.
void TempleWall::below() const {
    constexpr double kLong = 9.6, kApart = 6.4;
    constexpr int kRows = 3;
    for (const Stretch& gap : gaps()) {
        const int across = std::max(static_cast<int>(std::lround((gap.to - gap.from) / kWave)), 1);
        const double wide = (gap.to - gap.from) / across;
        for (int row = 0; row < kRows; row++) {
            for (int i = 0; i < across + row % 2; i++) {
                const double begin = std::max(gap.from + wide * (i - 0.5 * (row % 2)), gap.from), end = std::min(gap.from + wide * (i + 1 - 0.5 * (row % 2)), gap.to), high = -row * kApart;
                wave(right_of((begin + end) / 2), end - begin, high - kLong, high, UpperStorey::kBehind + 0.4 - 0.12 * row, blue(row ? 2 : 3, row ? 0.8 : 1), kPlain, false);
            }
        }
    }
}

// It leans in over the room and is lost in the dark, with a rib over every shaft. The north leans further than the sides, and in a corner it ends where the
// other wall is at that height.
void TempleWall::vault(const std::vector<double>& places) const {
    constexpr double kRib = 2.6, kOverNorth = 12, kOverSide = 5, kBends = 90;
    const double top = this->top();
    const int rows = site_.fine ? 5 : 3;
    const auto leaning = [&](bool north, double high) { return (north ? kOverNorth : kOverSide) * std::pow(std::clamp((high - kCornice) / kBends, 0.0, 1.0), 2.0) - 1; };
    const auto high_at = [&](double b) { return kCornice - 1 + (top - kCornice + 1) * (1 - b) * (1 - b); };
    const auto end_at = [&](bool first, double high) {
        const double other = leaning(!is_north(), high);
        return right_of(first ? run_.from + run_.begins * other : run_.to - run_.ends * other);
    };
    const bool mirrored = right_of(run_.from) > right_of(run_.to);
    Modeller model = at(0.8);
    model.surface(1, rows, blue(1, 0.8), [&](double a, double b) { return Vector{end_at((a < 0.5) != mirrored, high_at(b)), leaning(is_north(), high_at(b)), high_at(b)}; });
    for (const double place : places) {
        model.surface(1, rows, blue(3, 0.8), [&](double a, double b) { return Vector{right_of(place) + kRib * (2 * a - 1), leaning(is_north(), high_at(b)) + 2, high_at(b)}; });
    }
}

// What one sees around the glass: the deep sill and both sides
void TempleWall::behind(const std::vector<Bay>& bays) const {
    finish();
    below();
    Modeller model = at(0.86);
    for (const Bay& bay : bays) {
        const Opening at = opening_of(bay);
        for (const bool at_left : {true, false}) {
            const double side = at_left ? at.left : at.right;
            model.surface(1, 3, blue(2, 0.9), [&](double a, double b) { return Vector{side, at_left ? kGlass * (1 - a) : kGlass * a, kSprings + 2 - (kSprings + 2 - kSill) * b}; });
        }
        model.surface(1, 1, blue(3, 1), [&](double a, double b) { return Vector{at.left + (at.right - at.left) * a, kGlass * (1 - b), kSill}; });
    }
}

void TempleWall::before(const std::vector<Bay>& bays) const {
    std::vector<double> places = ends_of(run_, bays);
    // The light of a lamp under the sill falls between the piers. Give the stone a corner there to catch it.
    for (const Mark& mark : site_.marks) {
        if (!is_north() || mark.what != Mark::kLamp || mark.side != run_.side || std::fabs(mark.across - run_.at) > 24) continue;
        const auto next = std::lower_bound(places.begin(), places.end(), mark.at);
        if (next != places.begin() && next != places.end() && *next - mark.at > 1 && mark.at - *(next - 1) > 1) places.insert(next, mark.at);
    }
    const double first = bays.empty() ? run_.to : bays.front().from, last = bays.empty() ? run_.to : bays.back().to;
    for (const Bay& bay : bays) bars(bay);
    // Between the last arch and a corner there is only wall.
    for (const auto& [from, to] : {std::pair{run_.from, first}, std::pair{last, run_.to}}) {
        if (to - from > 0.5) courses(from, to, 0, kSprings, 0, blue(2, 0.9), {21.5, 12, 0.26, 0.75, 0.5});
    }
    if (run_.to - run_.from > 1) waves(run_.from, run_.to, bays);
    for (const Bay& bay : bays) ring(bay);
    // The ledge of the wall below goes back to the step on which all of this stands.
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, kStep - 0.1}}, places, blue(3, 1.2));
    moulding({{0, kStep}, {kSill - 0.6, kStep}, {kSill, kStep - 0.6}, {kSill, -0.2}}, places, blue(3, 1.05));
    // A single frame passes over the ledge, down to the flat head of the coloured glass.
    for (const Bay& bay : bays) {
        if (bay.over != Mark::kStained) continue;
        const Opening at = opening_of(bay);
        Modeller model = this->at(1);
        for (const double side : {-1.0, 1.0}) {
            const double x = at.middle + side * (at.half + 0.8);
            model.block({x - 1.0, 0, 0.1}, {x + 1.0, UpperStorey::kBehind + 0.4, kSill + 0.4}, 0.28, blue(3, 1.2));
        }
    }
    for (const Bay& bay : bays) shaft(bay.from);
    if (!bays.empty()) shaft(bays.back().to);
    std::vector<double> ribs;
    for (const Bay& bay : bays) ribs.push_back(bay.from);
    if (!bays.empty()) ribs.push_back(bays.back().to);
    vault(ribs);
    lip();
}

// One wall after the other
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) TempleWall(site, site.runs[at], to).behind(lay_temple_bays(site, site.runs[at]));
    return at + 1 < count;
}
bool before(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) TempleWall(site, site.runs[at], to).before(lay_temple_bays(site, site.runs[at]));
    return at + 1 < count;
}
// In both corners of the south stands one more of the shafts, before the room, dark and close to the eye. It is in the line of the wall at the side, so it hides nothing
// of the room.
void frame(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kAside = -3, kBehind = 10, kThick = 5.4, kFoot = 7.6, kDrum = 46, kTurned = 0.57;
    for (const WallFrame::Side side : {WallFrame::kWest, WallFrame::kEast}) {
        // Beside the piece of that wall which stands furthest in the south
        const auto last = std::find_if(site.runs.rbegin(), site.runs.rend(), [side](const Run& run) { return run.side == side; });
        if (last == site.runs.rend()) continue;
        const double way = side == WallFrame::kWest ? 1 : -1;
        ModelSpace space{};
        space.corner = {last->at + way * kAside, WallMass(site.walls).front() + kBehind, site.walls.base()};
        space.right = {1, 0, 0};
        space.down = {0, 1, 0};
        space.out = {0, 0, 1};
        space.light = 0.40;
        space.light_down = -0.05;  // It comes from the glass in the north, so only one edge of it is light.
        space.light_out = -0.002;
        space.least = 0.02;
        Modeller model(space, site.fine, to);
        const auto stone = [&](int tone, double light) {
            Modeller::Paint paint = wall_paint(site.kind, tone, light);
            paint.foot = 1;
            return paint;
        };
        model.block({-kFoot, -kFoot, 0}, {kFoot, kFoot, 4}, 0.8, stone(4, 0.8));
        // Only that half of it is there which the eye sees.
        const int pieces = site.fine ? 12 : 6;
        Outline half;
        for (int i = 0; i <= pieces; i++) half.push_back({-std::cos(kPi * i / pieces + way * kTurned), std::sin(kPi * i / pieces + way * kTurned)});
        const auto at = [&](double high, double more) { return Modeller::Slice{high, kThick + more, kThick + more}; };
        model.pillar(0, 0, half, {at(4, 1.6), at(5.4, 1.9), at(6.8, 1.5), at(7.6, 0.2), at(kDrum - 2, 0)}, stone(2, 1));
        model.pillar(0, 0, half, {at(kDrum - 2, 1.0), at(kDrum + 1.4, 1.3), at(kDrum + 2.4, 0.2), at(UpperStorey::kHigh, 0)}, stone(2, 1));
    }
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.raise = raise;
    hall.before = before;
    hall.opens = LakePanes::openings;
    hall.pours = LakePanes::build;
    hall.draws_water = draw_lake;
    hall.moment.goes = LakeLife::goes;
    hall.moment.more = 1800;
    hall.moment.enters = true;
    hall.moment.shadow = LakeLife::shadow;
    hall.moment.visits = 2;
    hall.windows = RoomWindow::kLake;
    hall.frame = frame;
    hall.carries = 1.23;
    hall.back = {0.002f, 0.006f, 0.010f};
    return hall;
}

}  // namespace

// The lower floor comes first. The upper picture lies over it once more, even over holes and in tall rooms
// where only the frames of the doors are on it. The bottom of a shaft has the dark of the hall behind it.
void trim_floors(Relief& relief, const RoomTiles& tiles, Rectangle (&lit)[2]) {
    constexpr float kAround = 4;  // one pixel of the coarse light, for the filter
    for (Relief::Part& part : relief.parts) {
        const bool upper = part.pass == Relief::kUpper, between = part.pass == Relief::kBetween;
        if (relief.meadow && !upper) continue;  // In the village only the blank upper picture over a lower road can go.
        if (!between && (part.layer != Relief::kLevel || (!upper && part.pass != Relief::kLower))) continue;
        Rectangle& area = lit[upper];
        const float margin = relief.meadow || between || lit[0].right > lit[0].left ? 0.5f : -0.01f;
        uint32_t first = part.first;
        for (uint32_t at = first; at < part.first + part.count; at++) {
#if defined(__3DS__)
            const Corner* const quad = relief.quad_at(4 * at);
#else
            const Corner* const quad = &relief.corners[4 * at];
#endif
            if (upper && relief.tall) continue;
            if ((relief.meadow || between || (upper && relief.below)) && !has_picture(tiles, quad, margin)) continue;
            if (!between) {
                if (quad->z == -Walls::kShaft) continue;
                if (area.left == area.right) area = {quad->x, quad->y, quad->x, quad->y};
                for (int i = 0; i < 4; i++) {
                    const Corner& c = quad[i];
                    area = {std::min(area.left, c.x - kAround), std::min(area.top, c.y - kAround), std::max(area.right, c.x + kAround), std::max(area.bottom, c.y + kAround)};
                }
            }
#if defined(__3DS__)
            if (first < at) std::copy_n(quad, 4, relief.quad_at(first * 4));
#else
            if (first < at) std::copy_n(quad, 4, &relief.corners[first * 4]);
#endif
            first++;
        }
        part.count = first - part.first;
    }
}

const Hall& hall_of_the_temple() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

std::vector<Bay> lay_temple_bays(const StoreySite& site, const Run& run) {
    // The blossoms of the lower wall set the axes. Two of them on the game's grid leave room for a third arch between them.
    std::vector<Mark> flowers;
    for (const Mark& mark : site.marks) {
        if (mark.what != Mark::kStained || mark.side != run.side || std::fabs(mark.across - run.at) >= 30) continue;
        if (mark.at >= run.from + 15 && mark.at <= run.to - 15) flowers.push_back(mark);
    }
    UpperStorey::Rhythm rhythm = kRhythm;
    // A projecting corner needs room for the whole capital, even on a short pier.
    const double from = run.from + (run.begins < 0 ? 3 : 0), to = run.to - (run.ends < 0 ? 3 : 0);
    if (to - from < 26) return {};
    if (flowers.empty()) {
        rhythm.wide = std::min(rhythm.wide, to - from);
        auto bays = lay_bays(run, site.marks, rhythm);
        if (!bays.empty()) {
            bays.front().from = std::max(bays.front().from, from);
            bays.back().to = std::min(bays.back().to, to);
        }
        // A side wall goes on behind the south wall. There the last arch would shine only on the far side of the stone.
        if (run.side != WallFrame::kNorth) {
            const auto reaches = [&](const Bay& bay) {
                const int row = static_cast<int>(std::floor((bay.middle - site.walls.y()) / kTile)) + 2;
                for (int tiles = 5; tiles <= 10; tiles++) {
                    const double x = run.at + (run.side == WallFrame::kWest ? tiles : -tiles) * kTile;
                    const int column = static_cast<int>(std::floor((x - site.walls.x()) / kTile));
                    if (site.walls.kind(column, row) == Walls::kOpen) return true;
                }
                return false;
            };
            while (!bays.empty() && !reaches(bays.back())) bays.pop_back();
        }
        return bays;
    }
    rhythm.least = 26;
    for (const Mark& mark : flowers) {
        rhythm.wide = std::min({rhythm.wide, 2 * (mark.at - from), 2 * (to - mark.at)});
        for (const Mark& other : flowers) {
            const double apart = other.at - mark.at;
            if (apart >= 58) rhythm.wide = std::min(rhythm.wide, apart / 2);
            else if (apart > 0) rhythm.wide = std::min(rhythm.wide, apart);
        }
    }
    return lay_bays(run, flowers, rhythm);
}

std::vector<LakePane> find_lake_panes(const StoreySite& site) {
    std::vector<LakePane> panes;
    for (const Run& run : site.runs) {
        const double back = run.side == WallFrame::kNorth || run.side == WallFrame::kWest ? kGlass : -kGlass;
        for (const Bay& bay : lay_temple_bays(site, run)) panes.push_back({run, bay.from + kPier, bay.to - kPier, run.at + back});
    }
    return panes;
}

}  // namespace beyond
