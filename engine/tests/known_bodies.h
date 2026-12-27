// Bodies that are not yet as they should be, by the rules of catalogue/judge.h. These lists only get shorter, and nothing new comes onto them. Whoever has
// repaired some calls `tools/beyond.py bodies --mended`, which takes them off. After a merge in which two have done that take either file and call it again.
#pragma once

#include "catalogue/judge.h"

namespace beyond {

constexpr const char* kKnown[kRules] = {
    // The game shows its inner side.
    "arcade/neon "
    "everywhere/medusa "
    "sewers/root-curtain "
    "temple/pearl "
    "winter/present winter/snowman-globe winter/tree-globe",
    // One sees into it from another side.
    "arcade/ball-rain arcade/cabinet arcade/claw-machine arcade/dance-stage arcade/neon arcade/pinball arcade/poker-machine arcade/pool-table "
    "arcade/pop-machine arcade/porch arcade/prizes arcade/racer arcade/racer-seat arcade/round-table arcade/small-table arcade/stool "
    "arcade/television "
    "basement/altar basement/banner basement/barrels basement/beer basement/carved-table basement/door basement/door-leaf basement/lattice "
    "basement/low-wall basement/pilaster basement/pillar basement/platform basement/rail basement/stairs basement/stone-knight "
    "basement/table-and-bench "
    "castle/banner castle/basin castle/blue-throne castle/breach castle/crest castle/door castle/door-leaf castle/goblet castle/low-wall "
    "castle/pilaster castle/pillar castle/platform castle/potion castle/rail castle/red-throne castle/stairs castle/stone-knight castle/table "
    "catacombs/altar catacombs/door catacombs/door-leaf catacombs/gravestone catacombs/great-skull catacombs/low-wall catacombs/niche "
    "catacombs/pilaster catacombs/pillar catacombs/platform catacombs/prisoner catacombs/rail catacombs/remains catacombs/shroud "
    "catacombs/skull-on-grave catacombs/slab catacombs/stairs "
    "everywhere/beamos everywhere/beamos-eye everywhere/cannon everywhere/chest everywhere/crystal-switch everywhere/golden-chest "
    "everywhere/kinstone-pedestal everywhere/large-chest everywhere/medusa everywhere/rod everywhere/rod-charger everywhere/tent-fire "
    "everywhere/wall-light "
    "forest/castle-wall "
    "fortress/boar fortress/crystal fortress/demon fortress/door fortress/door-leaf fortress/knight fortress/low-wall fortress/orb-on-hands "
    "fortress/pilaster fortress/pillar fortress/platform fortress/rail fortress/stairs fortress/wings fortress/wizard "
    "lanmola/coiled-pillar lanmola/door lanmola/door-leaf lanmola/gem-arch lanmola/glazed-beast lanmola/golden-beast lanmola/iron-basin "
    "lanmola/low-wall lanmola/pilaster lanmola/pillar lanmola/platform lanmola/rail lanmola/stairs lanmola/steel-basin "
    "last-floor/eyed-head last-floor/gate-post last-floor/mask-block "
    "mines/beam-rail mines/cart mines/coal-pit mines/crystals mines/door mines/door-leaf mines/forge mines/gem-baskets mines/gem-cauldron "
    "mines/iron-table mines/log-bridge mines/loose-gems mines/low-wall mines/pilaster mines/pillar mines/platform mines/rails mines/smiths-anvil "
    "mines/stairs mines/table-and-anvil mines/tools "
    "moldorm/altar moldorm/beast moldorm/coiled-pillar moldorm/door moldorm/door-leaf moldorm/gem-arch moldorm/great-skull moldorm/low-wall "
    "moldorm/pilaster moldorm/pillar moldorm/platform moldorm/rail moldorm/stairs "
    "prison/altar prison/banner prison/bench prison/carved-table prison/coiled-pillar prison/door prison/door-leaf prison/iron-table prison/jail "
    "prison/low-wall prison/pilaster prison/pillar prison/platform prison/rail prison/stairs prison/stone-knight prison/tools prison/used-sword "
    "ruins/altar ruins/door ruins/door-leaf ruins/low-wall ruins/mask ruins/masked-throne ruins/pilaster ruins/pillar ruins/platform ruins/rail "
    "ruins/stairs "
    "sewers/altar sewers/broken-pipes sewers/door sewers/door-leaf sewers/drain sewers/low-wall sewers/pilaster sewers/pillar sewers/platform "
    "sewers/rail sewers/ring-around-hole sewers/root-curtain sewers/stairs sewers/whole-pipes "
    "temple/basin temple/door temple/door-leaf temple/horned-altar temple/idol temple/low-wall temple/merman temple/pearl temple/pilaster "
    "temple/pillar temple/platform temple/rail temple/stairs "
    "village/ball-post village/bank-stakes village/beer village/bench village/blue-bed village/blue-mask village/board-house village/bones "
    "village/book village/bookcase village/bridge village/bronze-cauldron village/bull-skull village/cabinet village/cave-door "
    "village/cave-door-leaf village/cave-pilaster village/counter village/crate village/cup village/dark-table village/demon-head village/dishes "
    "village/drawers village/fence-end village/fence-post village/fence-rail village/fireplace village/gate-pillar village/glass-case "
    "village/glasses village/golden-shop village/grave village/guardian village/hedge village/house-door village/jar-shelf village/jug "
    "village/jug-shelf village/kerbstone village/kitchen village/knife village/laid-trunk-table village/leftovers village/light-barrel "
    "village/long-books village/long-drawers village/low-bed village/low-wall village/niche village/old-barrel village/open-bed "
    "village/overgrown-house village/palisade village/palisade-gate village/pegged-table village/pillar village/platform village/portrait "
    "village/red-barrel village/red-mask village/reed-hut village/round-stool village/shop-sign village/short-books village/short-drawers "
    "village/slab-table village/small-dishes village/square-stool village/square-tub village/stairs village/steel-cauldron village/stone-gate "
    "village/stove village/till village/tins village/trays village/trough village/trunk-table village/wardrobe village/waved-table "
    "village/weathercock "
    "winter/paper-lantern winter/present winter/snowman winter/snowman-globe winter/tree-globe",
    // It hovers over its ground.
    "arcade/neon "
    "mines/gem-baskets "
    "sewers/root-curtain "
    "village/bush village/red-bush village/shop-sign village/yellow-bush",
    // It reaches out over its drawing.
    "forest/tree "
    "village/bush village/cave-door village/fence-end village/golden-shop village/red-bush village/reed-hut village/yellow-bush",
    // Its pattern is drawn out to stripes.
    "everywhere/block everywhere/fire-bar everywhere/key-block everywhere/large-chest everywhere/push-block everywhere/running-spiked-block "
    "everywhere/spiked-block "
    "village/sign",
    // It has more faces than one can see.
    "arcade/porch "
    "basement/stone-knight "
    "castle/potion castle/stone-knight "
    "catacombs/remains catacombs/shroud catacombs/sign-on-grave catacombs/skull-on-grave "
    "everywhere/beamos-eye everywhere/rod everywhere/rod-charger-eye everywhere/skull "
    "last-floor/gate-post "
    "mines/cart "
    "prison/stone-knight prison/used-sword "
    "village/bones village/bull-skull village/cup village/leftovers village/red-mask "
    "winter/snowman-globe winter/tree-globe",
};

}  // namespace beyond
