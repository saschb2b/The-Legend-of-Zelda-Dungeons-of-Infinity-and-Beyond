// How high the snow lies on a floor outdoors, for an eye close to it (all_around.h). ground_snow.h paints it, and the same numbers say here where it is a body: it fills
// the joints between stones, lies over those that are low, is thick where nobody walks and thin where people do, and ends before a door that is used.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "view/ground.h"
#include "view/ground_use.h"

namespace beyond {

struct GroundStyle;

class SnowCover {
public:
    // Both have to stay until it is done. There is a number every `cell` pixels, `columns` in a row.
    SnowCover(const GroundPlan& ground, const GroundUse& use, int cell, int columns, int rows);
    bool step();                 // one of some short ones. False if nothing was left to do
    std::vector<float> take() { return std::move(high_); }  // in pixels over the floor. Where that is lower than what lies there is no snow.
    // As high as earth is what has no body of its own there, a kerb for example. From this height on nothing of it is to be seen.
    static constexpr float kFlat = 0.5f, kHides = kFlat + 0.25f;
    // How high what one walks on lies there: the tops of stones, or earth as it is in the middle between its lumps. The snow is so much higher as level_at() says.
    static float walked_at(const GroundStyle& style);

private:
    enum Stage { kBlotch, kWarp, kPaved, kLevel, kSoften, kDone };
    void lay(int row);
    void soften(bool down);

    const GroundPlan& ground_;
    const GroundUse& use_;
    const int cell_, columns_, rows_;
    int stage_ = kBlotch, done_ = 0;
    std::vector<float> blotch_, warp_;     // a number for every few pixels (GroundUse::kStep)
    std::unique_ptr<EdgeField> field_;
    std::vector<float> paved_;             // from every knot: how many pixels inside of the paving it lies. Empty if there is none
    std::vector<float> high_;
};

}  // namespace beyond
