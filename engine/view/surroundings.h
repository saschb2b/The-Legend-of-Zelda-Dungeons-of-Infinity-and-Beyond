// What the model of the title's room has beyond that room (valley.h): the castle's wall that climbs up both slopes, the path that comes from
// the south, and close beside it grass and old trees whose crowns the camera passes on its way to the hero. All other trees are painted
// (grove.h). It becomes a part of the model, so the scene lights and draws it like the rest.
//
// The game has two rooms there. In a window that shows more than its picture each of them has its own part of the same land.
#pragma once

#include <memory>
#include <vector>

#include "view/grove_looks.h"
#include "view/planter.h"
#include "view/plants.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/woods.h"

namespace beyond {

class Surroundings {
public:
    enum Room { kBoth, kSouth, kNorth };  // of the game, and the first one is that of the title
    // The window shows so much of the floor beside the game's picture.
    explicit Surroundings(const PlantSight& sight, Room room = kBoth, const TiltedCamera::Sides& seen = {}) : sight_(sight), room_(room), seen_(seen) {}

    // Under the ground of the room
    void add_land(Relief& relief) const;
    // After its own scenery: a portion of what stands there. False if nothing was left to do.
    bool step(PropBuilder& builder, Props& props);
    // And after its own meadow, which reaches so much further south then. `land` is the ground of the room.
    void add_meadow(Planter& planter, const GroundForm::Land& land, bool is_fine) const;
    double further() const;
    bool is_south() const { return room_ == kSouth; }

    // For whoever lays something on the floor of the two rooms, like fog. Around them the land goes on to the edges of the window (TiltedCamera::west and its
    // like). This says which place in the rooms has a ground like that of (x, y), how high the land is there and how much of what lies on it can be seen, from
    // 1 to 0: further to both sides there are only crowns of painted trees.
    struct Home {
        float x = 0, y = 0, z = 0, part = 1;
        bool is_here = true;  // it is that place itself
    };
    static Home home_of(float x, float y);

    // The game makes one room after the other. So the forest is the same around both, whoever asks first, this reads where the trees of both stand.
    static std::vector<Props::Trunk> trunks_of_rooms();

private:
    class PathEnds;

    bool is_seen(const GroveTree& tree) const;
    void grow_at(Planter& planter, const PathEnds& path, double x, double y, int number, int series) const;
    void add_tree(PropBuilder& builder, const GroveTree& tree, bool later);
    const std::vector<Corner>& leaves(LobeKind kind, int variant, bool later);

    const PlantSight sight_;
    const Room room_;
    const TiltedCamera::Sides seen_;
    int step_ = 0;
    std::unique_ptr<WoodsBuilder> woods_;                // while the trees grow
    std::vector<GroveTree> trees_;                       // all of them
    std::vector<const GroveTree*> models_;               // and those that have every leaf
    std::vector<Corner> leaves_[2][kLobeKinds][kLobeVariants], stem_[3];  // of which they are made (StemKind). The second leaves are for the game's camera
};

}  // namespace beyond
