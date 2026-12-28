// Bodies that are not yet as they should be, by the rules of catalogue/judge.h. These lists only get shorter, and nothing new comes onto them. Whoever has
// repaired some calls `tools/beyond.py bodies --mended`, which takes them off. After a merge in which two have done that take either file and call it again.
#pragma once

#include "catalogue/judge.h"

namespace beyond {

constexpr const char* kKnown[kRules] = {
    // The game shows its inner side.
    "arcade/neon "
    "winter/present winter/snowman-globe winter/tree-globe",
    // One sees into it from another side.
    "arcade/claw-machine arcade/neon arcade/pinball arcade/pool-table arcade/prizes arcade/racer arcade/racer-seat arcade/round-table "
    "arcade/small-table arcade/stool "
    "basement/door basement/door-leaf basement/lattice basement/low-wall basement/pilaster basement/stone-knight "
    "castle/door castle/door-leaf castle/low-wall castle/pilaster castle/stone-knight "
    "catacombs/door catacombs/door-leaf catacombs/pilaster catacombs/shroud "
    "everywhere/medusa everywhere/rod everywhere/wall-light "
    "forest/castle-wall "
    "fortress/door fortress/door-leaf fortress/wings "
    "lanmola/door-leaf lanmola/low-wall lanmola/pilaster "
    "last-floor/eyed-head "
    "mines/cart mines/crystals mines/door-leaf mines/gem-baskets mines/log-bridge mines/loose-gems mines/low-wall mines/rails "
    "moldorm/door moldorm/door-leaf moldorm/low-wall "
    "prison/bench prison/door prison/door-leaf prison/low-wall prison/pilaster prison/stone-knight prison/used-sword "
    "ruins/door ruins/door-leaf ruins/low-wall "
    "sewers/broken-pipes sewers/door sewers/door-leaf sewers/low-wall sewers/root-curtain sewers/whole-pipes "
    "temple/door temple/door-leaf "
    "village/beer village/blue-mask village/bull-skull village/cave-door village/cave-door-leaf village/crate village/fence-rail village/guardian "
    "village/house-door village/palisade village/portrait village/red-mask village/shop-sign village/tins village/weathercock "
    "winter/paper-lantern winter/present",
    // It hovers over its ground.
    "arcade/neon "
    "sewers/root-curtain "
    "village/bush",
    // It reaches out over its drawing.
    "forest/tree "
    "village/bush village/cave-door village/fence-end village/golden-shop village/red-bush village/reed-hut village/yellow-bush",
    // Its pattern is drawn out to stripes.
    "everywhere/block everywhere/fire-bar everywhere/key-block everywhere/push-block everywhere/running-spiked-block everywhere/spiked-block "
    "village/sign",
    // It has more faces than one can see.
    "arcade/porch "
    "basement/stone-knight "
    "castle/potion castle/stone-knight "
    "catacombs/remains catacombs/shroud catacombs/sign-on-grave catacombs/skull-on-grave "
    "everywhere/rod everywhere/rod-charger-eye everywhere/skull "
    "last-floor/gate-post "
    "mines/cart "
    "prison/stone-knight prison/used-sword "
    "village/bones village/bull-skull village/cup village/leftovers village/red-mask "
    "winter/snowman-globe winter/tree-globe",
};

}  // namespace beyond
