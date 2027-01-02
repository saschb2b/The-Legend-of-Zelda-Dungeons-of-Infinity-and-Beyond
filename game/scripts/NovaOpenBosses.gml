// A boss whom a group of an open dungeon fights together. Every game has a boss of its own who goes his own ways, but each blow of one of them counts for all. What they
// share is the energy of his lives, and a life has the same name in every game: an Armos knight by his number, a Lanmola by hers.

#macro NovaOpenLastKnight 6 // as soon as he is alone he has all of his energy again, whichever of them he is. So that is a life of its own

// Somebody begins to fight here, alone or with whoever of the group is here already. What he has done in an earlier attempt does not count
function NovaOpen_Challenge(place) {
    if (!NovaOpen_Request(NovaOpenAct.Arena, global.NovaOpenGame.team ? 0 : beyond_open_info(NovaOpenField.Me))) return;
    place.arena = true;
    place.lives = {};
    place.blows = [];
    place.hit = false;
    place.reported = false;
}

// What this game knows of a life. What it has lost since the last step was done here, and the host has to know of it. `lost`: so much more the others have taken from it.
// Too little to matter is only what remains of the 1/256 hearts in which the host counts
function NovaOpen_Life(place, kind, number, start, energy) {
    var name = string(kind) + ":" + string(number), life = place.lives[$ name];
    if (life == undefined) {
        life = {spot: (kind mod 1024) * 4194304 + 2047 * 2048 + number, pack: place.pack, start: start, last: 0, lost: 0};
        life.last = start - beyond_open_damage(life.spot) / 256;
        place.lives[$ name] = life;
    }
    if (life.last - energy > EnemyEnergyConsideredDead) NovaOpen_Blow(place, life, life.last - max(0, energy));
    life.last = energy;
    life.lost = energy - max(0, life.start - beyond_open_damage(life.spot) / 256);
    if (life.lost <= EnemyEnergyConsideredDead) life.lost = 0;
    return life;
}

// The blows of the others reach a boss as soon as he can be struck at all
function NovaOpen_Bosses(place) {
    if (beyond_open_info(NovaOpenField.Arena) == 0) return; // the host has not answered yet, or it is over
    with (oBoss_Armos) {
        var life = NovaOpen_Life(place, oBoss_Armos, id == oBoss_Armos_C.LastArmos_Inst ? NovaOpenLastKnight : ID, EnergyMax, Energy);
        // All of them go on together, also one who was just falling. Then he falls once more
        if (life.lost > 0 || (Energy <= EnemyEnergyConsideredDead && State != EnemyState.KnockBack)) {
            Enemy_Hit_KnockBack(false, life.lost);
            life.last = Energy;
        }
    }
    with (oBoss_Lanmola_C) for (var i = 0; i < 3; i++) {
        var life = NovaOpen_Life(place, oBoss_Lanmola, i, EnergyMax, Energy[i]); // the blow that ends it has to get to the others, too
        if (life.lost > 0 && !Hit[i] && !Destroyed[i]) with (oBoss_Lanmola) if (ID == i) {
            Energy -= life.lost;
            life.last -= life.lost;
            NovaStruck = true;
        }
    }
    with (oBoss_Moldorm) {
        var life = NovaOpen_Life(place, oBoss_Moldorm, 0, EnergyMax, Energy);
        if (life.lost > 0 && State == EnemyState.Walking) {
            Energy -= life.lost;
            life.last = Energy;
            with (oBoss_Moldorm_Tail) NovaStruck = true;
        }
    }
    with (oBoss_Aghanim) {
        var life = NovaOpen_Life(place, oBoss_Aghanim, 0, max(EnergyMax, Energy), Energy);
        if (life.lost > 0 && !Intro && !GravityBall && (State == EnemyState.Standing || State == EnemyState.Shooting)) {
            Enemy_Hit_KnockBack(false, life.lost);
            life.last = Energy;
        }
    }
    NovaOpen_Report(place);
}

// Of a Lanmola's head or Moldorm's tail: somebody else has struck it, and its energy is less already
function NovaOpen_IsStruck() {
    if (!variable_instance_exists(id, "NovaStruck") || !NovaStruck) return false;
    NovaStruck = false;
    return true;
}
