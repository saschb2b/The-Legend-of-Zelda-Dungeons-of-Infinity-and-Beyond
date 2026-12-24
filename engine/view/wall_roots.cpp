#include "view/wall_roots.h"

#include <algorithm>
#include <cmath>

#include "view/matter.h"
#include "view/solids.h"

namespace beyond {

namespace {

// Where a strand is: along the wall and down it, and how far in front of it, in pixels of the picture.
struct Bend {
    double along, down, out;
};
constexpr int kBends = 5, kSteps = 2;  // so many pieces from one bend to the next, to make them round
struct Strand {
    double wide;   // half of it
    double stump;  // how far down it is left once it is cut. 0 for one that grows out of another
    int bends;
    Bend at[kBends];
};

// They come from behind the edge of the wall's top. Those further in front come later.
constexpr Strand kHanging[] = {
    {0.8, 5, 4, {{9.6, -1, 0.6}, {10.6, 8, 0.8}, {8.6, 16.5, 0.6}, {9.8, 25, 0.2}}},
    {0.9, 8, 4, {{17.4, -1, 0.7}, {15.6, 6.5, 0.9}, {17.8, 14.5, 0.8}, {16.6, 22, 0.2}}},
    {0.8, 4, 4, {{25.4, -1, 0.6}, {26.4, 5.5, 0.8}, {24.6, 12, 0.7}, {25.2, 19, 0.2}}},
    {1.3, 7, 5, {{13.2, -1, 1.0}, {12.4, 5, 1.3}, {14.4, 13, 1.3}, {12.9, 21, 1.1}, {14.0, 28.5, 0.4}}},
    {1.5, 6, 5, {{29.5, -1, 1.2}, {28.1, 7.5, 1.4}, {30.0, 15, 1.4}, {28.6, 22.5, 1.2}, {29.6, 29.5, 0.4}}},
    {2.0, 9, 5, {{4.4, -1, 1.5}, {5.6, 7, 1.8}, {3.5, 15.5, 1.7}, {4.6, 24, 1.4}, {2.8, 31.5, 0.4}}},
    {2.1, 8, 5, {{21.2, -1, 1.5}, {22.6, 7.5, 1.9}, {20.2, 16.5, 1.8}, {21.6, 24, 1.5}, {19.9, 31.5, 0.5}}},
    {1.0, 0, 4, {{28.8, 7, 1.9}, {25.4, 13.5, 2.2}, {25.9, 21, 1.7}, {24.0, 28, 0.4}}},
    {1.2, 0, 5, {{22.4, 5, 2.4}, {17.6, 11, 3.0}, {11.6, 16, 3.0}, {8.4, 22.5, 1.9}, {9.4, 30, 0.4}}},
    {1.4, 0, 5, {{5.0, 6, 2.3}, {9.0, 12.5, 3.2}, {15.0, 17.5, 3.6}, {17.6, 24, 2.4}, {16.4, 31.5, 0.5}}},
};
// What lies at the foot of the wall once they are cut
constexpr Strand kFallen[] = {
    {1.2, 0, 5, {{1, 25.8, 1.0}, {5, 23.9, 1.5}, {9.5, 26.0, 1.7}, {14, 25.0, 1.5}, {18.5, 26.4, 0.8}}},
    {1.0, 0, 5, {{15, 23.6, 0.9}, {19, 25.4, 1.6}, {23.5, 23.8, 1.6}, {27, 26.0, 1.4}, {31, 25.0, 0.7}}},
    {1.4, 0, 5, {{0.6, 29.6, 1.3}, {6, 28.2, 2.2}, {11.5, 29.7, 2.4}, {16.5, 28.4, 2.1}, {21, 29.0, 1.0}}},
    {1.6, 0, 5, {{16.5, 30.0, 1.4}, {20.5, 28.6, 2.4}, {25, 30.0, 2.5}, {28.5, 28.6, 2.1}, {31.4, 29.8, 1.0}}},
    {1.0, 0, 4, {{2.2, 22.6, 0.8}, {3.6, 25.6, 2.0}, {2.8, 28.4, 2.8}, {5.8, 31, 1.4}}},
    {1.0, 0, 4, {{24.8, 23.0, 0.8}, {22.8, 26.4, 2.2}, {24.2, 29.2, 3.0}, {21.4, 31.2, 1.6}}},
};

// A place on the curve through its bends, `at` of them after the first one
Bend place_of(const Strand& strand, double at) {
    const int here = std::min(static_cast<int>(at), strand.bends - 2);
    const double part = at - here;
    const auto between = [&](double Bend::* what) {
        const auto of = [&](int i) { return strand.at[std::clamp(i, 0, strand.bends - 1)].*what; };
        const double before = of(here - 1), from = of(here), to = of(here + 1), after = of(here + 2);
        return from + part * (to - before + part * (2 * before - 5 * from + 4 * to - after + part * (3 * (from - to) + after - before))) / 2;
    };
    return {between(&Bend::along), between(&Bend::down), between(&Bend::out)};
}

// Places of the picture with the colours of a strand from one of its sides to the other, and of the dark between them
struct Seen {
    double along, down;
};
constexpr Seen kColours[] = {{4.5, 19.5}, {3.5, 3.5}, {4.5, 3.5}, {4.5, 7.5}}, kDark{0.5, 3.5};
constexpr double kAcross[] = {-1, -0.42, 0.42, 1}, kRound[] = {0, 1, 1, 0};  // where these colours lie, and how round it is there
constexpr int kStrips = 3;
constexpr double kKnots[] = {1, 0.94, 0.84, 0.92, 0.98, 0.86, 0.80, 0.9};     // darker and lighter along it

class RootFaces {
public:
    RootFaces(const WallFrame& frame, const RootLook& look, std::vector<Corner>& to) : frame_(frame), look_(look), to_(to) {}

    // One of them on this wall, down to about a row
    void begin(const Strand& strand, double till);
    void add_dark() const;  // what lies in its shade
    void add() const;

private:
    struct Place {
        Bend at;
        double across, down;  // the way to its side
        double wide;
    };
    void find_ways();
    void put(const Bend& at, const WallFrame::Place& way, double light, int matter, const Seen& seen) const {
        const WallFrame::Place there = frame_.at(at.along, at.down, at.out + look_.out);
        const WallFrame::Shown shown = frame_.shown(seen.along, seen.down);
        to_.push_back({static_cast<float>(there.x), static_cast<float>(there.y), static_cast<float>(there.z),
                       body_colour(way.x, way.y, 255 * light, matter), static_cast<float>(shown.u), static_cast<float>(shown.v)});
    }

    const WallFrame& frame_;
    const RootLook& look_;
    std::vector<Corner>& to_;
    Place places_[(kBends - 1) * kSteps + 1] = {};
    int count_ = 0;
};

void RootFaces::begin(const Strand& strand, double till) {
    count_ = 0;
    const int all = (strand.bends - 1) * kSteps + 1;
    for (int i = 0; i < all; i++) {
        Bend at = place_of(strand, static_cast<double>(i) / kSteps);
        if (look_.turned) at.along = frame_.wide() - at.along;
        const bool there = frame_.is_wall(at.along - strand.wide, at.down) && frame_.is_wall(at.along + strand.wide, at.down);
        if (!there && strand.stump <= 0) {
            count_ = 0;
            return;
        }
        if (there) places_[count_++] = {at, 0, 1, strand.wide};
        else if (count_ > 0) break;
        if (at.down > till) break;
    }
    // In a corner a piece alone would look lost.
    constexpr int kFew = 3;
    if (count_ < kFew) count_ = 0;
    else find_ways();
}

void RootFaces::find_ways() {
    for (int i = 0; i < count_; i++) {
        const Bend &before = places_[std::max(i - 1, 0)].at, &after = places_[std::min(i + 1, count_ - 1)].at;
        const double along = after.along - before.along, down = after.down - before.down, size = std::max(std::hypot(along, down), 0.001);
        places_[i].across = down / size;
        places_[i].down = -along / size;
    }
    places_[count_ - 1].wide *= 0.4;
}

void RootFaces::add_dark() const {
    constexpr double kMore = 0.9, kAside = 0.4, kOut = 0.25;
    const WallFrame::Place way = frame_.way(0, 0, 1);
    for (int i = count_ - 2; i >= 0; i--) {
        for (int corner = 0; corner < 4; corner++) {
            const Place& place = places_[i + corner / 2];
            const double side = (corner % 2 ? 1 : -1) * (place.wide + kMore) + kAside;
            put({place.at.along + place.across * side, place.at.down + place.down * side, kOut}, way, 0.8, Matter::kEarth, kDark);
        }
    }
}

void RootFaces::add() const {
    // What looks down first
    const bool backwards = count_ > 0 && frame_.way(places_[0].across, places_[0].down, 0).y < -0.1;
    for (int i = count_ - 2; i >= 0; i--) {
        for (int n = 0; n < kStrips; n++) {
            const int strip = backwards ? kStrips - 1 - n : n;
            for (int corner = 0; corner < 4; corner++) {
                const Place& place = places_[i + corner / 2];
                const int at = strip + corner % 2;
                const double side = kAcross[at], up = kRound[at], light = kKnots[(i + corner / 2) % 8];
                const Bend there{place.at.along + place.across * side * place.wide, place.at.down + place.down * side * place.wide,
                                 place.at.out + up * place.wide * 0.9 - (1 - up) * 0.6};
                put(there, frame_.way(place.across * side * 1.2, place.down * side * 1.2, 0.35 + up * 0.65), light * (0.72 + 0.28 * up), Matter::kRoots, kColours[at]);
            }
        }
    }
}

}  // namespace

void add_roots(const WallFrame& frame, const RootLook& look, std::vector<Corner>& to) {
    RootFaces faces(frame, look, to);
    for (const bool dark : {true, false}) {
        const auto add = [&](const Strand& strand, double till) {
            faces.begin(strand, till);
            if (dark) faces.add_dark();
            else faces.add();
        };
        for (const Strand& strand : kHanging) {
            if (!look.cut) add(strand, frame.tall());
            else if (strand.stump > 0) add(strand, strand.stump);
        }
        if (!look.cut) continue;
        for (const Strand& strand : kFallen) add(strand, frame.tall());
    }
}

}  // namespace beyond
