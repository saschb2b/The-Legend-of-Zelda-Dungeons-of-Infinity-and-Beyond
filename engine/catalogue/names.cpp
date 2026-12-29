// The names of all bodies, by which one finds them, talks of them and keeps notes on them: where one meets it first, and what it is. They never change. Whoever
// builds a new one gives it a name here, or a small test fails.
#include <iterator>
#include <string_view>

#include "catalogue/bodies.h"

namespace beyond {

namespace {

// How the key of a body begins (bodies.h), in whole words: "door 1" is not the beginning of "door 11". A star stands for the rest of a word. The longest one
// that fits counts.
struct Named {
    std::string_view key, name;
};
constexpr Named kNames[] = {
    {"thing oPot frame 0", "everywhere/pot"}, {"thing oPot frame 1", "everywhere/skull"}, {"piece 1,2", "everywhere/pot-plate"}, {"thing oTorch", "everywhere/torch"},
    {"hung sWallLight*", "everywhere/wall-light"}, {"chest sItem_Treasure", "everywhere/chest"}, {"chest sItem_Treasure_Key", "everywhere/golden-chest"},
    {"chest sTreasureLarge", "everywhere/large-chest"}, {"piece 1,0", "everywhere/block"}, {"thing oItem_TreasureBlock", "everywhere/block"},
    {"thing oPushBlock", "everywhere/push-block"}, {"thing oSpikeBlock", "everywhere/spiked-block"},
    {"thing oEnemy_MovingSpikeBlock", "everywhere/running-spiked-block"}, {"thing oKeyBlock", "everywhere/key-block"},
    {"thing oCrystalSwitch", "everywhere/crystal-switch"}, {"ring", "everywhere/switch-block"}, {"thing oFloorSwitch", "everywhere/floor-switch"},
    {"thing oOrb", "everywhere/orb"}, {"roller", "everywhere/roller"}, {"thing oEnemy_Guru_Bar", "everywhere/fire-bar"},
    {"thing oEnemy_Medusa", "everywhere/medusa"}, {"thing oEnemy_Cannon", "everywhere/cannon"}, {"thing oEnemy_Beamos", "everywhere/beamos"},
    {"piece 28,0", "everywhere/fairy-basin"}, {"piece 32,0", "everywhere/kinstone-pedestal"}, {"piece 36,0", "everywhere/rod-charger"}, {"thing oRodCharger", "everywhere/rod-charger-eye"},
    {"rod", "everywhere/rod"},
    {"thing oSaveTent", "everywhere/save-tent"}, {"thing oSaveTentFire", "everywhere/tent-fire"}, {"piece 116,4", "castle/blue-throne"},
    {"piece 120,4", "castle/red-throne"}, {"piece 124,4", "castle/table"}, {"piece 128,4", "castle/basin"}, {"hanging 132,4", "castle/banner"},
    {"hanging 142,4", "castle/crest"}, {"piece 136,8", "castle/pillar"}, {"piece 140,8", "castle/stone-knight"}, {"upon 125,8", "castle/potion"},
    {"upon 126,8", "castle/goblet"}, {"door 0", "castle/door"}, {"piece 116,10", "basement/table-and-bench"}, {"piece 120,10", "basement/carved-table"},
    {"piece 124,10", "basement/barrels"}, {"piece 128,10", "basement/altar"}, {"hanging 132,10", "basement/banner"}, {"hanging 142,10", "basement/lattice"},
    {"piece 136,14", "basement/pillar"}, {"piece 140,14", "basement/stone-knight"}, {"upon 117,14", "basement/beer"}, {"upon 122,14", "basement/beer"},
    {"upon 120,14", "basement/dish"}, {"door 1", "basement/door"}, {"piece 116,16", "prison/bench"}, {"piece 120,16", "prison/carved-table"},
    {"piece 124,16", "prison/iron-table"}, {"piece 128,16", "prison/altar"}, {"hanging 132,16", "prison/banner"},
    {"hanging 40,0", "prison/coiled-pillar"}, {"hanging 42,0", "prison/coiled-pillar"}, {"piece 136,20", "prison/pillar"},
    {"piece 140,20", "prison/stone-knight"}, {"jail", "prison/jail"}, {"upon 116,20", "prison/tools"}, {"upon 120,20", "prison/hurt-one"},
    {"upon 124,20", "prison/hurt-one"}, {"upon 128,20", "prison/used-sword"}, {"door 2", "prison/door"}, {"piece 116,22", "catacombs/great-skull"},
    {"piece 120,22", "catacombs/gravestone"}, {"piece 124,22", "catacombs/slab"}, {"piece 128,22", "catacombs/altar"},
    {"hanging 132,22", "catacombs/prisoner"}, {"hanging 142,22", "catacombs/niche"}, {"piece 136,26", "catacombs/pillar"}, {"piece 140,26", "catacombs/pillar"},
    {"upon 118,26", "catacombs/skull-on-grave"}, {"upon 124,26", "catacombs/sign-on-grave"}, {"upon 126,26", "catacombs/shroud"},
    {"upon 128,26", "catacombs/remains"}, {"upon 130,26", "catacombs/remains"}, {"door 3", "catacombs/door"}, {"piece 116,28", "sewers/broken-pipes"},
    {"piece 120,28", "sewers/whole-pipes"}, {"piece 128,28", "sewers/altar"}, {"hanging 132,28", "sewers/mouth"}, {"hanging 142,28", "sewers/drain"},
    {"piece 136,32", "sewers/pillar"}, {"piece 140,32", "sewers/pillar"}, {"hung sCurtain*", "sewers/root-curtain"}, {"door 4", "sewers/door"}, {"piece 116,40", "lanmola/glazed-beast"},
    {"piece 120,40", "lanmola/golden-beast"}, {"piece 124,40", "lanmola/iron-basin"}, {"piece 128,40", "lanmola/steel-basin"},
    {"hanging 132,40", "lanmola/face"}, {"hanging 142,40", "lanmola/gem-arch"}, {"hanging 44,0", "lanmola/coiled-pillar"},
    {"hanging 46,0", "lanmola/coiled-pillar"}, {"piece 136,44", "lanmola/pillar"}, {"piece 140,44", "lanmola/pillar"}, {"door 6", "lanmola/door"},
    {"piece 116,46", "ruins/masked-throne"}, {"piece 120,46", "ruins/ram"}, {"piece 124,46", "ruins/owl"}, {"piece 128,46", "ruins/altar"},
    {"hanging 132,46", "ruins/mask"}, {"hanging 142,46", "ruins/knotted-roots"}, {"piece 136,50", "ruins/pillar"}, {"piece 140,50", "ruins/pillar"}, {"door 7", "ruins/door"},
    {"piece 116,52", "temple/idol"}, {"piece 120,52", "temple/one-eyed"}, {"piece 124,52", "temple/horned-altar"}, {"piece 128,52", "temple/basin"},
    {"hanging 142,52", "temple/merman"}, {"piece 136,56", "temple/pillar"}, {"piece 140,56", "temple/pearl"},
    {"door 8", "temple/door"}, {"piece 116,64", "moldorm/beast"}, {"piece 120,64", "moldorm/great-skull"}, {"piece 124,64", "moldorm/boulder"},
    {"piece 128,64", "moldorm/altar"}, {"hanging 132,64", "moldorm/gem-arch"}, {"hanging 142,64", "moldorm/knotted-roots"},
    {"hanging 48,0", "moldorm/coiled-pillar"}, {"hanging 50,0", "moldorm/coiled-pillar"}, {"piece 136,68", "moldorm/pillar"},
    {"piece 140,68", "moldorm/pillar"}, {"door 10", "moldorm/door"}, {"piece 116,70", "fortress/wizard"}, {"piece 120,70", "fortress/knight"},
    {"piece 124,70", "fortress/demon"}, {"piece 128,70", "fortress/orb-on-hands"}, {"hanging 132,70", "fortress/horned-face"},
    {"hanging 142,70", "fortress/tusked-face"}, {"hanging 118,84", "fortress/wings"}, {"hanging 126,84", "fortress/boar"},
    {"piece 136,74", "fortress/pillar"}, {"piece 140,74", "fortress/crystal"}, {"door 11", "fortress/door"}, {"piece 134,84", "last-floor/mask-block"},
    {"hanging 74,0", "last-floor/eyed-head"}, {"hanging 77,0", "last-floor/eyed-head"},
    {"gate post", "last-floor/gate-post"}, {"piece 116,58", "mines/table-and-anvil"},
    {"piece 120,58", "mines/iron-table"}, {"piece 124,58", "mines/boulder"}, {"piece 128,58", "mines/gem-cauldron"}, {"thing oGemRock", "mines/gem-rock"},
    {"cart", "mines/cart"}, {"piece 81,88", "mines/forge"}, {"piece 81,86", "mines/smiths-anvil"}, {"piece 80,90", "mines/tools"},
    {"upon 120,62", "mines/gem-baskets"}, {"upon 124,62", "mines/gem-baskets"}, {"upon 129,62", "mines/gem-baskets"}, {"upon 122,62", "mines/loose-gems"},
    {"upon 126,62", "mines/loose-gems"}, {"upon 128,62", "mines/loose-gems"}, {"upon 116,62", "mines/hot-iron"}, {"piece 136,62", "mines/pillar"},
    {"piece 140,62", "mines/pillar"}, {"door 9", "mines/door"}, {"thing oBush frame -1", "village/bush"},
    {"thing oBush frame 1", "village/flowers"}, {"piece 42,82", "village/bones"}, {"piece 34,82", "village/tub-tree"}, {"piece 116,34", "village/tub-tree"}, {"piece 38,82", "village/pink-tub-tree"},
    {"piece 47,76", "village/red-bush"}, {"piece 45,76", "village/yellow-bush"}, {"piece 45,79", "village/cactus"}, {"piece 93,76", "forest/tree"}, {"piece 120,34", "village/boulder"},
    {"piece 26,82", "village/bench"}, {"piece 26,84", "village/fence-post"}, {"piece 29,84", "village/fence-end"}, {"piece 27,84", "village/fence-rail"},
    {"piece 28,84", "village/fence-rail"}, {"piece 26,86", "village/trough"}, {"piece 27,89", "village/square-tub"}, {"piece 40,86", "village/weathercock"},
    {"piece 36,87", "village/guardian"}, {"piece 46,85", "village/grave"}, {"piece 30,86", "village/stone-gate"}, {"piece 30,89", "village/gate-pillar"},
    {"piece 34,89", "village/ball-post"}, {"piece 48,89", "village/kerbstone"}, {"piece 19,76", "village/palisade-gate"},
    {"piece 124,34", "village/bronze-cauldron"}, {"piece 128,34", "village/steel-cauldron"}, {"piece 136,38", "village/pillar"},
    {"piece 140,38", "village/pillar"}, {"house 0", "village/house"}, {"house 1", "village/house"}, {"house 2", "village/house"},
    {"house 3", "village/golden-shop"}, {"house 4", "village/board-house"}, {"house 5", "village/overgrown-house"}, {"thing oStoreSign", "village/shop-sign"},
    {"thing oHouseDoor", "village/house-door"}, {"door 5", "village/cave-door"},
    {"thing oSign", "village/sign"}, {"thing oBook", "village/book"}, {"piece 50,76", "village/waved-table"},
    {"piece 54,76", "village/slab-table"}, {"piece 58,76", "village/dark-table"}, {"piece 62,76", "village/pegged-table"},
    {"piece 66,76", "village/trunk-table"}, {"piece 69,76", "village/laid-trunk-table"}, {"piece 50,86", "village/square-stool"},
    {"piece 50,88", "village/round-stool"}, {"piece 72,76", "village/fireplace"}, {"piece 76,76", "village/stove"}, {"piece 80,76", "village/kitchen"},
    {"piece 50,80", "village/blue-bed"}, {"piece 54,80", "village/open-bed"}, {"piece 58,80", "village/low-bed"}, {"piece 62,80", "village/jar-shelf"},
    {"piece 68,81", "village/jug-shelf"}, {"piece 74,81", "village/bookcase"}, {"piece 58,85", "village/glass-case"}, {"piece 62,85", "village/glasses"},
    {"piece 66,85", "village/wardrobe"}, {"piece 69,85", "village/drawers"}, {"piece 72,85", "village/cabinet"}, {"piece 75,85", "village/dishes"},
    {"piece 78,85", "village/small-dishes"}, {"piece 58,90", "village/long-drawers"}, {"piece 62,90", "village/long-books"}, {"piece 66,90", "village/trays"},
    {"piece 68,90", "village/short-drawers"}, {"piece 70,90", "village/short-books"}, {"piece 72,90", "village/niche"}, {"piece 74,90", "village/red-barrel"},
    {"piece 76,90", "village/old-barrel"}, {"piece 78,90", "village/light-barrel"}, {"piece 48,91", "village/crate"}, {"upon 52,86", "village/till"},
    {"upon 52,88", "village/beer"}, {"upon 53,88", "village/jug"}, {"upon 50,90", "village/dish"}, {"upon 52,90", "village/tins"},
    {"upon 51,92", "village/cup"}, {"upon 52,92", "village/leftovers"}, {"upon 9,93", "village/knife"}, {"thing oArcades sArcade", "arcade/cabinet"},
    {"thing oArcades sArcade_Poker", "arcade/poker-machine"}, {"thing oArcades sArcade_ShredderTV", "arcade/television"}, {"thing oNovaArcade sNovaArcade_Pinball", "arcade/pinball"},
    {"thing oNovaArcade sNovaArcade_Racer", "arcade/racer"}, {"thing oNovaArcade sNovaArcade_Seat", "arcade/racer-seat"}, {"thing oNovaArcade sNovaArcade_Stage", "arcade/dance-stage"},
    {"thing oNovaIceTable sNovaIce_Table", "arcade/table-of-ice"},
    {"thing oNovaArcade sNovaArcade_Rain", "arcade/ball-rain"}, {"thing oNovaArcade sNovaArcade_Table", "arcade/round-table"},
    {"thing oNovaArcade sNovaArcade_SmallTable", "arcade/small-table"}, {"thing oNovaArcade sNovaArcade_Stool", "arcade/stool"}, {"thing oNovaArcade sNovaArcade_Prizes", "arcade/prizes"},
    {"thing oNovaArcade sNovaArcade_Post", "arcade/fairy-post"}, {"thing oNovaArcade sNovaFair_Tower", "arcade/bell-tower"}, {"thing oNovaArcade sNovaFair_Bell", "arcade/tower-bell"},
    {"thing oNovaArcade sNovaFair_Puck", "arcade/tower-puck"}, {"thing oNovaArcade sNovaFair_Ride", "arcade/cucco-ride"}, {"thing oNovaArcade sNovaFair_Wing", "arcade/cucco-wing"},
    {"thing oNovaArcadePorch", "arcade/porch"}, {"thing oPoolTable", "arcade/pool-table"},
    {"thing oClawMachine", "arcade/claw-machine"}, {"thing oPopMachine", "arcade/pop-machine"}, {"hung sNovaArcade_Neon*", "arcade/neon"},
    {"thing oPot frame 2", "winter/snowman-globe"}, {"thing oPot frame 3", "winter/tree-globe"}, {"piece 9,2", "winter/globe-stand"}, {"pilaster 0", "castle/pilaster"},
    {"pilaster 1", "basement/pilaster"}, {"pilaster 2", "prison/pilaster"}, {"pilaster 3", "catacombs/pilaster"}, {"pilaster 4", "sewers/pilaster"},
    {"pilaster 5", "village/cave-pilaster"}, {"pilaster 6", "lanmola/pilaster"}, {"pilaster 7", "ruins/pilaster"}, {"pilaster 8", "temple/pilaster"},
    {"pilaster 9", "mines/pilaster"}, {"pilaster 10", "moldorm/pilaster"}, {"pilaster 11", "fortress/pilaster"}, {"counter", "village/counter"},
    {"trophy 0", "village/portrait"}, {"trophy 1", "village/bull-skull"}, {"trophy 2", "village/demon-head"}, {"trophy 3", "village/red-mask"},
    {"trophy 4", "village/blue-mask"}, {"door leaf 0", "castle/door-leaf"}, {"rail 0", "castle/rail"}, {"border 0", "castle/platform"},
    {"steps 0", "castle/platform-steps"}, {"parapet 0", "castle/low-wall"}, {"stairs 0", "castle/stairs"}, {"door leaf 1", "basement/door-leaf"},
    {"rail 1", "basement/rail"}, {"border 1", "basement/platform"}, {"steps 1", "basement/platform-steps"}, {"parapet 1", "basement/low-wall"},
    {"stairs 1", "basement/stairs"}, {"door leaf 2", "prison/door-leaf"}, {"rail 2", "prison/rail"}, {"border 2", "prison/platform"},
    {"steps 2", "prison/platform-steps"}, {"parapet 2", "prison/low-wall"}, {"stairs 2", "prison/stairs"}, {"door leaf 3", "catacombs/door-leaf"},
    {"rail 3", "catacombs/rail"}, {"border 3", "catacombs/platform"}, {"steps 3", "catacombs/platform-steps"}, {"parapet 3", "catacombs/low-wall"},
    {"stairs 3", "catacombs/stairs"}, {"door leaf 4", "sewers/door-leaf"}, {"rail 4", "sewers/rail"}, {"border 4", "sewers/platform"},
    {"steps 4", "sewers/platform-steps"}, {"parapet 4", "sewers/low-wall"}, {"stairs 4", "sewers/stairs"}, {"door leaf 5", "village/cave-door-leaf"},
    {"border 5", "village/platform"}, {"steps 5", "village/platform-steps"}, {"parapet 5", "village/low-wall"},
    {"stairs 5", "village/stairs"}, {"door leaf 6", "lanmola/door-leaf"}, {"rail 6", "lanmola/rail"}, {"border 6", "lanmola/platform"},
    {"steps 6", "lanmola/platform-steps"}, {"parapet 6", "lanmola/low-wall"}, {"stairs 6", "lanmola/stairs"}, {"door leaf 7", "ruins/door-leaf"},
    {"rail 7", "ruins/rail"}, {"border 7", "ruins/platform"}, {"steps 7", "ruins/platform-steps"}, {"parapet 7", "ruins/low-wall"},
    {"stairs 7", "ruins/stairs"}, {"door leaf 8", "temple/door-leaf"}, {"rail 8", "temple/rail"}, {"border 8", "temple/platform"},
    {"steps 8", "temple/platform-steps"}, {"parapet 8", "temple/low-wall"}, {"stairs 8", "temple/stairs"}, {"door leaf 9", "mines/door-leaf"},
    {"rail 9", "mines/beam-rail"}, {"border 9", "mines/platform"}, {"steps 9", "mines/platform-steps"}, {"parapet 9", "mines/low-wall"},
    {"stairs 9", "mines/stairs"}, {"door leaf 10", "moldorm/door-leaf"}, {"rail 10", "moldorm/rail"}, {"border 10", "moldorm/platform"},
    {"steps 10", "moldorm/platform-steps"}, {"parapet 10", "moldorm/low-wall"}, {"stairs 10", "moldorm/stairs"}, {"door leaf 11", "fortress/door-leaf"},
    {"rail 11", "fortress/rail"}, {"border 11", "fortress/platform"}, {"steps 11", "fortress/platform-steps"}, {"parapet 11", "fortress/low-wall"},
    {"stairs 11", "fortress/stairs"}, {"rim 4", "sewers/ring-around-hole"}, {"breach 0", "castle/breach"}, {"hut", "village/reed-hut"},
    {"hedge", "village/hedge"}, {"bridge", "village/bridge"}, {"bank stakes", "village/bank-stakes"}, {"palisade", "village/palisade"},
    {"long roots", "forest/roots"},
    {"track", "mines/rails"}, {"coal pit", "mines/coal-pit"}, {"log", "mines/log-bridge"}, {"crystal", "mines/crystals"}, {"eye", "everywhere/beamos-eye"},
    {"chest sItem_Treasure_Xmas1", "winter/present"}, {"chest sItem_Treasure_Xmas2", "winter/present"}, {"chest sItem_Treasure_XmasKey", "winter/present"},
    {"pumpkin", "autumn/pumpkin"}, {"raked leaves", "autumn/raked-leaves"},
    {"meal potter", "village/potters-breakfast"}, {"meal smith", "village/smiths-lunch"}, {"meal pirate", "village/pirates-plate"}, {"meal librarian", "village/librarians-tea"},
    {"meal ill", "village/cold-soup"}, {"meal guest", "village/guests-plate"}, {"meal lady", "village/ladys-tea"}, {"meal miners", "mines/bread"}, {"nest hen", "village/hens-nest"},
    {"fallen bough", "forest/fallen-bough"},
    {"snowman", "winter/snowman"}, {"lanterns", "winter/paper-lantern"}, {"rampart", "forest/castle-wall"}, {"rampart breach", "forest/castle-wall-door"},
    {"walls 0", "castle/walls"}, {"walls 1", "basement/walls"}, {"walls 2", "prison/walls"}, {"walls 3", "catacombs/walls"}, {"walls 4", "sewers/walls"},
    {"walls 5", "village/cliff"}, {"walls 6", "lanmola/walls"}, {"walls 7", "ruins/walls"}, {"walls 8", "temple/walls"}, {"walls 9", "mines/walls"},
    {"walls 10", "moldorm/walls"}, {"walls 11", "fortress/walls"}, {"walls 12", "last-floor/walls"}, {"walls 13", "village/house-walls"},
    {"walls 14", "village/house-walls"}, {"walls 15", "village/house-walls"},
};

bool fits(std::string_view key, std::string_view begins) {
    const bool goes_on = begins.back() == '*';
    if (goes_on) begins.remove_suffix(1);
    return key.substr(0, begins.size()) == begins && (goes_on || key.size() == begins.size() || key[begins.size()] == ' ');
}

}  // namespace

std::string name_of(const std::string& key) {
    const Named* best = nullptr;
    for (const Named& one : kNames) {
        if (fits(key, one.key) && (!best || one.key.size() > best->key.size())) best = &one;
    }
    return best ? std::string(best->name) : std::string();
}

}  // namespace beyond
