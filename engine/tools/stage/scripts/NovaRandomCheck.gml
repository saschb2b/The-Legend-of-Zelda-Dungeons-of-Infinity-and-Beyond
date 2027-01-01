// Test-only checks for Randomizer mode (engine/tests/randomizer.py).

function NovaRandomCheck_Apply(seed, enemies, bosses, items) {
    NovaRandom_Apply({seed: seed, enemies: enemies != 0, bosses: bosses != 0, items: items != 0});
}

function NovaRandomCheck_Report() {
    var run = global.NovaRandom;
    var lv = is_struct(global.Level) ? global.Level.Index : -1;
    var tmpl = is_struct(global.Level) ? global.Level.DungeonTemplate_Index : -1;
    var boss_at = lv >= 0 ? NovaRandom_BossAt(lv) : -1;
    var boss_room_tmpl = "";
    if (is_struct(global.Level) && global.Level.RoomIndex_Boss >= 0) {
        boss_room_tmpl = string(global.Level.Rooms[global.Level.RoomIndex_Boss].TemplateName);
    }
    var bosses = [];
    with (oBoss_Armos) array_push(bosses, "Armos:" + string(EnergyMax) + ":" + string(Attack));
    with (oBoss_Lanmola_C) array_push(bosses, "Lanmola:" + string(EnergyMax));
    with (oBoss_Lanmola) array_push(bosses, "LanmolaHead:" + string(Attack));
    with (oBoss_Moldorm) array_push(bosses, "Moldorm:" + string(EnergyMax) + ":" + string(LowEnergy));
    array_sort(bosses, true);
    var enemy_objs = [];
    with (oEnemy) {
        var name = object_get_name(object_index);
        if (!array_contains(enemy_objs, name)) array_push(enemy_objs, name);
    }
    array_sort(enemy_objs, true);

    var open_ok = 0;
    if (is_struct(global.Level) && instance_exists(oLink)) {
        var cap_off = !AttackOrDefenseTooHigh(8);
        var old_lim = global.ItemData[ItemClass.Rupee].LimitCount;
        global.ItemData[ItemClass.Rupee].LimitCount = 10;
        var lim_off = Item_Allowed(ItemClass.Rupee, 0, ItemFrom.Treasure);
        global.ItemData[ItemClass.Rupee].LimitCount = old_lim;
        var pend_ok = Item_Allowed(ItemClass.Pendant, Pendant.Secrets, ItemFrom.Treasure);
        var bow_ok = Item_Allowed(ItemClass.Bow, 1, ItemFrom.Treasure);
        open_ok = (cap_off && lim_off && pend_ok && bow_ok) ? 1 : 0;
    }

    show_debug_message("[random] active=" + string(run.active ? 1 : 0)
        + " seed=" + string(run.seed) + " run_seed=" + string(run.run_seed)
        + " flags=" + string(NovaRandom_Flags(run))
        + " floor=" + string(lv) + " tmpl=" + string(tmpl)
        + " boss_at=" + string(boss_at) + " boss_tmpl=" + boss_room_tmpl
        + " open_ok=" + string(open_ok)
        + " bosses=" + string_join_ext(",", bosses)
        + " enemies=" + string_join_ext(",", enemy_objs));
}
