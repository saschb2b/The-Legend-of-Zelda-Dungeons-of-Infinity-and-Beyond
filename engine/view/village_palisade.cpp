// The palisade of the village: stakes with their bark on and a point cut with an axe. The head of its gate has a file of its own (palisade_gate.cpp).

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint bark_of(PaintBox::Colour colour, double light) {
    Paint paint = painted(colour, Matter::kWood, light, 0.62, kGrownUp);
    paint.fibres = Modeller::kBark;
    paint.young = 2.4;
    return paint;
}
Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.85); }

// How one of them has grown and was cut. Six cuts of an axe go all around it, from its bark upwards.
struct Stake {
    Stake(int rows, int own_seed, bool is_fine) : seed(own_seed), each(is_fine ? 3 : 2), high(rows * 8 * kSolidRise - 6 - 3 * own(0)), bark(is_fine ? 0.5 : 0) {}
    double own(int which) const { return chance(seed, which, 47); }

    // One corner of its plan looks to the east and one to the west, so its outline is as wide as it is. Those beside it are wider, because one sees them from the side.
    double angle(int corner) const {
        const int here = (corner % corners + corners) % corners;
        const double even = 2 * kPi * here / corners, own_way = here % (corners / 2) ? 0.12 / each * (chance(seed, here * 6 / each, 52) - 0.5) : 0;
        return even + (each > 2 ? 0.30 : 0.15) * std::sin(2 * even) + 0.12 * (own(5) - 0.5) * std::sin(even) + own_way;
    }
    // The first corner of one of the cuts
    int first(int cut_number) const { return cut_number * each + turned; }
    // A flat cut through what is round ends lowest in its middle, and where two of them meet the bark goes up. On a small display one only sees that it is not quite straight.
    double edge(int corner) const {
        const int here = (corner - turned + corners) % corners, number = here / each;
        const double part = static_cast<double>(here % each) / each, low = 4 * part * (1 - part), at_outline = std::fabs(std::cos(angle(corner)));
        return cut + (1 - 0.6 * at_outline) * (each > 2 ? 0.45 : 0.35) * mix(0.3 + 0.5 * chance(seed, number, 53), -1 - 1.3 * chance(seed, number, 54), low);
    }
    Vector middle(double z) const { return {aside + leans * z / cut, kMiddle, z}; }
    // `inside`: so far below its surface
    Vector on_bark(int corner, double z, double inside = 0) const {
        const double swells = 0.05 * std::sin(z * 0.31 + seed) + 0.03 * std::sin(z * 0.53 + corner * 2 * kPi * 2 / corners + seed), foot = 0.06 * square(std::max(1 - z / kFlare, 0.0));
        return away(middle(z), angle(corner), thick * (1 + swells + foot) - inside);
    }
    // The middle of its point, so far up of all of that, and a place on it, so wide of what is left where the bark ends
    Vector axis(double up) const {
        const double z = mix(cut, peak, up);
        return {mix(middle(z).x, tip, up), kMiddle, z};
    }
    Vector on_point(int corner, double up, double wide) const { return away(axis(up), angle(corner), (thick - bark) * wide); }
    static Vector away(const Vector& from, double way, double far) { return {from.x + std::cos(way) * far, from.y + std::sin(way) * far, from.z}; }
    static double mix(double one, double other, double part) { return one + part * (other - one); }
    static double square(double one) { return one * one; }
    // The same on its wood, which an axe has left a little uneven
    Vector on_wood(int corner, double up, double wide) const { return on_point(corner, up, wide * (1 + 0.12 * (chance(seed, corner % corners, 55) - 0.5))); }
    // Its bark lies between lines all around it, the first one on the ground and the last one where it ends.
    int lines() const { return each > 2 ? 4 : 2; }
    double height(int line, int corner) const { return line == 0 ? 0 : line + 1 == lines() ? edge(corner) : line == 1 ? kFlare : cut * 0.52; }
    // On its bark as it is built: straight from one of its lines to the next one
    Vector on_side(int corner, double z) const {
        int line = 1;
        while (line + 1 < lines() && height(line, corner) < z) line++;
        const double from = height(line - 1, corner), till = height(line, corner);
        const Vector low = on_bark(corner, from), high_up = on_bark(corner, till);
        return low + (high_up - low) * ((z - from) / (till - from));
    }
    // How much light gets between it and those beside it
    double open(int corner) const { return 1 - 0.5 * square(std::cos(angle(corner))); }

    static constexpr int kCuts = 6;
    static constexpr double kMiddle = -4, kFlare = 5;
    int seed, each, corners = kCuts * each, turned = static_cast<int>(each * own(6));
    double high, bark;  // to the middle of its point, and how thick its bark is
    double aside = 0.5 * own(1) - 0.25, thick = 3.2 + 0.3 * own(2), leans = 0.7 * (own(3) - 0.5);
    double cut = high - 2.6 - 0.8 * own(4), peak = high + 5.2 + 0.8 * own(8), tip = aside + leans + 0.9 * (own(7) - 0.5);  // where its bark ends, its upper end, and how far aside that is
};

// Where a branch was cut off. Not every one of them has one: it takes the place of a piece of the bark that looks towards us.
struct Stump {
    Stump(const Stake& stake, int seed) : is_there(chance(seed, 60, 47) < 0.45), line(chance(seed, 61, 47) < 0.5 ? 3 : 2), left(1 + static_cast<int>(4.5 * chance(seed, 62, 47))), right(left + 2) {
        const auto angle = [&](int corner) { return stake.angle(stake.corners * 3 / 2 - corner); };
        while ((angle(left) - angle(right)) * stake.thick < kWide) right++;
        high = (angle(left) - angle(right)) * stake.thick * (0.85 + 0.2 * chance(seed, 64, 47)), upper = 0.12 + 0.4 * chance(seed, 63, 47), out = 0.7 + 0.45 * chance(seed, 65, 47);
    }
    static constexpr double kWide = 1.8;  // pixels, at least

    bool is_there;
    int line, left, right;   // It lies below this line of the bark, and from this corner to that one, from the west on
    double upper, high, out;  // so far down from that line, as a part of the way to the next one, so high, and so far out of the bark
};

// Its point is a blunt egg: at first hardly narrower than below, and then round. How far up, how wide, and how much it looks up there
struct Round {
    double up, wide, rises;
};
constexpr Round kNear[] = {{0.40, 0.98, 0.14}, {0.75, 0.72, 0.45}, {0.96, 0.37, 1}}, kFar[] = {{0.12, 0.99, 0.05}, {0.58, 0.84, 0.35}, {0.92, 0.40, 1}};

using Skin = Modeller::Skin;
Skin between(const Skin& one, const Skin& other, double part) {
    const auto mix = [&](double a, double b) { return a + part * (b - a); };
    return {one.at + (other.at - one.at) * part, one.facing + (other.facing - one.facing) * part, mix(one.light, other.light), {mix(one.wood.along, other.wood.along), mix(one.wood.across, other.wood.across)}};
}

// The corners where it comes out of the bark, from its left to its right
struct Around {
    std::vector<Skin> upper, lower;
};

// The bark between two lines, with a hole for it
Around add_bark_around(Modeller& to, const std::vector<Skin>& above, const std::vector<Skin>& below, const Stump& stump, const Paint& paint) {
    const auto left = static_cast<size_t>(stump.left), right = static_cast<size_t>(stump.right);
    const Vector wide = above[right].at - above[left].at;
    const double middle = above[left].at.z + (below[left].at.z - above[left].at.z) * stump.upper - stump.high / 2;
    Around hole;
    for (size_t i = left; i <= right; i++) {
        const double across = std::clamp(2 * dot(above[i].at - above[left].at, wide) / dot(wide, wide) - 1, -1.0, 1.0), high = stump.high * (0.22 + 0.28 * std::sqrt(1 - across * across));
        const auto at = [&](double z) { return between(above[i], below[i], (above[i].at.z - z) / (above[i].at.z - below[i].at.z)); };
        hole.upper.push_back(at(middle + high));
        hole.lower.push_back(at(middle - high));
    }
    for (size_t i = 0; i + 1 < above.size(); i++) {
        const Skin &a = above[i], &b = above[i + 1], &c = below[i + 1], &d = below[i];
        if (i + 1 == left) {
            to.face({a, b, hole.upper.front(), d}, paint);
            to.face({d, hole.upper.front(), hole.lower.front(), c}, paint);
        } else if (i >= left && i < right) {
            to.face({a, b, hole.upper[i - left + 1], hole.upper[i - left]}, paint);
            to.face({hole.lower[i - left], hole.lower[i - left + 1], c, d}, paint);
        } else if (i == right) {
            to.face({a, b, c, hole.upper.back()}, paint);
            to.face({hole.upper.back(), c, d, hole.lower.back()}, paint);
        } else {
            to.face({a, b, c, d}, paint);
        }
    }
    return hole;
}

void add_stump(Modeller& to, const Around& hole, const Stump& stump, double tone, const Paint& bark) {
    const size_t last = hole.upper.size() - 1;
    const Vector middle = (hole.upper.front().at + hole.upper.back().at + hole.lower.front().at + hole.lower.back().at) * 0.25, facing = unit(hole.upper.front().facing + hole.upper.back().facing);
    // It has grown upwards. One cut goes through all of it.
    const Vector grows = unit({facing.x, facing.y, 0.45}), across = unit(cross({0, 0, 1}, grows)), up = cross(grows, across);
    const auto on_end = [&](const Skin& from) {
        const Vector aside = from.at - middle;
        const double x = 0.92 * dot(aside, across), y = 0.92 * dot(aside, up);
        return Skin{middle + across * x + up * y + grows * (stump.out - 0.25 * y), unit(grows + up * 0.2), 1, {x, y}};
    };
    std::vector<Skin> upper, lower;
    for (const Skin& one : hole.upper) upper.push_back(on_end(one));
    for (const Skin& one : hole.lower) lower.push_back(on_end(one));
    // One side of it, from the bark outwards
    const double from = hole.upper.front().wood.along, beside = hole.upper.front().wood.across;
    const auto side = [&](const Skin& one, const Skin& other, const Skin& far, const Skin& near) {
        Skin around[] = {one, other, far, near};
        for (size_t i = 0; i < 4; i++) {
            const Vector way = around[i].at - middle;
            const double x = dot(way, across), y = dot(way, up);
            around[i].facing = unit(across * x + up * y + grows * 0.2);
            around[i].light = i > 1 ? 1 : 0.5;
            around[i].wood = {from + (i > 1 ? stump.out : 0), beside + (y > 0 ? x : 2 * stump.high - x)};
        }
        to.face(around, bark);
    };
    for (size_t i = last; AllAround::is_on() && i > 0; i--) side(hole.lower[i], hole.lower[i - 1], lower[i - 1], lower[i]);
    side(hole.lower.front(), hole.upper.front(), upper.front(), lower.front());
    side(hole.upper.back(), hole.lower.back(), lower.back(), upper.back());
    for (size_t i = 0; i < last; i++) side(hole.upper[i], hole.upper[i + 1], upper[i + 1], upper[i]);
    Paint cut = wood(Box::kTan, 1.05 * tone);
    cut.fibres = Modeller::kCutEnd;
    cut.flags = kGrownUp;
    cut.foot = 1;
    to.row(upper, lower, cut);
}

// In winter snow sits on its point like a cap, round and soft, and further down on one side than on the other. What an axe has cut does not show through it.
// So far up of the point it ends on that side.
double snow_ends(const Stake& stake, double turn) { return 0.57 + 0.07 * std::sin(turn + 7 * stake.own(20)) + (stake.each > 2 ? 0.09 : 0.05) * std::sin(3 * turn + 7 * stake.own(21)); }

void add_snow(Modeller& to, const Stake& stake) {
    struct Ring {
        double up, out, high, rises, light;  // where on the point, so far out of it and above it, how much it looks up, and how much light it has
    };
    constexpr Ring kCap[] = {{0, -0.05, 0, 0, 0.6}, {0.05, 0.55, 0.15, 0.4, 1}, {0.86, 0.5, 0.6, 1.1, 1}, {0.98, 0, 0.9, 3, 1}}, kCapFar[] = {{0, 0.15, 0, 0.1, 0.8}, {0.24, 0.6, 0.4, 0.8, 1}, {0.96, 0, 0.9, 4, 1}};
    const bool fine = stake.each > 2;
    const Ring* const rings = fine ? kCap : kCapFar;
    const Round* const rounds = fine ? kNear : kFar;
    const int count = static_cast<int>(fine ? std::size(kCap) : std::size(kCapFar)), sides = fine ? 12 : 6, last = sides - 1;
    const auto wide_at = [&](double up) {
        const int next = up > rounds[1].up ? 2 : 1;
        return Stake::mix(rounds[next - 1].wide, rounds[next].wide, std::min((up - rounds[next - 1].up) / (rounds[next].up - rounds[next - 1].up), 1.0));
    };
    const Paint snow = painted(Box::kSnow, Matter::kSand, 1, 1);
    std::vector<Skin> below;
    for (int number = 0; number < count; number++) {
        const Ring& ring = rings[number];
        std::vector<Skin> here;
        for (int side = sides; side >= 0; side--) {
            // Of so few sides each lies over one of the point, or that would look out in the middle of them.
            const double turn = fine ? 2 * kPi * side / sides : stake.angle(stake.each * side), ends = snow_ends(stake, turn);
            const double up = number == 0 || ring.up < 0.5 ? ends + ring.up : ring.up;
            here.push_back({Stake::away(stake.axis(up), turn, (stake.thick - stake.bark) * wide_at(up) + ring.out) + Vector{0, 0, ring.high}, unit({std::cos(turn), std::sin(turn), ring.rises}), ring.light, {}});
        }
        if (number > 0) to.row(here, below, snow);
        below = std::move(here);
    }
    for (int i = 0; i < sides / 2 - 1; i++) {
        const auto at = [&](int side) { return below[static_cast<size_t>(side)]; };
        to.face({at(i), at(last - i), at(last - i - 1), at(i + 1)}, snow);
    }
}

}  // namespace

// The drawing has a dark olive trunk that is light down its middle, a dark row where its bark ends, and a pale point. That is cut anew from time to time, so it is
// lighter than all other wood of the village.
//
// It is one skin: on the edge of its bark, which is thicker than what one sees of its wood, begin the cuts of its point.
void add_stake(Modeller& to, int rows, int seed, const NextStake& beside, bool snows) {
    const bool fine = to.is_fine();
    const Stake stake(rows, seed, fine);
    const int corners = stake.corners, half = corners / 2;
    // Its bark, from the west over the south to the east, and on around it
    const auto on_bark = [&](int i, double z, double light) {
        constexpr double kLonger = 0.35;  // A young trunk has grown fast, so it has long furrows and not the plates of an old tree.
        const double angle = stake.angle(i), around = angle + (i >= corners ? 2 * kPi : 0);
        return Skin{stake.on_bark(i, z), {std::cos(angle), std::sin(angle), 0}, light * stake.open(i), {z * kLonger, around * stake.thick + seed % 64}};
    };
    // Between two of them it is dark, as far up as the lower one of both has its bark. What closes the palisade there goes from line to line of both, and further up more and
    // more light comes in.
    if (beside.rows > 0) {
        constexpr double kFades = 6, kDark = 0.85;  // over so many pixels, and how dark it is where that begins
        const Stake other(beside.rows, beside.seed, fine);
        const double top = std::min(stake.edge(0), other.edge(half)), closed = top - kFades;
        const auto on = [&](const Stake& one, int corner, int line) { return one.on_side(corner, line + 1 == one.lines() ? closed : std::min(one.height(line, corner), closed)); };
        for (const bool back : {false, true}) {
            if (back && !AllAround::is_on()) continue;
            to.surface(1, stake.lines() - 1, wood(Box::kBlack, 0.8), [&](double across, double below) {
                const int line = static_cast<int>(std::lround((1 - below) * (stake.lines() - 1)));
                return (across < 0.5) != back ? on(stake, 0, line) : on(other, half, line) + Vector{kTile, 0, 0};
            });
            const auto at = [&](bool is_other, double z) { return is_other ? other.on_side(half, z) + Vector{kTile, 0, 0} : stake.on_side(0, z); };
            const Skin around[] = {{at(back, top), {}, 0, {}}, {at(!back, top), {}, 0, {}}, {at(!back, closed), {}, kDark, {}}, {at(back, closed), {}, kDark, {}}};
            to.face(around, painted(Box::kBlack, Matter::kShade, 1, 1));
        }
    }
    // The place on its wood where the bark ends. Little light gets down there.
    const auto on_wood = [&](int i, const Vector& facing, double light) {
        const double z = stake.edge(i) - 0.3 * stake.bark;
        return Skin{stake.on_bark(i, z, stake.bark), facing, light, {z, stake.angle(i) * stake.thick}};
    };
    const double tone = 0.95 + 0.1 * stake.own(9);
    Paint bark = bark_of(Box::kOlive, tone), rim = wood(Box::kBark, tone);
    bark.foot = rim.foot = 1;
    const Stump stump(stake, seed);
    std::vector<Skin> below;
    Around hole;
    for (int line = 0; line < stake.lines(); line++) {
        std::vector<Skin> here;
        for (int i = corners + half; i >= half; i--) here.push_back(on_bark(i, stake.height(line, i), line > 0 ? 1 : fine ? 0.6 : 0.8));
        if (line > 0 && fine && stump.is_there && stump.line == line) hole = add_bark_around(to, here, below, stump, bark);
        else if (line > 0) to.row(here, below, bark);
        below = std::move(here);
    }
    if (!hole.upper.empty()) add_stump(to, hole, stump, tone, bark);
    if (fine) {
        std::vector<Skin> inside, outside;
        for (int i = corners + half; i >= half; i--) {
            const double angle = stake.angle(i);
            const Vector up{-0.3 * std::cos(angle), -0.3 * std::sin(angle), 1};  // The bark is thickest on its outer side, so its rim falls towards the wood.
            inside.push_back(on_wood(i, up, 0.1));
            outside.push_back({stake.on_bark(i, stake.edge(i)), up, 0.9, {stake.edge(i), angle * stake.thick}});
        }
        to.row(inside, outside, rim);
    }

    // Its point
    Paint pale = wood(Box::kTan, 1.12 * tone);
    pale.fibres = Modeller::kHewn;
    pale.flags = kGrownUp;
    pale.foot = 1;
    const auto on_point = [&](int corner, const Round& round, const Vector& facing) {
        const Vector at = stake.on_wood(corner, round.up, round.wide);
        return Skin{at, facing, 1, {at.z, stake.angle(corner) * stake.thick}};
    };
    struct Cut {
        Skin around[4];
        bool operator<(const Cut& other) const { return far() < other.far(); }  // What lies further away comes first.
        double far() const { return around[0].at.y + around[1].at.y + around[2].at.y + around[3].at.y; }
    };
    std::vector<Cut> cuts;
    if (fine) {
        for (int number = 0; number < Stake::kCuts; number++) {
            const int right = stake.first(number), left = right + stake.each;  // as seen from outside
            // It is flat from side to side.
            const Vector from = stake.on_point(right, 0.4, 1), till = stake.on_point(left, 0.4, 1), way = unit({till.y - from.y, from.x - till.x, 0});
            const auto facing = [&](double rises) { return Vector{way.x, way.y, rises}; };
            Skin bottom[4], rights[3], lefts[3];
            for (int i = 0; i < 4; i++) bottom[i] = on_wood(right + i, facing(0.06), 0.25);
            for (int i = 0; i < 3; i++) rights[i] = on_point(right, kNear[i], facing(kNear[i].rises)), lefts[i] = on_point(left, kNear[i], facing(kNear[i].rises));
            cuts.push_back({{lefts[0], rights[0], bottom[0], bottom[1]}});
            cuts.push_back({{lefts[0], bottom[1], bottom[2], bottom[3]}});
            for (int i = 0; i < (snows ? 1 : 2); i++) cuts.push_back({{lefts[i + 1], rights[i + 1], rights[i], lefts[i]}});
        }
    } else {
        // The same egg, but round: on a small display flat cuts would be specks. What is left of the rim is a dark line around it.
        const auto around = [&](int corner, double rises) { return Vector{std::cos(stake.angle(corner)), std::sin(stake.angle(corner)), rises}; };
        Skin rings[std::size(kFar)][Stake::kCuts + 1];
        for (size_t ring = 0; ring < std::size(kFar); ring++) {
            for (int i = 0; i <= Stake::kCuts; i++) rings[ring][i] = on_point(stake.each * i, kFar[ring], around(stake.each * i, kFar[ring].rises));
        }
        for (int i = 0; i < Stake::kCuts; i++) {
            Skin low[3];
            for (int corner = 0; corner < 3; corner++) low[corner] = on_wood(stake.each * i + corner, around(stake.each * i + corner, 0), 0.2);
            to.face({rings[0][i + 1], rings[0][i], low[0], low[1]}, rim);
            to.face({rings[0][i + 1], low[1], low[2], low[2]}, rim);
            const bool is_below = snows && std::max(snow_ends(stake, stake.angle(stake.each * i)), snow_ends(stake, stake.angle(stake.each * (i + 1)))) < kFar[1].up;  // the snow on it
            for (size_t ring = 1; ring < std::size(kFar) - is_below; ring++) cuts.push_back({{rings[ring][i + 1], rings[ring][i], rings[ring - 1][i], rings[ring - 1][i + 1]}});
        }
        const Skin* top = rings[std::size(kFar) - 1];
        if (!snows) cuts.push_back({{top[0], top[1], top[2], top[3]}}), cuts.push_back({{top[0], top[3], top[4], top[5]}});
    }
    std::sort(cuts.begin(), cuts.end());
    for (const Cut& cut : cuts) to.face(cut.around, pale);
    if (snows) return add_snow(to, stake);
    if (!fine) return;
    // The last cut has taken its tip.
    Skin top[Stake::kCuts];
    for (int i = 0; i < Stake::kCuts; i++) {
        top[i] = on_point(stake.first(i), kNear[2], {0.2 * std::cos(stake.angle(stake.first(i))), 0.2 * std::sin(stake.angle(stake.first(i))), 1});
        top[i].wood = {top[i].at.x, top[i].at.y};
    }
    to.face({top[0], top[1], top[2], top[3]}, pale);
    to.face({top[0], top[3], top[4], top[5]}, pale);
}

}  // namespace beyond
