// What the laboratory (NovaRules.gml) counts of enemies: whom each of Link's weapons hurts and how often it has to hit, and what each of them does to him.
// All of it happens in one step. The game's own functions decide, this only asks them again and again.

// Somebody of this kind as he is made on this floor
function NovaRules_Foe(object, floor_number) {
    var was = global.Level.Index, one = noone;
    global.Level.Index = floor_number;
    random_set_seed(1);
    try {
        var about = {FloorLevel: UPPER, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1, EnemyIndex: 0, HeadIndex: 0, From: ItemFrom.Enemy};
        if (object == oBoss_Armos) one = instance_create_layer(oLink.x, oLink.y, "System", oBoss_Armos_C, about).ArmosInst[0];
        else one = instance_create_layer(oLink.x + 12, oLink.y, "Objs_Upper", object, about);
        with (one) if (object_index == oEnemy_Soldier_Advanced) event_perform(ev_step, ev_step_begin);  // where he learns his colour on the last floors
    } catch (error) {
        with (object) instance_destroy(id, false);
        one = noone;
    }
    global.Level.Index = was;
    return one;
}
function NovaRules_Gone(object) {
    var kinds = [oSoldierWeapon, oBoss_Armos_C, oEnemy, oProjectile, oItem, oEffects, object];
    for (var i = 0; i < array_length(kinds); i++) with (kinds[i]) instance_destroy(id, false);  // some of them have made others
    with (oLink) {
        State = LinkState.Standing;
        Invincible = false;
        HitFlashingStatus = false;
        BounceBack = false;
        for (var i = 0; i < 12; i++) alarm[i] = -1;
        vx = 0;
        vy = 0;
    }
}
function NovaRules_Kind(object) {
    return string_replace(string_replace(object_get_name(object), "oEnemy_", ""), "oBoss_", "boss ");
}
// He is this in the moment in which one can hurt him
function NovaRules_Open(object) {
    switch (object) {
        case oEnemy_Wizzrobe: return EnemyState.Shooting;
        case oBoss_Aghanim: return EnemyState.Standing;
        case oBoss_Armos: return EnemyState.Jumping;
    }
    return EnemyState.Walking;
}
// What becomes of him if this weapon hits him until something happens: the number of hits until he is dead, or a word
function NovaRules_Fight(object, floor_number, weapon, open) {
    var one = NovaRules_Foe(object, floor_number), ends = "", hits = 0;
    if (one == noone) return "?";
    try {
        while (ends == "" && hits < 60) {
            with (one) with (one) {  // twice, so that he is his own `other`, as in his own step
                State = open ? NovaRules_Open(object) : EnemyState.Idle;
                Hit = false;
                Hit_Allowed = true;
                if (!open) {
                    if (object == oEnemy_Helmasaur) Dir = OppositeDir(oLink.Facing);
                    if (variable_instance_exists(id, "Pushback")) Pushback = true;
                    if (object == oEnemy_Bari) CanShock = true;
                } else if (object == oEnemy_Helmasaur) Dir = oLink.Facing;
                var before = Energy;
                if (!Enemy_LinkWeaponHit(weapon, 0, id, x, y, 0)) { ends = "nothing"; break; }
                hits++;
                Enemy_CheckHit();
                if (State == EnemyState.OnFire) ends = "burns";
                else if (State == EnemyState.Frozen) ends = "freezes";
                else if (State == EnemyState.Stone) ends = "stone";
                else if (State == EnemyState.Transformed) ends = "changes";
                else if (State == EnemyState.Shock) ends = "shocks Link";
                else if (State == EnemyState.PushBack) ends = "pushes";
                else if (State == EnemyState.KnockBack && Hit_Stun) ends = "stuns";
                else if (Energy <= EnemyEnergyConsideredDead) ends = string(hits);
                else if (Energy == before) ends = State == EnemyState.KnockBack ? "throws" : "clinks";
            }
        }
    } catch (error) { ends = "? " + (is_struct(error) ? error.message : string(error)); }
    NovaRules_Gone(object);
    return ends == "" ? "endless" : ends;
}
// What he is made with on each floor on which he lives, or on all if nobody chooses him by chance: "1-11: 4, 12: 6"
function NovaRules_ByFloor(values) {
    var text = "", begun = 0;
    for (var i = 1; i <= array_length(values); i++) {
        if (i < array_length(values) && values[i] == values[begun]) continue;
        if (values[begun] != undefined) text += (text == "" ? "" : ", ") + string(begun + 1) + (i - 1 > begun ? "-" + string(i) : "") + ": " + NovaRules_Number(values[begun]);
        begun = i;
    }
    return text;
}
function NovaRules_Weapons(object, at, open) {
    var names = ["sword", "pot", "arrow", "boomerang", "hookshot", "bomb", "fire", "ice", "sword beam", "stone", "powder"], swords = "", others = "";
    for (var level = 0; level < 6; level++) {
        NovaRules_Gear(level, 0, -1, -1);
        swords += (level > 0 ? ", " : "") + NovaRules_Fight(object, at, LinkWeaponClass.Sword, open);
    }
    for (var weapon = 1; weapon < LinkWeapons; weapon++) {
        NovaRules_Gear(0, 0, -1, -1);
        var first = NovaRules_Fight(object, at, weapon, open);
        NovaRules_Gear(5, 0, -1, 1);
        var best = NovaRules_Fight(object, at, weapon, open);
        others += (weapon > 1 ? ", " : "") + names[weapon] + " " + first + (best == first ? "" : " to " + best);
    }
    NovaRules_Gear(0, 0, -1, -1);
    return [swords, others];
}
function NovaRules_Foes() {
    for (var object = 0; object < array_length(global.EnemyData); object++) {
        if (!is_struct(global.EnemyData[object])) continue;
        var kind = NovaRules_Kind(object), often = global.EnemyData[object].Levels, by_chance = false, energies = array_create(13, undefined), strengths = array_create(13, undefined), known = [];
        for (var i = 0; i < 13; i++) by_chance = by_chance || often[i] > 0;
        for (var i = 0; i < 13; i++) {
            if (by_chance && often[i] == 0) continue;
            var one = NovaRules_Foe(object, i + 1);
            if (one == noone) continue;
            energies[i] = one.Energy;
            strengths[i] = one.Attack;
            NovaRules_Gone(object);
        }
        if (by_chance) NovaRules_Tell(kind + ", how often on each floor", string_replace_all(string_join_ext(" ", often), ".00", ""));
        NovaRules_Tell(kind + ", energy by floor", NovaRules_ByFloor(energies));
        NovaRules_Tell(kind + ", strength by floor", NovaRules_ByFloor(strengths));
        for (var i = 0; i < 13; i++) {
            if (energies[i] == undefined || array_contains(known, energies[i])) continue;
            array_push(known, energies[i]);
            var who = kind + (array_length(known) > 1 ? " with " + NovaRules_Number(energies[i]) + " of energy" : "");
            var awake = NovaRules_Weapons(object, i + 1, true);
            NovaRules_Tell(who + ", hits of each sword", awake[0]);
            NovaRules_Tell(who + ", hits of the others, with the first sword and with the best", awake[1]);
            if (array_length(known) > 1) continue;
            var asleep = NovaRules_Weapons(object, i + 1, false);
            if (asleep[0] != awake[0]) NovaRules_Tell(kind + " asleep or on guard, hits of each sword", asleep[0]);
            if (asleep[1] != awake[1]) NovaRules_Tell(kind + " asleep or on guard, hits of the others, with the first sword and with the best", asleep[1]);
        }
    }
}
function NovaRules_Number(value) {
    var text = string_format(value, 1, 4);
    while (string_char_at(text, string_length(text)) == "0") text = string_delete(text, string_length(text), 1);
    return string_char_at(text, string_length(text)) == "." ? string_delete(text, string_length(text), 1) : text;
}
// What Link has lost and how he is thrown when this touches him in this moment. Nothing is left of it afterwards
function NovaRules_Hurts() {
    var items = global.Inventory.ItemData, text = "";
    items[ItemClass.Heart].Amount = 16;
    items[ItemClass.Magic].Amount = MAGICAMOUNT_MAX;
    with (oLink) {
        State = LinkState.Standing;
        Invincible = false;
        vx = 0;
        vy = 0;
        CheckEnemies();
        if (State == LinkState.Shocked) text = "shocks him with " + NovaRules_Number(ShockEnemyAttack);
        else if (State == LinkState.Hit) {
            text = "takes " + NovaRules_Number(16 - items[ItemClass.Heart].Amount) + ", throws " + NovaRules_Number(point_distance(0, 0, vx, vy)) + " a step for " + string(alarm[2]);
            if (items[ItemClass.Magic].Amount < MAGICAMOUNT_MAX) text += ", takes " + NovaRules_Number(MAGICAMOUNT_MAX - items[ItemClass.Magic].Amount) + " of " + NovaRules_Number(MAGICAMOUNT_MAX) + " magic";
        } else text = "nothing";
    }
    items[ItemClass.Heart].Amount = 16;
    items[ItemClass.Magic].Amount = MAGICAMOUNT_MAX;
    return text;
}
function NovaRules_Touches() {
    for (var object = 0; object < array_length(global.EnemyData); object++) {
        if (!is_struct(global.EnemyData[object])) continue;
        var one = NovaRules_Foe(object, 7);
        if (one == noone) continue;
        with (one) {
            Enemy_UpdateState(NovaRules_Open(object));
            z = 0;
            x = oLink.x + 4;
            ObjSetY(oLink.y);
            vx = -1;
            if (object == oEnemy_Wallmaster) CanHurtLink = true;
        }
        NovaRules_Tell("touch of " + NovaRules_Kind(object) + " with a strength of " + NovaRules_Number(one.Attack), NovaRules_Hurts());
        NovaRules_Gone(object);
    }
}
// Moldorm keeps his energy in his head and loses it by his tail, and the last of the Armos is harder to hurt than the others
function NovaRules_Bosses() {
    var names = ["sword", "pot", "arrow", "boomerang", "hookshot", "bomb", "fire", "ice", "sword beam", "stone", "powder"];
    for (var round_ = 0; round_ < 2; round_++) {
        var text = "";
        for (var i = 0; i < LinkWeapons + 5; i++) {
            var weapon = i < 6 ? LinkWeaponClass.Sword : i - 5, taken = 0;
            NovaRules_Gear(i < 6 ? i : 0, 0, -1, -1);
            if (round_ == 0) {
                var head = NovaRules_Foe(oBoss_Moldorm, 12), before = head.Energy;
                head.State = EnemyState.Walking;
                with (oBoss_Moldorm_Tail) with (id) {
                    x = oLink.x + 60;  // away from the body, which hides him
                    ObjSetY(oLink.y);
                    State = EnemyState.Walking;
                    if (Enemy_LinkWeaponHit(weapon, 0, id, x, y, 0)) { Enemy_CheckHit(); event_perform(ev_step, ev_step_end); }
                }
                taken = before - head.Energy;
            } else {
                var last = NovaRules_Foe(oBoss_Armos, 3), before = last.Energy;
                oBoss_Armos_C.LastArmos_Inst = last;
                with (last) with (last) {
                    State = EnemyState.Jumping;
                    if (Enemy_LinkWeaponHit(weapon, 0, id, x, y, 0)) Enemy_CheckHit();
                }
                taken = before - last.Energy;
            }
            NovaRules_Gone(oBoss_Moldorm);
            text += (i == 0 ? "" : ", ") + (i < 6 ? "sword " + string(i + 1) : names[weapon]) + " " + NovaRules_Number(taken);
        }
        NovaRules_Tell(round_ == 0 ? "the tail of boss Moldorm, what a hit takes from him" : "the last of the boss Armos, what a hit takes from him", text);
    }
    NovaRules_Gear(0, 0, -1, -1);
}
// Everything that somebody throws or shoots: what it does to Link without a shield, and which shield holds it back from which side
function NovaRules_Shots() {
    var shields = ["none", "wooden", "triforce", "mirror", "golden"], sides = [["before", 4, 0], ["above", 0, -4], ["below", 0, 4], ["behind", -4, 0]];
    for (var object = 0; object_exists(object); object++) {
        if (!object_is_ancestor(object, oProjectile)) continue;
        var kind = string_replace(string_delete(object_get_name(object), 1, 1), "Enemy_", ""), told = "", held = "";
        try {
            for (var shield = -1; shield < 4; shield++) for (var side = 0; side < 4; side++) {
                NovaRules_Gear(0, 0, shield, -1);
                oLink.Facing = RIGHT;
                random_set_seed(1);
                var one = instance_create_layer(oLink.x + sides[side][1], oLink.y - 6 + sides[side][2], "Objs_Upper", object, {FloorLevel: UPPER, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1, Dir: LEFT, Index: 0, From: ItemFrom.Enemy});
                if (!one.Enemy) { instance_destroy(one, false); break; }
                one.x = oLink.x + sides[side][1];
                one.y = oLink.y - 6 + sides[side][2];
                oLink.DefensePoints = 0;  // the shield itself takes a part of what it does not hold back
                var hurts = NovaRules_Hurts();
                if (shield < 0 && side == 0) told = hurts;
                else if (shield < 0 && hurts != told) told += ", " + sides[side][0] + " " + hurts;
                else if (shield >= 0 && hurts == "nothing") held += (held == "" ? "" : ", ") + shields[shield + 1] + " " + sides[side][0];
                NovaRules_Gone(object);
            }
        } catch (error) {
            NovaRules_Gone(object);
            told = "? " + (is_struct(error) ? error.message : string(error));
        }
        if (told != "") NovaRules_Tell("shot " + kind, told + ", held back by " + (held == "" ? "nothing" : held));
    }
    NovaRules_Gear(0, 0, -1, -1);
}
// From which side the best shield holds something back while he does something else
function NovaRules_Shield() {
    var sides = [["the right", 4, 0], ["above", 0, -4], ["below", 0, 4], ["the left", -4, 0]], ways = [UP, DOWN, LEFT, RIGHT], names = ["up", "down", "left", "right"];
    var does = ["stands", "walks", "holds the sword out", "swings", "carries something", "wears the cape"];
    for (var what = 0; what < array_length(does); what++) for (var way = 0; way < 4; way++) {
        var held = "";
        for (var side = 0; side < 4; side++) {
            NovaRules_Gear(0, 0, 3, -1);
            var one = instance_create_layer(oLink.x + sides[side][1], oLink.y - 6 + sides[side][2], "Objs_Upper", oRedBall, {FloorLevel: UPPER, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1, Dir: LEFT});
            with (oLink) {
                Facing = ways[way];
                State = what == 1 ? LinkState.Walking : (what == 3 ? LinkState.Sword : LinkState.Standing);
                SwordCharge = what == 2 ? 0.5 : 0;
                ItemHolding = what == 4 ? id : noone;
                Cape = what == 5;
                if (Shield_Hit(one, one.x, one.y)) held += (held == "" ? "" : ", ") + sides[side][0];
                ItemHolding = noone;
                SwordCharge = 0;
                Cape = false;
            }
            NovaRules_Gone(oRedBall);
        }
        NovaRules_Tell("he looks " + names[way] + " and " + does[what] + ": the shield holds back what comes from", held == "" ? "nowhere" : held);
    }
    NovaRules_Gear(0, 0, -1, -1);
}
// What a hit of 2 takes with each tunic, shield and glove
function NovaRules_Defence() {
    for (var tunic = 0; tunic < 4; tunic++) for (var gloves = -1; gloves < 2; gloves++) {
        var text = "";
        for (var shield = -1; shield < 4; shield++) {
            NovaRules_Gear(0, tunic, shield, gloves);
            global.Inventory.ItemData[ItemClass.Heart].Amount = 16;
            with (oLink) LinkHit(0, 1, 1, 2);
            text += (shield < 0 ? "" : ", ") + NovaRules_Number(16 - global.Inventory.ItemData[ItemClass.Heart].Amount);
            NovaRules_Gone(oProjectile);
        }
        NovaRules_Tell("a hit of 2 with tunic " + string(tunic) + " and " + (gloves < 0 ? "no gloves" : "gloves " + string(gloves)) + ", without a shield and with each", text);
    }
    global.Inventory.ItemData[ItemClass.Heart].Amount = 16;
    NovaRules_Gear(0, 0, -1, -1);
}
// How many enemies come as guests to a room for two, for three and for four: into one that has few, one that is nearly full and one that is full for two already
function NovaRules_Guests() {
    for (var is_large = 0; is_large < 2; is_large++) for (var foes = 4; foes < 15; foes += 3) {
        var text = "";
        for (var heroes = 2; heroes <= NovaPartyMost; heroes++) text += (heroes == 2 ? "" : " ") + string(NovaPartyFoes_Wanted(heroes, is_large == 1, 0, foes));
        NovaRules_Tell("guests in " + (is_large == 1 ? "a large room" : "a small room") + " with " + string(foes) + " enemies, for two, three and four", text);
    }
    var one_by_one = "", had = 0;
    for (var heroes = 2; heroes <= NovaPartyMost; heroes++) {
        had = max(had, NovaPartyFoes_Wanted(heroes, true, had, 5 + had));
        one_by_one += (heroes == 2 ? "" : " ") + string(had);
    }
    NovaRules_Tell("guests in a large room with 5 enemies once the second, the third and the fourth of them have come in one after the other", one_by_one);
}
