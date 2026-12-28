// Roots that grow over a wall and over each other (view/root_net.h) are one skin: whatever goes below another one ends on the side of that and goes on beyond it.
// Nothing gets lost on the way, nothing lies inside of anything, and the lighter qualities have the same form with fewer faces.
//
//   test_view_root_net
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

#include "view/chance.h"
#include "view/root_net.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

using Bends = std::vector<RootBend>;
struct Grown {
    Bends bends;
    int from = RootNet::kNone, into = RootNet::kNone;
};

RootNet net_of(const std::vector<Grown>& roots, bool fine) {
    RootNet net(fine);
    for (size_t i = 0; i < roots.size(); i++) net.add(roots[i].bends.data(), static_cast<int>(roots[i].bends.size()), {RootNet::kPoint, RootNet::kPoint, roots[i].from, roots[i].into, static_cast<double>(i) * 1.9});
    net.build();
    return net;
}

// Calls `tell` for both triangles of a face, with the place of its corners in the order of the hands of a clock
template <class Tell>
void each_half(const RootNet::Face& face, const Tell& tell) {
    tell(face.edges[0], face.edges[1], face.edges[2]);
    tell(face.edges[1], face.edges[3], face.edges[2]);
}
double turn_of(const RootNet::Edge& a, const RootNet::Edge& b, const RootNet::Edge& c) { return (b.along - a.along) * (c.down - a.down) - (b.down - a.down) * (c.along - a.along); }

// How high one of them stands out of the wall over a place there, or 0 beside it
double height_of(const RootNet& net, int root, double along, double down) {
    double most = 0;
    for (const RootNet::Face& face : net.faces()) {
        if (face.root != root) continue;
        each_half(face, [&](const RootNet::Edge& a, const RootNet::Edge& b, const RootNet::Edge& c) {
            const RootNet::Edge at{along, down, 0, 0, 0, 0, 0, 0, 0};
            const double whole = turn_of(a, b, c);
            if (std::fabs(whole) < 1e-9) return;
            const double of_b = turn_of(a, at, c) / whole, of_c = turn_of(a, b, at) / whole;
            if (of_b > -1e-6 && of_c > -1e-6 && of_b + of_c < 1 + 1e-6) most = std::max(most, a.out + of_b * (b.out - a.out) + of_c * (c.out - a.out));
        });
    }
    return most;
}

// The deepest place of one root below the skin of another one
double depth_below(const RootNet& net, int lower, int upper) {
    double most = 0;
    for (const RootNet::Face& face : net.faces()) {
        if (face.root != lower) continue;
        each_half(face, [&](const RootNet::Edge& a, const RootNet::Edge& b, const RootNet::Edge& c) {
            for (int i = 0; i <= 4; i++) {
                for (int k = 0; k <= 4 - i; k++) {
                    const double of_b = i / 4.0, of_c = k / 4.0, along = a.along + of_b * (b.along - a.along) + of_c * (c.along - a.along), down = a.down + of_b * (b.down - a.down) + of_c * (c.down - a.down);
                    most = std::max(most, height_of(net, upper, along, down) - (a.out + of_b * (b.out - a.out) + of_c * (c.out - a.out)));
                }
            }
        });
    }
    return most;
}

int faces_of(const RootNet& net, int root) {
    return static_cast<int>(std::count_if(net.faces().begin(), net.faces().end(), [&](const RootNet::Face& face) { return face.root == root; }));
}
bool is_there(const RootNet& net, int root, double from, double till) {
    return std::any_of(net.faces().begin(), net.faces().end(), [&](const RootNet::Face& face) {
        return face.root == root && std::all_of(std::begin(face.edges), std::end(face.edges), [&](const RootNet::Edge& edge) { return edge.along > from && edge.along < till; });
    });
}

const Grown kLevel{{{0, 10, 0.3, 1}, {7, 10.4, 1.4, 1.5}, {14, 9.8, 1.4, 1.5}, {21, 10, 0.3, 1}}}, kDown{{{10, 0, 0.3, 1}, {10.6, 7, 2, 1.6}, {10.2, 14, 2, 1.6}, {10, 21, 0.3, 1}}};

void test_crossing() {
    bool found = true, both = true, outside = true, closed = true, last = true, upright = true;
    for (const bool fine : {true, false}) {
        const RootNet net = net_of({kLevel, kDown}, fine);
        found = found && net.lost() == 0;
        both = both && is_there(net, 0, 0, 9.5) && is_there(net, 0, 11.5, 21.1) && !is_there(net, 0, 9.4, 11.6);
        outside = outside && depth_below(net, 0, 1) < 0.12;
        // The line where it ends lies on the other one.
        double most = 0;
        for (const RootNet::Face& face : net.faces()) {
            if (face.root != 0 || face.on == RootNet::kNone) continue;
            for (const RootNet::Edge& edge : face.edges) {
                if (edge.open <= 0) most = std::max(most, std::fabs(height_of(net, 1, edge.along, edge.down) - edge.out));
            }
        }
        closed = closed && most < 0.12;
        const std::vector<int> order = net.order(0, 0.5);
        for (size_t i = 0; i < order.size(); i++) {
            const int on = net.faces()[static_cast<size_t>(order[i])].on;
            if (on != RootNet::kNone) last = last && std::find(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(i), on) != order.begin() + static_cast<std::ptrdiff_t>(i);
        }
        for (const RootNet::Face& face : net.faces()) each_half(face, [&](const RootNet::Edge& a, const RootNet::Edge& b, const RootNet::Edge& c) { upright = upright && turn_of(a, b, c) > -1e-6; });
    }
    check(found, "whatever goes below another one finds both of its sides");
    check(both, "and is there before and behind it, but not below it");
    check(outside, "nothing of it lies inside of the upper one");
    check(closed, "and the lower one ends on the skin of the upper one");
    check(last, "what ends on a side is drawn after that");
    check(upright, "all faces look out of the wall");
}

// One that grows out of another begins on its side, and one that comes back to itself goes over itself.
void test_branches() {
    const Grown branch{{{10.4, 6, 1.2, 0.9}, {14, 4, 1, 0.9}, {18, 5, 0.2, 0.7}}, 0};
    const Grown ring{{{2, 3, 0.3, 1}, {9, 2.6, 1.3, 1.3}, {13, 7, 1.4, 1.3}, {8, 11, 1.4, 1.3}, {4.4, 7, 1.8, 1.3}, {6, 1.8, 2, 1.3}, {7, -3, 0.3, 1}}};
    bool grown = true, over = true, one = true;
    for (const bool fine : {true, false}) {
        const RootNet two = net_of({kDown, branch}, fine), alone = net_of({ring}, fine);
        grown = grown && two.lost() == 0 && depth_below(two, 1, 0) < 0.12 && is_there(two, 1, 11, 19) && !is_there(two, 1, 9.4, 11.4);
        over = over && alone.lost() == 0;
        // There is a place at which it crosses itself, and only the later part of it is there.
        const auto shares = [&](double down) {
            int count = 0;
            for (const RootNet::Face& face : alone.faces()) {
                each_half(face, [&](const RootNet::Edge& a, const RootNet::Edge& b, const RootNet::Edge& c) {
                    const RootNet::Edge at{5.9, down, 0, 0, 0, 0, 0, 0, 0};
                    count += turn_of(a, b, at) > 1e-6 && turn_of(b, c, at) > 1e-6 && turn_of(c, a, at) > 1e-6;
                });
            }
            return count;
        };
        one = one && shares(2.55) <= 1 && shares(2.95) <= 1;
    }
    check(grown, "a branch begins on the side of the root that it grows out of");
    check(over, "a root that comes back to itself finds its own sides");
    check(one, "and is there only once where it crosses itself");
}

// Where a ring bends, its inner side comes closer to its middle and slowly goes back from there. So its hole gets narrower up to its end and has no tooth in it.
void test_ring() {
    const Grown slit{{{0.5, 10.8, 0.3, 1}, {2.4, 10.3, 1.6, 1.65}, {5, 10.9, 2.1, 1.85}, {6.9, 12.7, 2.2, 1.9}, {7, 15.2, 2.1, 1.85}, {6.4, 17.6, 2.1, 1.85}, {5.1, 19.7, 2.2, 2.1}, {3.2, 19.6, 2.3, 2.15},
                      {2.15, 17.4, 2.1, 1.9}, {2.05, 14.9, 2, 1.85}, {2.3, 12.6, 1.7, 1.65}, {3.6, 10.8, 0.8, 1.3}}, RootNet::kNone, 0};
    double wide = 9, again = 0;
    for (const bool fine : {true, false}) {
        const RootNet net = net_of({slit}, fine);
        double most = 0, least = 9;
        for (double down = 14.6; down < 19; down += 0.1) {
            double free = 0;
            for (double along = 3; along < 6; along += 0.02) free += height_of(net, 0, along, down) > 0 ? 0 : 0.02;
            most = std::max(most, free), least = std::min(least, free);
            again = std::max(again, free - least);
        }
        wide = std::min(wide, most);
    }
    check(wide > 0.6 && again < 0.2, "the hole of a ring is " + std::to_string(wide) + " pixels wide and gets no wider again: " + std::to_string(again));
}

void test_far() {
    const std::vector<Grown> both{kLevel, kDown};
    const RootNet near = net_of(both, true), far = net_of(both, false);
    check(near.faces().size() < 80 && far.faces().size() * 2 <= near.faces().size(), "close by they have few faces, and far away at most half of those: " + std::to_string(near.faces().size()) + " and " + std::to_string(far.faces().size()));
    double off = 0;
    for (double at = 1; at < 20; at += 1) {
        // How wide they are there, and how high
        const auto sides = [&](const RootNet& net, int root) {
            double first = 99, last = -99, high = 0;
            for (double down = 5; down < 15; down += 0.1) {
                const double here = root ? height_of(net, 1, down, at) : height_of(net, 0, at, down);
                if (here > 0) first = std::min(first, down), last = std::max(last, down);
                high = std::max(high, here);
            }
            return Vector{first, last, high};
        };
        for (const int root : {0, 1}) {
            if (root == 0 && at > 7 && at < 14) continue;  // It is below the other one there.
            const Vector one = sides(near, root), other = sides(far, root);
            off = std::max({off, std::fabs(one.x - other.x), std::fabs(one.y - other.y), std::fabs(one.z - other.z)});
        }
    }
    check(off < 0.7, "with the same outline within less than a pixel of the game: " + std::to_string(off));
    check(faces_of(far, 0) > 0 && faces_of(far, 1) > 0, "and none of them is left out");
}

// However they lie, what comes out can be drawn.
void test_any() {
    bool finite = true, few = true;
    for (int seed = 0; seed < 120; seed++) {
        std::vector<Grown> all;
        const auto own = [&](int root, int which) { return chance(seed, root * 40 + which, 471); };
        for (int root = 0; root < 7; root++) {
            Grown one;
            for (int i = 0; i < 3 + static_cast<int>(own(root, 0) * 5); i++) one.bends.push_back({24 * own(root, 4 * i + 1), 24 * own(root, 4 * i + 2), 0.2 + 2 * own(root, 4 * i + 3), 0.3 + 1.6 * own(root, 4 * i + 4)});
            if (root > 0 && own(root, 38) < 0.5) one.from = static_cast<int>(own(root, 37) * root);
            if (own(root, 39) < 0.3) one.into = root;
            all.push_back(one);
        }
        for (const bool fine : {true, false}) {
            const RootNet net = net_of(all, fine);
            few = few && net.faces().size() < 1500 && net.order(0, 0.5).size() == net.faces().size();
            for (const RootNet::Face& face : net.faces()) {
                for (const RootNet::Edge& edge : face.edges) finite = finite && std::isfinite(edge.along + edge.down + edge.out + edge.across + edge.below + edge.up + edge.far + edge.around + edge.open) && edge.out >= 0 && edge.out < 4;
            }
        }
    }
    check(finite, "in 120 nets that nobody would grow every corner is a place on the wall");
    check(few, "and none of them has too many faces");
}

}  // namespace

// What ends as round as a finger is wider close to its end than what ends in a point. Far away it is as wide there as it is anyway, and further on nothing of it changes.
void test_ends() {
    const RootBend bends[] = {{4, 0, 0.1, 1.2}, {4, 1.2, 1.4, 1.9}, {4, 3.2, 1.9, 2.2}, {4, 5.4, 1.7, 2.1}, {4, 7.2, 0.1, 1.2}};
    const auto wide_at = [&](RootNet::End end, bool fine, double down) {
        RootNet net(fine);
        net.add(bends, static_cast<int>(std::size(bends)), {end, end});
        net.build();
        double wide = 0;
        while (height_of(net, 0, 4 + wide, down) > 0) wide += 0.05;
        return wide;
    };
    for (const double down : {0.5, 6.7}) {
        const double round = wide_at(RootNet::kRound, true, down), pointed = wide_at(RootNet::kPoint, true, down);
        check(round > 1.2 * pointed && round < 1.7, "a round end is wide at once: " + std::to_string(round) + ", and a point there " + std::to_string(pointed));
    }
    check(wide_at(RootNet::kRound, false, 0.3) > 1.1 && std::fabs(wide_at(RootNet::kRound, true, 3.5) - wide_at(RootNet::kWide, true, 3.5)) < 0.12, "far away it is as wide as the root, and its middle is the same");
}

int main() {
    test_ends();
    test_crossing();
    test_branches();
    test_ring();
    test_far();
    test_any();
    return result();
}
