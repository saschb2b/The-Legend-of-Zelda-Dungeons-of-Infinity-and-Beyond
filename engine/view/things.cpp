#include "view/things.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "view/all_around.h"
#include "view/arcade_fair.h"
#include "view/arcade_machines.h"
#include "view/chest_motion.h"
#include "view/pots.h"
#include "view/pumpkin_form.h"
#include "view/read.h"
#include "view/screen_light.h"
#include "view/solid_things.h"
#include "view/still_things.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr const char* kLevelNames[kLevels] = {"Objs_Lower", "ObjsHigher_Lower", "Objs_Upper", "ObjsHigher_Upper", "ObjsHighest"};
constexpr double kDepths[kLevels] = {1600, 1500, 600, 400, 100};
constexpr int kBlow = 10;  // EnemyState.KnockBack in __Enemies
enum { kFloorLower, kFloorUpper, kFloorBoth };  // as the game counts them

// Whether what is in the air has something below that it could land on: only over a hole it has no mark.
bool can_land(const RoomModels& rooms, double x, double y) { return rooms.has_floor(x, y) || rooms.is_wall(x, y) || rooms.has_liquid(x, y); }
}  // namespace

void Things::begin(int passed) {
    passed_ = passed;
    gliding_.erase(std::remove_if(gliding_.begin(), gliding_.end(), [](const Gliding& one) { return !one.seen; }), gliding_.end());
    for (Gliding& one : gliding_) one.seen = false;
    rings_.erase(std::remove_if(rings_.begin(), rings_.end(), [](const Ring& one) { return !one.seen; }), rings_.end());
    for (Ring& one : rings_) one.seen = false;
    for (int level = 0; level < kLevels; level++) levels_[level] = world_.layers.find(kLevelNames[level]);
    floors_[0] = world_.layers.find("ObjsFloor_Lower");
    floors_[1] = world_.layers.find("ObjsFloor_Upper");
    doors_[0] = world_.layers.find("ObjsDoors_Lower");
    doors_[1] = world_.layers.find("ObjsDoors_Upper");
    pieces_.clear();
    held_up_ = find_held_up();
}

double Things::read(Instance& instance, Name name, double otherwise) const { return read_number(instance.find(name), otherwise); }

const PotForm& Things::pot_from(double x, double y) {
    const int floor = rooms_.floor(), name = PotForm::name_of(x, y);
    if (!pots_.empty() && pots_.front().floor != floor) pots_.clear();
    const auto found = std::find_if(pots_.begin(), pots_.end(), [&](const PotForm& pot) { return pot.name == name; });
    if (found != pots_.end()) return *found;
    pots_.push_back(PotForm::of(floor, x, y));
    return pots_.back();
}

// What runs on a machine of the arcade and how that is painted, or what lies in it (SolidPlace::scene). -1 for anything else
int Things::inside_of(Instance& instance, ThingShape shape) const {
    const auto number = [&](Name name, int otherwise) { return static_cast<int>(read(instance, name, otherwise)); };
    switch (shape) {
        case ThingShape::kClawMachine: return std::clamp(number(known_.prizes, 0), 0, kMostPrizes);
        case ThingShape::kDanceStage: return ArcadeScenes::kDance;
        case ThingShape::kRacer: return ArcadeScenes::kRace + std::clamp(static_cast<int>(instance.image_index), 0, ArcadeScenes::kRaces - 1);
        case ThingShape::kRoundTable:
        case ThingShape::kSmallTable: return ArcadeScenes::kEggs;
        case ThingShape::kCabinet:
        case ThingShape::kPokerCabinet:
        case ThingShape::kTelevision: {
            const int scene = games_.of(number(known_.screen, -1));
            // Two of those that one plays are painted like the turquoise one and the green one.
            const int look = number(known_.front, scene == ArcadeScenes::kRobots ? 0 : scene == ArcadeScenes::kMoth ? ArcadeScenes::kMothLook : 3);
            return scene == ArcadeScenes::kNone ? -1 : scene | std::clamp(look, 0, ArcadeScenes::kLooks - 1) << 4;
        }
        default: return -1;
    }
}

// What falls out of such a machine
int Things::screen_of(const Instance& instance, ThingShape shape, int inside) {
    const auto look = [&](int first, int end) { return std::clamp(first + static_cast<int>(instance.image_index), first, end - 1); };
    switch (shape) {
        case ThingShape::kPinball: return look(ArcadeScenes::kPinball, ArcadeScenes::kRain);
        case ThingShape::kBallRain: return look(ArcadeScenes::kRain, ArcadeScenes::kPicture);
        case ThingShape::kBellTower: return inside < 1 ? -1 : ArcadeScenes::kFields + std::min(inside, ArcadeScenes::kFieldLights) - 1;  // that of the last field
        case ThingShape::kTowerBell: return ArcadeScenes::kLights - 1;
        default: return !ScreenLight::glass_of(shape) ? -1 : inside < 0 ? static_cast<int>(ArcadeScenes::kPicture) : inside & 15;
    }
}

// Which layer of objects a thing belongs to, -1 for none. Effects that are placed by their depth alone join the layer beside them,
// still in front of or behind everything there.
int Things::level_of(const Instance& instance, const Layer& layer) const {
    if (type_of(instance).last) return kLevelHighest;
    for (int level = 0; level < kLevels; level++) {
        if (layer.name.empty() ? std::fabs(instance.depth - kDepths[level]) <= 30 : &layer == levels_[level]) return level;
    }
    // A chest's item and the Fairy Queen come from above all layers.
    if (instance.depth == 0 && (type_of(instance).sorted || instance.object == fairy_queen_)) return kLevelHighest;
    // So do the stars around the pendant that brings the player back, and its pieces.
    if (layer.name.empty() && instance.depth < kDepths[kLevelHighest] && death_ >= 0 && world_.first(death_)) return kLevelHighest;
    // The game paints pots, chests and switches onto the floor, and to the north also a rod in his hand and an arrow that has just left the
    // bow. Here nothing of that lies.
    const ThingType& type = type_of(instance);
    if (!type.solid && !type.held && type.flight <= 0) return -1;
    return &layer == floors_[0] || &layer == doors_[0] ? kLevelLower : &layer == floors_[1] || &layer == doors_[1] ? kLevelUpper : -1;
}

// Which floor a thing belongs to. Above the upper one the layer does not say it: effects, jumping creatures and items from chests of
// both are there, and what flies. The game's own number is only sure for the lower one.
int Things::floor_of(Instance& instance, int level) const {
    if (level <= kLevelUpper) return level < kLevelUpper ? kFloorLower : kFloorUpper;
    return read_whole(instance.find(known_.floor), kFloorBoth) == kFloorLower ? kFloorLower : kFloorBoth;
}

bool Things::is_on_lower(Instance& instance) const {
    const Layer* const layer = world_.layers.find(instance.lies_on);
    const int level = layer ? level_of(instance, *layer) : -1;
    return level >= 0 && floor_of(instance, level) == kFloorLower;
}

// What flies from one floor to the other does not jump to its height, a statue does not wake up at once, and the lid of a chest swings.
double Things::glide(const Instance& instance, Slow what, double to) {
    constexpr double kPaces[] = {1.5, 0.04, 1};
    const double pace = kPaces[what] * passed_;
    const auto found = std::find_if(gliding_.begin(), gliding_.end(), [&](const Gliding& one) { return one.instance == instance.id && one.what == what; });
    if (found == gliding_.end()) {
        gliding_.push_back({instance.id, what, to, true});
        return to;
    }
    found->seen = true;
    return found->value = std::clamp(to, found->value - pace, found->value + pace);
}

int Things::raised(const Instance& ring, double picture) {
    auto found = std::find_if(rings_.begin(), rings_.end(), [&](const Ring& one) { return one.instance == ring.id; });
    if (found == rings_.end()) {
        found = rings_.insert(rings_.end(), {ring.id, {}, true});
        found->rising.begin(picture);
    }
    found->seen = true;
    found->rising.go_on(picture, passed_);
    return found->rising.raised();
}

Things::Size Things::size_of(const Instance& instance) const {
    const SpriteFacts* const sprite = world_.sprites.find(instance.sprite);
    if (!sprite) return {};
    const double across = instance.image_xscale, down = instance.image_yscale;
    return {std::fabs(sprite->width * across), std::fabs(sprite->height * down),
            across < 0 ? (sprite->origin_x - sprite->width) * across : sprite->origin_x * across,
            down < 0 ? (sprite->origin_y - sprite->height) * down : sprite->origin_y * down};
}

bool Things::is_out_of_sight(const Instance& instance, const Layer& layer) const {
    if (!type_of(instance).placed) return false;
    const Rectangle part = drawn_part(instance);
    const float x = static_cast<float>(instance.x), y = static_cast<float>(instance.y);
    const Rectangle shown = {x + part.left, y + part.top, x + part.right, y + part.bottom};
    bool is_hidden = rooms_.hides(shown, layer.depth);
    world_.lists.each(waterfall_, [&](Instance& water) {
        const Layer* const own = world_.layers.find(water.lies_on);
        const Fall fall = fall_of(water);
        is_hidden = is_hidden || (own && own->depth < layer.depth && shown.left >= fall.x && shown.right <= fall.x + fall.wide && shown.top >= fall.y && shown.bottom <= fall.y + fall.tall);
    });
    return is_hidden;
}

// The part of an instance's picture that has pixels, from its place.
Rectangle Things::drawn_part(const Instance& instance) const {
    const size_t number = static_cast<size_t>(instance.sprite);
    if (number >= world_.game.sprites.size()) return {-7, -22, 7, 1};  // only Link's pictures are made by the game itself
    const Game::Sprite& sprite = world_.game.sprites[number];
    const auto part_of = [&](size_t picture) -> Rectangle {
        const Game::TextureItem& item = world_.game.texture_items[static_cast<size_t>(sprite.pictures[picture])];
        const int left = item.target_x + item.empty_left - sprite.origin_x, top = item.target_y + item.empty_top - sprite.origin_y;
        const int right = item.target_x + item.target_width - item.empty_right - sprite.origin_x;
        const int bottom = item.target_y + item.target_height - item.empty_bottom - sprite.origin_y;
        return {static_cast<float>(left), static_cast<float>(top), static_cast<float>(right), static_cast<float>(bottom)};
    };
    Rectangle part = part_of(static_cast<size_t>(std::max(instance.image_index, 0.0f)) % sprite.pictures.size());
    // A foot that is lifted for a moment does not lift the shadow.
    float lowest = part.bottom;
    for (size_t i = 0; i < sprite.pictures.size(); i++) lowest = std::max(lowest, part_of(i).bottom);
    if (lowest - part.bottom <= 1) part.bottom = lowest;
    const float across = static_cast<float>(instance.image_xscale), down = static_cast<float>(instance.image_yscale);
    part = {part.left * across, part.top * down, part.right * across, part.bottom * down};
    return {std::min(part.left, part.right), std::min(part.top, part.bottom), std::max(part.left, part.right), std::max(part.top, part.bottom)};
}

constexpr int kPickUp = 1, kPickedUp = 2, kThrow = 3;  // what a pot does (PickupObjState in __PickupObj.gml)

// From the step on in which the player lifts it, until it flies
bool Things::is_in_hands(Instance& instance) const {
    if (type_of(instance).weighs <= 0) return false;
    constexpr double kNoWord = -1;
    const double chicken = read(instance, known_.picked_up, kNoWord), state = read(instance, known_.state);
    return chicken == kNoWord ? state >= kPickUp && state <= kThrow : chicken > 0.5;
}

const Stand* find_hero(const std::vector<Stand>& stands, int hero) {
    const auto found = std::find_if(stands.begin(), stands.end(), [&](const Stand& stand) { return stand.type->hero && (hero < 0 || stand.hero == hero); });
    return found == stands.end() ? nullptr : &*found;
}

const Stand* find_hero_of(const std::vector<Stand>& stands, const Stand& thing) {
    if (thing.hero >= 0) return find_hero(stands, thing.hero);
    const Stand* nearest = nullptr;
    double least = 0;
    for (const Stand& stand : stands) {
        if (!stand.type->hero || (nearest && nearest->hero == stand.hero)) continue;
        const double far = std::hypot(stand.middle - thing.middle, stand.spot.y - thing.spot.y);
        if (!nearest || far < least) nearest = &stand, least = far;
    }
    return nearest;
}

HeroGear Things::gear() const { return hero_sprites_.gear(world_.scripts.globals(), world_.party); }

// What he has bought or been given he holds over his head. The game only draws it there, and its foot is where it lay until then. Today's eye sees no difference, but one that
// goes around him sees it stand on the floor behind him.
constexpr int kHoldsUp = 9;  // LinkState

void Things::lay_in_fist(Instance& instance, int hero, Stand& stand) const {
    const bool is_tool = instance.object == cane_ || instance.object == hookshot_ || (instance.object == boomerang_ && read(instance, known_.thrown) < 0.5);
    Instance* const link = world_.first(link_);
    const bool is_find = link && read_whole(link->find(known_.state), -1) == kHoldsUp && read_whole(link->find(known_.holds), 0) == instance.id;
    if (is_find) stand.middle = link->x;
    if (is_tool || is_find) stand.in_fist = static_cast<int8_t>(hero);
}

int Things::find_held_up() const {
    Instance* const link = AllAround::is_on() ? world_.first(link_) : nullptr;
    return link && read_whole(link->find(known_.state), -1) == kHoldsUp ? std::max(read_whole(link->find(known_.holds), 0), 0) : 0;
}

// What the player carries moves with them, though by its own account it still stands where it was. Everything else holds itself.
Instance* Things::holder_of(Instance& instance) const {
    Instance* const link = type_of(instance).held || is_in_hands(instance) || instance.id == held_up_ ? world_.first(link_) : nullptr;
    return link ? link : &instance;
}

// Where the game has laid it, until somebody lifts or breaks the pot.
bool Things::is_under_pot(const Instance& instance) const {
    bool found = false;
    world_.lists.each(pot_, [&](Instance& pot) {
        const double across = pot.x - instance.x, down = pot.y - instance.y;
        found = found || (across > 0 && across < 16 && down > 0 && down < 16 && read(pot, known_.state) < kPickedUp);
    });
    return found;
}

bool Things::find_stand(Instance& instance, const Layer& layer, Stand& stand) {
    const ThingType& type = type_of(instance);
    stand.type = &type;
    stand.object = instance.object;
    stand.instance = instance.id;
    stand.x = instance.x;
    stand.y = instance.y;
    stand.start = {static_cast<double>(instance.xstart), static_cast<double>(instance.ystart)};
    if (type.kind == ThingType::kSky) {
        stand.level = kLevelLower;
        stand.low = true;
        stand.spot = {0, kLowerFloor, 0, -std::numeric_limits<double>::infinity()};
        return true;
    }
    if (const WallPicture* const picture = hung_as(instance)) {
        const Size size = size_of(instance);
        WallFrame frame;
        stand.hung = picture;
        stand.level = kLevelUpper;
        stand.middle = instance.x;
        stand.spot = {instance.y, 0, instance.y, instance.y};
        return rooms_.find_hung(*picture, instance.x - size.left, instance.y - size.top, frame) != nullptr;
    }
    int level = level_of(instance, layer);
    // What lies on the floor belongs to its picture, unless it is on scenery. So do blocks that are sunk into it.
    const bool flat = level < 0;
    if (flat && type.placed) level = &layer == floors_[0] ? kLevelLower : &layer == floors_[1] || &layer == doors_[1] ? kLevelUpper : -1;
    if (level < 0 || (instance.object == ring_ && low_walls_.picture(instance) < 1)) return false;

    // `foot` is the row of the floor on which it stands or over which it flies, `end` the lowest row of its picture that touches it there.
    Instance& holder = *holder_of(instance);
    double foot = read(holder, known_.foot, holder.y), order = foot, end = foot, middle = type.held ? holder.x : instance.x;
    const Size size = size_of(instance);
    const bool is_held_up = instance.id == held_up_;
    if ((size.height > 0 || type.hero) && !type.held) {  // The hero of the title has no sprite (NovaVista_DrawHero)
        constexpr double kMostBelow = 14;
        const double bottom = drawn_part(instance).bottom;
        // Blocks and signs are placed by their upper left corner, a few creatures by their middle.
        if (size.top * 2 < size.height && !is_held_up) {
            foot += bottom;
            end = foot;
            if (!type.sorted) order = foot;
        } else {
            end += std::clamp(instance.y + bottom - foot, 0.0, kMostBelow);
        }
        if (size.left * 4 < size.width) middle += size.width / 2 - size.left;
    }
    if (layer.name.empty()) order += (kDepths[level] - instance.depth) * 100;
    if (holder.object == link_) order -= 1;  // the game's own list, too, has him a row further back
    stand.borne = &holder != &instance;
    if (is_held_up) stand.in_hands = 1;
    if (type.held && (&layer == doors_[0] || &layer == doors_[1])) order -= 0.5;  // that rod is behind him
    stand.level = level;
    stand.middle = middle;
    const int floor = floor_of(instance, level);
    const RoomModel* const room = rooms_.room_at(middle, foot);
    // A ghost belongs to the upper floor, which brings him over everything in the flat picture, even where there is only the lower one.
    const bool is_over_none = type.spirit > 0 && room && room->relief.tall;
    if (is_over_none) stand.level = kLevelLower;
    stand.low = is_over_none || floor == kFloorLower || (floor == kFloorBoth && rooms_.is_low(middle, foot));
    stand.tall = stand.low && room && room->relief.tall;

    if (instance.object == house_door_ && rooms_.is_dark(middle, instance.y + 1)) return false;  // the game shows no door there either
    // A sign hangs on a house, and a switch lies on the plate of a pot.
    const bool painted = type.kind == ThingType::kPainted;
    stand.raised = painted && type.placed && rooms_.find_roof(middle, end - 2, stand.spot);
    if (!stand.raised) stand.raised = rooms_.find_spot(middle, end - 2, stand.low, stand.spot) && (stand.spot.step || (type.placed && !painted));
    if (stand.raised) {
        if (stand.spot.foot == end - 2) stand.spot.foot += 2, stand.spot.y += 2;
        const double rise = stand.spot.z - (stand.low ? kLowerFloor : 0);
        stand.flat = rise > 0 && rise < Stand::kFlat;  // 0: before something that stands
        stand.casts = stand.flat && type.casts && type.kind == ThingType::kStanding;
        return true;
    }
    if (flat) return false;
    stand.spot = {end, stand.low ? kLowerFloor : 0, end, order};
    // He rides a cucco in the arcade, and has nothing below him that he could stand on.
    if (const double up = type.hero ? read(instance, known_.up) : 0; up > 0) {
        stand.spot.z += up;
        stand.raised = true;
        return true;
    }
    if (!type.stays) stand.gate = rooms_.find_way(middle, foot, stand.inside);
    if (stand.gate && AllAround::is_on()) {
        Walls::Place drawn;
        if (stand.gate->is_wall_at(stand.inside)) stand.gate = nullptr;
        else stand_off(type, foot, end, stand, drawn);
    }
    // The picture of a hole in a wall is not cut out, so he is drawn over it.
    if (stand.gate && stand.gate->hole) stand.spot.order = std::max(order, stand.gate->y + Door::kDeep + 2);
    if (!stand.gate) {
        place(type, foot, end, stand);
        if (floor == kFloorBoth) stand.spot.z = glide(instance, kHeight, stand.spot.z);
        // What flies over a table is in front of it.
        Spot table;
        if (rooms_.find_spot(middle, foot - 1, stand.low, table) && !table.wall) stand.spot.order = std::max(order, table.order);
        if (type.held && size.height > 0) stand.spot.order = std::max(stand.spot.order, order_over(instance, stand.low));
    }
    stand.casts = type.casts && type.kind == ThingType::kStanding && rooms_.has_floor(middle, foot);
    return true;
}

// That of the scenery which its picture covers: a sword swings over the table beside the player.
double Things::order_over(const Instance& instance, bool lower) const {
    const Rectangle part = drawn_part(instance);
    double order = -std::numeric_limits<double>::infinity();
    for (const float x : {part.left, part.right}) {
        for (const float y : {part.top, part.bottom}) {
            Spot spot;
            if (rooms_.find_spot(instance.x + x, instance.y + y, lower, spot)) order = std::max(order, spot.order);
        }
    }
    return order;
}

// For an eye behind him he is no nearer to a wall than half of him is wide, nor to anything else that his feet touch. What he has on him or in his hands goes with him: as far
// as he does, and not by its own place.
bool Things::stand_off(const ThingType& type, double foot, double end, Stand& stand, Walls::Place& off) const {
    if (!AllAround::is_on() || !(type.hero || stand.borne)) return false;
    Instance* const link = stand.borne ? world_.first(link_) : nullptr;
    const double x = link ? link->x : stand.middle, y = link ? read(*link, known_.foot, link->y) : foot;
    off = {x, y - off_, stand.low ? kLowerFloor : 0};
    if (!rooms_.stand_off(x, y - off_, stand.low, off) && off_ <= 0) return false;
    stand.spot.y = end + off.y - y;
    stand.spot.aside = off.x - x;
    return true;
}

// On the floor, or on a wall where the flat picture shows it. What flies stays as high as it flew when it hits a wall, and does not
// climb it. Only the walls south of a floor lift it, since the camera would not see what is behind them.
void Things::place(const ThingType& type, double foot, double end, Stand& stand) const {
    const bool flies = type.flies && !type.held;
    Walls::Place at, base;
    const bool is_on_wall = rooms_.find_place(stand.middle, foot, stand.low, at);
    if (stand_off(type, foot, end, stand, base)) {
        if (is_on_wall) stand.spot.z = base.z;
        if (is_on_wall) return;
    } else if (is_on_wall) {
        // An enemy crossing a wall stays behind its stones. Projecting it on the wall lifts it up to the coping.
        if (AllAround::is_on() && type.stays) return;
        if (flies && rooms_.find_foot(stand.middle, foot, stand.low, base) && base.y >= foot) at = base;
        stand.spot.y = at.y + end - foot;
        stand.spot.z = at.z;
        stand.spot.aside = at.x - stand.middle;
        return;
    }
    const double height = rooms_.height_at(stand.middle, foot, stand.low), floor = stand.low ? kLowerFloor : 0;
    constexpr double kThick = 3 * kTile;
    const bool climbs = flies && height > floor && rooms_.height_at(stand.middle, foot - kThick, stand.low) >= height;
    stand.spot.z = climbs && !rooms_.is_on_stairs(stand.middle, foot) ? floor : height;
    if (!flies) stand.spot.z += rooms_.ground_at(stand.middle, foot, stand.low);
}

int Things::find_guest(Instance& instance, const Stand& host, Stand& guest) const {
    if (!type_of(instance).hosts) return -1;
    double middle = instance.x, foot = read(instance, known_.player_foot, instance.y) + 1;
    int sprite = read_whole(instance.find(known_.player), -1);
    if (instance.object == turn_) {
        const Cutting dwarf = cut_at_switch(instance);
        sprite = dwarf.sprite < 0 ? -1 : instance.sprite;
        middle = dwarf.x + dwarf.wide / 2.0;
        foot = dwarf.y + dwarf.tall;
    } else if (instance.object == cart_) {
        // At a switch the cart changes its direction, and nobody is there.
        sprite = read(instance, known_.leaves) > 0.5 ? -1 : read_whole(instance.find(known_.pusher), -1);
        const Pusher* const pusher = std::find_if(pushers_, pushers_ + kWays, [&](const Pusher& one) { return one.sprite == sprite; });
        if (pusher == pushers_ + kWays) return -1;
        middle += pusher->middle;
        foot = instance.y + pusher->foot;
    }
    if (sprite < 0) return -1;
    guest = {};
    guest.type = &guest_type_;
    guest.x = guest.middle = middle;
    guest.y = foot;
    guest.level = host.level;
    guest.low = host.low;
    guest.tall = host.tall;
    guest.spot = {foot, host.low ? kLowerFloor : 0, foot, foot};
    place(guest_type_, foot, foot, guest);
    guest.touch.x = middle;
    guest.touch.y = foot;
    guest.casts = true;
    return sprite;
}

Things::Cutting Things::cut_at_switch(Instance& instance) const {
    if (instance.object == cart_) {
        if (read(instance, known_.leaves) <= 0.5) return {};
        return {instance.sprite, 0, instance.x, instance.y};
    }
    if (instance.object != turn_) return {};
    const int* const turn = std::find(turns_, turns_ + kCartTurns, instance.sprite);
    if (turn == turns_ + kCartTurns) return {};
    const CartStep step = cart_step(static_cast<int>(turn - turns_), std::clamp(static_cast<int>(instance.image_index), 0, kStepsOfTurn - 1));
    const DwarfPose& pose = kDwarfPoses[step.pose];
    return {poses_[step.pose], pose.picture, instance.x + static_cast<double>(step.x), instance.y + static_cast<double>(step.y), pose.left, pose.top, pose.wide, pose.tall};
}

// --- What it is in the picture ---------------------------------------------------------------------------------------

const Form* Things::form_of(Instance& instance, const Size& size) const {
    for (int i = 0; i < kForms; i++) {
        const Form& form = kFormTable[i];
        if (size.width != form.width || size.height != form.height || form_objects_[i] < 0) continue;
        if (!world_.lists.is_a(instance.object, form_objects_[i])) continue;
        const int frame = static_cast<int>(form.numbered ? read(instance, known_.which) : instance.image_index);
        if (form.frame < 0 || form.frame == frame) return &form;
    }
    return nullptr;
}

const WallPicture* Things::hung_as(const Instance& instance) const {
    const int* const found = std::find(hung_, hung_ + kWallPictures, instance.sprite);
    return type_of(instance).kind != ThingType::kPainted || found == hung_ + kWallPictures ? nullptr : &kWallPictureTable[found - hung_];
}

// The numbers are those of the game's own lists of states (EnemyState in __Enemies.gml, LinkState in __Link.gml).
bool Stand::breaks(Breaks& what, int& which) const {
    const bool is_tree = form && form->shape == ThingShape::kTreeGlobe, is_globe = is_tree || (form && form->shape == ThingShape::kSnowmanGlobe);
    if (!pot && pumpkin < 0 && !is_globe && !(form && form->shape == ThingShape::kSkull)) return false;
    what = pot ? Breaks::kClayPot : pumpkin >= 0 ? Breaks::kPumpkin : is_globe ? Breaks::kGlobe : Breaks::kSkull;
    which = pumpkin >= 0 ? pumpkin : is_globe ? BodyCuts::globe_of(is_tree, AllAround::is_on()) : instance;
    return true;
}

Stand::Condition Things::condition_of(Instance& instance) const {
    if (type_of(instance).hero) {
        enum { kShocked = 20, kStar = 21 };
        const int state = read_whole(instance.find(known_.state), -1);
        return state == kShocked || state == kStar ? Stand::kShocked : Stand::kUsual;
    }
    if (!type_of(instance).stays) return Stand::kUsual;
    enum { kBlowOnWorm = 12, kShock = 14, kIce = 15, kFire = 16, kRock = 17, kBossEnds = 19 };
    switch (read_whole(instance.find(known_.state), -1)) {
        case kBlow:
        case kBlowOnWorm:
        case kBossEnds: return Stand::kStruck;
        case kShock: return Stand::kShocked;
        case kIce: return Stand::kFrozen;
        case kFire: return Stand::kBurning;
        case kRock: return Stand::kPetrified;
        default: return Stand::kUsual;
    }
}

Stand::Lifting Things::lifting_of(Instance& hero) const {
    enum { kPicksUp = 6, kPutsDown = 7 };
    enum { kUp = 1, kDown = 2, kLeft = 3, kRight = 4 };  // in __Header.gml
    const int state = read_whole(hero.find(known_.state), -1), way = read_whole(hero.find(known_.facing), 0);
    if (state != kPicksUp && state != kPutsDown) return {};
    return {static_cast<float>(hero.image_index), state == kPutsDown, static_cast<int8_t>((way == kRight) - (way == kLeft)), static_cast<int8_t>((way == kDown) - (way == kUp))};
}

HeroMoment Things::moment_of(Instance& hero) {
    HeroMoment moment;
    const SpriteFacts* const facts = world_.sprites.find(hero.sprite);
    if (!facts || !hero_sprites_.find(world_.scripts.globals(), hero.sprite, moment)) return {};
    moment.picture = static_cast<float>(hero.image_index);
    moment.pictures = std::max(facts->pictures, 1);
    moment.x = hero.x, moment.y = hero.y;
    moment.gear = gear();
    moment.gear.is_lit = is_lit_;
    moment.is_hidden = read_whole(hero.find(known_.cape), 0) != 0;
    moment.dies = death_ >= 0 && world_.first(death_);
    moment.listens = talk_ >= 0 && world_.first(talk_);
    moment.sits = read(hero, known_.up) > 0 && read(hero, known_.sits) > 0;
    if (InDoorway::is_one(moment.act)) moment.turned = InDoorway::of(moment, AllAround::is_on()).turned;
    if (on_stair_ != 0) {
        moment.act = HeroMoment::kWalk;
        moment.way = on_stair_ > 0 ? HeroMoment::kRight : HeroMoment::kLeft;
        moment.turned = HeroMoment::kAsWay;
        moment.x = on_stair_, moment.y = 0;
    }
    return moment;
}

bool Things::unhide(Instance& hero) {
    Value* const blinks = hero.find(known_.blinks);
    const Value* const shield = hero.find(known_.shield);
    if (!shield || read_number(blinks, 0) <= 0.5) return false;
    hidden_[0] = std::exchange(*blinks, Value(false));
    hidden_[1] = *shield;
    return true;
}

void Things::hide(Instance& hero) {
    *hero.find(known_.blinks) = std::exchange(hidden_[0], {});
    *hero.find(known_.shield) = std::exchange(hidden_[1], {});
}

bool Things::is_asleep(Instance& instance) const {
    enum { kIdle = 0, kSleep = 8 };
    const int state = read_whole(instance.find(known_.state), -1);
    return state == kIdle || state == kSleep;
}

void Things::add(Instance& instance, Stand stand, std::vector<Stand>& to) {
    // The game's pot covers all of a switch. From where this view looks the edge of its slot would be seen, and give the secret away.
    if (instance.object == floor_switch_ && is_under_pot(instance)) return;
    const Size size = size_of(instance);
    const Rectangle drawn = size.height > 0 ? drawn_part(instance) : Rectangle{};
    stand.left = instance.x - size.left;
    stand.top = instance.y - size.top;
    Stand::Touch& touch = stand.touch;
    touch.x = instance.x;
    touch.y = stand.spot.foot;
    if (size.height > 0) {
        touch.x += (drawn.left + drawn.right) / 2;
        // Some hide by showing an empty picture.
        const float wide = drawn.right - drawn.left;
        touch.half = wide < 2 ? 0 : std::clamp(wide / 2, 3.0f, 24.0f);
        touch.air = std::max((stand.mark.half > 0 ? stand.mark.y : stand.spot.foot) - (instance.y + drawn.bottom), 0.0);
    }
    if (stand.mark.half > 0) {
        // Whoever draws nothing else is up there in another shape: Agahnim, when he flies across the room as a ball.
        constexpr double kOutOfSight = 8;
        const bool is_seen = stand.drawing.count > 0;
        if (!is_seen) touch.air = std::max(touch.air, kOutOfSight);
        // The Kinstone goes up and down over its pedestal, and its own place stays there. The game's shadow below it is as dark when it comes down.
        constexpr double kOverPlace = 4;
        if (const Value* const row = instance.find(known_.drawn_at)) touch.air = std::max(stand.mark.y - (read_number(row, instance.y) + static_cast<double>(drawn.bottom)), kOverPlace);
        // As wide as he is himself, in all of his pictures.
        touch.half = std::max(stand.mark.half + 1, is_seen ? std::min(size.width * 0.36, 14.0) : 0);
        touch.x = stand.mark.x;
        if (touch.air > 0) touch.y = stand.mark.y;
        stand.casts = stand.casts || (!stand.raised && can_land(rooms_, stand.mark.x, stand.mark.y));
    }
    if (stand.type->flight > 0 && stand.mark.half <= 0 && !stand.raised && !stand.gate) {
        touch.air = stand.type->flight;
        touch.y = stand.spot.foot + touch.air;
        stand.casts = can_land(rooms_, touch.x, touch.y);
    }
    // Whoever goes into a house has no sun any more. It would lay his shadow on the roof over him.
    constexpr double kChest = 12;
    if (touch.air <= 0 && !stand.raised && rooms_.is_below_roof(stand.middle, stand.spot.foot - kChest)) stand.casts = false;
    touch.parted = touch.air;  // until somebody knows how it was before
    if (touch.air > 0) {
        // It is on what lies below it, and the stones of a wall may belong to either floor.
        const bool is_wall = rooms_.is_wall(touch.x, touch.y);
        touch.on_other = is_wall || (!stand.low && rooms_.is_low(touch.x, touch.y));
        touch.on_own = is_wall || !touch.on_other;
    }
    if (stand.type->held && !stand.type->last) touch.half = 0;
    if (stand.wading.deep > 0) {
        // The picture shows the surface there on the floor further back.
        constexpr double kOnFloor = 1.2, kWide = 16, kWidest = 40;
        stand.wading.x = touch.x = stand.middle;
        stand.wading.half = touch.half = std::min(read(instance, known_.ring, kWide), kWidest) / 2;
        touch.y = stand.spot.foot - stand.wading.deep * kOnFloor;
    }
    if (instance.object == ring_) return add_ring(instance, stand, to);
    if (instance.object == roller_) return add_roller(instance, stand, to);
    stand.form = size.height > 0 && stand.wading.deep <= 0 ? form_of(instance, size) : nullptr;
    if (instance.object == cart_ && size.width == 16) {
        const bool is_across = instance.sprite == across_[0] || instance.sprite == across_[1];
        MineCart cart;
        cart.load = std::clamp(read_whole(instance.find(known_.load), 0), 0, MineCart::kLoads - 1);
        cart.step = read(instance, known_.leaves) > 0.5 ? 0 : std::max(static_cast<int>(instance.image_index), 0) % MineCart::kSteps;
        cart.reversed = instance.sprite == across_[0] || instance.sprite == forward_;
        pieces_.push_back(form_of_cart(is_across, cart));
        stand.form = &pieces_.back();
    }
    if (stand.form && stand.form->shape != ThingShape::kNone && instance.image_xscale < 0) {
        pieces_.push_back(*stand.form);
        pieces_.back().mirrored = true;
        stand.form = &pieces_.back();
    }
    if (stand.form && (stand.form->shape == ThingShape::kPot || stand.form->shape == ThingShape::kSkull)) {
        if (rooms_.level().has_pumpkins()) stand.pumpkin = stand.instance % PumpkinForm::kKinds;
        else if (stand.form->shape == ThingShape::kPot) stand.pot = &pot_from(stand.start.x, stand.start.y);
        // It stands in the middle of its plate. In his hands it is where the game draws it.
        const double foot = stand.top + stand.form->height;
        if (stand.pot && rooms_.has_shape(ThingShape::kPlate, stand.left, foot, stand.low)) stand.spot.y = foot + kPlateY - kPotY;
    }
    // The game's Draw event gives stopping time, stone and a blow precedence over the warning.
    if (stand.form && stand.form->shape == ThingShape::kBeamos && read(instance, known_.flashes) > 0.5 && read(instance, known_.stopped) < 0.5 &&
        read(instance, known_.stoned) < 0.5 && read_whole(instance.find(known_.state), -1) != kBlow) {
        pieces_.push_back(*stand.form);
        pieces_.back().frame = kWarns;
        stand.form = &pieces_.back();
    }
    const int inside = stand.form ? inside_of(instance, stand.form->shape) : -1;
    if (stand.form && is_fair(stand.form->shape)) stand.moved = static_cast<float>(read(instance, known_.moved));
    const int runs = stand.form && stand.form->shape == ThingShape::kBellTower ? static_cast<int>(stand.moved) : inside;
    stand.screen = stand.form ? screen_of(instance, stand.form->shape, runs) : -1;
    if (inside >= 0) {
        pieces_.push_back(*stand.form);
        pieces_.back().frame = static_cast<int8_t>(inside);
        stand.form = &pieces_.back();
        if (inside == ArcadeScenes::kDance) beats_ = read(instance, known_.timer);
    }
    stand.priced = read(instance, known_.shows_price) > 0.5 && read(instance, known_.price) > 1;
    const int* const chest = std::find(chests_, chests_ + kChestKinds, instance.sprite);
    if (stand.form && chest != chests_ + kChestKinds) {
        stand.chest = static_cast<int>(chest - chests_);
        stand.opened = glide(instance, kLid, instance.image_index >= 1 ? kChestCalm : 0);
    } else if (stand.form && stand.priced) {
        pieces_.push_back(form_with_price(*stand.form));
        stand.form = &pieces_.back();
        stand.left -= Form::kAside;
    }
    stand.twin = stand.form && rooms_.has_shape(stand.form->shape, stand.left, stand.top + stand.form->height, stand.low);
    constexpr int kFloats = 9;  // the game's number for what comes out of a chest (ItemSpawnType)
    if (read_whole(instance.find(known_.spawns), -1) == kFloats) {
        stand.rises = std::max(read(instance, known_.high), 0.0);
        stand.rows = static_cast<double>(drawn.bottom - drawn.top);
    }
    stand.condition = condition_of(instance);
    if (stand.type->hero) {
        stand.lifting = lifting_of(instance);
        stand.carries = read_whole(instance.find(known_.holds), 0);
        constexpr int kRides = 1, kFlies = 2;  // NovaPartyDoes
        const int act = read_whole(instance.find(known_.party_act), 0);
        if (act == kRides || act == kFlies) stand.riding = static_cast<float>(read(instance, known_.foot, instance.y) - instance.y);
    }
    if (follows_hero_) stand.shown = moment_of(stand.type->hero ? instance : *world_.first(link_));
    if (stand.type->weighs > 0 && stand.borne) stand.lifting = lifting_of(*world_.first(link_));
    if (stand.type->statue) stand.asleep = static_cast<float>(glide(instance, kStone, is_asleep(instance) ? 1 : 0));
    stand.burns = instance.object == torch_ && (read(instance, known_.lit) > 0.5 || read(instance, known_.lighting) > 0.5);
    to.push_back(stand);
}

// It touches nothing.
void Things::add_gear(const Stand& bearer, Piece piece, std::vector<Stand>& to) const {
    to.push_back(bearer);
    to.back().type = &gear_types_[piece - kGear];
    to.back().borne = true;
    to.back().touch.half = 0;
    to.back().wading = {};
}

// The eye goes around the head of its statue and is as far away from us as that. A post stands on the floor by itself, and a rod in the middle of its ring,
// before that one's far side.
void Things::add_part(Instance& instance, const Stand& whole, int sprite, double x, double y, std::vector<Stand>& to) {
    const SpriteFacts* const facts = world_.sprites.find(sprite);
    if (!facts) return;
    const int step = sprite == eye_ ? eye_step(x - whole.x, y - (whole.y - kEyeHigh)) : 0;
    pieces_.push_back(sprite == eye_ ? form_of_eye(step) : sprite == rod_ ? form_of_rod(static_cast<int>(read(instance, known_.rod))) : form_of_gate_post());
    Stand part = whole;
    part.form = &pieces_.back();
    part.left = x - facts->origin_x;
    part.top = y - facts->origin_y;
    part.middle = part.left + facts->width / 2.0;
    if (sprite == eye_ && AllAround::is_on()) {
        const Vector corner = eye_corner(step);
        // The statue's left edge is set only on the copy made by add().
        part.spot.aside += instance.x - size_of(instance).left + corner.x - part.left;
        part.spot.y += corner.y;
        part.spot.z += corner.z;
        part.spot.foot = part.top + facts->height;
    } else if (sprite == eye_) {
        part.spot.aside += (x - whole.x) * (eye_out() / kEyeWide - 1);
    } else {
        const double foot = part.top + facts->height;
        part.spot.y += foot - whole.spot.foot;
        part.spot.foot = foot;
        if (sprite == post_) {
            part.spot.order = foot;
            part.casts = rooms_.has_floor(part.middle, foot);
        }
    }
    part.touch = {part.middle, part.spot.foot, 0, 0};
    to.push_back(part);
}

// It hangs as high as a hand holds it, unless its shadow says how high that is.
void Things::add_link(const Stand& chain, int sprite, double x, double y, double below, std::vector<Stand>& to) const {
    constexpr double kHand = 8;
    const SpriteFacts* const facts = world_.sprites.find(sprite);
    const double wide = facts ? facts->width : 0, end = facts ? y - facts->origin_y + facts->height : y, foot = chain.type->hovers ? below : y + kHand;
    Stand link = chain;
    link.level = chain.low ? kLevelLower : kLevelUpper;
    link.middle = x;
    link.spot = {foot, chain.low ? kLowerFloor : 0, foot, foot};
    link.raised = false;
    link.gate = rooms_.find_way(x, foot, link.inside);
    if (!link.gate) place(*chain.type, foot, foot, link);
    link.touch = {x, foot, std::clamp(wide / 2, 3.0, 8.0), std::max(foot - end, 0.0)};
    link.casts = rooms_.has_floor(x, foot);
    to.push_back(link);
}

std::vector<Rectangle> Things::sunk_parts(Instance& instance) const {
    std::vector<Rectangle> parts;
    if (instance.object != ring_ || low_walls_.picture(instance) >= 1) return parts;
    low_walls_.each(instance, [&](double x, double y, double wide, double deep) {
        parts.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + wide), static_cast<float>(y + deep)});
    });
    return parts;
}

// Its corners and sides stand in front of and behind other things.
void Things::add_ring(Instance& instance, const Stand& ring, std::vector<Stand>& to) {
    constexpr int kPiece = 16, kShortest = 24, kFoot = SwitchWall::kFoot;
    const int high = raised(instance, low_walls_.picture(instance));
    low_walls_.each(instance, [&](double x, double y, double wide, double tall) {
        if (wide < 6 || wide > 255) return;
        const int rows = static_cast<int>(tall) - kFoot;
        for (int from = 0; from < rows;) {
            const int deep = rows - from < kShortest ? rows - from : kPiece;  // no short rest
            pieces_.push_back(form_of_ring(static_cast<int>(wide), deep, from == 0, from + deep == rows, high));
            Stand piece = ring;
            piece.form = &pieces_.back();
            piece.left = x;
            piece.top = y + from;
            piece.middle = x + wide / 2;
            const double end = piece.top + piece.form->height;
            piece.spot = {end, ring.spot.z, end, piece.top + deep + SwitchWall::kJoint};
            piece.touch = {piece.middle, end, wide / 2, 0};
            to.push_back(piece);
            from += deep;
        }
    });
}

// A roller with spikes is as long as the way it blocks. The game stretches its picture.
void Things::add_roller(Instance& instance, const Stand& roller, std::vector<Stand>& to) {
    const double wide = read(instance, known_.width, 12), deep = read(instance, known_.height, 12);
    if (wide < 1 || deep < 1 || wide > 255 || deep > 255) return;
    pieces_.push_back(form_of_roller(static_cast<int>(wide), static_cast<int>(deep), wide >= deep ? instance.y : instance.x, static_cast<int>(instance.image_index) % 2));
    Stand stand = roller;
    stand.form = &pieces_.back();
    stand.left = instance.x;
    stand.top = instance.y;
    stand.middle = instance.x + wide / 2;
    // Whatever stands beside a long one is in front of its far end.
    constexpr double kRound = 12;
    const double end = instance.y + deep;
    stand.spot = {end, stand.low ? kLowerFloor : 0, end, instance.y + std::min(deep, kRound)};
    stand.raised = false;
    stand.gate = nullptr;
    stand.inside = 0;
    stand.touch = {stand.middle, end, std::min(wide / 2, 24.0), 0};
    to.push_back(stand);
}

Fall Things::fall_of(Instance& instance) const {
    const Size size = size_of(instance);
    return {instance.x, instance.y, read(instance, known_.width, size.width), read(instance, known_.height, size.height),
            read(instance, known_.colour) > 0.5};
}

}  // namespace beyond
