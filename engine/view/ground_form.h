// The broad form of what one walks on, on one floor of a room: how high the wind has blown sand, which tiles lie under a carpet, and where
// spikes stand. All that is finer is painted (ground_painter.h).
//
// The relief lies this much over its floor (relief_builder.h), and whoever walks there stands on it. Plain data.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/ground.h"
#include "view/ground_use.h"

namespace beyond {

struct GroundForm {
    static constexpr float kCloth = 1.4f;  // how thick a carpet is, in pixels
    // Two blades stand on a tile with spikes, where the game draws them: the feet lie so far from its left and from its upper edge, the one further
    // back first. The pixel right above a foot has the colour of the steel (ground_looks.cpp), and the blade hides it.
    struct Blade {
        float across, down;
        int row() const { return static_cast<int>(down) - 1; }
    };
    static constexpr Blade kBlades[] = {{5.5f, 4.9f}, {1.5f, 6.6f}};
    static constexpr float kBladeHigh = 10.8f, kBladeQuad = 12.2f, kBladeHalf = 2.3f;  // what shows it is a little larger (blade_shaders.h)

    // The ground of a forest (woodland.h), a few numbers for each tile
    struct Land {
        static constexpr int kStep = 4;    // pixels from one point to the next
        static constexpr float kFar = 1000;
        struct Point {
            float high = 0;                // over the floor,
            float open = 1;                // and how much of the light from above gets there
            float lawn = kFar;             // How far it is from the edge of the way that people have trodden. Below 0 it is on it.
            bool is_plain() const { return high == 0 && open == 1; }
        };
        // A tile at that edge shows something else than there is: the edge of a tile. So the mud is painted below all of it (Woodland::lay_way), and so many
        // tiles beside it there is a picture of nothing but grass. Those around them also show that one: whatever reads a picture at the end of a tile
        // gets some of the next one, and grass would end there in a thin line of mud.
        struct Edge {
            static constexpr int kMost = 8;
            int8_t lawn_x = 0, lawn_y = 0;
            bool has_mud = false;
            bool is_here() const { return lawn_x != 0 || lawn_y != 0; }
            int number() const { return (lawn_y + kMost) * (2 * kMost + 1) + lawn_x + kMost; }  // for the shader (Relief::kTrodden)
            static Edge with_lawn(int number) {  // the other way around
                Edge edge;
                edge.lawn_x = static_cast<int8_t>(number % (2 * kMost + 1) - kMost);
                edge.lawn_y = static_cast<int8_t>(number / (2 * kMost + 1) - kMost);
                return edge;
            }
            bool operator==(const Edge& other) const { return lawn_x == other.lawn_x && lawn_y == other.lawn_y && has_mud == other.has_mud; }
        };
        int columns = 0, rows = 0;         // points
        std::vector<Point> points;         // Empty: it is as level as any floor
        std::vector<Edge> edges;           // of every tile
        bool empty() const { return points.empty(); }
        Edge edge(int column, int row) const;           // of a tile. None beside the room
        const Point& point(int column, int row) const;  // the nearest one there is
        Point at(double x, double y) const;             // what lies between them, in pixels from the room's corner
    } land;

    // What lies on it for an eye close to the ground (ground_bodies.h): a number every so many pixels
    struct Near {
        static constexpr int kParts = 64;  // of a pixel of height
        int step = 1, columns = 0, rows = 0;
        std::vector<uint8_t> high;
        std::vector<Rectangle> timbers;    // of a kerb (kerb_boards.h). They lie on that,
        float at(double x, double y) const;
        float beside_timbers(double x, double y) const;  // and this is how high it is without them
        // And what has come up there: where in the room, and how large it is, from 0 to 1
        struct Sprout {
            enum Kind : uint8_t { kTuft, kDry, kSmall };
            float x, y, size;
            Kind kind;
        };
        std::vector<Sprout> sprouts;
    };
    std::shared_ptr<const Near> near;      // None for all other eyes
    // A little stone that lies loose on a path: its middle in the room, and half its width
    struct Pebble {
        static constexpr float kLeast = 1.1f;  // Smaller ones have no body.
        float x, y, wide;
    };

    int columns = 0, rows = 0;             // tiles
    std::vector<float> heights;            // of sand at every corner of a tile, `columns` + 1 in a row. Empty: there is none
    std::vector<uint8_t> cloth;            // which tiles lie under a carpet. Empty: there is none
    std::vector<uint8_t> spikes;           // and which have spikes

    bool empty() const { return heights.empty() && cloth.empty() && spikes.empty() && land.empty() && !near; }
    bool is_cloth(int column, int row) const {
        return !cloth.empty() && column >= 0 && row >= 0 && column < columns && row < rows && cloth[static_cast<size_t>(row * columns + column)];
    }
    bool has_spikes(int column, int row) const {
        return !spikes.empty() && column >= 0 && row >= 0 && column < columns && row < rows && spikes[static_cast<size_t>(row * columns + column)];
    }
    float height(int column, int row) const {  // at a corner
        return heights.empty() || column < 0 || row < 0 || column > columns || row > rows ? 0 : heights[static_cast<size_t>(row * (columns + 1) + column)];
    }
    // At a place in pixels from the room's corner. The edge of a carpet is soft for feet.
    float height_at(double x, double y) const;
    float round_at(float x, float y) const;  // of sand alone, which has no edges then, and is as high at the corners of tiles
};

GroundForm find_form(const GroundPlan& ground, const GroundUse& use);

}  // namespace beyond
