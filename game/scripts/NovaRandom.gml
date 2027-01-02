// Randomizer mode for a new adventure: optional shareable run seed, Enemizer
// (cross-floor enemy pools), Boss Shuffle across floors 3/7/11, and an open item
// pool without floor tier caps or small-chest cooldowns. Off by default; when
// off, nothing in the game or its random numbers changes.

#macro NovaRandom_SeedMax 999999
#macro NovaRandom_SeedDigits 6

function NovaRandom_Off() { return {seed: 0, enemies: false, bosses: false, items: false}; }

function NovaRandom_Standard() { return {seed: 0, enemies: true, bosses: true, items: true}; }

function NovaRandom_Copy(cfg) {
    if (!is_struct(cfg)) return NovaRandom_Off();
    var seed = NovaShape_IsNumber(cfg[$ "seed"], 0, NovaRandom_SeedMax) ? clamp(floor(cfg.seed), 0, NovaRandom_SeedMax) : 0;
    return {
        seed: seed,
        enemies: cfg[$ "enemies"] == true || cfg[$ "enemies"] == 1,
        bosses: cfg[$ "bosses"] == true || cfg[$ "bosses"] == 1,
        items: cfg[$ "items"] == true || cfg[$ "items"] == 1
    };
}

function NovaRandom_Any(cfg) {
    return is_struct(cfg) && (cfg.seed > 0 || cfg.enemies || cfg.bosses || cfg.items);
}

// 0 = Off, 1 = On (all three shuffles with a random seed), 2 = Custom
function NovaRandom_Mode(cfg) {
    if (!NovaRandom_Any(cfg)) return 0;
    if (cfg.seed == 0 && cfg.enemies && cfg.bosses && cfg.items) return 1;
    return 2;
}

function NovaRandom_Flags(cfg) {
    if (!is_struct(cfg)) return 0;
    return (cfg.enemies ? 1 : 0) | (cfg.bosses ? 2 : 0) | (cfg.items ? 4 : 0);
}

function NovaRandom_SeedText(seed) {
    var whole = clamp(floor(seed), 0, NovaRandom_SeedMax);
    if (whole <= 0) return "";
    var text = string(whole);
    while (string_length(text) < NovaRandom_SeedDigits) text = "0" + text;
    return text;
}

function NovaRandom_SeedCode(seed) {
    var text = NovaRandom_SeedText(seed);
    return text == "" ? "" : string_copy(text, 1, 3) + "-" + string_copy(text, 4, 3);
}

// Pure integer Lehmer generator (mod 2^31 - 1, multiplier 48271). Every product
// stays below 2^47, so every platform computes the same sequence to the last bit.
function NovaRandom_Step(state) {
    var next = (state * 48271) mod 2147483647;
    return next <= 0 ? next + 2147483646 : next;
}

function NovaRandom_Mix(a, b, c = 1) {
    var state = ((abs(floor(a)) mod 2147483646) + 1);
    state = NovaRandom_Step(state);
    state = ((state + abs(floor(b)) * 65537 + 17) mod 2147483646) + 1;
    state = NovaRandom_Step(state);
    state = ((state + abs(floor(c)) * 131071 + 31) mod 2147483646) + 1;
    state = NovaRandom_Step(state);
    return NovaRandom_Step(state);
}

function NovaRandom_FloorSeed(run_seed, level_index, flags) {
    return NovaRandom_Mix(run_seed, level_index + 1, flags + 1);
}

// Four Zelda item icons (0..11, matching NovaTogether_Icon) derived from the
// seed and rule flags so racers can verify identical runs at a glance.
function NovaRandom_HashIcons(run_seed, flags) {
    var state = NovaRandom_Mix(run_seed, flags + 97, 7331);
    var icons = array_create(4, 0);
    for (var i = 0; i < 4; i++) {
        state = NovaRandom_Step(state);
        icons[i] = state mod 12;
    }
    return icons;
}

// ---- Active run state

function NovaRandom_StateOff() {
    return {
        active: false,
        started: false,
        seed: 0,
        run_seed: 0,
        enemies: false,
        bosses: false,
        items: false,
        boss_map: undefined,
        enemy_pools: undefined,
        wall_pools: undefined,
        dungeon_plans: undefined
    };
}

global.NovaRandom = NovaRandom_StateOff();
global.NovaRandom_ItemPools = undefined;

function NovaRandom_Reset() { global.NovaRandom = NovaRandom_StateOff(); }
function NovaRandom_IsOn() { return global.NovaRandom.active; }
function NovaRandom_EnemizerOn() { return global.NovaRandom.active && global.NovaRandom.enemies; }
function NovaRandom_BossShuffleOn() { return global.NovaRandom.active && global.NovaRandom.bosses; }
function NovaRandom_OpenItemsOn() { return global.NovaRandom.active && global.NovaRandom.items; }

function NovaRandom_Apply(cfg) {
    if (!NovaRandom_Any(cfg) || global.NovaOpenGame != undefined) {
        NovaRandom_Reset();
        return;
    }
    var copy = NovaRandom_Copy(cfg);
    var run = NovaRandom_StateOff();
    run.active = true;
    run.seed = copy.seed;
    run.run_seed = copy.seed > 0 ? copy.seed : irandom_range(1, NovaRandom_SeedMax);
    run.enemies = copy.enemies;
    run.bosses = copy.bosses;
    run.items = copy.items;
    global.NovaRandom = run;
    NovaRandom_BuildPlan();
}

// Called at the start of a fresh run in oGame/Create_0. On Start Over, a fixed
// seed replays identically while an unseeded run rolls a fresh seed.
function NovaRandom_StartRun() {
    var run = global.NovaRandom;
    if (!run.active) return;
    if (run.started && run.seed == 0) run.run_seed = irandom_range(1, NovaRandom_SeedMax);
    run.started = true;
    NovaRandom_BuildPlan();
    random_set_seed(NovaRandom_FloorSeed(run.run_seed, 0, NovaRandom_Flags(run)));
    TreasureLimiter_Reset();
    if (run.items) {
        for (var i = 0; i < ItemClasses; i++) global.ItemData[i].LimitCount = 0;
    }
}

function NovaRandom_Save() {
    var run = global.NovaRandom;
    return {seed: run.seed, run_seed: run.run_seed, enemies: run.enemies, bosses: run.bosses, items: run.items};
}

function NovaRandom_Fits(saved) {
    if (saved == undefined) return true;
    if (!is_struct(saved)) return false;
    if (!NovaShape_IsWhole(saved[$ "seed"], 0, NovaRandom_SeedMax)) return false;
    if (!NovaShape_IsWhole(saved[$ "run_seed"], 1, NovaRandom_SeedMax)) return false;
    var keys = ["enemies", "bosses", "items"];
    for (var i = 0; i < array_length(keys); i++) {
        var val = saved[$ keys[i]];
        if (!is_bool(val) && !NovaShape_IsWhole(val, 0, 1)) return false;
    }
    return true;
}

function NovaRandom_Load(saved) {
    if (!is_struct(saved) || !NovaRandom_Fits(saved)) {
        NovaRandom_Reset();
        return;
    }
    var run = NovaRandom_StateOff();
    run.active = true;
    run.started = true;
    run.seed = floor(saved.seed);
    run.run_seed = floor(saved.run_seed);
    run.enemies = saved.enemies == true || saved.enemies == 1;
    run.bosses = saved.bosses == true || saved.bosses == 1;
    run.items = saved.items == true || saved.items == 1;
    global.NovaRandom = run;
    NovaRandom_BuildPlan();
}

// ---- Deterministic run plan (dungeon templates, boss order, enemy pools)

function NovaRandom_BuildPlan() {
    var run = global.NovaRandom;
    if (!run.active) return;
    var flags = NovaRandom_Flags(run);
    var state = NovaRandom_Mix(run.run_seed, flags + 13, 4219);

    // Dungeon template index per floor, independent of each player's profile history
    var class_lists = array_create(DungeonClasses - 1, undefined);
    var class_pos = array_create(DungeonClasses - 1, 0);
    for (var c = 0; c < DungeonClasses - 1; c++) {
        var count = array_length(global.Templates_Dungeon[c]);
        var order = array_create(count, 0);
        for (var i = 0; i < count; i++) order[i] = i;
        for (var i = count - 1; i > 0; i--) {
            state = NovaRandom_Step(state);
            var j = state mod (i + 1);
            var tmp = order[i];
            order[i] = order[j];
            order[j] = tmp;
        }
        class_lists[c] = order;
    }
    var plans = array_create(DungeonLevels, 0);
    for (var lv = 0; lv < DungeonLevels; lv++) {
        var cls = Dungeon_PickClass(lv);
        if (cls == DungeonClass.Special) continue;
        var list = class_lists[cls];
        plans[lv] = list[class_pos[cls] mod array_length(list)];
        class_pos[cls]++;
    }
    run.dungeon_plans = plans;

    // Boss shuffle across floors 3 (Armos), 7 (Lanmola), 11 (Moldorm).
    // Five non-identity permutations guarantee at least two bosses trade places.
    var bmap = array_create(DungeonLevels, 0);
    for (var lv = 0; lv < DungeonLevels; lv++) bmap[lv] = lv;
    if (run.bosses) {
        static boss_perms = [
            [DungeonLevel.CastleJails,  DungeonLevel.MoldormsLair, DungeonLevel.LanmolasLair],
            [DungeonLevel.LanmolasLair, DungeonLevel.CastleJails,  DungeonLevel.MoldormsLair],
            [DungeonLevel.LanmolasLair, DungeonLevel.MoldormsLair, DungeonLevel.CastleJails],
            [DungeonLevel.MoldormsLair, DungeonLevel.CastleJails,  DungeonLevel.LanmolasLair],
            [DungeonLevel.MoldormsLair, DungeonLevel.LanmolasLair, DungeonLevel.CastleJails]
        ];
        state = NovaRandom_Step(state);
        var perm = boss_perms[state mod array_length(boss_perms)];
        bmap[DungeonLevel.CastleJails] = perm[0];
        bmap[DungeonLevel.LanmolasLair] = perm[1];
        bmap[DungeonLevel.MoldormsLair] = perm[2];
    }
    run.boss_map = bmap;

    // Enemizer pools per combat floor
    if (run.enemies) NovaRandom_BuildEnemyPools(state);
    else {
        run.enemy_pools = undefined;
        run.wall_pools = undefined;
    }
}

function NovaRandom_PrepareFloor(level_index) {
    if (!NovaRandom_IsOn()) return;
    var run = global.NovaRandom;
    if (run.dungeon_plans == undefined) NovaRandom_BuildPlan();
    random_set_seed(NovaRandom_FloorSeed(run.run_seed, level_index, NovaRandom_Flags(run)));
    NovaRandom_RenewBags();
}

// Reset room template bags and transform order so every racer sees the same floor
function NovaRandom_RenewBags() {
    for (var c = 0; c < RoomTemplateClasses; c++) {
        var subs = array_length(global.UnusedRoomTemplatesList[c]);
        for (var s = 0; s < subs; s++) ds_list_clear(global.UnusedRoomTemplatesList[c][s]);
    }
    ds_list_clear(global.RoomTransformTypeList);
    for (var t = 0; t < TransformTypes; t++) ds_list_add(global.RoomTransformTypeList, t);
    ResetUnusedPrisonerList();
    ResetUnusedShopKeeperList();
}

function NovaRandom_DungeonTemplate(level_index) {
    var run = global.NovaRandom;
    if (run.dungeon_plans == undefined) NovaRandom_BuildPlan();
    return run.dungeon_plans[level_index];
}

// ---- Boss Shuffle

function NovaRandom_BossAt(level_index) {
    if (!NovaRandom_BossShuffleOn()) return level_index;
    var run = global.NovaRandom;
    if (run.boss_map == undefined) NovaRandom_BuildPlan();
    return run.boss_map[level_index];
}

function NovaRandom_BossSlotEnergy(level_index) {
    switch (level_index) {
        case DungeonLevel.CastleJails: return 10;
        case DungeonLevel.LanmolasLair: return 11;
        case DungeonLevel.MoldormsLair: return 12;
    }
    return 11;
}

function NovaRandom_BossAttack(default_attack) {
    if (!NovaRandom_BossShuffleOn() || !is_struct(global.Level)) return default_attack;
    switch (global.Level.Index) {
        case DungeonLevel.CastleJails: return min(default_attack, 1.25);
        case DungeonLevel.LanmolasLair: return clamp(default_attack, 1.5, 2.25);
        case DungeonLevel.MoldormsLair: return max(default_attack, 2);
    }
    return default_attack;
}

// ---- Enemizer (terrain-safe cross-floor enemy pools)

function NovaRandom_BuildEnemyPools(state) {
    var run = global.NovaRandom;
    // Stairs-safe, key-holding enemies with PackPoints <= 4: guarantees every
    // room, key room and stair room always has valid spawnable enemies.
    var anchors = [
        oEnemy_Rat, oEnemy_Rope, oEnemy_Popo, oEnemy_Skeleton, oEnemy_Crab,
        oEnemy_Gibdo, oEnemy_Octorok, oEnemy_SnapDragon, oEnemy_Soldier_Simple,
        oEnemy_Soldier_Advanced
    ];
    // General combat enemies safe on any dungeon floor.
    var general = [
        oEnemy_Rat, oEnemy_Keese, oEnemy_Rope, oEnemy_Buzz, oEnemy_Poe,
        oEnemy_Bari, oEnemy_Zol, oEnemy_BuzzBlob, oEnemy_Pikit, oEnemy_Popo,
        oEnemy_Skeleton, oEnemy_Hoarder, oEnemy_Crab, oEnemy_Gibdo, oEnemy_Helmasaur,
        oEnemy_Kodongo, oEnemy_Moldorm, oEnemy_Octorok, oEnemy_Ropa, oEnemy_Wizzrobe,
        oEnemy_HardhatBeetle, oEnemy_SnapDragon, oEnemy_Goriya, oEnemy_Zirro,
        oEnemy_Zazak, oEnemy_Eyegore, oEnemy_Tektite, oEnemy_Armos, oEnemy_Hinox,
        oEnemy_Soldier_Simple, oEnemy_Soldier_Advanced, oEnemy_Soldier_Mace, oEnemy_Bubble
    ];
    var combat_floors = [
        DungeonLevel.Castle, DungeonLevel.CastleBasement, DungeonLevel.CastleJails,
        DungeonLevel.Catacombs, DungeonLevel.Sewers, DungeonLevel.LanmolasLair,
        DungeonLevel.Ruins, DungeonLevel.WaterTemple, DungeonLevel.MoldormsLair,
        DungeonLevel.Aghanim1
    ];
    var pools = array_create(DungeonLevels, undefined);
    var walls = array_create(DungeonLevels, undefined);
    var enemy_count = array_length(global.EnemyData);

    for (var f = 0; f < array_length(combat_floors); f++) {
        var lv = combat_floors[f];
        var weights = array_create(enemy_count, 0);
        var chosen = [];

        // Pick 2 distinct anchor enemies (at least one with PackPoints <= 3)
        for (var a = 0; a < 2; a++) {
            var guard = 0;
            while (guard++ < 40) {
                state = NovaRandom_Step(state);
                var pick = anchors[state mod array_length(anchors)];
                if (array_contains(chosen, pick)) continue;
                if (a == 0 && global.EnemyData[pick].PackPoints > 3) continue;
                array_push(chosen, pick);
                state = NovaRandom_Step(state);
                weights[pick] = 2 + (state mod 2);
                break;
            }
        }

        // Pick 3..4 more distinct enemies from the full roster
        state = NovaRandom_Step(state);
        var extras = 3 + (state mod 2);
        for (var e = 0; e < extras; e++) {
            var guard = 0;
            while (guard++ < 60) {
                state = NovaRandom_Step(state);
                var pick = general[state mod array_length(general)];
                if (array_contains(chosen, pick)) continue;
                array_push(chosen, pick);
                state = NovaRandom_Step(state);
                weights[pick] = pick == oEnemy_Bubble ? 1 : 1 + (state mod 3);
                break;
            }
        }

        // Terrain-specific bonus enemies only on floors that have that terrain
        if (lv == DungeonLevel.Sewers || lv == DungeonLevel.WaterTemple || lv == DungeonLevel.Aghanim1) {
            state = NovaRandom_Step(state);
            if ((state mod 2) == 0) {
                state = NovaRandom_Step(state);
                var water_foe = (state mod 2) == 0 ? oEnemy_Hover : oEnemy_Kyameron_Emitter;
                weights[water_foe] = 2;
            }
        }
        if (lv == DungeonLevel.LanmolasLair) {
            state = NovaRandom_Step(state);
            if ((state mod 2) == 0) {
                state = NovaRandom_Step(state);
                var sand_foe = (state mod 2) == 0 ? oEnemy_Leever : oEnemy_Geldman;
                weights[sand_foe] = 2;
            }
        }

        pools[lv] = weights;

        // Wall hazards shuffled on floors 2..12
        var w = [0, 0, 0]; // Beamos, Cannon, Medusa
        if (lv >= DungeonLevel.CastleBasement) {
            var wall_kinds = lv <= DungeonLevel.CastleJails ? 1 : 2;
            for (var k = 0; k < wall_kinds; k++) {
                state = NovaRandom_Step(state);
                var kind = state mod 3;
                state = NovaRandom_Step(state);
                w[kind] = 1 + (state mod 2);
            }
        }
        walls[lv] = w;
    }

    run.enemy_pools = pools;
    run.wall_pools = walls;
}

function NovaRandom_EnemyWeight(obj_index, level_index) {
    var run = global.NovaRandom;
    if (run.enemy_pools == undefined) NovaRandom_BuildPlan();
    var weights = run.enemy_pools[level_index];
    if (!is_array(weights) || obj_index < 0 || obj_index >= array_length(weights)) return global.EnemyData[obj_index].Levels[level_index];
    return weights[obj_index];
}

function NovaRandom_WallWeight(obj_index, level_index) {
    var run = global.NovaRandom;
    if (run.wall_pools == undefined) NovaRandom_BuildPlan();
    var w = run.wall_pools[level_index];
    if (!is_array(w)) return global.EnemyData[obj_index].Levels[level_index];
    switch (obj_index) {
        case oEnemy_Beamos: return w[0];
        case oEnemy_Cannon: return w[1];
        case oEnemy_Medusa: return w[2];
    }
    return 0;
}

function NovaRandom_AdjustEnergyIndex(energy_index, obj_index) {
    if (!is_struct(global.Level)) return energy_index;
    if (NovaRandom_BossShuffleOn()) {
        switch (obj_index) {
            case oBoss_Armos:
            case oBoss_Lanmola_C:
            case oBoss_Lanmola:
            case oBoss_Moldorm:
                return NovaRandom_BossSlotEnergy(global.Level.Index);
        }
    }
    if (NovaRandom_EnemizerOn() && energy_index <= 9) {
        var cap = 9;
        switch (global.Level.Index) {
            case DungeonLevel.Castle:
            case DungeonLevel.CastleBasement: cap = 3; break;
            case DungeonLevel.CastleJails:
            case DungeonLevel.Catacombs: cap = 5; break;
            case DungeonLevel.Sewers: cap = 6; break;
            case DungeonLevel.LanmolasLair:
            case DungeonLevel.Ruins: cap = 7; break;
            case DungeonLevel.WaterTemple: cap = 8; break;
        }
        return min(energy_index, cap);
    }
    return energy_index;
}

function NovaRandom_ScaleEnemy(inst) {
    if (!NovaRandom_EnemizerOn() || !instance_exists(inst) || !is_struct(global.Level)) return;
    var cap = 99;
    switch (global.Level.Index) {
        case DungeonLevel.Castle: cap = 0.75; break;
        case DungeonLevel.CastleBasement: cap = 1; break;
        case DungeonLevel.CastleJails:
        case DungeonLevel.Catacombs: cap = 1.5; break;
        case DungeonLevel.Sewers: cap = 1.75; break;
        case DungeonLevel.LanmolasLair:
        case DungeonLevel.Ruins: cap = 2.25; break;
        case DungeonLevel.WaterTemple: cap = 2.75; break;
    }
    if (inst.Attack > cap) inst.Attack = cap;
}

// ---- Open Item Pool

function NovaRandom_InitItemPools() {
    if (is_array(global.NovaRandom_ItemPools)) return;
    var pools = [];

    // Open chest pool: lower rupee filler, adds Boomerang, Hookshot, Pendant,
    // and MoonPearl alongside every gear and bag upgrade from floor 1.
    var chest = ds_list_create();
    repeat (12) ds_list_add(chest, ItemClass.Rupee);
    repeat (3) ds_list_add(chest, ItemClass.Map, ItemClass.Compass);
    repeat (2) ds_list_add(chest, ItemClass.Gem, ItemClass.Kinstone, ItemClass.MagicLarge, ItemClass.Food, ItemClass.Pop, ItemClass.Orb, ItemClass.Potion, ItemClass.Arrows, ItemClass.Bombs, ItemClass.Coupon);
    repeat (3) ds_list_add(chest, ItemClass.BagSlot, ItemClass.HeartPiece);
    repeat (2) ds_list_add(chest, ItemClass.Bow, ItemClass.Ring, ItemClass.Rod, ItemClass.Shield, ItemClass.Sword, ItemClass.Tunic, ItemClass.Gloves, ItemClass.Pendant, ItemClass.Lamp, ItemClass.Cape);
    ds_list_add(chest, ItemClass.Boomerang, ItemClass.Hookshot, ItemClass.MoonPearl, ItemClass.ArrowQuiver, ItemClass.BombBag, ItemClass.GemBag, ItemClass.FoodBag, ItemClass.PendantBag);
    pools[ItemFrom.Treasure] = chest;

    // Open shop pool: includes Boomerang, Hookshot and MoonPearl
    var shop = ds_list_create();
    ds_list_copy(shop, global.PossibleItemLists[ItemFrom.Shop]);
    repeat (2) ds_list_add(shop, ItemClass.Boomerang, ItemClass.Hookshot, ItemClass.MoonPearl);
    pools[ItemFrom.Shop] = shop;

    // Slightly livelier pot pool (consumables and pickups only, never unique gear)
    var pot = ds_list_create();
    ds_list_copy(pot, global.PossibleItemLists[ItemFrom.Pot]);
    repeat (3) ds_list_add(pot, ItemClass.Bombs, ItemClass.Arrows, ItemClass.Gem, ItemClass.Orb, ItemClass.Kinstone, ItemClass.Fairy);
    pools[ItemFrom.Pot] = pot;

    global.NovaRandom_ItemPools = pools;
}

function NovaRandom_ItemPool(from_kind) {
    NovaRandom_InitItemPools();
    if (from_kind >= 0 && from_kind < array_length(global.NovaRandom_ItemPools)) {
        var custom = global.NovaRandom_ItemPools[from_kind];
        if (custom != undefined && ds_exists(custom, ds_type_list)) return custom;
    }
    return global.PossibleItemLists[from_kind];
}
