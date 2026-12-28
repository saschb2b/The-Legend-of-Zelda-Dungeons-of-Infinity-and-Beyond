#include "view/root_net.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace beyond {

namespace {

constexpr int kSamples = 8;      // of its curve, from one bend to the next
constexpr double kFlatBack = 0.94;  // a wide one has a back a third as wide as it is, and that is so high instead of a ridge
constexpr double kThick = 1.0, kThickest = 1.6;  // half as wide as this and more it has that back, and from this on it is round: with a ridge and a shoulder on both sides
constexpr double kShoulder = 0.6, kShoulderHigh = 0.8;  // so far from its middle that is, and so high
constexpr double kThin = 0.65, kThinFar = 1.12;  // and up to this it is one strip that only looks round. Each half of it would be hardly a pixel of the display wide
constexpr double kOfStrip = 0.6;  // so high over the wall is that one
constexpr double kSteps = 0.25;  // pixels from one try to the next where one goes below another
constexpr double kBelly = 0.4;   // so far along a short one it is thickest
constexpr double kTip = 1.4;     // so long is its point, of half its width
constexpr double kRoundEnd = 1.7, kRoundTip = 1;  // and pixels: how long a round end is, and how far from its end there is a ring, if its bends lie evenly
constexpr double kReach = 1.3;   // so many bends before and after a place still count as there

// A root that joins a trunk keeps its full ring there, just as a wide end does.
bool has_tip(RootNet::End end) { return end == RootNet::kPoint || end == RootNet::kRound; }

double mix(double one, double other, double part) { return one + part * (other - one); }
double square(double one) { return one * one; }

}  // namespace

RootBend root_at(const RootBend* bends, int count, double at) {
    const int here = std::clamp(static_cast<int>(at), 0, count - 2);
    const double part = at - here;
    const auto between = [&](double RootBend::* what) {
        const auto of = [&](int i) { return bends[std::clamp(i, 0, count - 1)].*what; };
        const double before = of(here - 1), from = of(here), to = of(here + 1), after = of(here + 2);
        return from + part * (to - before + part * (2 * before - 5 * from + 4 * to - after + part * (3 * (from - to) + after - before))) / 2;
    };
    return {between(&RootBend::along), between(&RootBend::down), between(&RootBend::high), between(&RootBend::wide)};
}

// --- One root --------------------------------------------------------------------------------------------------------

RootNet::Spot RootNet::curve(const Root& root, double at) {
    constexpr double kBeside = 0.02;
    const int count = static_cast<int>(root.bends.size());
    const RootBend here = root_at(root.bends.data(), count, at), before = root_at(root.bends.data(), count, std::max(at - kBeside, 0.0)), after = root_at(root.bends.data(), count, std::min(at + kBeside, root.last()));
    const double along = after.along - before.along, down = after.down - before.down, size = std::max(std::hypot(along, down), 1e-6);
    const double swells = 1 + 0.06 * std::sin(at * 2.3 + root.ends.turn) + 0.04 * std::sin(at * 3.9 + root.ends.turn * 1.7), wide = std::max(here.wide * swells, 0.05);
    return {here.along, here.down, std::max(here.high, 0.05), wide, down / size, -along / size, {wide, wide}, 0};
}

void RootNet::round_off(Root& root) {
    const auto is_round = [](End end, int other) { return end == kRound && other == kNone; };
    const double all = root.spots.back().far;
    for (Spot& here : root.spots) {
        const double left = 1 - std::min({is_round(root.ends.first, root.ends.from) ? here.far / kRoundEnd : 1, is_round(root.ends.last, root.ends.into) ? (all - here.far) / kRoundEnd : 1, 1.0}), part = std::max(std::sqrt(1 - left * left), 0.05);
        here.high *= part;
        here.wide *= part;
        for (double& side : here.sides) side *= part;
    }
}

// Its edge inside of a bend stays away from the middle of that, or it would lie over itself.
void RootNet::narrow(Root& root) {
    constexpr int kAround = 3;
    constexpr double kMost = 0.6;
    const int last = static_cast<int>(root.spots.size()) - 1;
    for (int i = 0; i <= last; i++) {
        const Spot &before = root.spots[static_cast<size_t>(std::max(i - kAround, 0))], &after = root.spots[static_cast<size_t>(std::min(i + kAround, last))];
        // The way to its right side turns by as much as its own way, and what it turns away from lies inside of the bend.
        const double turns = after.across * before.below - after.below * before.across;
        if (std::fabs(turns) < 1e-6) continue;
        double& side = root.spots[static_cast<size_t>(i)].sides[turns > 0 ? 1 : 0];
        side = std::min(side, kMost * (after.far - before.far) / std::fabs(std::asin(std::clamp(turns, -1.0, 1.0))));
    }
    // It comes back from there slowly, or it would stand into the hole of a ring as a tooth.
    constexpr double kGrows = 0.25;  // for each pixel of its way
    const auto follow = [&](int i, int from) {
        Spot& here = root.spots[static_cast<size_t>(i)];
        const Spot& there = root.spots[static_cast<size_t>(from)];
        for (const int k : {0, 1}) here.sides[k] = std::min(here.sides[k], here.wide * there.sides[k] / there.wide + kGrows * std::fabs(here.far - there.far));
    };
    for (int i = 1; i <= last; i++) follow(i, i - 1);
    for (int i = last - 1; i >= 0; i--) follow(i, i + 1);
}

RootNet::Spot RootNet::spot(const Root& root, double at) {
    const double sample = std::clamp(at, 0.0, root.last()) * kSamples;
    const size_t here = std::min(static_cast<size_t>(sample), root.spots.size() - 2);
    const double part = sample - static_cast<double>(here);
    const Spot &one = root.spots[here], &other = root.spots[here + 1];
    const auto between = [&](double Spot::* what) { return mix(one.*what, other.*what, part); };
    const double across = between(&Spot::across), below = between(&Spot::below), size = std::max(std::hypot(across, below), 0.001);
    return {between(&Spot::along), between(&Spot::down), between(&Spot::high), between(&Spot::wide), across / size, below / size,
            {mix(one.sides[0], other.sides[0], part), mix(one.sides[1], other.sides[1], part)}, between(&Spot::far)};
}

double RootNet::step_of(const Root& root, double at) {
    constexpr double kBeside = 0.1;
    const double from = std::max(at - kBeside, 0.0), till = std::min(at + kBeside, root.last());
    return (till - from) / std::max(spot(root, till).far - spot(root, from).far, 0.01);
}

// A smaller face is not worth its corners: it would cover less than two pixels of the display close by, and less than ten far away. One strip is as wide as two.
double RootNet::shortest(const Root& root, double at) const { return (fine_ ? 1.1 : 3.3) * (root.strips == 1 ? 0.5 : 1) / std::max(spot(root, at).wide, 0.7); }

// As few rings as hold its form: where it bends they lie closer together.
void RootNet::find_needs(Root& root) const {
    const double longest = fine_ ? 6.5 : 8;
    const int samples = static_cast<int>(root.spots.size()) - 1;
    struct Way {
        double along, down, high;
    };
    const auto way = [&](int from) {
        const auto here = static_cast<size_t>(std::clamp(from, 0, samples - 1));
        const Spot &one = root.spots[here], &other = root.spots[here + 1];
        const double along = other.along - one.along, down = other.down - one.down, high = other.high - one.high, size = std::max(std::sqrt(along * along + down * down + high * high), 0.001);
        return Way{along / size, down / size, high / size};
    };
    root.needs = {0};
    for (int i = 1; i <= samples; i++) {
        const Way before = way(i - 2), after = way(i);
        const double along = after.along - before.along, down = after.down - before.down, high = after.high - before.high;
        const Spot &one = root.spots[static_cast<size_t>(i - 1)], &other = root.spots[static_cast<size_t>(i)];
        const double size = other.far - one.far;
        double folds = 0;
        for (const Fold& fold : folds_) {
            const double from = fold.is_along ? one.along : one.down, to = fold.is_along ? other.along : other.down, beside = fold.is_along ? one.down : one.along;
            if (beside < fold.least || beside > fold.most) continue;
            folds += fold.turn * std::fabs(std::clamp(to, fold.from, fold.to) - std::clamp(from, fold.from, fold.to)) / (fold.to - fold.from);
        }
        const double turns = std::sqrt((along * along + down * down + high * high) / 4 + folds * folds);
        root.needs.push_back(root.needs.back() + std::max(std::sqrt(turns * size / (8 * off_)), size / longest));
    }
}

// Between two rings, with even steps from one to the other
void RootNet::add_rings(Root& root, double from, double till) const {
    const auto need_at = [&](double at) {
        const double sample = at * kSamples;
        const size_t here = std::min(static_cast<size_t>(sample), root.needs.size() - 2);
        return mix(root.needs[here], root.needs[here + 1], sample - static_cast<double>(here));
    };
    const double begins = need_at(from), needs = need_at(till) - begins, size = spot(root, till).far - spot(root, from).far;
    const int count = std::min(static_cast<int>(std::ceil(needs - 0.3)), static_cast<int>(size / shortest(root, (from + till) / 2)));
    size_t sample = 1;
    for (int i = 1; i < count; i++) {
        const double need = begins + needs * i / count;
        while (root.needs[sample] < need) sample++;
        const double before = root.needs[sample - 1], after = root.needs[sample];
        root.rings.push_back((static_cast<double>(sample) - 1 + (need - before) / std::max(after - before, 1e-9)) / kSamples);
    }
}

// Those rings lie where one sees them. Next to another one that lies over it there is one more, because the shade of that does not reach far, and there is one
// where its point begins.
void RootNet::find_rings(Root& root, const std::vector<Gap>& gaps) const {
    root.rings = {0};
    // `before` and `after`: so many pixels from its beginning and from its end there is a ring. 0 for none
    const auto add_piece = [&](double from, double till, double before, double after, bool is_point) {
        const double middle = (from + till) / 2, least = shortest(root, middle), size = spot(root, till).far - spot(root, from).far, pixel = (till - from) / std::max(size, 0.01);
        if (before > 0 && after > 0 && size < before + after + 0.8 * least) {
            // There is room for one only.
            if (size > after + 0.8 * least) root.rings.push_back(is_point ? till - after * pixel : mix(from, till, before / (before + after)));
            return;
        }
        const double begins = from + (size > before + least ? before : 0) * pixel, ends = till - (size > after + least ? after : 0) * pixel;
        if (begins > from) root.rings.push_back(begins);
        add_rings(root, begins, ends);
        if (ends < till) root.rings.push_back(ends);
    };
    const auto tip = [&](double at, int other, End end) { return other != kNone || !has_tip(end) ? 0 : end == kRound ? kRoundTip : std::max(kTip * spot(root, at).wide, 0.7 * shortest(root, at)); };
    const auto shaded = [&](double at) { return std::max(fine_ ? 1.0 : 2.0, shortest(root, at)); };
    const double last = tip(root.last(), root.ends.into, root.ends.last);
    double from = 0, before = tip(0, root.ends.from, root.ends.first);
    bool goes_on = true;
    for (const Gap& gap : gaps) {
        if (gap.before.is_there) add_piece(from, gap.before.at, before, shaded(gap.before.at), false);
        goes_on = gap.after.is_there;
        if (!goes_on) break;
        if (gap.before.is_there) root.rings.push_back((gap.before.at + gap.after.at) / 2);
        from = gap.after.at;
        before = shaded(from);
    }
    if (goes_on) add_piece(from, root.last(), before, last, last > 0);
    if (root.rings.size() == 1) root.rings.push_back(kBelly * root.last());  // Both of its ends lie on the wall.
    root.rings.push_back(root.last());
}

// Its lines from the left to the right, as parts of its half width
double RootNet::side_of(const Root& root, int i) {
    const int middle = root.strips / 2;
    if (root.strips < 4 || i == 0 || i == middle || i == root.strips) return 2.0 * i / root.strips - 1;
    return i < middle ? -kShoulder : kShoulder;
}

// How high it is on this side of its middle, of all of its height
double RootNet::profile(const Root& root, double side) {
    const double far = std::fabs(side);
    if (root.strips == 4) return far < kShoulder ? 1 - (1 - kShoulderHigh) * far / kShoulder : kShoulderHigh * (1 - far) / (1 - kShoulder);
    return root.strips == 1 ? kOfStrip : root.strips == 2 ? 1 - far : kFlatBack * std::min((1 - far) * 1.5, 1.0);
}

RootNet::Edge RootNet::edge(const Root& root, double at, double side) {
    const Spot here = spot(root, at);
    const double far = side * here.sides[side > 0 ? 1 : 0];
    return {here.along + here.across * far, here.down + here.below * far, here.high * profile(root, side), here.across * side, here.below * side, root.strips == 1 ? 0.5 : std::sqrt(std::max(1 - side * side, 0.0)),
            here.far, std::asin(side) * here.wide, 1};
}

// The same on its faces, which are straight from one ring to the next
RootNet::Between RootNet::between(const Root& root, double at, double side) {
    const auto edges = static_cast<size_t>(root.strips + 1);
    size_t ring = 0;
    while (ring + 2 < root.rings.size() && root.rings[ring + 1] < at) ring++;
    const double along = std::clamp((at - root.rings[ring]) / (root.rings[ring + 1] - root.rings[ring]), 0.0, 1.0);
    int line = 0;
    while (line + 2 < root.strips + 1 && side_of(root, line + 1) <= side + 1e-9) line++;
    const double left = side_of(root, line), part = std::clamp((side - left) / (side_of(root, line + 1) - left), 0.0, 1.0);
    const auto strip = static_cast<size_t>(line);
    return {&root.skin[ring * edges + strip], edges, part, along};
}

double RootNet::Between::of(double Edge::* what) const { return mix(mix(first[0].*what, first[1].*what, part), mix(first[edges].*what, first[edges + 1].*what, part), along); }

RootNet::Edge RootNet::on_skin(const Root& root, double at, double side) {
    const Between place = between(root, at, side);
    Edge to{};
    for (double Edge::* const what : {&Edge::along, &Edge::down, &Edge::out, &Edge::across, &Edge::below, &Edge::up, &Edge::far, &Edge::around, &Edge::open}) to.*what = place.of(what);
    return to;
}

void RootNet::find_skin(Root& root) const {
    const int edges = root.strips + 1;
    root.skin.clear();
    for (const double at : root.rings) {
        const bool first = at <= 0, is_end = (first && root.ends.from == kNone) || (at >= root.last() && root.ends.into == kNone);
        const End end = first ? root.ends.first : root.ends.last;
        const bool is_point = is_end && root.strips > 1 && has_tip(end);
        for (int i = 0; i < edges; i++) {
            Edge one = edge(root, at, is_point ? 0 : side_of(root, i));
            if (is_end && end != kOpen) one.out = 0, one.open = 0;
            root.skin.push_back(one);
        }
    }
    // Inside of a bend its edges come so close to each other that they are one.
    const double together = fine_ ? 0.6 : 1;
    for (const int side : {0, root.strips}) {
        for (size_t i = 1; i < root.rings.size(); i++) {
            const Edge& before = root.skin[(i - 1) * static_cast<size_t>(edges) + static_cast<size_t>(side)];
            Edge& here = root.skin[i * static_cast<size_t>(edges) + static_cast<size_t>(side)];
            const Spot there = spot(root, root.rings[i]);
            if (there.sides[side ? 1 : 0] < there.wide - 1e-6 && std::hypot(here.along - before.along, here.down - before.down) < together) here.along = before.along, here.down = before.down;
        }
    }
}

int RootNet::add(const RootBend* bends, int count, const Ends& ends) {
    Root root;
    root.bends.assign(bends, bends + count);
    root.ends = ends;
    for (End* const end : {&root.ends.first, &root.ends.last}) {
        if (!fine_ && *end == kRound) *end = kWide;
    }
    double wide = 0;
    for (const RootBend& bend : root.bends) wide = std::max(wide, bend.wide);
    root.strips = wide <= (fine_ ? kThin : kThinFar) ? 1 : !fine_ || ends.is_small || wide < kThick ? 2 : wide < kThickest ? 3 : kMostStrips;
    for (int i = 0; i <= (count - 1) * kSamples; i++) {
        Spot here = curve(root, static_cast<double>(i) / kSamples);
        if (i > 0) here.far = root.spots.back().far + std::hypot(here.along - root.spots.back().along, here.down - root.spots.back().down);
        root.spots.push_back(here);
    }
    round_off(root);
    narrow(root);
    find_needs(root);
    find_rings(root, {});
    find_skin(root);
    roots_.push_back(std::move(root));
    return static_cast<int>(roots_.size()) - 1;
}

// --- One over another ------------------------------------------------------------------------------------------------

// Only near one place of it, because it may come by there again.
RootNet::Flats RootNet::flats(const Root& root, double near) {
    const auto edges = static_cast<size_t>(root.strips + 1);
    Flats to;
    for (size_t ring = 0; ring + 1 < root.rings.size(); ring++) {
        if (root.rings[ring + 1] < near - kReach || root.rings[ring] > near + kReach) continue;
        for (size_t i = 0; i + 1 < edges; i++) {
            const Edge* const row = &root.skin[ring * edges + i];
            for (const bool second : {false, true}) {
                const Edge &a = row[second ? 1 : 0], &b = row[second ? edges + 1 : 1], &c = row[edges];
                const double b_along = b.along - a.along, b_down = b.down - a.down, c_along = c.along - a.along, c_down = c.down - a.down, size = b_along * c_down - b_down * c_along;
                if (std::fabs(size) <= 1e-9) continue;
                to.all.push_back({a.along, a.down, a.out, c_down / size, -c_along / size, -b_down / size, b_along / size, b.out - a.out, c.out - a.out});
                to.least = {std::min({to.least.along, a.along, b.along, c.along}), std::min({to.least.down, a.down, b.down, c.down})};
                to.most = {std::max({to.most.along, a.along, b.along, c.along}), std::max({to.most.down, a.down, b.down, c.down})};
            }
        }
    }
    return to;
}

// How high they stand out of the wall over a place there, or 0 beside them
double RootNet::height(const Flats& flats, double along, double down) {
    constexpr double kBeside = 1e-6, kFar = 0.01;  // the first one is a part of a flat, the other one pixels
    if (along < flats.least.along - kFar || along > flats.most.along + kFar || down < flats.least.down - kFar || down > flats.most.down + kFar) return 0;
    double most = 0;
    for (const Flat& one : flats.all) {
        const double x = along - one.along, y = down - one.down, of_b = x * one.b_along + y * one.b_down, of_c = x * one.c_along + y * one.c_down;
        if (of_b > -kBeside && of_c > -kBeside && of_b + of_c < 1 + kBeside) most = std::max(most, one.out + of_b * one.b_out + of_c * one.c_out);
    }
    return most;
}

// Goes from where one lies under another to one side (`way`) until nothing of it is under that any more. From there each of its lines goes back until it meets the
// side of the upper one, and ends there. Only `is_exact` follows that where it bends between two of those lines.
RootNet::Side RootNet::trim(int lower, int upper, double at, double upper_at, int way, bool is_exact) {
    constexpr int kMostSteps = 48, kHalves = 6;
    constexpr double kSinks = 0.03, kShort = 0.3, kDeep = 0.1, kStraight = 0.012;  // pixels
    const Root& under = roots_[static_cast<size_t>(lower)];
    const Flats over = flats(roots_[static_cast<size_t>(upper)], upper_at);
    const double step = kSteps * step_of(under, at) * way;
    const auto is_below = [&](double here, double side) {
        const Between one = between(under, here, side);
        const double high = height(over, one.of(&Edge::along), one.of(&Edge::down));
        return high > 0 && high >= one.of(&Edge::out);
    };
    const auto is_beside = [&](double here) {
        for (int i = 0; i <= under.strips; i++) {
            const Between one = between(under, here, side_of(under, i));
            if (height(over, one.of(&Edge::along), one.of(&Edge::down)) > 0) return false;
        }
        return true;
    };
    Side to;
    double free = at;
    for (int i = 0; i < kMostSteps && !to.is_there; i++) {
        free += step;
        if (free < 0 || free > under.last()) return to;  // There is nothing of it on this side.
        to.is_there = is_beside(free);
    }
    if (!to.is_there) {
        lost_++;
        return to;
    }
    to.at = free;
    to.on = upper;
    to.on_at = upper_at;
    struct Place {
        double side = 0, at = 0;
        Edge edge{};
        bool is_met = false;
    };
    // `from` is a place beside the upper one that is not far from it.
    const auto meet = [&](double side, double from) {
        Place met;
        met.side = side;
        double beside = from, below = from;
        for (int k = 0; k < kMostSteps && !met.is_met; k++) {
            beside = below;
            below = std::clamp(below - step, 0.0, under.last());
            met.is_met = is_below(below, side);
        }
        if (!met.is_met) below = beside = at;
        for (int k = 0; k < kHalves && met.is_met; k++) {
            const double middle = (beside + below) / 2;
            (is_below(middle, side) ? below : beside) = middle;
        }
        met.at = below;
        met.edge = on_skin(under, below, side);
        met.edge.out = std::max(met.edge.out - kSinks, 0.0);
        met.edge.open = 0;
        return met;
    };
    Place ends[kMostStrips + 1];
    for (int i = 0; i <= std::min(under.strips, kMostStrips); i++) {
        ends[i] = meet(side_of(under, i), free);
        to.edges[i] = ends[i].edge;
        lost_ += ends[i].is_met ? 0 : 1;
    }
    if (!is_exact) return to;

    // The one between two places on it that is farthest away from the straight line, if that would be far inside of the upper one
    const auto bend = [&](const Place& one, const Place& other, Place& met) {
        const auto far = [](const Edge& a, const Edge& b) { return std::sqrt(square(a.along - b.along) + square(a.down - b.down) + square(a.out - b.out)); };
        const double whole = far(one.edge, other.edge), first = way > 0 ? std::max(one.at, other.at) : std::min(one.at, other.at);
        const auto off = [&](double part) {
            double from = first + step;
            for (int k = 0; k < kMostSteps && is_below(from, mix(one.side, other.side, part)); k++) from += step;
            met = meet(mix(one.side, other.side, part), from);
            const double before = far(one.edge, met.edge), after = far(met.edge, other.edge), half = (before + after + whole) / 2;
            return met.is_met ? 2 * std::sqrt(std::max(half * (half - before) * (half - after) * (half - whole), 0.0)) / std::max(whole, 0.001) : 0;
        };
        // From both ends it goes straight away from that line, up to where the upper one bends.
        const double offs[] = {off(0.25), off(0.5), off(0.75)};
        if (std::max({offs[0], offs[1], offs[2]}) < kStraight) return false;
        const double rises = std::max(offs[0] / 0.25, offs[1] / 0.5), falls = std::max(offs[2] / 0.25, offs[1] / 0.5), inside = off(falls / (rises + falls));
        const double before = far(one.edge, met.edge), after = far(met.edge, other.edge);
        return (before > kShort && inside * (before + after) > kDeep * before) || (after > kShort && inside * (before + after) > kDeep * after);
    };
    for (int i = 0; i < under.strips; i++) {
        Place middle, before, after;
        if (!bend(ends[i], ends[i + 1], middle)) continue;
        const bool is_before = bend(ends[i], middle, before), is_after = !is_before && bend(middle, ends[i + 1], after);
        to.bent[i] = 1 + (is_before || is_after);
        to.bends[i][0] = is_before ? before.edge : middle.edge;
        to.bends[i][1] = is_before ? middle.edge : after.edge;
    }
    return to;
}

// Whether this one ends in the other there, so that it is the lower one of both whichever came first
bool RootNet::is_crossed_at_its_end(int one, double at, int other) const {
    const Root& root = roots_[static_cast<size_t>(one)];
    return (root.ends.from == other && at < 1) || (root.ends.into == other && at > root.last() - 1);
}

RootNet::Course RootNet::course(const Root& root) {
    Course to;
    for (const double at : root.rings) {
        const Spot here = spot(root, at);
        to.places.push_back({here.along, here.down});
        to.least = {std::min(to.least.along, here.along), std::min(to.least.down, here.down)};
        to.most = {std::max(to.most.along, here.along), std::max(to.most.down, here.down)};
    }
    return to;
}

std::vector<RootNet::Gap> RootNet::find_gaps(int number, const std::vector<Course>& courses, bool is_exact) {
    const Root& root = roots_[static_cast<size_t>(number)];
    std::vector<Gap> gaps;
    // Its own ends in others
    for (const bool first : {true, false}) {
        const int other = first ? root.ends.from : root.ends.into;
        if (other == kNone) continue;
        const Root& host = roots_[static_cast<size_t>(other)];
        const double at = first ? 0 : root.last();
        const Spot end = spot(root, at);
        double nearest = 1e9, near = 0;
        for (size_t i = 0; i < host.spots.size(); i++) {
            const double there = static_cast<double>(i) / kSamples, far = std::hypot(host.spots[i].along - end.along, host.spots[i].down - end.down);
            if (far < nearest && (other != number || std::fabs(there - at) >= 2)) nearest = far, near = there;
        }
        Gap gap;
        (first ? gap.after : gap.before) = trim(number, other, at, near, first ? 1 : -1, is_exact);
        gaps.push_back(gap);
    }
    // And whatever lies over it: what came later, or itself later on its way
    const Course& own = courses[static_cast<size_t>(number)];
    for (int other = number; other < static_cast<int>(roots_.size()); other++) {
        const Course& its = courses[static_cast<size_t>(other)];
        if (!own.meets(its)) continue;
        const Root& over = roots_[static_cast<size_t>(other)];
        double found = -9;
        for (size_t i = 0; i + 1 < root.rings.size(); i++) {
            const Course::Place a = own.places[i], b = own.places[i + 1];
            for (size_t k = other == number ? i + 2 : 0; k + 1 < over.rings.size(); k++) {
                const Course::Place c = its.places[k], d = its.places[k + 1];
                const double along = b.along - a.along, down = b.down - a.down, over_along = d.along - c.along, over_down = d.down - c.down, turn = along * over_down - down * over_along;
                if (std::fabs(turn) < 1e-9) continue;
                const double part = ((c.along - a.along) * over_down - (c.down - a.down) * over_along) / turn, over_part = ((c.along - a.along) * down - (c.down - a.down) * along) / turn;
                if (part < 0 || part >= 1 || over_part < 0 || over_part >= 1) continue;
                const double at = mix(root.rings[i], root.rings[i + 1], part), over_at = mix(over.rings[k], over.rings[k + 1], over_part);
                if (std::fabs(at - found) < 0.2 || is_crossed_at_its_end(other, over_at, number) || is_crossed_at_its_end(number, at, other)) continue;
                found = at;
                gaps.push_back({trim(number, other, at, over_at, -1, is_exact), trim(number, other, at, over_at, 1, is_exact)});
            }
        }
    }
    const auto begins = [](const Gap& gap) { return gap.before.is_there ? gap.before.at : -1; };
    std::sort(gaps.begin(), gaps.end(), [&](const Gap& a, const Gap& b) { return begins(a) < begins(b); });
    // What is left between two of them that lie side by side would be too short to see.
    const double close = 0.3 * step_of(root, root.last() / 2);
    size_t kept = 0;
    for (size_t i = 1; i < gaps.size(); i++) {
        Gap& gap = gaps[kept];
        const Gap& next = gaps[i];
        if (gap.after.is_there && begins(next) > gap.after.at + close) gaps[++kept] = next;
        else if (gap.after.is_there && (!next.after.is_there || next.after.at > gap.after.at)) gap.after = next.after;
    }
    if (!gaps.empty()) gaps.resize(kept + 1);
    return gaps;
}

// --- Its faces -------------------------------------------------------------------------------------------------------

// A part of a root that one sees, from its beginning or from behind what lies over it before, to its end or to the next one that lies over it
void RootNet::add_piece(int number, double from, double till, const Side* before, const Side* after) {
    const Root& root = roots_[static_cast<size_t>(number)];
    const int edges = root.strips + 1;
    const double close = (fine_ ? 0.25 : 0.6) * step_of(root, (from + till) / 2);
    std::vector<double> places;
    for (const double at : root.rings) {
        if (at > from + (before ? close : 1e-6) && at < till - (after ? close : 1e-6)) places.push_back(at);
    }

    std::vector<Ring> rings;
    std::vector<double> at_ring;
    const auto put = [&](double at) {
        const bool is_point = root.strips > 1 && ((at <= 0 && root.ends.from == kNone && has_tip(root.ends.first)) || (at >= root.last() && root.ends.into == kNone && has_tip(root.ends.last)));
        Ring ring;
        ring.count = is_point ? 1 : edges;
        for (int i = 0; i < ring.count; i++) ring.edges[i] = on_skin(root, at, side_of(root, i));
        rings.push_back(ring);
        at_ring.push_back(at);
    };
    const auto put_side = [&](const Side& side) {
        Ring ring;
        ring.count = edges;
        ring.ends_on = &side;
        std::copy(side.edges, side.edges + edges, ring.edges);
        rings.push_back(ring);
        at_ring.push_back(side.at);
    };
    before ? put_side(*before) : put(0);
    for (const double at : places) put(at);
    after ? put_side(*after) : put(root.last());

    for (size_t i = 0; i + 1 < rings.size(); i++) {
        const Ring &one = rings[i], &other = rings[i + 1];
        rows_.push_back({number, static_cast<int>(faces_.size()), 0, std::min(at_ring[i], at_ring[i + 1]), std::max(at_ring[i], at_ring[i + 1])});
        const Side* const side = one.ends_on ? one.ends_on : other.ends_on;
        const auto face = [&](const Edge& a, const Edge& b, const Edge& c, const Edge& d) {
            faces_.push_back({{a, b, c, d}, number, side ? side->on : kNone});
            on_at_.push_back(side ? side->on_at : 0);
            rows_.back().count++;
        };
        if (one.count == other.count) {
            // Where the line on that side has one bend, a triangle is left over next to it. Those of two strips lie beside each other and are one face.
            const auto is_left_over = [&](int k) { return side && k >= 0 && k + 1 < edges && side->bent[k] == 1; };
            for (int k = 0; k + 1 < edges; k++) {
                const Edge &a = one.edges[k], &b = one.edges[k + 1], &c = other.edges[k], &d = other.edges[k + 1];
                const int bent = side ? side->bent[k] : 0;
                if (bent == 0) {
                    face(a, b, c, d);
                    continue;
                }
                const Edge(&bends)[2] = side->bends[k];
                const bool begins = one.ends_on != nullptr, first = k % 2 == 0 && is_left_over(k) && is_left_over(k + 1), second = k % 2 == 1 && is_left_over(k) && is_left_over(k - 1);
                if (second) {
                    begins ? face(bends[0], b, c, d) : face(a, b, bends[0], d);
                    face(side->bends[k - 1][0], a, c, bends[0]);
                    continue;
                }
                begins ? face(a, bends[0], c, d) : face(a, b, c, bends[0]);
                if (first) continue;
                if (begins) bent == 2 ? face(bends[0], bends[1], d, b) : face(bends[0], b, d, d);
                else bent == 2 ? face(bends[0], b, bends[1], d) : face(b, b, bends[0], d);
            }
            continue;
        }
        // Two of the triangles of a point lie in one face, and with three of them the last one is alone.
        const bool is_first = one.count == 1;
        const Ring &wide = is_first ? other : one, &point = is_first ? one : other;
        for (int k = 0; k + 1 < edges; k += 2) {
            const Edge &first = wide.edges[k], &last = wide.edges[std::min(k + 2, edges - 1)];
            face(is_first ? last : first, wide.edges[k + 1], point.edges[0], is_first ? first : last);
        }
    }
}

namespace {

struct Middle {
    double along = 0, down = 0;
};
Middle middle_of(const RootNet::Face& face) {
    Middle to;
    for (const RootNet::Edge& one : face.edges) to.along += one.along / 4, to.down += one.down / 4;
    return to;
}

}  // namespace

// Until now each knows only the root that it ends on.
void RootNet::find_upper_faces() {
    for (size_t i = 0; i < faces_.size(); i++) {
        Face& face = faces_[i];
        if (face.on == kNone) continue;
        const Middle here = middle_of(face);
        double nearest = 1e9;
        int found = kNone;
        for (const Row& row : rows_) {
            if (row.root != face.on || row.from > on_at_[i] || row.till < on_at_[i]) continue;
            for (int k = row.first; k < row.first + row.count; k++) {
                if (k == static_cast<int>(i)) continue;
                const Middle there = middle_of(faces_[static_cast<size_t>(k)]);
                const double far = std::hypot(there.along - here.along, there.down - here.down);
                if (far < nearest) nearest = far, found = k;
            }
        }
        face.on = found;
    }
}

void RootNet::build(bool woven) {
    faces_.clear(), rows_.clear(), on_at_.clear();
    lost_ = 0;
    woven_ = woven;
    // Twice, because only then is it known where one sees them, and that is where they have their rings.
    std::vector<std::vector<Gap>> all(roots_.size());
    for (int times = 0; times < 2 && woven; times++) {
        lost_ = 0;
        std::vector<Course> courses;
        for (const Root& root : roots_) courses.push_back(course(root));
        for (size_t i = 0; i < roots_.size(); i++) all[i] = find_gaps(static_cast<int>(i), courses, times > 0);
        for (size_t i = 0; i < roots_.size() && times == 0; i++) find_rings(roots_[i], all[i]), find_skin(roots_[i]);
    }
    for (int number = 0; number < static_cast<int>(roots_.size()); number++) {
        const std::vector<Gap>& gaps = all[static_cast<size_t>(number)];
        const double last = roots_[static_cast<size_t>(number)].last();
        const Side* before = nullptr;
        bool goes_on = true;
        for (const Gap& gap : gaps) {
            if (gap.before.is_there) add_piece(number, before ? before->at : 0, gap.before.at, before, &gap.before);
            goes_on = gap.after.is_there;
            if (!goes_on) break;
            before = &gap.after;
        }
        if (goes_on) add_piece(number, before ? before->at : 0, last, before, nullptr);
    }
    find_upper_faces();
}

// What is further towards the eye comes later. What ends on the side of another one comes after that side.
std::vector<int> RootNet::order(double along, double down) const {
    std::vector<double> nearer;
    for (const Face& face : faces_) nearer.push_back(middle_of(face).along * along + middle_of(face).down * down);
    const std::vector<double> own = nearer;
    for (size_t i = 0; i < faces_.size(); i++) {
        if (faces_[i].on != kNone) nearer[i] = std::max(own[i], own[static_cast<size_t>(faces_[i].on)] + 1e-4);
    }
    std::vector<int> to(faces_.size());
    std::iota(to.begin(), to.end(), 0);
    std::stable_sort(to.begin(), to.end(), [&](int a, int b) {
        const auto one = static_cast<size_t>(a), other = static_cast<size_t>(b);
        return !woven_ && faces_[one].root != faces_[other].root ? faces_[one].root < faces_[other].root : nearer[one] < nearer[other];
    });
    return to;
}

}  // namespace beyond
