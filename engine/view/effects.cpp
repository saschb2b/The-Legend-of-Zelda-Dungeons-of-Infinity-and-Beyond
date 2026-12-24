#include "view/effects.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr int kMost[kQualities] = {130, 260, 420, 420};    // particles at a time
constexpr float kMany[kQualities] = {0.45f, 0.75f, 1, 1};
constexpr int kAfterRoom = 14;                             // steps that something may still be seen after its room was left

int find_sprite(const Game& game, std::string_view name) {
    for (size_t sprite = 0; sprite < game.sprites.size(); sprite++) {
        if (game.sprites[sprite].name == name) return static_cast<int>(sprite);
    }
    return -1;
}

}  // namespace

// The later entry wins.
const Effects::Kind Effects::kKinds[] = {
    {"oSword", &Effects::watch_sword},
    {"oSwordSpinSpark", &Effects::watch_spin_spark},
    {"oSparkle", &Effects::watch_sparkle},
    {"oSparkle2", &Effects::watch_charge_spark},
    {"oSwordBeam_Effect", &Effects::watch_sword_beam},
    {"oSwordBeamHit", &Effects::watch_beam_hit},
    {"oWallHit", &Effects::watch_wall_hit},
    {"oBomb", &Effects::watch_bomb},
    {"oBombExplosion", &Effects::watch_explosion},
    {"oExplosion_Large", &Effects::watch_large_explosion},
    {"oEnemy_Zirro_BombExplosion", &Effects::watch_small_explosion},
    {"oPotExplosion", &Effects::watch_pot},
    {"oBush_Destroy", &Effects::watch_bush},
    {"oRock_Explosion", &Effects::watch_broken_rock},
    {"oFireEffect", &Effects::watch_fire},
    {"oLampFlame", &Effects::watch_lamp_flame},
    {"oCoal", &Effects::watch_coal},
    {"oMineFire", &Effects::watch_mine_fire},
    {"oFireTower", &Effects::watch_fire_tower},
    {"oEnemy", &Effects::watch_enemy},
    {"oEnemy_Leever", &Effects::watch_digger},
    {"oEnemy_Geldman", &Effects::watch_digger},
    {"oEnemy_Zol", &Effects::watch_slime},
    {"oEnemy_Wizzrobe", &Effects::watch_magician},
    {"oEnemy_Beamos", &Effects::watch_statue},
    {"oBeamosHit", &Effects::watch_ray_hit},
    {"oEnemy_Guru", &Effects::watch_fire_bar},
    {"oEnemy_Bubble", &Effects::watch_bubble},
    {"oEnemy_RollingSpike", &Effects::watch_roller},
    {"oEnemy_MovingSpikeBlock", &Effects::watch_roller},
    {"oEnemy_Destroy", &Effects::watch_defeat},
    {"oEnemy_Fireball", &Effects::watch_fire_ball},
    {"oEnemy_Fireball2", &Effects::watch_fire_dart},
    {"oRedBall", &Effects::watch_red_ball},
    {"oRedBallTail", nullptr},
    {"oBeam", &Effects::watch_half_moon},
    {"oArrow", &Effects::watch_arrow},
    {"oEnemy_Zirro_Bomb", &Effects::watch_falling_bomb},
    {"oLink", &Effects::watch_player},
    {"oPushBlock", &Effects::watch_push_block},
    {"oMineCart", &Effects::watch_cart},
    {"oPoof", &Effects::watch_poof},
    {"oPoof_NoSound", &Effects::watch_poof},
    {"oItem", &Effects::watch_item, kPlain, &Effects::leave_item},
    {"oItem_Rupee", &Effects::watch_item, kRupee, &Effects::leave_item},
    {"oItem_Gem", &Effects::watch_item, kGem, &Effects::leave_item},
    {"oItem_Heart", &Effects::watch_item, kHeart, &Effects::leave_item},
    {"oItem_HeartPiece", &Effects::watch_item, kHeart, &Effects::leave_item},
    {"oItem_Key", &Effects::watch_item, kGolden, &Effects::leave_item},
    {"oItem_Key_Master", &Effects::watch_item, kGolden, &Effects::leave_item},
    {"oItem_Key_Special", &Effects::watch_item, kGolden, &Effects::leave_item},
    {"oItem_Magic", &Effects::watch_item, kMagic, &Effects::leave_item},
    {"oItem_Magic_Large", &Effects::watch_item, kMagic, &Effects::leave_item},
    {"oItem_Crystal", &Effects::watch_item, kCrystal, &Effects::leave_item},
    {"oItem_Star", &Effects::watch_item, kStar, &Effects::leave_item},
    {"oItem_Fairy", &Effects::watch_item, kFairy, &Effects::leave_item},
    {"oWarp", &Effects::watch_warp},
    {"oCrystalSwitch", &Effects::watch_switch},
    {"oFairy_Health", &Effects::watch_great_fairy},
    {"oFairy_Queen", &Effects::watch_great_fairy, 1},
    {"oRodBeam", &Effects::watch_rod_beam, 0, &Effects::leave_rod_beam},
    {"oRodBeamTail", nullptr},
    {"oRodFireEffect", &Effects::watch_rod_fire},
    {"oCaneBeam", &Effects::watch_cane_beam},
    {"oCaneBeamTail", nullptr},
    {"oCaneBeamHit", &Effects::watch_cane_hit},
    {"oPowder", &Effects::watch_powder},
    {"oBoomerang", &Effects::watch_boomerang},
    {"oHookshot", &Effects::watch_hookshot},
    {"oRodCharger", &Effects::watch_rod_charger},
    {"oIceTower", &Effects::watch_ice_tower},
    {"oIceShard", &Effects::watch_ice_shard, 0, &Effects::leave_ice_shard},
    {"oEnemy_BuzzBlob", &Effects::watch_shocker},
    {"oEnemy_Bari", &Effects::watch_shocker, 1},
    {"oCastleWallDoor", &Effects::watch_wall_door},
    {"oRainDrop", nullptr},
    {"oRainSplash", nullptr},
    {"oLeaf_Outside", nullptr},
    {"oLeaf_Inside", &Effects::watch_leaf},
};

Effects::Known::Known(Names& names)
    : paused(names.number("Paused")), foot(names.number("y_base")), height(names.number("z")), index(names.number("Index")),
      palette(names.number("PaletteIndex")), state(names.number("State")), facing(names.number("Facing")), wide(names.number("W")),
      high(names.number("H")), size(names.number("Size")), type(names.number("Type")), weapon(names.number("Hit_LinkWeaponClass")),
      hit_across(names.number("Hit_DirX")), hit_down(names.number("Hit_DirY")), shooting(names.number("Shooting")),
      ray_x(names.number("LaserPointsX")), ray_y(names.number("LaserPointsY")), visible(names.number("Visible")), spawning(names.number("Spawning")),
      spawn_type(names.number("SpawnType")), burns(names.number("FireLit")) {}

Effects::Effects(World& world, Drawing& drawing, const RoomModels& rooms, const Lighting& lighting)
    : world_(world), drawing_(drawing), rooms_(rooms), lighting_(lighting), known_(world.memory.names), kinds_(world.game.objects.size(), kNone), storm_(rooms) {
    for (size_t kind = 0; kind < std::size(kKinds); kind++) {
        const int ancestor = find_object(world.game, kKinds[kind].object);
        for (size_t object = 0; ancestor >= 0 && object < kinds_.size(); object++) {
            if (world.lists.is_a(static_cast<int>(object), ancestor)) kinds_[object] = static_cast<uint8_t>(kind);
        }
    }
    link_ = find_object(world.game, "oLink");
    medallion_ = find_object(world.game, "oMedallion");
    queen_ = find_object(world.game, "oFairy_Queen");
    cape_ = find_object(world.game, "oCape");
    campfire_ = find_object(world.game, "oSaveTentFire");
    for (int sword = 0; sword < kSwords; sword++) swords_[sword] = find_sprite(world.game, "sSword" + std::to_string(sword));
    flowers_sprite_ = find_sprite(world.game, "sBush_Destroy_1");
    ray_sprite_ = find_sprite(world.game, "sEnemy_Beamos_Laser");
    no_sprite_ = find_sprite(world.game, "sEmptyMask");
    shock_sprite_ = find_sprite(world.game, "sEnemy_Bari_Shock");
    campfire_sprite_ = find_sprite(world.game, "sFireEffect_Continuous");
}

void Effects::open(Quality quality, const Pixels& noise) {
    quality_ = quality;
    storm_.open(quality, noise);
    particles_.allow(kMost[static_cast<int>(quality)]);
    leaves_.allow(many(60));
}

void Effects::clear() {
    sights_.clear();
    particles_.clear();
    leaves_.clear();
    shown_.clear();
    bands_.clear();
    bolts_.clear();
    pieces_.clear();
    hidden_.clear();
    glows_.clear();
    lamps_.clear();
    storm_.clear();
    player_ = {};
    player_does_ = 0;
}

// Menus and talks stop the game. But it also does so to show something, and then the effects have to go on.
bool Effects::is_still() const {
    return read_number(world_.scripts.globals().find(known_.paused), 0) > 0.5 && !shows_something();
}

// A medallion, the queen of the fairies, the fire before his tent, or what he finds in a chest and holds up.
bool Effects::shows_something() const {
    constexpr int kOpensChest = 8, kHoldsUp = 9;  // LinkState
    if ((medallion_ >= 0 && world_.first(medallion_)) || (queen_ >= 0 && world_.first(queen_))) return true;
    Instance* const campfire = campfire_ >= 0 ? world_.first(campfire_) : nullptr;
    if (campfire && read_number(campfire->find(known_.burns), 0) > 0.5) return true;
    Instance* const link = world_.first(link_);
    const int state = link ? read_whole(link->find(known_.state), 0) : 0;
    return state == kOpensChest || state == kHoldsUp;
}

void Effects::begin(int64_t steps) {
    constexpr int64_t kMostSteps = 8;  // after a long wait nothing has to catch up
    is_still_ = is_still();
    elapsed_ = steps_ == 0 ? 0 : static_cast<int>(std::clamp<int64_t>(steps - steps_, 0, kMostSteps));
    passed_ = is_still_ ? 0 : elapsed_;
    steps_ = steps;
    if (rooms_.place() != place_) {
        particles_.fade(kAfterRoom);
        bands_.clear();
        bolts_.clear();
        place_ = rooms_.place();
    }
    pieces_.clear();
    shown_.clear();
    for (Sight& sight : sights_) sight.seen = false;
}

Effects::Sight& Effects::find_sight(Instance& instance) {
    const auto found = std::find_if(sights_.begin(), sights_.end(), [&](const Sight& sight) { return sight.id == instance.id; });
    if (found != sights_.end()) {
        if (!found->seen) found->age = std::max(found->age + passed_, 1);
        return *found;
    }
    Sight& sight = sights_.emplace_back();
    sight.id = instance.id;
    sight.object = instance.object;
    return sight;
}

void Effects::describe(Instance& instance, const Stand& stand, Sight& sight) const {
    sight.last_x = sight.x;
    sight.last_y = sight.y;
    sight.last_picture = sight.picture;
    sight.picture = instance.image_index;
    sight.aside = stand.spot.aside;
    sight.foot = stand.spot.foot;
    sight.row = stand.spot.y;
    // What stands is as far from the row of its foot on the floor as in the flat picture.
    sight.x = instance.x + stand.spot.aside;
    sight.y = stand.spot.y + instance.y - stand.spot.foot;
    sight.z = stand.spot.z;
    sight.rests = !stand.type;
    sight.depth.low = stand.low;
    sight.depth.tall = stand.tall;
    sight.depth.level = static_cast<uint8_t>(stand.level == kLevelHighest ? kLevelHighest : stand.low ? kLevelLower : kLevelUpper);
    if (sight.age > 0) return;
    sight.last_x = sight.x;
    sight.last_y = sight.y;
    sight.last_picture = sight.picture;
}

bool Effects::see(Instance& instance, const Stand& stand) {
    const uint8_t kind = kinds_[static_cast<size_t>(instance.object)];
    if (kind == kNone) return true;
    if (!kKinds[kind].watch) return false;
    Sight& sight = find_sight(instance);
    if (sight.seen) return sight.wanted;  // the game draws some things twice
    describe(instance, stand, sight);
    sight.seen = true;
    sight.instance = &instance;
    sight.wanted = (this->*kKinds[kind].watch)(sight);
    sight.instance = nullptr;
    return sight.wanted;
}

bool Effects::see_at_rest(Instance& instance) {
    const uint8_t kind = kinds_[static_cast<size_t>(instance.object)];
    if (kind == kNone || (kKinds[kind].watch != &Effects::watch_leaf && kKinds[kind].watch != &Effects::watch_sparkle)) return true;
    Stand stand;
    stand.low = rooms_.is_low(instance.x, instance.y);
    stand.level = stand.low ? kLevelLower : kLevelUpper;
    stand.spot.y = stand.spot.foot = read_number(instance.find(known_.foot), instance.y);
    stand.spot.z = stand.low ? kLowerFloor : 0;
    return see(instance, stand);
}

void Effects::end(const std::vector<Stand>& stands, const Lighting& lighting, const TiltedCamera& camera, int64_t time) {
    const float pictures = static_cast<float>(time % 100000);
    for (size_t i = 0; i < sights_.size(); i++) {
        const Leave leave = kKinds[kinds_[static_cast<size_t>(sights_[i].object)]].leave;
        if (!sights_[i].seen && leave) (this->*leave)(sights_[i]);
    }
    sights_.erase(std::remove_if(sights_.begin(), sights_.end(), [](const Sight& sight) { return !sight.seen; }), sights_.end());
    open_walls();
    Instance* const link = world_.first(link_);
    follow_player(link);
    if (link && cape_ >= 0 && world_.first(cape_)) follow_cape(*link);
    if (medallion_ >= 0 && world_.first(medallion_)) follow_medallion(camera);
    else storm_of_fire_ = 0;
    for (int i = 0; i < elapsed_; i++) particles_.step({&ground, this}, {lighting.mood().wind, pictures}, is_still_);
    for (Glow& glow : glows_) glow.age += passed_;
    bands_.step(passed_, pieces_);
    move_bolts();
    const int facing = link ? read_whole(link->find(known_.facing), 0) : 0;
    storm_.step({camera, pictures, passed_, lighting, stands, link, facing});
    if (storm_.falls()) blow_leaves(camera, pictures);
    dry(link, stands, facing);
    glows_.erase(std::remove_if(glows_.begin(), glows_.end(), [](const Glow& glow) { return glow.age >= glow.life; }), glows_.end());
    lamps_.clear();
    for (const Glow& glow : glows_) {
        const float rest = 1 - static_cast<float>(glow.age) / static_cast<float>(glow.life);
        Lamp lamp = glow.lamp;
        lamp.colour = lamp.colour * (rest * (2 - rest));
        lamp.halo *= rest;
        lamps_.push_back({glow.name, lamp, glow.weight * rest});
    }
}

// The floor for what falls: over a hole there is none.
float Effects::ground(const void* self, float x, float y, bool& low) {
    constexpr float kNothing = -200;
    const RoomModels& rooms = static_cast<const Effects*>(self)->rooms_;
    low = low || rooms.is_low(x, y);
    const float high = static_cast<float>(rooms.height_at(x, y, low)), floor = low ? kLowerFloor : 0;
    return high <= floor + 0.5f && !rooms.has_floor(x, y) ? kNothing : high;
}

double Effects::read(const Sight& sight, Name name, double otherwise) const { return read_number(sight.instance->find(name), otherwise); }

void Effects::add(Particle particle, float matters) {
    particle.waits = !is_still_;  // what appears while the game waits does not wait with it
    particles_.add(particle, matters);
}

int Effects::many(float count) const { return std::max(static_cast<int>(std::lround(count * kMany[static_cast<int>(quality_)])), 1); }

bool Effects::now(const Sight& sight, int every, int from) const {
    if (passed_ == 0 && sight.age > 0) return false;
    const int since = sight.age - from;
    return since >= 0 && since % every < std::max(passed_, 1);
}

Particle Effects::at(const Sight& sight, double x, double y, double up) const {
    Particle particle;
    particle.depth = sight.depth;
    particle.x = static_cast<float>(x + sight.aside);
    particle.y = static_cast<float>(sight.y + y - sight.instance->y);
    particle.z = static_cast<float>(sight.z + up);
    return particle;
}

Particle Effects::on(const Sight& sight, double x, double y) const {
    Particle particle = at(sight, x, sight.foot);
    particle.z += static_cast<float>(sight.foot - y) * static_cast<float>(kSolidRise);
    return particle;
}

}  // namespace beyond
