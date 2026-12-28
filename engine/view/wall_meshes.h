// The models of what changes on the walls of a room while one looks at it: leaves of doors, lights and curtains. Each is built once for
// every kind of wall and drawn wherever it hangs, with the shader of scenery.
#pragma once

#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/carving_faces.h"
#include "view/wall_frame.h"

namespace beyond {

class WallMeshes {
public:
    explicit WallMeshes(Graphics& graphics) : graphics_(graphics) {}

    void close();
    struct Mesh {
        int number = 0;              // in Graphics
        std::vector<uint32_t> ends;  // the faces up to every row, from the lowest one
        uint32_t faces() const { return ends.back(); }
    };
    const Mesh& carving(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot);
    // A plain part of the drawing on the wall, without a picture.
    const Mesh& opening(const WallFrame& frame, const Rectangle& part);

    // Anything else: `add(frame, corners)` gives its faces when it is drawn for the first time. `what` and `shape` tell it from others.
    template <typename Add>
    const Mesh& model(const void* what, int shape, const WallFrame& frame, Add&& add, int variant = 0) {
        const WallFrame own = from_corner(frame);
        CarvingSpot spot;
        spot.first = shape;
        spot.last = variant;
        if (const Mesh* const known = find(what, own, spot)) return *known;
        std::vector<Corner> corners;
        add(own, corners);
        const uint32_t faces = static_cast<uint32_t>(corners.size() / 4);
        return keep(what, own, spot, std::move(corners), {faces});
    }

    // Faces are made from their upper left corner to the right, and then below. In a mesh the corners go around them.
    static void go_around(std::vector<Corner>& corners);
    // Tells the present shader where a drawing hangs and where its picture is.
    void put_place(const WallFrame& frame, const Atlas& atlas) const;

private:
    struct Entry {
        const void* what;
        CarvingSpot spot;
        WallFrame frame;
        Mesh mesh;
    };
    // What every place on the same kind of wall has in common
    static WallFrame from_corner(const WallFrame& frame) { return frame.moved(-frame.left(), -frame.top()); }
    const Mesh* find(const void* what, const WallFrame& frame, const CarvingSpot& spot) const;
    const Mesh& keep(const void* what, const WallFrame& frame, const CarvingSpot& spot, std::vector<Corner> corners, std::vector<uint32_t> ends);

    Graphics& graphics_;
    std::deque<Entry> entries_;  // which stay where they are
};

}  // namespace beyond
