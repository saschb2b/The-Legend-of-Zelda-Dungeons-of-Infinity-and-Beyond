// What the model of the title's room has beyond that room (valley.h): the castle's wall that climbs up both slopes, the path that comes from
// the south, and close beside it grass and old trees whose crowns the camera passes on its way to the hero. All other trees are painted
// (grove.h). It becomes a part of the model, so the scene lights and draws it like the rest.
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
    explicit Surroundings(const PlantSight& sight) : sight_(sight) {}

    // Under the ground of the room
    static void add_land(Relief& relief);
    // After its own scenery: a portion of what stands there. False if nothing was left to do.
    bool step(PropBuilder& builder, Props& props);
    // And after its own meadow
    void add_meadow(Planter& planter, bool is_fine) const;

private:
    void add_tree(PropBuilder& builder, const GroveTree& tree, bool later);
    const std::vector<Corner>& leaves(LobeKind kind, int variant, bool later);

    const PlantSight sight_;
    int step_ = 0;
    std::unique_ptr<WoodsBuilder> woods_;                // while the trees grow
    std::vector<GroveTree> trees_;                       // all of them
    std::vector<const GroveTree*> models_;               // and those that have every leaf
    std::vector<Corner> leaves_[2][3][kLobeVariants], stem_;  // of which they are made. The second ones are for the game's camera
};

}  // namespace beyond
