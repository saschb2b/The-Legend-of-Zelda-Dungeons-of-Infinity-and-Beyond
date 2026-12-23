#include "view/things.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/read.h"
#include "view/relief.h"
#include "view/rooms.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr const char* kLevelNames[kLevels] = {"Objs_Lower", "ObjsHigher_Lower", "Objs_Upper", "ObjsHigher_Upper", "ObjsHighest"};
constexpr double kDepths[kLevels] = {1600, 1500, 600, 400, 100};
enum { kFloorLower, kFloorUpper, kFloorBoth };  // as the game counts them

// The game draws these itself, in the order of their position.
constexpr const char* kSorted[] = {"oLink", "oEnemy", "oSword", "oItem", "oBomb", "oShopKeeper", "oHeartGuy", "oArcades", "oNPC", "oEffects",
                                   "oZora"};
constexpr const char* kSkies[] = {"oStarfield"};
constexpr const char* kFloor[] = {"oRainDrop", "oRainSplash", "oLeaf_Outside", "oCrystalEnd", "oEnemy_RollingSpike"};
constexpr const char* kPainted[] = {"oHookshot", "oEnemy_Pikit_Tongue", "oPushBlock", "oWallLight", "oMovingFloor", "oWarp", "oFloorSwitch",
                                    "oStoreSign", "oCurtain", "oBoss_Lanmola_Dirt1", "oBoss_Lanmola_Dirt2", "oDelavantDirt", "oCoal"};
constexpr const char* kFalls[] = {"oWaterfall"};
constexpr const char* kCovers[] = {"oChessBoard"};
constexpr const char* kSorters[] = {"oDepthDrawObjs"};
// These throw a shadow on the floor. Lights, projectiles and effects do not.
constexpr const char* kBodies[] = {"oLink", "oEnemy", "oNPC", "oShopKeeper", "oHeartGuy", "oDeadHungryGuy", "oPickupObj", "oItem", "oArcades",
                                   "oSign", "oTorch", "oGemRock", "oPrisoner", "oFairy_Queen", "oTreasureLarge", "oSaveTent", "oPopMachine"};
constexpr const char* kShining[] = {"oTorch", "oLampFlame", "oMineFire", "oSaveTentFire", "oFireEffect", "oRodFireEffect", "oFireTower", "oIceTower",
                                    "oFireIceTower", "oBombExplosion", "oExplosion_Large", "oExplosionLight", "oEnemy_Zirro_BombExplosion",
                                    "oBoss_Armos_Explosion", "oFairy_Health", "oFairy_Queen", "oItem_Fairy", "oItem_Magic", "oItem_Magic_Large",
                                    "oItem_Crystal", "oBossHeartCrystal", "oCrystalEnd", "oEnemy_Fireball", "oEnemy_Fireball2", "oEnemy_Bubble", "oBeam",
                                    "oBeamosHit", "oCaneBeam", "oCaneBeamTail", "oCaneBeamHit", "oRodBeam", "oRodBeamTail", "oSwordBeam",
                                    "oSwordBeam_Effect", "oSwordBeamHit", "oSparkle", "oSparkle2", "oRedBall", "oRedBallTail", "oWallLight",
                                    "oAghanim_EnergyBall", "oAghanim_EnergyBall_Trail", "oAghanim_MorphBall", "oAghanim_NewBlueBall", "oStarfield"};
constexpr const char* kFalling[] = {"oRainDrop", "oRainSplash", "oLeaf_Outside"};
constexpr const char* kLifted[] = {"oPickupObj"};
constexpr const char* kHeld[] = {"oSword", "oHookshot"};
// Shots, what they leave behind them, and where they hit.
constexpr const char* kFlying[] = {"oProjectile", "oWallHit", "oSwordBeam_Effect", "oSwordBeamHit", "oCaneBeamTail", "oCaneBeamHit", "oRodBeamTail",
                                   "oRodFireEffect", "oFireEffect", "oBeamosHit", "oRock_Explosion", "oPotExplosion", "oRedBallTail",
                                   "oAghanim_EnergyBall_Trail"};
constexpr const char* kPlaced[] = {"oItem", "oGemRock", "oBook", "oNovaFoodBag", "oStoreSign", "oNPC_OldLady", "oVillager_SleepingMan",
                                   "oTombSkeleton", "oRodCharger"};

}  // namespace

Things::Things(World& world, const RoomModels& rooms)
    : world_(world), rooms_(rooms), foot_(world.memory.names.number("y_base")), width_(world.memory.names.number("W")),
      height_(world.memory.names.number("H")), floor_(world.memory.names.number("FloorLevel")), state_(world.memory.names.number("State")),
      types_(world.game.objects.size()) {
    link_ = find_object(world.game, "oLink");
    camera_ = find_object(world.game, "oCamera");
    renderer_ = find_object(world.game, "oRender");
    intro_ = find_object(world.game, "oIntro");
    fairy_queen_ = find_object(world.game, "oFairy_Queen");
    mark(kSorted, &ThingType::sorted);
    mark(kBodies, &ThingType::casts);
    mark(kPlaced, &ThingType::placed);
    mark(kShining, &ThingType::shines);
    mark(kFalling, &ThingType::falls);
    mark(kLifted, &ThingType::lifted);
    mark(kHeld, &ThingType::held);
    mark(kFlying, &ThingType::flies);
    set_kind(kSkies, ThingType::kSky);
    set_kind(kFloor, ThingType::kFloor);
    set_kind(kPainted, ThingType::kPainted);
    set_kind(kFalls, ThingType::kFall);
    set_kind(kCovers, ThingType::kCover);
    set_kind(kSorters, ThingType::kSorter);
}

// These count for an object and its descendants, the kinds only for the object itself.
template <size_t kCount>
void Things::mark(const char* const (&names)[kCount], bool ThingType::*what) {
    for (const char* name : names) {
        const int ancestor = find_object(world_.game, name);
        for (size_t object = 0; ancestor >= 0 && object < types_.size(); object++) {
            if (world_.lists.is_a(static_cast<int>(object), ancestor)) types_[object].*what = true;
        }
    }
}

template <size_t kCount>
void Things::set_kind(const char* const (&names)[kCount], ThingType::Kind kind) {
    for (const char* name : names) {
        const int object = find_object(world_.game, name);
        if (object >= 0) types_[static_cast<size_t>(object)].kind = kind;
    }
}

void Things::begin() {
    flights_.erase(std::remove_if(flights_.begin(), flights_.end(), [](const Flight& flight) { return !flight.seen; }), flights_.end());
    for (Flight& flight : flights_) flight.seen = false;
    for (int level = 0; level < kLevels; level++) levels_[level] = world_.layers.find(kLevelNames[level]);
    floors_[0] = world_.layers.find("ObjsFloor_Lower");
    floors_[1] = world_.layers.find("ObjsFloor_Upper");
}

// Which layer of objects a thing belongs to, -1 for none. Effects that are placed by their depth alone join the layer beside them,
// still in front of or behind everything there.
int Things::level_of(const Instance& instance, const Layer& layer) const {
    for (int level = 0; level < kLevels; level++) {
        if (layer.name.empty() ? std::fabs(instance.depth - kDepths[level]) <= 30 : &layer == levels_[level]) return level;
    }
    // A chest's item and the Fairy Queen come from above all layers.
    if (instance.depth == 0 && (type_of(instance).sorted || instance.object == fairy_queen_)) return kLevelHighest;
    return -1;
}

// Which floor a thing belongs to. Above the upper one the layer does not say it: effects, jumping creatures and items from chests of
// both are there, and what flies. The game's own number is only sure for the lower one.
int Things::floor_of(Instance& instance, int level) const {
    if (level <= kLevelUpper) return level < kLevelUpper ? kFloorLower : kFloorUpper;
    return read_whole(instance.find(floor_), kFloorBoth) == kFloorLower ? kFloorLower : kFloorBoth;
}

// What flies from one floor to the other does not jump to its height.
double Things::glide(int instance, double height) {
    constexpr double kPace = 1.5;
    const auto found = std::find_if(flights_.begin(), flights_.end(), [&](const Flight& flight) { return flight.instance == instance; });
    if (found == flights_.end()) {
        flights_.push_back({instance, height, true});
        return height;
    }
    found->seen = true;
    return found->height = std::clamp(height, found->height - kPace, found->height + kPace);
}

Things::Size Things::size_of(const Instance& instance) const {
    const SpriteFacts* const sprite = world_.sprites.find(instance.sprite);
    if (!sprite) return {};
    const double across = instance.image_xscale, down = instance.image_yscale;
    return {std::fabs(sprite->width * across), std::fabs(sprite->height * down),
            across < 0 ? (sprite->origin_x - sprite->width) * across : sprite->origin_x * across,
            down < 0 ? (sprite->origin_y - sprite->height) * down : sprite->origin_y * down};
}

double Things::height_of(const ThingType& type, double x, double y, bool low) const {
    const double height = rooms_.height_at(x, y, low);
    if (!type.flies || type.held) return height;
    // The camera looks over a wall that rises to the south, and would not see what is behind it.
    constexpr double kThick = 3 * kTile;
    if (rooms_.height_at(x, y - kThick, low) < height) return height;
    if (!low) return std::min(height, 0.0);
    return rooms_.cell_at(x, y) & kCellUnder ? kLowerFloor : height;
}

// What the player carries moves with them, though by its own account it still stands where it was. Everything else holds itself.
Instance* Things::holder_of(Instance& instance) const {
    constexpr int kCarried = 2;
    const ThingType& type = type_of(instance);
    Instance* const link = type.held || (type.lifted && read_whole(instance.find(state_), 0) == kCarried) ? world_.first(link_) : nullptr;
    return link ? link : &instance;
}

// How far a figure reaches below the origin of its sprite. What the picture has below that is empty.
double Things::drawn_below(const Instance& instance) const {
    const size_t number = static_cast<size_t>(instance.sprite);
    if (number >= world_.game.sprites.size()) return 1;  // only Link's pictures are made by the game itself
    const Game::Sprite& sprite = world_.game.sprites[number];
    const auto reaches = [&](size_t picture) -> double {
        const Game::TextureItem& item = world_.game.texture_items[static_cast<size_t>(sprite.pictures[picture])];
        return item.target_y + item.target_height - item.empty_bottom - sprite.origin_y;
    };
    const double now = reaches(static_cast<size_t>(std::max(instance.image_index, 0.0f)) % sprite.pictures.size());
    double lowest = now;
    for (size_t i = 0; i < sprite.pictures.size(); i++) lowest = std::max(lowest, reaches(i));
    // A foot that is lifted for a moment does not lift the shadow.
    return (lowest - now <= 1 ? lowest : now) * std::fabs(instance.image_yscale);
}

bool Things::find_stand(Instance& instance, const Layer& layer, Stand& stand) {
    const ThingType& type = type_of(instance);
    stand.type = &type;
    stand.object = instance.object;
    stand.x = instance.x;
    stand.y = instance.y;
    if (type.kind == ThingType::kSky) {
        stand.level = kLevelLower;
        stand.low = true;
        stand.spot = {0, kLowerFloor, 0, -std::numeric_limits<double>::infinity()};
        return true;
    }
    int level = level_of(instance, layer);
    // What lies on the floor belongs to its picture, unless it is on scenery.
    const bool flat = level < 0;
    if (flat && type.placed) level = &layer == floors_[0] ? kLevelLower : &layer == floors_[1] ? kLevelUpper : -1;
    if (level < 0) return false;

    Instance& holder = *holder_of(instance);
    // The row of the floor on which it stands or over which it flies.
    double foot = read_number(holder.find(foot_), holder.y), order = foot, middle = type.held ? holder.x : instance.x, below = 0;
    const double above = foot - instance.y;  // the floor
    const Size size = size_of(instance);
    if (size.height > 0 && !type.held) {
        // Blocks and signs are placed by their upper left corner, a few creatures by their middle.
        below = size.height - size.top;
        if (size.top * 2 < size.height) {
            foot += below;
            below = 0;
            if (!type.sorted) order = foot;
        }
        if (size.left * 4 < size.width) middle += size.width / 2 - size.left;
    }
    if (type.kind == ThingType::kFall) {
        middle = instance.x + read_number(instance.find(width_), size.width) / 2;
        foot = order = instance.y + read_number(instance.find(height_), size.height);
        below = 0;
    }
    if (layer.name.empty()) order += (kDepths[level] - instance.depth) * 100;
    if (holder.object == link_) order -= 1;  // the game's own list, too, has him a row further back
    stand.level = level;
    stand.below = std::clamp(std::min(below, drawn_below(instance)) - above, 0.0, Stand::kMostBelow);
    stand.middle = middle;
    const int floor = type.kind == ThingType::kFall ? kFloorLower : floor_of(instance, level);
    stand.low = floor == kFloorLower || (floor == kFloorBoth && rooms_.is_low(middle, foot));
    stand.raised = rooms_.find_spot(middle, foot + below - 2, stand.low, stand.spot) && (type.placed || stand.spot.step);
    if (!stand.raised) {
        const double height = height_of(type, middle, foot, stand.low);
        // What flies over a table is in front of it.
        Spot table;
        if (rooms_.find_spot(middle, foot - 1, stand.low, table) && !table.wall) order = std::max(order, table.order);
        stand.spot = {foot, floor == kFloorBoth ? glide(instance.id, height) : height, foot, order};
    }
    // The game draws a spot under whatever flies. A shadow somewhere else would be one too many.
    if (type.casts && type.kind == ThingType::kStanding && !stand.raised && rooms_.has_floor(middle, foot)) {
        stand.casts = std::clamp(static_cast<float>(16 - above) / 10, 0.0f, 1.0f);
    }
    return !flat || stand.raised;
}

}  // namespace beyond
