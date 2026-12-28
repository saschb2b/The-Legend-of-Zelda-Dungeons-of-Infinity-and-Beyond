// Cameras: which part of the room a view shows.
#pragma once

#include <memory>
#include <vector>

namespace beyond {

struct Camera {
    int id = 0;                                     // as scripts know it
    float x = 0, y = 0, width = 0, height = 0;      // the part of the room, in its pixels
    float angle = 0;                                // degrees, turns around the middle of that part
};

class Cameras {
public:
    Camera& make(float x, float y, float width, float height);
    void remove(int id);
    // nullptr if there is none. The pointer stays good until the camera is removed.
    Camera* find(int id);
    const Camera* find(int id) const { return const_cast<Cameras*>(this)->find(id); }

private:
    friend struct WholeState;
    std::vector<std::unique_ptr<Camera>> cameras_;  // by their number, with gaps
};

}  // namespace beyond
