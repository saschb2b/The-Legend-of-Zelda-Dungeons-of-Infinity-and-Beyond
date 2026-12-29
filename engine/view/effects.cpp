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
    {"oNovaKnock", &Effects::watch_knock},
    {"oNovaDraught", &Effects::watch_draught},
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
    {"oBeam", &Effects::watch_half_moon},
    {"oArrow", &Effects::watch_arrow, 0, &Effects::leave_arrow},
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
    {"oItem_Kinstone_Main", &Effects::watch_kinstone, kPlain, &Effects::leave_item},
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
    {"oOrb", &Effects::watch_orb, 0, &Effects::leave_orb},
    {"oIceTower", &Effects::watch_ice_tower},
    {"oIceShard", &Effects::watch_ice_shard, 0, &Effects::leave_ice_shard},
    {"oEnemy_BuzzBlob", &Effects::watch_shocker},
    {"oEnemy_Bari", &Effects::watch_shocker, 1},
    {"oWaterSplash", &Effects::watch_water_splash},
    {"oZora", &Effects::watch_zora},
    {"oZoraSplash", &Effects::watch_zora_splash},
    {"oZora_SplashLarge", &Effects::watch_great_splash},
    {"oEnemy_Kyameron_Emitter", &Effects::watch_water_source},
    {"oEnemy_Kyameron_Moving", &Effects::watch_water_ball},
    {"oEnemy_Kyameron_Exploding", &Effects::watch_water_burst},
    {"oBoss_Armos", &Effects::watch_great_statue},
    {"oBoss_Armos_Explosion", &Effects::watch_broken_statue},
    {"oBoss_Lanmola_Dirt1", &Effects::watch_heaving_sand},
    {"oBoss_Lanmola_Dirt2", &Effects::watch_heaving_sand, 1},
    {"oBoss_Lanmola_DirtSplash", &Effects::watch_sand_fountain},
    {"oBoss_Lanmola_Rock", &Effects::watch_rolling_rock, 0, &Effects::leave_rolling_rock},
    {"oBoss_Moldorm", &Effects::watch_tower_worm},
    {"oAghanim_EnergyBall", &Effects::watch_energy_ball},
    {"oAghanim_NewBlueBall", &Effects::watch_energy_ball, 1},
    {"oAghanim_GravityBall", &Effects::watch_gravity_ball},
    {"oAghanim_MorphBall", &Effects::watch_dark_ball},
    {"oLinkRevive", &Effects::watch_sword_beam},
    {"oCrystalEnd", &Effects::watch_last_crystals},
    {"oCastleWallDoor", &Effects::watch_wall_door},
    {"oCurtain", &Effects::watch_curtain},
    {"oKeyBlock", &Effects::watch_key_block, 0, &Effects::leave_key_block},
    {"oFloorSwitch", &Effects::watch_floor_switch},
    {"oSwitchBlock", &Effects::watch_low_walls},
    {"oRainDrop", nullptr},
    {"oRainSplash", nullptr},
    {"oLeaf_Outside", nullptr},
    {"oLeaf_Inside", &Effects::watch_leaf},
};

// What the game hides in the dark must not give itself away by a light of ours: whoever hurts, and whatever can be found. With all their
// descendants.
const char* const Effects::kSecret[] = {"oEnemy", "oEnemy_Fireball", "oEnemy_Fireball2", "oRedBall", "oBeam", "oEnemy_Zirro_Bomb", "oItem", "oSwitch",
                                        "oWarp", "oFairy_Health", "oFairy_Queen", "oRodCharger"};

Effects::Known::Known(Names& names)
    : paused(names.number("Paused")), foot(names.number("y_base")), height(names.number("z")), index(names.number("Index")),
      palette(names.number("PaletteIndex")), state(names.number("State")), facing(names.number("Facing")), wide(names.number("W")),
      high(names.number("H")), size(names.number("Size")), type(names.number("Type")), weapon(names.number("Hit_LinkWeaponClass")),
      hit_across(names.number("Hit_DirX")), hit_down(names.number("Hit_DirY")), shooting(names.number("Shooting")),
      ray_x(names.number("LaserPointsX")), ray_y(names.number("LaserPointsY")), visible(names.number("Visible")), spawning(names.number("Spawning")),
      spawn_type(names.number("SpawnType")), burns(names.number("FireLit")), in_water(names.number("InWater")),
      energy_palette(names.number("EnergyBall_PalIndex")), crystal_x(names.number("Cx")), crystal_y(names.number("Cy")),
      crystal_z(names.number("Cz")), crystal_visible(names.number("CVisible")), crystals_begin(names.number("Start")),
      meets_across(names.number("WallCollide_X")), meets_down(names.number("WallCollide_Y")), revealed(names.number("Revealed")),
      unlocked(names.number("Unlocked")), beam_colour(names.number("BeamColor")),
      beam_x(names.number("BeamPosX")), beam_y(names.number("BeamPosY")), beam_turn(names.number("RotAngle")), beam_way(names.number("RotDir")),
      started(names.number("Started")), christmas(names.number("Xmas")), blade_meets(names.number("Meets")), hollow(names.number("Hollow")),
      struck(names.number("Struck")), opened(names.number("Opened")), comes(names.number("Comes")), there(names.number("There")), air(names.number("Air")),
      way_across(names.number("Way_x")), way_down(names.number("Way_y")), puff(names.number("Puff")), puff_much(names.number("PuffMuch")), leaf(names.number("Leaf")),
      leaf_aside(names.number("LeafAside")), up(names.number("NovaUp")), half_x(names.number("BaseX")), half_y(names.number("SpriteY")) {}

Effects::Effects(World& world, Drawing& drawing, const RoomModels& rooms, const Lighting& lighting, const Tossing* tossing)
    : world_(world), drawing_(drawing), rooms_(rooms), lighting_(lighting), tossing_(tossing), known_(world.memory.names), low_walls_(world.memory.names),
      kinds_(world.game.objects.size(), kNone), secret_(world.game.objects.size(), false), foes_(world.game.objects.size(), false), storm_(rooms), life_(rooms) {
    for (size_t kind = 0; kind < std::size(kKinds); kind++) {
        const int ancestor = find_object(world.game, kKinds[kind].object);
        for (size_t object = 0; ancestor >= 0 && object < kinds_.size(); object++) {
            if (world.lists.is_a(static_cast<int>(object), ancestor)) kinds_[object] = static_cast<uint8_t>(kind);
        }
    }
    for (const char* const name : kSecret) {
        const int ancestor = find_object(world.game, name);
        for (size_t object = 0; ancestor >= 0 && object < secret_.size(); object++) {
            if (world.lists.is_a(static_cast<int>(object), ancestor)) secret_[object] = true;
        }
    }
    for (const char* const name : {"oEnemy", "oBoss"}) {
        const int ancestor = find_object(world.game, name);
        for (size_t object = 0; ancestor >= 0 && object < foes_.size(); object++) {
            if (world.lists.is_a(static_cast<int>(object), ancestor)) foes_[object] = true;
        }
    }
    link_ = find_object(world.game, "oLink");
    ray_hit_ = find_object(world.game, "oBeamosHit");
    medallion_ = find_object(world.game, "oMedallion");
    message_ = find_object(world.game, "oDialogueBox");
    constexpr const char* kShowing[kShows] = {"oMedallion", "oFairy_Queen", "oZora", "oLinkDeath", "oNovaPool"};
    for (int i = 0; i < kShows; i++) shows_[i] = find_object(world.game, kShowing[i]);
    waterfall_ = find_object(world.game, "oWaterfall");
    pond_ = find_object(world.game, "oGemPondWater");
    magician_ = find_object(world.game, "oBoss_Aghanim");
    splash_sprite_ = find_sprite(world.game, "sZora_Splash2");
    wakings_[0] = find_sprite(world.game, "sZora_Waking1");
    wakings_[1] = find_sprite(world.game, "sZora_Waking2");
    cape_ = find_object(world.game, "oCape");
    campfire_ = find_object(world.game, "oSaveTentFire");
    kinstone_ = find_object(world.game, "oItem_Kinstone_Main");
    bowl_ = find_object(world.game, "oTorch");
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
    life_.open(quality);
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
    before_.clear();
    first_band_ = after_bands_ = 0;
    is_back_ = false;
    hidden_.clear();
    happened_.clear();
    broken_.clear();
    later_.clear();
    glows_.clear();
    shots_.clear();
    lamps_.clear();
    storm_.clear();
    life_.clear();
    for (Player& player : players_) player.sight = {}, player.does = 0;
}

Effects::Player& Effects::player() { return players_[static_cast<size_t>(std::clamp(world_.party.now(), 0, Heroes::kMost - 1))]; }
Effects::Player& Effects::player_of(const Instance& tool) { return tool.bearer < 0 ? player() : players_[static_cast<size_t>(std::min<int>(tool.bearer, Heroes::kMost - 1))]; }

// Menus and talks stop the game. But it also does so to show something, and then the effects have to go on. So do they while one of two still plays.
bool Effects::is_still() const {
    bool is_still = true;
    world_.party.each_shown([&](int) { is_still = is_still && read_number(world_.scripts.globals().find(known_.paused), 0) > 0.5 && !shows_something(); });
    return is_still;
}

bool Effects::is_christmas() const { return read_number(world_.scripts.globals().find(known_.christmas), 0) > 0.5; }

// A medallion, the queen of the fairies, Zora, how he dies and comes back, the fire before his tent, two halves of a stone that become one, what he finds
// in a chest and holds up, his ride on a cucco in the arcade, or a game of pool.
bool Effects::shows_something() const {
    constexpr int kOpensChest = 8, kHoldsUp = 9;  // LinkState
    constexpr int kFuses = 2;                     // from this state on, of such a stone
    if (std::any_of(shows_, shows_ + kShows, [&](int object) { return object >= 0 && world_.first(object); })) return true;
    Instance* const campfire = campfire_ >= 0 ? world_.first(campfire_) : nullptr;
    if (campfire && read_number(campfire->find(known_.burns), 0) > 0.5) return true;
    Instance* const kinstone = kinstone_ >= 0 ? world_.first(kinstone_) : nullptr;
    if (kinstone && read_whole(kinstone->find(known_.state), 0) >= kFuses) return true;
    Instance* const link = world_.first(link_);
    const int state = link ? read_whole(link->find(known_.state), 0) : 0;
    return state == kOpensChest || state == kHoldsUp || (link && read_number(link->find(known_.up), 0) > 0);
}

void Effects::begin(int64_t steps, const TiltedCamera& camera) {
    constexpr int64_t kMostSteps = 8;  // after a long wait nothing has to catch up
    camera_ = camera;
    is_still_ = is_still();
    elapsed_ = steps_ == 0 ? 0 : static_cast<int>(std::clamp<int64_t>(steps - steps_, 0, kMostSteps));
    passed_ = is_still_ ? 0 : elapsed_;
    // Or else whoever talks after a blow stands in smoke that does not move
    flown_ = message_ >= 0 && world_.first(message_) ? elapsed_ : passed_;
    steps_ = steps;
    if (rooms_.place() != place_) {
        particles_.fade(kAfterRoom);
        bands_.clear();
        bolts_.clear();
        place_ = rooms_.place();
    }
    pieces_.clear();
    shown_.clear();
    stirs_.clear();
    steady_.clear();
    happened_.clear();
    broken_.clear();
    is_back_ = is_chased_ = false;
    before_.begin();
    for (Trace& sight : sights_) sight.seen = false;
    ponds_.clear();
    if (pond_ < 0) return;
    world_.lists.each(pond_, [&](Instance& pond) {
        const double wide = read_number(pond.find(known_.wide), 0), high = read_number(pond.find(known_.high), 0);
        ponds_.push_back({static_cast<float>(pond.x), static_cast<float>(pond.y), static_cast<float>(pond.x + wide), static_cast<float>(pond.y + high)});
    });
}

Effects::Trace& Effects::find_trace(const Instance& instance) {
    const auto found = std::find_if(sights_.begin(), sights_.end(), [&](const Trace& sight) { return sight.id == instance.id; });
    if (found != sights_.end()) {
        if (!found->seen) found->age = std::max(found->age + passed_, 1);
        return *found;
    }
    Trace& sight = sights_.emplace_back();
    sight.id = instance.id;
    sight.object = instance.object;
    return sight;
}

void Effects::describe(const Instance& instance, const Stand& stand, Trace& sight) const {
    sight.last_x = sight.x;
    sight.last_y = sight.y;
    sight.last_picture = sight.picture;
    sight.picture = instance.image_index;
    sight.aside = stand.spot.aside;
    sight.foot = stand.spot.foot;
    sight.row = stand.spot.y;
    sight.order = stand.spot.order;
    // What stands is as far from the row of its foot on the floor as in the flat picture.
    sight.x = instance.x + stand.spot.aside;
    sight.y = stand.spot.y + instance.y - stand.spot.foot;
    sight.z = stand.spot.z;
    sight.rests = !stand.type;
    sight.armed = stand.type && stand.type->armed;
    sight.depth.low = stand.low;
    sight.depth.tall = stand.tall;
    sight.level = static_cast<uint8_t>(stand.level);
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
    Trace& trace = find_trace(instance);
    if (trace.seen) return trace.wanted;  // the game draws some things twice
    describe(instance, stand, trace);
    trace.seen = true;
    Sight sight(trace, &instance);
    if (secret_[static_cast<size_t>(instance.object)]) shown_part_ = shown_there(at(sight, instance.x, instance.y));
    if (foes_[static_cast<size_t>(instance.object)] && is_awake(sight)) is_chased_ = true;
    sight.wanted = (this->*kKinds[kind].watch)(sight);
    if (keeps_) before_.belongs(sight.id, shown_, pieces_);
    shown_part_ = 1;
    trace = sight;
    return sight.wanted;
}

bool Effects::see_at_rest(Instance& instance) {
    if (kinds_[static_cast<size_t>(instance.object)] == kNone) return true;
    Stand stand;
    stand.low = rooms_.is_low(instance.x, instance.y);
    stand.level = stand.low ? kLevelLower : kLevelUpper;
    stand.spot.y = stand.spot.foot = read_number(instance.find(known_.foot), instance.y);
    stand.spot.z = stand.low ? kLowerFloor : 0;
    return see(instance, stand);
}

void Effects::end(const std::vector<Stand>& stands, const Heroes& heroes, int64_t time) {
    const float pictures = static_cast<float>(time % 100000);
    for (size_t i = 0; i < sights_.size(); i++) {
        const Leave leave = kKinds[kinds_[static_cast<size_t>(sights_[i].object)]].leave;
        if (!sights_[i].seen && leave) (this->*leave)(sights_[i]);
    }
    sights_.erase(std::remove_if(sights_.begin(), sights_.end(), [](const Trace& sight) { return !sight.seen; }), sights_.end());
    turn_blows();
    was_polished_.swap(polished_);
    polished_.clear();
    open_walls();
    follow_waterfalls();
    world_.party.each_shown([&](int) { follow_player(world_.first(link_), player()); });
    if (cape_ >= 0) world_.lists.each(cape_, [&](Instance& cape) { follow_cape(player_of(cape)); });
    const Instance* const medallion = medallion_ >= 0 ? world_.first(medallion_) : nullptr;
    if (medallion) follow_medallion(player_of(*medallion));
    else storm_of_fire_ = 0;
    for (int i = 0; i < elapsed_; i++) particles_.step({&ground, this, &water}, {lighting_.mood().wind, pictures}, flown_ == 0);
    blacken_floor();
    pick_up();
    for (Glow& glow : glows_) glow.age += flown_;
    bands_.step(flown_);
    if (keeps_) before_.belongs(0, shown_, pieces_);
    first_band_ = pieces_.size();
    bands_.cut(0, pieces_);
    after_bands_ = pieces_.size();
    move_bolts();
    if (keeps_) before_.belongs(ShownBefore::kNobody, shown_, pieces_);
    std::array<int, Heroes::kMost> facing;
    std::transform(players_.begin(), players_.end(), facing.begin(), [](const Player& one) { return one.facing; });
    storm_.step({camera_, pictures, elapsed_, lighting_, stands, link_, world_.party.places(), facing});
    if (storm_.falls() && lighting_.rain()) blow_leaves(pictures);
    for (const Heroes::Place& hero : heroes) {
        Player& player = players_[static_cast<size_t>(hero.hero)];
        dry(player, stands, hero.hero);
        tread(player, stands, hero.hero);
    }
    live(stands, heroes, pictures);
    if (keeps_) {
        before_.belongs(0, shown_, pieces_);
        before_.learn(shown_, pieces_, flown_);
    }
    glows_.erase(std::remove_if(glows_.begin(), glows_.end(), [](const Glow& glow) { return glow.age >= glow.life; }), glows_.end());
    lamps_.clear();
    for (const Glow& glow : glows_) {
        const float rest = 1 - static_cast<float>(glow.age) / static_cast<float>(glow.life);
        Lamp lamp = glow.lamp;
        const float opened = glow.opens > 0 ? std::min(static_cast<float>(glow.age) / glow.opens, 1.0f) : 1;
        lamp.colour = lamp.colour * (rest * (2 - rest) * opened);
        lamp.halo *= rest;
        lamps_.push_back({glow.name, lamp, glow.weight * rest});
    }
    for (const Glow& glow : steady_) lamps_.push_back({glow.name, glow.lamp, glow.weight});
    shots_.step(flown_);
    for (const ShotLights::Light& shot : shots_.all()) {
        constexpr float kWeight = 0.7f;  // in a lit room, as the game's own lamp has there
        const float open = lighting_.room_at(static_cast<double>(shot.lamp.x), static_cast<double>(shot.lamp.y)).open;
        const Lamp lamp = shots_.in(shot, open);
        if (lamp.sum() > 0) lamps_.push_back({shot.name, lamp, kLeastWeight + (kWeight - kLeastWeight) * open, open * shot.there});
    }
}

void Effects::live(const std::vector<Stand>& stands, const Heroes& heroes, float time) {
    const Life::Now now{camera_, lighting_, stands, time, flown_, heroes, {&ground, this, &water}, is_quiet(), kettle_};
    kettle_ = {};
    life_.step(now);
    shown_.insert(shown_.end(), life_.particles().begin(), life_.particles().end());
    shown_.insert(shown_.end(), life_.shown().begin(), life_.shown().end());
    pieces_.insert(pieces_.end(), life_.pieces().begin(), life_.pieces().end());
}

// Nothing that comes by itself comes while somebody fights, or in the room of a boss, whether he is there or not.
bool Effects::is_quiet() const {
    const RoomModel* const room = rooms_.current();
    if (is_chased_ || !room || lighting_.is_lair(room->index)) return false;
    const std::vector<Door>& doors = rooms_.doors();
    return std::none_of(doors.begin(), doors.end(), [&](const Door& door) {
        constexpr double kInside = 24;  // from the middle of its frame to the floor before it
        const bool is_shut = door.status == Door::kClosed || door.status == Door::kHalfClosed;
        return is_shut && rooms_.room_at(door.x + Door::kWide / 2 - door.across * kInside, door.y + Door::kDeep / 2 - door.down * kInside) == room;
    });
}

// An enemy who neither sleeps nor waits to be woken. One in the dark does not count, or whatever stays away because of him would tell that he is there.
bool Effects::is_awake(const Sight& sight) const {
    enum { kIdle = 0, kSleeps = 8 };  // EnemyState
    const int does = read_whole(sight.instance->find(known_.state), kIdle);
    return does != kIdle && does != kSleeps && shown_part_ > 0.3f && rooms_.room_at(sight.x, sight.y) == rooms_.current();
}

// The floor for what falls: over a hole there is none.
float Effects::ground(const void* self, float x, float y, bool& low) {
    constexpr float kNothing = -200;
    const RoomModels& rooms = static_cast<const Effects*>(self)->rooms_;
    low = low || rooms.is_low(x, y);
    const float high = static_cast<float>(rooms.height_at(x, y, low)), floor = low ? kLowerFloor : 0;
    return high <= floor + 0.5f && !rooms.has_floor(x, y) && !rooms.has_liquid(x, y) ? kNothing : high + static_cast<float>(rooms.ground_at(x, y, low));
}

bool Effects::water(const void* self, float x, float y, Colour& ring) {
    const Effects& effects = *static_cast<const Effects*>(self);
    if (!effects.is_water(x, y)) return false;
    Particle place;
    place.x = x;
    place.y = y;
    ring = effects.water_of(place) * effects.shown_there(place);
    return true;
}

double Effects::read(const Sight& sight, Name name, double otherwise) const { return read_number(sight.instance->find(name), otherwise); }

void Effects::add(Particle particle, float matters) {
    particle.waits = !is_still_;  // what appears while the game waits does not wait with it
    if (particle.light != Particle::kLit) particle.strength *= shown_part_;
    particles_.add(particle, matters);
}

int Effects::many(float count) const { return std::max(static_cast<int>(std::lround(count * kMany[static_cast<int>(quality_)])), 1); }

bool Effects::now(const Trace& sight, int every, int from) const {
    if (passed_ == 0 && sight.age > 0) return false;
    const int since = sight.age - from;
    return since >= 0 && since % every < std::max(passed_, 1);
}

Particle Effects::at(const Trace& sight, double x, double y, double up) const {
    Particle particle;
    particle.depth = sight.depth;
    particle.x = static_cast<float>(x + sight.aside);
    particle.y = static_cast<float>(sight.row + y - sight.foot);
    particle.z = static_cast<float>(sight.z + up);
    return particle;
}

Particle Effects::over(const Trace& sight, double x, double y, double pixels) const {
    Particle particle = at(sight, x, y);
    const TiltedCamera::Above place = camera_.above(particle.x, particle.y, particle.z, pixels);
    particle.x = static_cast<float>(place.x);
    particle.z = static_cast<float>(place.z);
    return particle;
}

}  // namespace beyond
