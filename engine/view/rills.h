// Threads of water on wet ground: in the rain each runs from one puddle to the next, along the lowest way between them.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

struct RillPlace {
    double x = 0, y = 0;
};
using Rill = std::vector<RillPlace>;  // from its upper end to the lower one, in pixels

// `water` says for places kRillStep pixels apart how much of it has collected there (rings.h). It is below 0 where the ground is not bare.
constexpr int kRillStep = 2;
std::vector<Rill> find_rills(const std::vector<float>& water, int width, int height);

class Rills {
public:
    Rills(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    // Finds those of one room before it rains there, because that takes a while. False if there is nothing left to find.
    bool prepare();
    void close();
    void draw(const Frame& frame);  // those on the upper floor

private:
    struct Model {
        int serial = 0, mesh = 0;   // of the room, and 0 if it has none
        uint32_t quads = 0;
    };
    const Model* find(const RoomModel& room) const;
    const Model& model_of(const RoomModel& room);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<Model> models_;
};

}  // namespace beyond
