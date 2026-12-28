// A model in pieces, so that a picture can leave out those that it does not show. Of a large room that is most of it, and on a weak chip each corner costs as much as
// several pixels.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"

namespace beyond {

class ModelPieces {
public:
    static constexpr int kFaces = 32;  // of one, which were built one after the other
    // Around all places where something of it may be seen
    struct Box {
        float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
        void take(float x, float y, float z, float around = 0);
    };

    // Finds them for so many quads that stay where they are, or for scenery, of which some leans back, sways and turns (kBodyCorner).
    void measure(const std::vector<Corner>& corners, size_t quads);
    void measure_scenery(const std::vector<Corner>& corners);
    const std::vector<Box>& boxes() const { return boxes_; }

    // Calls `draw(first, last)` for all quads from one to another that a camera may show. Others come with them where not more than `worth` of them lie between two
    // that it shows, because each call takes its time, too.
    template <typename Draw>
    void each_shown(const TiltedCamera& camera, int from, int to, int worth, Draw&& draw) const {
        int first = to, last = to;  // what is drawn next
        for (int at = from; at < to;) {
            const int next = std::min((at / kFaces + 1) * kFaces, to);
            if (is_shown(camera, boxes_[static_cast<size_t>(at / kFaces)])) {
                if (first < last && at - last >= worth) draw(first, last), first = to;
                first = std::min(first, at), last = next;
            }
            at = next;
        }
        if (first < last) draw(first, last);
    }

private:
    static bool is_shown(const TiltedCamera& camera, const Box& box);

    std::vector<Box> boxes_;  // of the first ones, those after them and so on
};

}  // namespace beyond
