// The forest around the title's two rooms, where no player ever gets: woods.h says what stands where, and valley.h how the ground rises. A
// few hundred trees with a thousand leaves each are too much for any graphics processor. So each of their shapes (grove_looks.h) is painted
// once, leaf by leaf, and a tree is a net of a few quads that shows this picture. The net is as deep as the tree and keeps its shape for a
// camera that passes.
//
// The pictures have no colours. They only say how much light from everywhere, from the moon and from lightning comes back to the eye, so one
// read is enough for a pixel at every moment.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/grove_looks.h"
#include "view/look.h"
#include "view/plants.h"
#include "view/props.h"
#include "view/quality.h"
#include "view/shader_set.h"
#include "view/valley.h"
#include "view/woods.h"

namespace beyond {

class Grove {
public:
    Grove(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // Those that it draws with.
    std::vector<int> shaders();
    // One pixel of the game is so many of the window, and most of the time one sees the trees from there. The best qualities have those beside the
    // way of the camera as models with all of their leaves (surroundings.h).
    void open(Quality quality, double unit, const PlantSight& sight);
    void close();
    // A portion of what takes long, for the trees around this room. False if nothing was left to do. A whole tree is much for a weak chip that shows
    // something else meanwhile, so `gently` paints one piece of it after the other there.
    bool prepare(const Props& room, bool gently = false);

    // Before a picture, with the colour of the air. The lens says how much of that lies before everything (lens.h), but not in the smallest
    // quality, so there it is added here.
    void begin(const Frame& frame, const Colour& air);
    void draw_ground(const Frame& frame);  // over the edges of the room's own
    bool has(double from, double to) const;  // whether one sees some of its trees whose feet lie between two rows
    void draw(const Frame& frame, double from, double to, float mark);  // them, and the row of the picture there
    // Of the room's own quads those that one sees, piece by piece, and how much of each piece is there: without the trees beside the picture.
    template <typename Draw>
    void each_seen(const Props::Range& range, Draw&& draw) const {
        uint32_t at = range.first;
        const uint32_t end = range.first + range.count;
        for (auto model = std::lower_bound(models_.begin(), models_.end(), at, [](const Model& one, uint32_t first) { return one.first < first; }); model != models_.end() && model->first < end; ++model) {
            if (model->there >= 1) continue;
            if (model->first > at) draw(Props::Range{at, model->first - at}, 1.0f);
            if (model->there > 0) draw(Props::Range{model->first, model->count}, model->there);
            at = model->first + model->count;
        }
        if (at < end) draw(Props::Range{at, end - at}, 1.0f);
    }
    // At the end of the way into the game its own trees take the place of those in the rooms. How much of all of them is there in this picture
    float near_trees() const { return near_; }
    // What it adds before a row of the ground in the smallest quality: its light, and how much of what lies behind it is not seen.
    struct Air {
        Colour light;
        float much = 0;
    };
    Air air(double row) const;

    const std::vector<Valley::Crown>& crowns() const { return crowns_; }

    static constexpr int kInRow = 7, kRows = (kGroveLooks + kInRow - 1) / kInRow;                   // pictures on their canvas,
    static constexpr double kCellWide = 112, kCellHigh = 128, kBelow = 18, kSmaller = 0.5;          // the size of each in pixels of the game, so much
                                                                                                    // of it below the foot, and those of groups are smaller
private:
    // A tree as a net, from its foot: every corner has its place, its place in the picture and how far up it is.
    struct Knot {
        float x = 0, y = 0, z = 0, u = 0, v = 0, up = 0;
    };
    void add_shaders();
    void add_models(const Props& room);
    void look_for_trees(const TiltedCamera& camera);
    void change_trees(double passed);
    void make_page();
    bool paint(int look, int from, int count);  // so many pieces of it: its trunk, its boughs, its crowns. Whether more of them are left
    std::vector<Knot> weave(int look) const;
    void add_tree(const GroveTree& tree);
    void add_ground_row(double y);
    void add_veil();
    size_t find(double row) const;  // the first tree that stands so far south
    void use(const Frame& frame, int shader);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    Quality quality_ = Quality::kSmallest;
    PlantSight sight_;
    int page_width_ = 0, page_height_ = 0;
    int stage_ = 0, step_ = 0, piece_ = 0;  // how much of it is made
    int page_ = 0, trees_mesh_ = 0, ground_mesh_ = 0;
    uint32_t ground_ = 0, rims_ = 0, veils_ = 0;  // quads of the ground, of its rims, through which one sees that of the room, and of the air before it
    Colour air_;                            // that of this picture,
    double clear_ = 0, low_ = 0;            // up to which row there is none, and how much of it there is
    float near_ = 0;
    // Only while the pictures are painted: the leaves and the stem, the same as meshes, and what the last one looks like
    std::vector<Corner> leaves_[kLobeKinds][kLobeVariants], stem_;
    int leaf_meshes_[kLobeKinds][kLobeVariants] = {}, stem_mesh_ = 0;
    Silhouette outline_;
    int page_shader_ = -1, tree_shader_ = -1, ground_shader_ = -1;
    std::unique_ptr<WoodsBuilder> woods_;   // while they grow
    std::vector<GroveTree> trees_;          // with those of the rooms
    std::vector<uint32_t> firsts_;          // the first quad of each of them, and at last the end. Models have none
    std::vector<uint8_t> is_seen_;          // and whether one sees it,
    std::array<double, 9> seen_by_{};       // by a camera like this
    struct Model {
        uint32_t first = 0, count = 0;      // quads of the room
        size_t tree = 0;                    // or behind the last one, if it is a copy beyond the edge of the room
        bool later = false, is_pair = false;  // One of the game takes the place of one of the title,
        float moment = 0, there = 1;        // at a moment of its own. How much of it this picture shows
    };
    std::vector<Model> models_;             // in order
    std::vector<Knot> nets_[kGroveLooks];
    std::vector<Corner> corners_, rim_corners_, last_row_[2];  // of what is being made, and the lower edge of the ground in the west and in the east
    std::vector<Valley::Crown> crowns_;
    void add_crowns(const GroveTree& tree);
};

}  // namespace beyond
