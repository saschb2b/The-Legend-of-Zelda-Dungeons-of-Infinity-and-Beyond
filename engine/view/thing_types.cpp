// What the view knows of the game's objects by their names.
#include <algorithm>
#include <iterator>

#include "view/read.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

// The game draws these itself, in the order of their position.
constexpr const char* kSorted[] = {"oLink", "oEnemy", "oSword", "oItem", "oBomb", "oShopKeeper", "oHeartGuy", "oArcades", "oNPC", "oEffects",
                                   "oZora", "oNovaArcade", "oNovaArcadePorch"};
// These throw a shadow on the floor. Lights, projectiles and effects do not.
constexpr const char* kBodies[] = {"oLink", "oEnemy", "oNPC", "oShopKeeper", "oHeartGuy", "oDeadHungryGuy", "oPickupObj", "oItem", "oArcades",
                                   "oSign", "oTorch", "oGemRock", "oPrisoner", "oFairy_Queen", "oTreasureLarge", "oSaveTent", "oPopMachine",
                                   "oClawMachine", "oPoolTable", "oMineCart", "oPushBlock", "oItem_TreasureBlock", "oSpikeBlock", "oSwitchBlock",
                                   "oKeyBlock", "oCrystalSwitch", "oBush", "oEnemy_Guru_Bar", "oLinkDeath", "oNovaArcade", "oDwarfWorker"};
constexpr const char* kShading[] = {"oSword"};  // and is nothing solid
constexpr const char* kStaying[] = {"oEnemy"};  // though some fly over walls
constexpr const char* kFinds[] = {"oItem"};
constexpr const char* kStatues[] = {"oEnemy_Armos", "oEnemy_Eyegore", "oBoss_Armos"};
constexpr const char* kFalling[] = {"oRainDrop", "oRainSplash", "oLeaf_Outside"};
constexpr const char* kHeroes[] = {"oLink"};
constexpr const char* kHeld[] = {"oSword", "oRod_Cane", "oLinkDeath", "oLinkRevive", "oNovaKnock"};
constexpr const char* kChains[] = {"oHookshot", "oEnemy_Pikit_Tongue", "oSoldierWeapon_Mace"};
constexpr const char* kHovering[] = {"oCrystalEnd"};
// These draw the hero while he dies and comes back, and the crystals before the last gate, above everything else.
constexpr const char* kLast[] = {"oLinkDeath", "oLinkRevive", "oCrystalEnd"};
// Shots, what they leave behind them, and where they hit.
constexpr const char* kFlying[] = {"oProjectile", "oWallHit", "oSwordBeam_Effect", "oSwordBeamHit", "oCaneBeamTail", "oCaneBeamHit", "oRodBeamTail",
                                   "oRodFireEffect", "oFireEffect", "oBeamosHit", "oRock_Explosion", "oPotExplosion", "oRedBallTail",
                                   "oAghanim_EnergyBall_Trail"};
// Those of them that belong to one that the game takes away outside of its picture
constexpr const char* kFollowing[] = {"oSwordBeam_Effect", "oSwordBeamHit", "oAghanim_EnergyBall_Trail"};
// Those of them that lie in the air, how high that is, and for which the game draws no shadow.
constexpr struct {
    const char* object;
    float height;
} kInFlight[] = {{"oArrow", 8}, {"oBoomerang", 8}, {"oBone", 8}, {"oRock", 8}, {"oBoss_Lanmola_Rock", 6}};
constexpr const char* kBosses[] = {"oBoss_Aghanim", "oBoss_Armos", "oBoss_Lanmola", "oBoss_Moldorm"};
constexpr const char* kPlaced[] = {"oItem", "oGemRock", "oBook", "oNovaFoodBag", "oStoreSign", "oNPC_OldLady", "oVillager_SleepingMan",
                                   "oCastleWallDoor", "oFloorSwitch"};
constexpr const char* kHosts[] = {"oArcades", "oMineCart", "oMineCartDirSwitch"};
constexpr const char* kBuilt[] = {"oCastleWallDoor"};
constexpr const char* kBreathing[] = {"oLink", "oNPC", "oShopKeeper", "oHeartGuy"};
// The dead, and how much of them the game shows at most.
constexpr struct {
    const char* object;
    float shown;
} kSpirits[] = {{"oVillager_King", 0.55f}};

// Whoever pushes a cart, and where he stands from its upper left corner.
constexpr struct {
    const char* sprite;
    double middle, foot;
} kPushers[] = {{"sMineCart_Dwarf_Up", 8, 27}, {"sMineCart_Dwarf_Down", 8, 5}, {"sMineCart_Dwarf_Left", 22, 18}, {"sMineCart_Dwarf_Right", -6, 19}};

constexpr struct {
    const char* object;
    ThingType::Kind kind;
} kKinds[] = {
    {"oStarfield", ThingType::kSky}, {"oRainDrop", ThingType::kFloor}, {"oRainSplash", ThingType::kFloor}, {"oLeaf_Outside", ThingType::kFloor},
    {"oWallLight", ThingType::kPainted}, {"oMovingFloor", ThingType::kPainted}, {"oWarp", ThingType::kPainted},
    {"oFloorSwitch", ThingType::kPainted}, {"oStoreSign", ThingType::kPainted}, {"oCurtain", ThingType::kPainted}, {"oNovaArcadeNeon", ThingType::kPainted},
    {"oBoss_Lanmola_Dirt1", ThingType::kPainted}, {"oBoss_Lanmola_Dirt2", ThingType::kPainted}, {"oDelavantDirt", ThingType::kPainted},
    {"oCoal", ThingType::kPainted}, {"oWaterfall", ThingType::kFall}, {"oWaterfall_Base", ThingType::kHidden},
    {"oNovaArcadeFront", ThingType::kHidden},  // the sign and the porch of its house have tubes of their own
    {"oChessBoard", ThingType::kCover},
    {"oDepthDrawObjs", ThingType::kSorter},
};

// What things are made of. It counts for all that descend from an object, and the later entry wins.
constexpr struct {
    const char* object;
    Matter::Kind matter;
} kMadeOf[] = {
    {"oItem", Matter::kGlaze}, {"oItem_Treasure", Matter::kGold}, {"oItem_Key", Matter::kGold}, {"oItem_Key_Master", Matter::kGold},
    {"oItem_Key_Special", Matter::kGold}, {"oItem_MagicKey", Matter::kGold}, {"oItem_Bombs", Matter::kIron}, {"oItem_BombBag", Matter::kCloth},
    {"oItem_FoodBag", Matter::kCloth}, {"oItem_GemBag", Matter::kCloth}, {"oItem_PendantBag", Matter::kCloth}, {"oItem_BagSlot", Matter::kCloth},
    {"oItem_Tunic", Matter::kCloth}, {"oItem_Gloves", Matter::kCloth}, {"oItem_Map", Matter::kCloth}, {"oItem_Coupon", Matter::kCloth},
    {"oItem_Arrows", Matter::kVarnish}, {"oItem_Bow", Matter::kVarnish}, {"oItem_Boomerang", Matter::kVarnish}, {"oItem_Shovel", Matter::kSteel},
    {"oItem_Book", Matter::kVarnish}, {"oItem_Shield", Matter::kSteel}, {"oItem_Sword", Matter::kSteel}, {"oItem_Hookshot", Matter::kSteel},
    {"oItem_Rupee", Matter::kCrystal}, {"oItem_Gem", Matter::kCrystal}, {"oItem_Crystal", Matter::kCrystal}, {"oItem_Mirror", Matter::kGlass},
    {"oItem_Potion", Matter::kGlass}, {"oItem_Pop", Matter::kGlass}, {"oItem_Orb", Matter::kGlass}, {"oItem_Ring", Matter::kGold},
    {"oItem_Medallion", Matter::kGold}, {"oItem_Pendant", Matter::kGold}, {"oItem_Compass", Matter::kGold}, {"oItem_Lamp", Matter::kGold},
    {"oItem_Kinstone", Matter::kGold}, {"oItem_Kinstone_Main", Matter::kGold}, {"oItem_WishStone", Matter::kGold}, {"oWishStone", Matter::kGold},
    {"oItem_Mushroom", Matter::kFigure}, {"oItem_Food", Matter::kClay}, {"oGem", Matter::kCrystal}, {"oOrb", Matter::kGlass},
    {"oPot", Matter::kClay}, {"oBomb", Matter::kIron}, {"oBush", Matter::kLeaves}, {"oGemRock", Matter::kCrystal}, {"oSign", Matter::kWood},
    {"oBook", Matter::kVarnish}, {"oPotion_Treasure", Matter::kGlass}, {"oPotion_Thrown", Matter::kGlass}, {"oSword", Matter::kSteel},
    {"oHookshot", Matter::kSteel}, {"oRod_Cane", Matter::kGlaze}, {"oEnemy_Pikit_Tongue", Matter::kSlime},
    {"oSoldierWeapon", Matter::kSteel}, {"oSoldierWeapon_Mace", Matter::kIron}, {"oBoomerang", Matter::kVarnish}, {"oArrow", Matter::kVarnish},
    {"oBone", Matter::kBone}, {"oRock", Matter::kStone}, {"oIceShard", Matter::kCrystal}, {"oMineCart", Matter::kIron}, {"oSaveTent", Matter::kCloth},
    {"oPushBlock", Matter::kStone}, {"oItem_TreasureBlock", Matter::kStone}, {"oSpikeBlock", Matter::kIron}, {"oSwitchBlock", Matter::kStone},
    {"oKeyBlock", Matter::kSteel},
    {"oTorch", Matter::kLamp}, {"oFloorSwitch", Matter::kGold}, {"oCrystalSwitch", Matter::kCrystal}, {"oRodCharger", Matter::kCrystal}, {"oArcades", Matter::kGlaze},
    {"oPopMachine", Matter::kGlaze}, {"oClawMachine", Matter::kGlaze}, {"oNovaArcade", Matter::kGlaze}, {"oNovaArcadePerson", Matter::kFigure},
    {"oNovaFairStar", Matter::kFire}, {"oNovaFairFeather", Matter::kCloth},
    // Creatures
    {"oEnemy_FootSoldier", Matter::kArmour}, {"oEnemy_Soldier_Advanced", Matter::kArmour}, {"oEnemy_Soldier_Mace", Matter::kArmour},
    {"oEnemy_Soldier_Simple", Matter::kArmour}, {"oEnemy_Soldier_Slasher", Matter::kArmour}, {"oEnemy_Armos", Matter::kArmour},
    {"oBoss_Armos", Matter::kArmour}, {"oEnemy_Beamos", Matter::kStone}, {"oEnemy_Cannon", Matter::kIron}, {"oEnemy_HardhatBeetle", Matter::kGlaze},
    {"oEnemy_Helmasaur", Matter::kArmour}, {"oEnemy_Moldorm", Matter::kGlaze}, {"oBoss_Moldorm", Matter::kGlaze}, {"oBoss_Lanmola", Matter::kGlaze},
    // Shells and scales
    {"oEnemy_Crab", Matter::kVarnish}, {"oEnemy_Hoarder", Matter::kVarnish}, {"oEnemy_Tektite", Matter::kVarnish}, {"oEnemy_Pikit", Matter::kVarnish},
    {"oEnemy_Octorok", Matter::kVarnish}, {"oEnemy_Buzz", Matter::kVarnish}, {"oEnemy_Hover", Matter::kVarnish}, {"oEnemy_Rope", Matter::kBone},
    {"oEnemy_Kodongo", Matter::kBone}, {"oEnemy_SnapDragon", Matter::kBone}, {"oFrog", Matter::kVarnish}, {"oZora", Matter::kVarnish},
    {"oEnemy_MovingSpikeBlock", Matter::kSteel}, {"oEnemy_RollingSpike", Matter::kSteel}, {"oEnemy_Medusa", Matter::kStone},
    {"oEnemy_Eyegore", Matter::kStone}, {"oEnemy_Bari", Matter::kSlime}, {"oEnemy_BuzzBlob", Matter::kSlime}, {"oEnemy_Zol", Matter::kSlime},
    {"oEnemy_Popo", Matter::kSlime}, {"oEnemy_Skeleton", Matter::kBone}, {"oEnemy_Gibdo", Matter::kCloth},
    {"oWaterfall", Matter::kGlass}, {"oWaterSplash", Matter::kGlass}, {"oZoraSplash", Matter::kGlass},
    // These shine by themselves.
    {"oLampFlame", Matter::kFire}, {"oMineFire", Matter::kFire}, {"oSaveTentFire", Matter::kFire}, {"oFireEffect", Matter::kFire},
    {"oRodFireEffect", Matter::kFire}, {"oFireTower", Matter::kFire}, {"oIceTower", Matter::kFire}, {"oFireIceTower", Matter::kFire},
    {"oFireTower_Orb", Matter::kFire}, {"oBombExplosion", Matter::kFire}, {"oExplosion_Large", Matter::kFire}, {"oExplosionLight", Matter::kFire},
    {"oEnemy_Zirro_BombExplosion", Matter::kFire}, {"oBoss_Armos_Explosion", Matter::kFire}, {"oFairy_Health", Matter::kFire},
    {"oFairy_Queen", Matter::kFire}, {"oItem_Fairy", Matter::kFire}, {"oItem_Magic", Matter::kFire}, {"oItem_Magic_Large", Matter::kFire},
    {"oItem_Star", Matter::kFire}, {"oBossHeartCrystal", Matter::kFire}, {"oCrystalEnd", Matter::kFire}, {"oEnemy_Fireball", Matter::kFire},
    {"oEnemy_Fireball2", Matter::kFire}, {"oEnemy_Fire", Matter::kFire}, {"oEnemy_Bubble", Matter::kFire}, {"oEnemy_Spark", Matter::kFire},
    {"oEnemy_Guru", Matter::kFire}, {"oEnemy_Guru_Bar", Matter::kStone}, {"oBeam", Matter::kFire}, {"oBeamosHit", Matter::kFire},
    {"oCaneBeam", Matter::kFire}, {"oCaneBeamTail", Matter::kFire}, {"oCaneBeamHit", Matter::kFire}, {"oRodBeam", Matter::kFire},
    {"oRodBeamTail", Matter::kFire}, {"oSwordBeam", Matter::kFire}, {"oSwordBeam_Effect", Matter::kFire}, {"oSwordBeamHit", Matter::kFire},
    {"oSwordSpinSpark", Matter::kFire}, {"oSparkle", Matter::kFire}, {"oSparkle2", Matter::kFire}, {"oRedBall", Matter::kFire},
    {"oRedBallTail", Matter::kFire}, {"oWarp", Matter::kFire}, {"oWallLight", Matter::kFire}, {"oStarfield", Matter::kFire}, {"oNovaArcadeNeon", Matter::kFire},
    {"oAghanim_EnergyBall", Matter::kFire}, {"oAghanim_EnergyBall_Trail", Matter::kFire}, {"oAghanim_NewBlueBall", Matter::kFire},
    {"oAghanim_GravityBall", Matter::kFire}, {"oAghanim_MorphBall", Matter::kFire},
};

// Large balls that are drawn round already, with a dark core: the light would find a part in each of their rings.
constexpr const char* kDrawnRound[] = {"oBoss_Moldorm", "oBoss_Moldorm_BodyL", "oBoss_Moldorm_BodyS", "oBoss_Moldorm_Tail"};

// What is grey or golden of these is metal.
constexpr const char* kArmed[] = {"oEnemy_FootSoldier", "oEnemy_Soldier_Advanced", "oEnemy_Soldier_Mace", "oEnemy_Soldier_Simple",
                                  "oEnemy_Soldier_Slasher", "oVillager_SwordMan", "oHeartGuy"};
// So it is of the sprites of these names, which the player's Draw event draws for what he holds.
constexpr const char* kGearSprites[] = {"sShield", "sBow"};
// What the player can lift, and what it weighs for him (tossing.h)
constexpr struct {
    const char* object;
    float weighs;
} kLifted[] = {{"oPickupObj", 1}, {"oBush", 0.35f}, {"oGem", 0.6f}, {"oWishStone", 0.6f}, {"oEnemy_Chicken", 0.35f}};

// Light goes through these. The last number is light of their own.
constexpr struct {
    const char* object;
    float clear, glow;
} kClear[] = {
    {"oEnemy_Bari", 0.55f, 0.05f}, {"oEnemy_BuzzBlob", 0.45f, 0}, {"oEnemy_Zol", 0.55f, 0}, {"oEnemy_Popo", 0.35f, 0},
    {"oEnemy_Kyameron_Moving", 0.35f, 0}, {"oEnemy_Kyameron_Emitter", 0.35f, 0}, {"oEnemy_Poe", 0.60f, 0.22f}, {"oWaterSplash", 0.60f, 0}, {"oZoraSplash", 0.60f, 0},
};

// These are known by their colours, or somebody wants them to be seen, so they keep so much of them in every area (tones.h). A sign is lighter than
// the room, too, as in the game: it wants to be read. So is a lamp, because one has to see in the dark where there could be light.
constexpr struct {
    const char* object;
    float own;
} kKeeping[] = {
    {"oSwitchBlock", 1.3f}, {"oKeyBlock", 1}, {"oCrystalSwitch", 1}, {"oFloorSwitch", 1}, {"oOrb", 1}, {"oBomb", 1}, {"oPot", 1.2f}, {"oGemRock", 0.9f}, {"oItem", 1}, {"oItem_TreasureBlock", 0},
    {"oItem_Treasure", 1.1f}, {"oTreasureLarge", 1.1f}, {"oBook", 0.8f}, {"oSign", 1.3f}, {"oTorch", 1.5f}, {"oSaveTent", 1.5f}, {"oSaveTentFire", 0.8f},
    {"oArcades", 0.8f}, {"oPopMachine", 0.8f}, {"oClawMachine", 0.8f}, {"oPoolTable", 0.6f}, {"oSpikeBlock", 0.8f},
    {"oNovaArcade", 0.8f}, {"oNovaArcadePerson", 0},
};

// The game's own shadows, and half their width.
constexpr struct {
    const char* sprite;
    double half;
} kShadowSprites[] = {{"sShadow_Large", 6}, {"sShadow_Medium", 4}, {"sShadow_Small", 3}, {"sShadow_Sign", 12}, {"sShadow_Armos", 13}, {"sLeaf_Shadow", 4}};

// The ring around somebody who stands in one of these.
constexpr struct {
    const char* sprite;
    Liquid liquid;
} kRippleSprites[] = {{"sInWater", Liquid::kBlue}, {"sInMineWater", Liquid::kGreen}, {"sInBlood", Liquid::kRed}, {"sInSand", Liquid::kNone}};

// Pieces of the floor, and which one is the first of each (ground_pieces.h)
constexpr struct {
    const char* sprite;
    GroundStyle::Kind kind;
} kFloorSprites[] = {{"sMovingFloorUp", GroundStyle::kUpward}, {"sMovingFloorDown", GroundStyle::kDownward}, {"sMovingFloorLeft", GroundStyle::kLeftward},
                     {"sMovingFloorRight", GroundStyle::kRightward}, {"sFloorSwitch", GroundStyle::kSwitch}, {"sWarp", GroundStyle::kWarp}};

}  // namespace

Things::Known::Known(Names& names)
    : foot(names.number("y_base")), width(names.number("W")), height(names.number("H")), floor(names.number("FloorLevel")),
      state(names.number("State")), colour(names.number("Color")), lit(names.number("Lit")), lighting(names.number("Lighting")),
      which(names.number("Index")), shows_price(names.number("ShowPrice")), price(names.number("Price")), player(names.number("Player")),
      player_foot(names.number("PlayerY")), pusher(names.number("DwarfSprite")), leaves(names.number("DirSwitch")), load(names.number("RockIndex")),
      ring(names.number("InWaterSprW")),
      screen(names.number("MiniScreen_Sprite")), front(names.number("Front")), prizes(names.number("Prizes")), timer(names.number("Timer")),
      blinks(names.number("HitFlashingStatus")), shield(names.number("ShieldDir")), rod(names.number("RodIndex")), facing(names.number("Facing")),
      picked_up(names.number("PickedUp")), spawns(names.number("SpawnType")), high(names.number("z")), holds(names.number("ItemHolding")), thrown(names.number("Thrown")), cape(names.number("Cape")), sits(names.number("NovaSits")), moved(names.number("NovaMoved")), up(names.number("NovaUp")),
      drawn_at(names.number("SpriteY")), flashes(names.number("Flashing")), stopped(names.number("StopWatch")), stoned(names.number("Stoned")), party_act(names.number("NovaDoes")) {}

Things::Things(World& world, const RoomModels& rooms, const ArcadeScenes& games)
    : world_(world), rooms_(rooms), known_(world.memory.names), low_walls_(world.memory.names), games_(games), types_(world.game.objects.size()), hero_sprites_(world.memory.names) {
    const Game& game = world.game;
    link_ = find_object(game, "oLink");
    sword_ = find_object(game, "oSword");
    cane_ = find_object(game, "oRod_Cane");
    hookshot_ = find_object(game, "oHookshot");
    boomerang_ = find_object(game, "oBoomerang");
    camera_ = find_object(game, "oCamera");
    renderer_ = find_object(game, "oRender");
    intro_ = find_object(game, "oIntro");
    fairy_queen_ = find_object(game, "oFairy_Queen");
    death_ = find_object(game, "oLinkDeath");
    talk_ = find_object(game, "oDialogueBox");
    ring_ = find_object(game, "oSwitchBlock");
    roller_ = find_object(game, "oEnemy_RollingSpike");
    torch_ = find_object(game, "oTorch");
    cart_ = find_object(game, "oMineCart");
    house_door_ = find_object(game, "oHouseDoor");
    turn_ = find_object(game, "oMineCartDirSwitch");
    pot_ = find_object(game, "oPot");
    floor_switch_ = find_object(game, "oFloorSwitch");
    waterfall_ = find_object(game, "oWaterfall");
    charger_ = find_object(game, "oRodCharger");
    across_[0] = find_sprite(game, "sMineCart_Left");
    across_[1] = find_sprite(game, "sMineCart_Right");
    forward_ = find_sprite(game, "sMineCart_Down");
    eye_ = find_sprite(game, "sEnemy_Beamos_Eye");
    post_ = find_sprite(game, "sFinalBossGate_Pole");
    rod_ = find_sprite(game, "sItem_Rod");
    for (int i = 0; i < kCartTurns; i++) turns_[i] = find_sprite(game, kCartTurnSprites[i]);
    for (int i = 0; i < kPosesOfDwarf; i++) poses_[i] = find_sprite(game, kDwarfPoses[i].sprite);
    mark(kSorted, &ThingType::sorted);
    mark(kBodies, &ThingType::casts);
    mark(kBodies, &ThingType::solid);
    mark(kShading, &ThingType::casts);
    mark(kPlaced, &ThingType::placed);
    mark(kHosts, &ThingType::hosts);
    mark(kBuilt, &ThingType::built);
    mark(kBreathing, &ThingType::breathes);
    mark(kStaying, &ThingType::stays);
    mark(kFinds, &ThingType::found);
    mark(kStatues, &ThingType::statue);
    mark(kFalling, &ThingType::falls);
    mark(kHeroes, &ThingType::hero);
    mark({"oFinalBossGate"}, &ThingType::seal);
    mark(kHeld, &ThingType::held);
    mark(kChains, &ThingType::strung);
    mark(kHovering, &ThingType::hovers);
    mark(kLast, &ThingType::last);
    mark(kFlying, &ThingType::flies);
    mark(kFollowing, &ThingType::follows);
    mark(kBosses, &ThingType::boss);
    mark(kArmed, &ThingType::armed);
    for (int form = 0; form < kForms; form++) {
        form_objects_[form] = find_object(game, kFormTable[form].object);
        mark({kFormTable[form].object}, &ThingType::solid);
    }
    for (const auto& [name, kind] : kKinds) {
        const int object = find_object(game, name);
        if (object >= 0) types_[static_cast<size_t>(object)].kind = kind;
    }
    for (const auto& [name, matter] : kMadeOf) {
        each_kind_of(find_object(game, name), [made = matter](ThingType& type) { type.matter = made; });
    }
    for (const auto& [name, clear, glow] : kClear) {
        each_kind_of(find_object(game, name), [through = clear, own = glow](ThingType& type) { type.clear = through, type.glow = own; });
    }
    for (const char* const name : kDrawnRound) each_kind_of(find_object(game, name), [](ThingType& type) { type.round = 0; });
    for (const auto& [name, own] : kKeeping) {
        each_kind_of(find_object(game, name), [kept = own](ThingType& type) { type.own = kept; });
    }
    for (const auto& [name, shown] : kSpirits) {
        each_kind_of(find_object(game, name), [most = shown](ThingType& type) { type.spirit = most, type.casts = type.breathes = false; });
    }
    for (const auto& [name, weighs] : kLifted) {
        each_kind_of(find_object(game, name), [heavy = weighs](ThingType& type) { type.weighs = heavy; });
    }
    for (const auto& [name, height] : kInFlight) {
        each_kind_of(find_object(game, name), [high = height](ThingType& type) { type.flight = high; });
    }
    for (ThingType& type : gear_types_) type.held = true;
    for (ThingType* const type : {&gear_types_[0], &gear_types_[1]}) type->armed = type->casts = true, type->matter = Matter::kVarnish;
    gear_types_[1].thick = 0;  // So little a thing would look as if it stood in a boot.
    gear_types_[2].lantern = true;
    gear_types_[2].matter = Matter::kFire;
    lantern_ = find_sprite(game, "sNovaLantern");
    flame_ = find_sprite(game, "sNovaLantern_Light");
    for (size_t sprite = 0; sprite < game.sprites.size(); sprite++) {
        for (const std::string_view name : kGearSprites) {
            if (game.sprites[sprite].name.compare(0, name.size(), name) == 0) gear_.push_back(static_cast<int>(sprite));
        }
    }
    static_assert(std::size(kShadowSprites) == kShadows);
    for (int i = 0; i < kShadows; i++) shadows_[i] = find_sprite(game, kShadowSprites[i].sprite);
    static_assert(std::size(kRippleSprites) == kRipples);
    for (int i = 0; i < kRipples; i++) ripples_[i] = find_sprite(game, kRippleSprites[i].sprite);
    for (int i = 0; i < kWallPictures; i++) hung_[i] = find_sprite(game, kWallPictureTable[i].sprite);
    for (int i = 0; i < kChestKinds; i++) chests_[i] = find_sprite(game, kChestTable[i].sprite);
    static_assert(std::size(kFloorSprites) == kPieces);
    for (int i = 0; i < kPieces; i++) floor_[i] = find_sprite(game, kFloorSprites[i].sprite);
    static_assert(std::size(kPushers) == kWays);
    for (int i = 0; i < kWays; i++) pushers_[i] = {find_sprite(game, kPushers[i].sprite), kPushers[i].middle, kPushers[i].foot};
}

// Goes through an object and all that descend from it.
template <typename Change>
void Things::each_kind_of(int ancestor, Change&& change) {
    for (size_t object = 0; ancestor >= 0 && object < types_.size(); object++) {
        if (world_.lists.is_a(static_cast<int>(object), ancestor)) change(types_[object]);
    }
}

template <size_t kCount>
void Things::mark(const char* const (&names)[kCount], bool ThingType::*what) {
    for (const char* name : names) each_kind_of(find_object(world_.game, name), [what](ThingType& type) { type.*what = true; });
}

Things::Piece Things::gear_of(const ThingType& type, int sprite) const {
    if (!type.hero || sprite < 0) return kItself;
    if (sprite == lantern_ || sprite == flame_) return sprite == flame_ ? kFlame : kLantern;
    return std::find(gear_.begin(), gear_.end(), sprite) != gear_.end() ? kGear : kItself;
}

bool Things::is_shadow(int sprite, double& half) const {
    for (int i = 0; i < kShadows; i++) {
        if (sprite != shadows_[i]) continue;
        half = kShadowSprites[i].half;
        return true;
    }
    return false;
}

bool Things::find_piece(const Instance& instance, FloorPiece& piece) const {
    constexpr float kLights = 3;  // pictures of a warp until its light is where it began
    const int* const found = std::find(std::begin(floor_), std::end(floor_), instance.sprite);
    if (found == std::end(floor_) || instance.sprite < 0) return false;
    piece.kind = kFloorSprites[found - floor_].kind;
    const float picture = std::max(instance.image_index, 0.0f);
    if (piece.kind == GroundStyle::kSwitch && picture >= 1) piece.kind = GroundStyle::kSwitchDown;
    piece.phase = piece.kind == GroundStyle::kWarp ? std::fmod(picture / kLights, 1.0f) : std::fmod(picture, 8.0f);
    const Size size = size_of(instance);
    const float left = static_cast<float>(instance.x - size.left), top = static_cast<float>(instance.y - size.top);
    piece.part = {left, top, left + static_cast<float>(size.width), top + static_cast<float>(size.height)};
    return true;
}

bool Things::is_ripple(int sprite) const { return std::find(std::begin(ripples_), std::end(ripples_), sprite) != std::end(ripples_); }

void Things::set_wading(int ripple, double y, Stand& stand) const {
    constexpr double kLeast = 4, kMost = 7;
    const SpriteFacts* const facts = world_.sprites.find(ripple);
    if (!facts) return;
    stand.wading.deep = std::clamp(stand.spot.foot - (y - facts->origin_y + facts->height * 0.5), kLeast, kMost);
    stand.wading.liquid = kRippleSprites[std::find(std::begin(ripples_), std::end(ripples_), ripple) - std::begin(ripples_)].liquid;
}

}  // namespace beyond
