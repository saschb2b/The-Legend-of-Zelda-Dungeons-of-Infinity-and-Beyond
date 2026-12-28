// The town over the rooms of the mines (storey_mines.h) before any of it is built: its streets one above the other, and what stands along each of them. Every room
// has a town of its own that is always the same, so that one knows a dark room again: by where the lantern of the first street hangs and by what it shows there.
//
// Along a wall x goes to the right, as one sees that wall from the room, y out of it and z up from its crown (storey_mason.h).
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/upper_storey.h"
#include "view/wall_frame.h"

namespace beyond {

struct MinesPlan {
    static constexpr double kFront = 26.4, kBrow = 13.6;  // So high is a house, and the rock over it that hangs out over the street and carries the next one.
    static constexpr double kNext = kFront + kBrow;
    static constexpr double kBack = 6;           // so much further back each street lies
    static constexpr int kBuilt = 3, kMost = 5;  // So many are built, and of those above one sees only what a pane lights.
    static constexpr double kPier = 9;           // so much of a street lies behind the rock in a corner
    static constexpr double kPost = 2.6;         // how broad the timbers of a front are, and the props under the rock:
    static constexpr double kProp = 3.4;
    static constexpr double kBank = 4;           // so much broader than its water is the place of a spring, at each side
    static constexpr double kEyes = 30;          // Two panes that shine closer to each other than that would look like eyes.

    struct Bay {
        enum What : uint8_t { kWindow, kDoor } what = kWindow;
        double left = 0, right = 0;  // from one timber to the next
        bool is_lit = false;
        double middle() const { return (left + right) / 2; }
    };
    struct Lot {
        enum What : uint8_t { kHouse, kRock, kSpring } what = kRock;  // A fall comes out of the last one.
        double left = 0, right = 0;
        int dice = 0;           // for whatever is its own
        std::vector<Bay> bays;  // of a house
        bool has_lantern = false;  // beside its door, or on a prop before the rock:
        double lantern = 0;        // there
        enum Holds : uint8_t { kNothing, kCask, kLogs } holds = kNothing;  // what stands in a hollow of that rock and is seen by it, too:
        double thing = 0;          // there
        double wide() const { return right - left; }
        double middle() const { return (left + right) / 2; }
    };
    struct Street {
        int number = 0;  // from below
        std::vector<Lot> lots;
        std::vector<double> props;  // before the rock between them
    };

    bool is_north = true;
    double left = 1, right = 1;  // how the wall ends there, as Run::begins says it
    double begins = 0, stops = 0;  // where the wall itself begins at the left and stops at the right
    std::vector<double> pillars;   // of the wall below. Over them props carry the rock, wherever none of the houses is there.
    struct Stretch {
        double left, right;
    };
    std::vector<Stretch> springs;  // Here falls come out of the rock and over the edge of the first street. Of that nothing is there.
    std::vector<double> ways;      // The middle of each way that leads through the wall below. No house stands there, for its door would look like one more.
    std::vector<Street> streets;

    // A cart can roll through behind the rock of both corners.
    bool has_rails() const { return is_north && left > 0 && right > 0 && springs.empty(); }
    std::vector<Stretch> without_springs(int street, double from, double to) const;

    // Out of the wall: the fronts along a street, and its edge
    static double front_of(bool north, int street) { return (north ? -14.0 : -5.5) - kBack * street; }
    static double edge_of(bool north, int street) { return street ? front_of(north, street) + kBack + 2.6 : 2.5; }
};

MinesPlan plan_mines(const StoreySite& site, const UpperStorey::Run& run);

}  // namespace beyond
