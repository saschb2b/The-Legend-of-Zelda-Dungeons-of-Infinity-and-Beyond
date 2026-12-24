// Waterfalls: a stream on top of a wall runs over its edge and down its face, and the water at its foot boils.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/things.h"
#include "view/water.h"

namespace beyond {

class Falls {
public:
    Falls(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, const Water& water)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), water_(water) {}

    void close();
    // Before a picture with these in it.
    void update(const std::vector<Fall>& falls);
    // What of them belongs to the wall around the lower floor, to that above the upper one, and on top of it. It is drawn after these.
    enum Part { kAtLower, kAtUpper, kOverEdge, kParts };
    void draw(const Frame& frame, Part part) const;

private:
    struct Model {
        Fall fall;
        int mesh = 0;
        uint32_t first[kParts + 1] = {};  // quads of every part, and at last the end
        float length = 0;                 // of the way that the water falls
    };
    // Where a row of the ribbon of water is, how far it is behind the edge, and where the piece below it faces.
    struct Row {
        double y, z, along = 0, south = 0, up = 1;
    };
    std::vector<Row> find_rows(const Fall& fall, bool tall, bool from_meadow) const;
    Model build(const Fall& fall) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    const Water& water_;
    std::vector<Model> models_;
    uint32_t version_ = 0;  // of the rooms that they were built for
};

}  // namespace beyond
