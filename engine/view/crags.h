// Rock that nobody has hewn, as the face of a wall. The game draws it in rows: large boulders above, whose tops are light, and smaller and
// darker ones the further one looks down. Here each of them is a cell of a net that has such rows. Its knots do not lie quite evenly, and
// now and then one is missing, so no boulder is like another one. The same place always has the same rock.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

namespace beyond {

class Crag {
public:
    // What the rock meets at one of its ends: something flat, another wall in a corner of the room, or one around a corner that stands out.
    enum Side : uint8_t { kFlat, kInner, kOuter };
    struct End {
        double at = 0, moves = 0;  // where it is at the foot of the wall, and how far that moves for every pixel up the wall's face
        Side side = kFlat;
        bool operator==(const End& other) const { return at == other.at && moves == other.moves && side == other.side; }
    };
    // A row of them in the drawing
    struct Row {
        double high = 8, wide = 8;      // of each
        double leans = 0.6;             // how steeply its upper side falls back,
        double stands = 2.4;            // and how far its peak stands out
        double dark = 0, light = 4;     // the tones of the drawing (wall_styles.h) for sides that look away from the light, and for those that look at it
        bool shifted = false;           // they lie over the joints of the row above
        double uneven = 1;              // how far they differ in size and place
        double gaps = 0.10;             // so many of them are missing
    };
    struct Pattern {
        const Row* rows;                // from the top down. A low wall has only the first ones
        int count;
    };
    struct Wall {
        End first, last;
        const Pattern* pattern = nullptr;
        double all = 0;            // the way up all of its face,
        double begins = 0;         // where this part of it begins, if there is something else below that,
        double tall = 0;           // and how far it goes on from there
        double top = 0;            // how deep its top is. 0: it ends below something
        double ragged = 1;         // how far the edge of that rises and falls
        double sideways = 1;       // so much of what stands out goes over the floor. Less on a slope, which one sees from above
        bool lies = false;         // it is no wall but level ground, on which they lie side by side (crests.h)
        bool closed = false;       // the loose stones over the lip of a cliff can also be seen from below
        int seed = 0;
        bool operator==(const Wall& other) const {
            return first == other.first && last == other.last && pattern == other.pattern && all == other.all && begins == other.begins && tall == other.tall && top == other.top &&
                   ragged == other.ragged && sideways == other.sideways && lies == other.lies && closed == other.closed && seed == other.seed;
        }
    };
    // A place on it: along the wall and up its face, before that, and higher. How much light gets there, and how far away the next joint is.
    struct Point { double along = 0, up = 0, out = 0, raised = 0, open = 1, joint = 0; };
    struct Face {
        int first = 0, count = 0;  // of the lump's points. It is flat, and they go against the clock
        bool is_edge = false;      // along the top of the wall
        bool is_top = false;       // or behind that
    };
    struct Lump {
        int number = 0;
        const Row* row = nullptr;
        double along = 0, up = 0;      // its middle
        double least = 0, most = 0;    // from where to where it goes along the wall
        std::vector<Point> points;
        std::vector<Face> faces;
    };

    static constexpr double kReach = 20;  // none reaches further from its middle

    // Those between two places. The ones at the foot come first, because others may stand out over them.
    static std::vector<Lump> build(const Wall& wall, double from, double to);
};

}  // namespace beyond
