// How a floor has been used: how far the walls are, and where one walks from door to door. One number for every few pixels, and what lies
// softly between them.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#if defined(__3DS__)
#include <memory>
#endif
#include <utility>
#include <vector>

#include "view/ground.h"

namespace beyond {

class GroundUse {
public:
    static constexpr int kStep = 4;                // pixels between two numbers

    explicit GroundUse(const GroundPlan& ground);
    // Or little by little: this only finds the walls and the doors, and each step the ways from one of these. False if nothing was left to do.
    struct InSteps {};
    GroundUse(const GroundPlan& ground, InSteps);
    bool step(const GroundPlan& ground);
    int across() const { return across_; }         // numbers in a row
    int down() const { return down_; }
    size_t node(float x, float y) const {          // the nearest number to a place in pixels
        return static_cast<size_t>(std::clamp(static_cast<int>(y / kStep + 0.5f), 0, down_ - 1) * across_ + std::clamp(static_cast<int>(x / kStep + 0.5f), 0, across_ - 1));
    }
    // What lies softly between four numbers of such a field
    float between(const std::vector<float>& field, float x, float y) const {
        const float right = std::clamp(x / kStep, 0.0f, static_cast<float>(across_ - 1) - 0.001f), down = std::clamp(y / kStep, 0.0f, static_cast<float>(down_ - 1) - 0.001f);
        const int column = static_cast<int>(right), row = static_cast<int>(down);
        const auto at = [&](int i) { return field[static_cast<size_t>((row + i / 2) * across_ + column + i % 2)]; };
        const float part = right - static_cast<float>(column), above = at(0) + (at(1) - at(0)) * part, below = at(2) + (at(3) - at(2)) * part;
        return above + (below - above) * (down - static_cast<float>(row));
    }
    const std::vector<float>& near() const { return near_; }      // pixels to the next wall, up to kFar
    const std::vector<float>& walked() const { return walked_; }  // from 0 to 1
    static constexpr float kFar = 96;
    // How much of everything around it is wall, from 0 to 1: a half beside a straight one, and more in a corner
    const std::vector<float>& shut() const { return shut_; }

private:
    void measure_walls(const GroundPlan& ground);
    void find_doors(const GroundPlan& ground);
    void walk_from(size_t door, const GroundPlan& ground);
    void tread(const GroundPlan& ground);

    int across_, down_;
    std::vector<float> near_, walked_, shut_;
    std::vector<int> doors_;                                      // the tile in the middle of each, and then those before chests
    std::vector<float> treads_;                                   // and how much feet have worn the floor on the way to it (GroundPlan::Goal)
    size_t only_doors_ = 0;                                       // so many are doors
    std::vector<float> marks_;                                    // how often one walks over each tile
    size_t next_ = 0;                                             // the next one of the doors
};

#if defined(__3DS__)
// Stores a width x height float field in 32-row strips (~64 KiB each at width=512) so large
// distance fields pack into fragmented heap holes without >1 MiB contiguous allocations.
class RowField {
public:
    static constexpr int kStrip = 32;

    RowField() = default;
    RowField(int width, int height, float value) : width_(width), height_(height) {
        if (width <= 0 || height <= 0) return;
        strips_.reserve(static_cast<size_t>((height + kStrip - 1) / kStrip));
        for (int y = 0; y < height; y += kStrip) {
            const int rows = std::min(kStrip, height - y);
            const size_t count = static_cast<size_t>(rows) * static_cast<size_t>(width);
            auto block = std::make_unique<float[]>(count);
            std::fill_n(block.get(), count, value);
            strips_.push_back(std::move(block));
        }
    }

    bool empty() const { return strips_.empty(); }
    int width() const { return width_; }
    int height() const { return height_; }
    float* row(int y) { return strips_[static_cast<size_t>(y / kStrip)].get() + static_cast<size_t>(y % kStrip) * static_cast<size_t>(width_); }
    const float* row(int y) const { return strips_[static_cast<size_t>(y / kStrip)].get() + static_cast<size_t>(y % kStrip) * static_cast<size_t>(width_); }
    std::vector<float> flatten() const {
        std::vector<float> out(static_cast<size_t>(width_) * static_cast<size_t>(height_));
        for (int y = 0; y < height_; ++y) std::copy_n(row(y), width_, out.data() + static_cast<size_t>(y) * static_cast<size_t>(width_));
        return out;
    }

private:
    int width_ = 0, height_ = 0;
    std::vector<std::unique_ptr<float[]>> strips_;
};
#endif

// Pixels to the edge of what `inside` marks with 1, from pixel to pixel and up to `most`: above 0 inside of it and below 0 outside.
class EdgeField {
public:
    EdgeField(std::vector<uint8_t> inside, int width, int height, float most);
    bool step(int pixels);                                        // goes over about so many. False if nothing was left to do
#if defined(__3DS__)
    std::vector<float> take() { return in_.flatten(); }
    RowField take_rows() { return std::move(in_); }
#else
    std::vector<float> take() { return std::move(in_); }
#endif

private:
#if defined(__3DS__)
    enum Stage { kFindBox, kFill, kInDown, kInUp, kFillOut, kOutDown, kOutUp, kJoin, kDone };
#else
    enum Stage { kFindBox, kFill, kInDown, kInUp, kOutDown, kOutUp, kJoin, kDone };
#endif
    void do_row(int y);

    const std::vector<uint8_t> inside_;
    const int width_, height_;
    const float most_;
#if defined(__3DS__)
    RowField in_;
#else
    std::vector<float> in_;
    std::vector<float> out_;
#endif
    int left_, top_, right_ = -1, bottom_ = -1;                   // further away than `most` from all that is marked nothing changes
    int stage_ = kFindBox, done_ = 0;                             // rows of this stage
};

}  // namespace beyond
