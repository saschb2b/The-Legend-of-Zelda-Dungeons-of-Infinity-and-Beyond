// A player that walks by himself and presses the buttons of a controller. "STEP auto …" puts a task behind the others, and he does one after the
// other. Every change of his fingers stands in the log ("[press] STEP up&A"), so what he played can be played again with --input.
//   walk X Y              to a place of the room, in pixels from its corner, around what stands in the way
//   press A [STEPS]       A B X Y L R ZR STICK START SELECT up down left right, several with & between them
//   wait STEPS            and "until free": until he can walk
//   listen STEPS          waits, and reads on whenever somebody says something
//   door WHERE            through a door: top, bottom, left, right, or the number of the room behind it
//   fight [STEPS]         until nobody is left who can be hurt
//   chest                 opens the nearest chest that is closed
//   take OBJECT           walks onto the nearest one
//   beside OBJECT SIDE    stands above, below, left or right of it and looks at it
//   play [STEPS] [quick]  this floor as a player does it, and out of it, in so many steps at most: all rooms, keys, chests, shops, what lies there, the boss.
//                         quick: down as soon as he knows the stairs. late: that from floor 8 on
//   eat                   something out of his bag that gives hearts
//   raise                 helps his friend up, who floats beside him
//   answers yes|no        what he says to whoever asks him something
//   follow OBJECT [STEPS] walks up to the nearest one and stays beside it
//   drops ROUNDS          opens the bag, goes to the bombs and drops them, fast and slow, every second time by heart, and tells when something else was dropped
//   statues OBJECT STEPS  puts enemies of this kind into the corners of his room, comes near them in every way, and tells who stands still
//   say WORDS             a mark in the log
//   plan N                the next floor that the stage makes gets this plan of its kind
//   end                   ends the program
//   safe                  gives him back every heart that somebody takes, and counts them
//   hands                 throws away what he holds
//   stops STEP            ends all playing at this step, for what stands behind it
//   hears                 from now on tells when a sound begins
//   swing TIMES [STEPS]   the sword, once in so many steps
//   watch OBJECT [STEPS]  tells every so many steps where all of them are and what they do
//   shows FROM TO         tells between these steps what he sees and what he thinks of the places around him
//   tells [STEP]          from this step on tells what was there whenever something hurts him
//   minds                 from now on tells whenever one of two heroes is not as he should be (NovaMinds.gml)
//   visits [STEPS]        from now on one of the others goes home each time after so many steps, and comes in again after half as many (NovaBotParty.gml)
//   hand                  tells what lies on X
//   places                tells every door and thing of the room, and whether he gets there
//   inside                goes through all rooms of the floor with the stage and tells which doors and things belong together
//   opens [CHESTS], keys  tries with the stage every switch and torch, hidden chest, or key of the floor
//   stick, gaze, duel, lock, hits  with both sticks and ZL, for the eye behind him (NovaPilot.gml)
//   dance [ROUNDS] [MISSES] follows the arrows at Cucco Hop (NovaBotDance.gml)
//   pool [ROUNDS] [N]     plays at the pool table before him, so many rounds or until so many strokes are on it (NovaBotPool.gml)
//   ice [ROUNDS] [MISSES] pushes at the table of ice. A 1 in the repeating pattern aims wide for a moment
function NovaBot_New() { return {queue: [], tries_room: 0, task: undefined, frame: 0, age: 0, phase: 0, keys: [], held: "", target: noone, path: [], goal: [-1, -1],
    leg: 0, tries: 0, still: 0, was: [0, 0], box: noone, boxed: 0, boxtext: "", since: 0, bad: {}, bold: {}, missed: {}, answers: "no", inside: undefined, swing: 0, calm: 0,
    waits: 0, begun: 0, pressed: {}, fresh: [], miss: 0, tells: false, begins: 0, far: [], known: [], wide: 0, one: 0, watch: noone, often: 20,
    hears: false, sounds: [], round: 0, gap: 0, tap: "", hold: 0, side: 0, map: undefined, diary: [], shows: false, showsat: [-1, -1], ways: {},
    shotfor: "", shotat: 0, shotplace: [128, 146], health: 0, lost: 0, safe: false, seenframe: -1, dangers: [], struck: 0, goes: 0, before: [],
    spots_list: undefined, steers: true, vain: [], vainway: 0, vainenergy: 0, vaintimes: 0, eaten: 0, warps: 0, timed: undefined,
    timedagain: 0, meal: -1, tellsfrom: 0, stopsat: 0, one_side: false, lost_side: false, revived: -10000, steersuntil: 0, steersto: [0, 0], notes: [], strikesat: 0,
    heldup: 0, aligns: [0, 0], brave: 0, over_spikes: 0, off: undefined, offs: 0, energies: 0, better: 0, wasstate: 0, edges: {}, edgesroom: "", centre: undefined, centreroom: "",
    lazy: 0, least: 0, why: "", anyfoe: noone, anyuntil: 0, anyplace: undefined, legwas: -1, region: undefined, regionat: -1000, regionroom: -1, heart: [], helped: -1000, raises: noone, lure: undefined}; }
global.NovaBot = NovaBot_New();

function NovaBot_Add(words) {
    var task = [];
    for (var i = 2; i < array_length(words); i++) array_push(task, words[i]);
    // These take no step, so that everything goes the same way as without them
    if (task[0] == "stops") global.NovaBot.stopsat = NovaBot_Number(task, 1, 0);
    else if (task[0] == "tells") global.NovaBot.tellsfrom = NovaBot_Number(task, 1, 1);
    else if (task[0] == "minds") NovaMinds_Begin();
    else if (task[0] == "visits") global.NovaBotVisits.every = NovaBot_Number(task, 1, 6000);
    else if (task[0] == "shows") global.NovaBot.showsat = [NovaBot_Number(task, 1, 0), NovaBot_Number(task, 2, 0)];
    else if (task[0] == "watch") {
        global.NovaBot.watch = asset_get_index(task[1]);
        global.NovaBot.often = NovaBot_Number(task, 2, 20);
    }
    else array_push(global.NovaBot.queue, task);
    return "auto " + string_join_ext(" ", task);
}
function NovaBot_Verbs(button) {
    switch (button) {
        case "A": return ["action", "nova_confirm", "menu_input"];
        case "B": return ["sword", "nova_back"];
        case "X": return ["item"];
        case "Y": return ["map"];
        case "L": return ["nova_bag_previous"];
        case "R": return ["nova_bag_next"];
        case "ZR": return ["strafe"];
        case "STICK": return ["hud"];
        case "START": return ["inventory", "menu_input"];
        case "SELECT": return ["menu_access"];
        // Keys, with all that they mean at once
        case "CTRL": return ["sword", "nova_confirm", "menu_input"];
        case "ALT": return ["action", "nova_back"];
        case "KEYZ": return ["item"];
        case "ENTER": return ["inventory", "menu_input"];
        case "ESC": return ["menu_access"];
    }
    return [button];
}
function NovaBot_Press(name) {
    if (!array_contains(global.NovaBot.keys, name)) array_push(global.NovaBot.keys, name);
}
function NovaBot_Level() { return string(global.Level.Index) + (global.SaveLevel ? "s" : ""); }
function NovaBot_Say(text) {
    show_debug_message("[bot] " + NovaBot_Who() + string(global.NovaBot.frame) + " " + text);
}
// "as 1 hand" can ask about one hero immediately, even when the bot runs as another.
function NovaBot_Hand() {
    var slot = Inventory_NoItemIsEquiped ? undefined : Inventory_EquipedItem;
    return "on X: " + (slot == undefined ? "nothing" : object_get_name(ObjIndexFromItemClass(slot.ItemClass)) + " " + string(slot.ItemIndex) + ", " + string(slot.Amount) + " of them");
}
function NovaBot_Where() {
    return "floor " + NovaBot_Level() + " room " + string(global.CurrentRoomIndex) + " at " + string(round(oLink.x - global.CurrentRoomX)) + "," + string(round(oLink.y - global.CurrentRoomY))
        + " level " + string(oLink.FloorLevel) + " state " + string(oLink.State) + " hearts " + string(LinkHealth) + "/" + string(global.Inventory.ItemData[ItemClass.HeartPiece].Amount)
        + " rupees " + string(global.Inventory.ItemData[ItemClass.Rupee].Amount) + " keys " + string(global.Inventory.ItemData[ItemClass.Key].Amount);
}
function NovaBot_Step(frame) {
    var bot = global.NovaBot;
    bot.frame = frame;
    bot.before = bot.keys;
    bot.keys = [];
    if (beyond_party_now() == 0) NovaBot_Songs(frame);  // the music is that of his room
    NovaRules_Step(frame);  // a trial of the laboratory (NovaRules.gml) holds its buttons with his hands
    if (bot.hears) {
        for (var i = 0; i < 1000 && audio_exists(i); i++) {
            var plays = audio_is_playing(i);
            if (plays && (array_length(bot.sounds) <= i || !bot.sounds[i])) show_debug_message("[hear] " + string(frame) + " " + audio_get_name(i));
            bot.sounds[i] = plays;
        }
    }
    if (bot.watch != noone && frame mod bot.often == 0) {
        var told = "";
        with (bot.watch) {
            if (Dungeon_GetRoomIndex(x, y) != global.CurrentRoomIndex) continue;
            told += "  " + string(real(id)) + " " + string(round(x - global.CurrentRoomX)) + "," + string(round(y - global.CurrentRoomY));
            if (object_index == oLink) told += " state " + string(State);
            else if (object_index == oEnemy || object_is_ancestor(object_index, oEnemy)) told += " state " + string(State) + " energy " + string(Energy) + " z " + string(round(z));
        }
        NovaBot_Say("sees " + object_get_name(bot.watch) + (instance_exists(oLink) ? " Link " + string(round(oLink.x - global.CurrentRoomX)) + "," + string(round(oLink.y - global.CurrentRoomY)) + " state " + string(oLink.State) : "") + ":" + told);
    }
    if (bot.stopsat > 0 && frame == bot.stopsat) {  // no more playing, somebody else goes on
        bot.task = undefined;
        while (array_length(bot.queue) > 0 && bot.queue[0][0] == "play") array_delete(bot.queue, 0, 1);
    }
    if (bot.tellsfrom > 0 && frame >= bot.tellsfrom) bot.tells = true;
    if (instance_exists(oLink)) {  // who takes his hearts
        if (LinkHealth < bot.health) {
            var who = global.NovaTell.hurt;
            bot.lost += bot.health - LinkHealth;
            show_debug_message("[hurt] " + NovaBot_Who() + string(frame) + " " + string(bot.health - LinkHealth) + " by " + (is_string(who) ? who : object_get_name(who)) + ", " + string(LinkHealth) + " left, floor " + NovaBot_Level() + " room " + string(global.CurrentRoomIndex));
            if (bot.tells) NovaBot_TellHurt(bot);
            if (bot.safe) global.Inventory.ItemData[ItemClass.Heart].Amount = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
        }
        bot.health = LinkHealth;
        if (bot.tells) {
            if (oLink.State == LinkState.Falling && bot.wasstate != LinkState.Falling) {
                show_debug_message("[falls] " + NovaBot_Who() + string(frame) + ", " + NovaBot_Where());
                NovaBot_TellHurt(bot);
            }
            bot.wasstate = oLink.State;
            NovaBot_Notes(bot);
        }
    }
    if (bot.task == undefined && array_length(bot.queue) > 0) {
        bot.task = array_shift(bot.queue);
        bot.age = 0;
        bot.begins = 0;
        bot.side = 0;
        bot.phase = 0;
        bot.path = [];
        bot.goal = [-1, -1];
        bot.tries = 0;
        bot.target = noone;
        bot.inside = undefined;
        NovaBot_Say(string_join_ext(" ", bot.task));
    }
    if (bot.task != undefined && !NovaBot_IsCarried(bot) && !NovaBot_Floats(bot)) {
        var done = true;
        try { done = NovaSigns_Rests() ? false : NovaBot_Do(bot, bot.task); }
        catch (error) {
            NovaBot_Say("error: " + (is_struct(error) ? error.message : string(error)));
            done = true;
        }
        bot.age++;
        if (done) bot.task = undefined;
    }
    if (NovaBot_WouldLift(bot)) for (var i = array_length(bot.keys) - 1; i >= 0; i--) if (bot.keys[i] == "A") array_delete(bot.keys, i, 1);
    var names = string_join_ext("&", bot.keys);
    if (names != bot.held) {
        show_debug_message("[press] " + NovaBot_Who() + string(frame) + " " + names);
        bot.held = names;
    }
    if (NovaBot_IsApart()) return NovaBot_Send(bot);
    // The library that reads the controller has a state for each verb. Nothing that this game has left of it lets a script press one, so this writes
    // into the state, after the library has done so in this step
    var players = variable_struct_get(__input_global(), "__players"), states = variable_struct_get(players[0], "__verb_state_dict"), pressed = {};
    for (var i = 0; i < array_length(bot.keys); i++) {
        var verbs = NovaBot_Verbs(bot.keys[i]);
        for (var j = 0; j < array_length(verbs); j++) {
            var state = variable_struct_get(states, verbs[j]);
            variable_struct_set(state, "__press", !variable_struct_exists(bot.pressed, verbs[j]));
            variable_struct_set(state, "__held", true);
            variable_struct_set(state, "__value", 1);
            variable_struct_set(state, "__raw", 1);  // for NovaWay, which asks where the thumb points
            variable_struct_set(state, "__release", false);
            variable_struct_set(state, "__consumed", false);
            pressed[$ verbs[j]] = true;
        }
    }
    var before = variable_struct_get_names(bot.pressed);
    for (var i = 0; i < array_length(before); i++) if (!variable_struct_exists(pressed, before[i])) {
        var state = variable_struct_get(states, before[i]);
        variable_struct_set(state, "__press", false);
        variable_struct_set(state, "__held", false);
        variable_struct_set(state, "__value", 0);
        variable_struct_set(state, "__raw", 0);
        variable_struct_set(state, "__release", true);
    }
    bot.fresh = [];
    var names_now = variable_struct_get_names(pressed);
    for (var i = 0; i < array_length(names_now); i++) if (!variable_struct_exists(bot.pressed, names_now[i])) array_push(bot.fresh, names_now[i]);
    bot.pressed = pressed;
}
// If each hero has a program of his own (NovaPartyWire.gml), what he presses goes out like the buttons of whoever sits there, and only from there
function NovaBot_Send(bot) {
    if (beyond_party_now() != beyond_party_only()) return;
    if (array_length(bot.keys) == 0 && bot.task == undefined) return; // he has nothing to do, and the player has already sent what he holds
    var every = NovaPartyWire_Verbs(), down = 0, holds = function(down, place) { return (down >> place) & 1; };
    for (var i = 0; i < array_length(bot.keys); i++) {
        var verbs = NovaBot_Verbs(bot.keys[i]);
        for (var j = 0; j < array_length(verbs); j++) down |= 1 << array_get_index(every, verbs[j]);
    }
    beyond_party_hold(down, holds(down, 3) - holds(down, 2), holds(down, 1) - holds(down, 0), 0, 0);
}
// oGame looks for the buttons of the bag, the map and the pause before he has his turn, so it finds them one step later
function NovaBot_Early() {
    if (NovaBot_IsApart()) return;
    var bot = global.NovaBot, verbs = ["inventory", "map", "menu_access", "hud"];
    if (array_length(bot.fresh) == 0) return;
    var players = variable_struct_get(__input_global(), "__players"), states = variable_struct_get(players[0], "__verb_state_dict");
    for (var i = 0; i < array_length(verbs); i++) if (array_contains(bot.fresh, verbs[i])) {
        var state = variable_struct_get(states, verbs[i]);
        variable_struct_set(state, "__press", true);
        variable_struct_set(state, "__held", true);
        variable_struct_set(state, "__consumed", false);
    }
}
// What was there in the last steps, for whoever wants to know why it hit him
function NovaBot_Notes(bot) {
    var list = NovaBot_Dangers(bot), left = global.CurrentRoomX, top = global.CurrentRoomY, text = string(bot.frame) + " Link " + string(round(oLink.x - left)) + "," + string(round(oLink.y - top)) + " state " + string(oLink.State) + " moves " + string(oLink.vx) + "," + string(oLink.vy) + " does " + bot.held + " goes " + string(bot.goes) + " :";
    for (var i = 0; i < array_length(list); i++) {
        var it = list[i];
        if (abs((it.left + it.right) / 2 - oLink.x) > 60 || abs((it.top + it.bottom) / 2 - oLink.y) > 60) continue;
        text += "  " + (instance_exists(it.who) ? string_delete(object_get_name(it.who.object_index), 1, 1) : "gone") + " kind " + string(it.goes) + " " + string(round(it.left - left)) + "," + string(round(it.top - top)) + "-" + string(round(it.right - left)) + "," + string(round(it.bottom - top)) + " goes " + string(it.vx) + "," + string(it.vy) + " z " + string(it.z) + " from " + string(it.from);
    }
    if (array_length(bot.notes) >= 24) array_delete(bot.notes, 0, 1);
    array_push(bot.notes, text);
}
function NovaBot_TellHurt(bot) {
    for (var i = 0; i < array_length(bot.notes); i += 2) show_debug_message("[note] " + bot.notes[i]);
    show_debug_message("[note] ends, box " + string(oLink.HitBox.bbox_left - oLink.HitBox.x) + "," + string(oLink.HitBox.bbox_top - oLink.HitBox.y) + " to " + string(oLink.HitBox.bbox_right - oLink.HitBox.x) + "," + string(oLink.HitBox.bbox_bottom - oLink.HitBox.y) + " body " + string(oLink.bbox_left - oLink.x) + "," + string(oLink.bbox_top - oLink.y) + " to " + string(oLink.bbox_right - oLink.x) + "," + string(oLink.bbox_bottom - oLink.y));
}
function NovaBot_Number(task, index, otherwise) {
    return array_length(task) > index ? real(task[index]) : otherwise;
}
function NovaBot_Do(bot, task) {
    switch (task[0]) {
        case "say": return true;
        case "answers": bot.answers = task[1]; return true;
        case "end": game_end(); return true;
        case "party": return NovaBot_Party(bot, NovaBot_Number(task, 1, 2));
        case "dance": return NovaBot_Dance(bot, task);
        case "pool": return NovaBot_Pool(bot, task);
        case "ice": return NovaBot_Ice(bot, task);
        case "plan":  // of the kind to which this floor belongs
            var user = global.Users[global.UserIndex], kind = global.Level.Class;
            if (user.DungeonSeqIndex[kind] >= array_length(user.DungeonSeq[kind])) user.DungeonSeqIndex[kind] = 0;
            user.DungeonSeq[kind][user.DungeonSeqIndex[kind]] = real(task[1]);
            return true;
        case "safe": bot.safe = true; return true;
        case "hears": bot.hears = true; return true;
        case "hand":
            NovaBot_Say(NovaBot_Hand());
            return true;
        case "swing":  // the sword so many times, every so many steps
            var gap = NovaBot_Number(task, 2, 24);
            if (bot.age mod gap < 3) NovaBot_Press("B");
            return bot.age >= NovaBot_Number(task, 1, 1) * gap;
        case "do":
            var words = [string(bot.frame)];
            for (var i = 1; i < array_length(task); i++) array_push(words, task[i]);
            var answer = "";
            with (oNovaStage) answer = Run(words);
            NovaBot_Say(answer);
            return true;
        case "press":
            var long = NovaBot_Number(task, 2, 4);
            if (bot.age < long) {
                var names = string_split(task[1], "&");
                for (var i = 0; i < array_length(names); i++) NovaBot_Press(names[i]);
            }
            return bot.age >= long + 3;
        case "wait":
            if (task[1] == "until") return NovaBot_Talks(bot) ? false : NovaBot_IsFreeToWalk();
            return bot.age >= real(task[1]);
        case "listen":
            NovaBot_Talks(bot);
            return bot.age >= real(task[1]);
    }
    if (!instance_exists(oLink) || room != Room_Dungeon) return bot.age > 1200;
    if (task[0] == "drops") return NovaBot_Drops(bot, real(task[1]));
    if (task[0] == "statues") return NovaStatue_Do(bot, task);
    if (NovaBot_Talks(bot)) return false;
    switch (task[0]) {
        case "walk":
            var there = NovaBot_Walk(bot, real(task[1]), real(task[2]), 1);
            if (there < 0) NovaBot_Say("cannot get there, " + NovaBot_Where());
            return there != 0;
        case "door":
            if (bot.age - bot.begins > 1200) {
                NovaBot_Say("does not find to the door, " + NovaBot_Where());
                return true;
            }
            return NovaBot_Door(bot, task[1]);
        case "fight": return NovaBot_Fight(bot) || bot.age - bot.begins > NovaBot_Number(task, 1, 1500);
        case "follow":
            var foe = instance_nearest(oLink.x, oLink.y, asset_get_index(task[1]));
            if (foe != noone && NovaBot_IsFreeToWalk()) {
                var there = NovaBot_Walk(bot, foe.x - global.CurrentRoomX + 12 * dcos(bot.age * 2), foe.y - global.CurrentRoomY + 12 * dsin(bot.age * 2), 3);
                if (there != 0) bot.goal = [-1, -1];
                bot.tries = 0;
            }
            return bot.age > NovaBot_Number(task, 2, 1000);
        case "stick": case "gaze": case "duel": case "lock": case "hits": return NovaPilot_Do(bot, task);
        case "chest": return NovaBot_Chest(bot);
        case "take": return NovaBot_Take(bot, asset_get_index(task[1]));
        case "beside": return NovaBot_Beside(bot, asset_get_index(task[1]), task[2]);
        case "play": return NovaBot_Play(bot, NovaBot_Number(task, 1, 20000), array_contains(task, "quick") || (array_contains(task, "late") && global.Level.Index >= DungeonLevel.Ruins), array_contains(task, "runs"));
        case "inside": return NovaBot_Inside(bot);
        case "opens": return NovaBot_Opens(bot, array_length(task) > 1);
        case "keys": return NovaBot_Keys(bot);
        case "eat": return NovaBot_Eat(bot);
        case "raise": return NovaBot_Raises(bot);
        case "places":  // everything in the room, from where he can do something with it, and whether he gets there
            bot.map ??= NovaBot_NewMap();
            var spots_here = NovaBot_Spots();
            NovaBot_Plan(bot, -1000, -1000);
            for (var i = 0; i < array_length(spots_here); i++) {
                var spots_at = NovaBot_SpotPlaces(spots_here[i]), told_at = "";
                for (var j = 0; j < array_length(spots_at); j++) told_at += " " + string(spots_at[j]) + (NovaBot_Reached(bot, spots_at[j][0], spots_at[j][1], spots_at[j][2]) ? "!" : "");
                NovaBot_Say("place " + spots_here[i].kind + " " + string(spots_here[i].x) + "," + string(spots_here[i].y) + ":" + told_at);
            }
            return true;
        case "hands":  // away with what he holds
            if (oLink.ItemHolding == noone) return NovaBot_IsFreeToWalk();
            if (bot.age mod 12 < 3) NovaBot_Press("A");
            return bot.age > 600;
    }
    NovaBot_Say("does not know this");
    return true;
}
function NovaBot_IsFreeToWalk() {
    if (!instance_exists(oLink) || global.Paused || oCamera.RoomTransition != NONE) return false;
    return oLink.State == LinkState.Standing || oLink.State == LinkState.Walking || oLink.State == LinkState.Pushing;
}
// Goes on in a message, after the time that somebody needs to see it. To questions he says no.
function NovaBot_Talks(bot) {
    if (!instance_exists(oDialogueBox)) {
        bot.box = noone;
        return false;
    }
    var box = instance_find(oDialogueBox, 0);
    var text = is_array(box.DialogueArray) ? string_join_ext(" / ", box.DialogueArray) : "";
    if (bot.box != box.id || bot.boxtext != text) {
        bot.box = box.id;
        bot.boxtext = text;
        bot.boxed = 0;
        if (text != "") NovaBot_Say("reads: " + text);
    }
    bot.boxed++;
    var asks = box.Status == DialogueBoxStatus.Input;
    if (asks && (bot.answers == "no") == (box.InputChoice == 0)) {  // the first one is "Yes" or "Buy", the second one "No" or "Cancel"
        if (bot.boxed mod 12 < 3) NovaBot_Press("right");
        return true;
    }
    if (bot.boxed mod 40 >= 34) NovaBot_Press("A");
    return true;
}

// From here on everything is in pixels of the room
#macro NovaBot_Cell 4
#macro NovaBot_Down 2  // side doors have room for him only two pixels below the lines of a grid of four
function NovaBot_IsHole(tile) {
    switch (tile) {
        case 0: return false;
        case global.HoleTileID_TL: case global.HoleTileID_TM: case global.HoleTileID_TR: case global.HoleTileID_ML: case global.HoleTileID_MR: case global.HoleTileID_BL:
        case global.HoleTileID_BM: case global.HoleTileID_BR: case global.HoleTileID_ITL: case global.HoleTileID_ITR: case global.HoleTileID_IBL: case global.HoleTileID_IBR: return true;
    }
    return false;
}
function NovaBot_IsFreePlace(px, py, level, list) {  // of Link
    if (global.Level.Index != DungeonLevel.Start) {
        var map = level == UPPER ? global.TMID_Floor_Upper : global.TMID_Floor_Lower;
        if (level == UPPER && global.Level.Index == DungeonLevel.Village && !NovaBot_IsOpen()) map = global.TMID_Floor_Lower;  // in a house he counts as standing above, but its floor is below
        var tile = tilemap_get_at_pixel(map, px, py);
        if (tile == 0 && OnStairs(px, py) == NONE && !(level == UPPER && position_meeting(px, py, oDrawBridgeArea))) return false;
        if (NovaBot_IsHole(tile)) return false;
        // Two pixels from the edge, for he does not walk to the pixel
        if (NovaBot_IsHole(tilemap_get_at_pixel(map, px - 2, py)) || NovaBot_IsHole(tilemap_get_at_pixel(map, px + 2, py)) || NovaBot_IsHole(tilemap_get_at_pixel(map, px, py - 2)) || NovaBot_IsHole(tilemap_get_at_pixel(map, px, py + 2))) return false;
        if (global.NovaBot.frame >= global.NovaBot.over_spikes && (OnSpikeTile(map, px, py) || OnSpikeTile(map, px - 2, py) || OnSpikeTile(map, px + 2, py) || OnSpikeTile(map, px, py - 2) || OnSpikeTile(map, px, py + 2))) return false;
        if (place_meeting(px, py, oSpikeBlock)) return false;
        if (global.Level.Index == DungeonLevel.Village && place_meeting(px, py + 6, oHouseDoor)) return false;  // it would take him inside
    }
    ds_list_clear(list);
    var count = instance_place_list(px, py, oWall, list, false);
    for (var i = 0; i < count; i++) {
        var wall = list[| i];
        if ((wall.BlockLink || (wall.BlockLinkCarry && ItemHolding != noone)) && (wall.FloorLevel == level || wall.FloorLevel == UPPERLOWER)) return false;
    }
    return true;
}
// A warp takes him in as soon as his feet are on it
function NovaBot_OnWarp(px, py, level) {
    var warp = collision_rectangle(px - 2, py - 4, px + 2, py, oWarp, false, true);
    return warp != noone && warp.visible && warp.FloorLevel == level;
}
// The way to a place, as the corners at which he turns, or the way to the place nearest to it
function NovaBot_Plan(bot, tx, ty, begins = undefined) {
    var place = global.Level.Rooms[max(global.CurrentRoomIndex, 0)], left = global.CurrentRoomX, top = global.CurrentRoomY + NovaBot_Down;
    var wide = place.width div NovaBot_Cell, high = place.height div NovaBot_Cell, one = wide * high;
    var known = array_create(one * 2, 0), far = array_create(one * 2, -1), from = array_create(one * 2, -1);
    var list = ds_list_create();
    var best = -1, least = 1000000, ledge = undefined, order = [], head = 0, open = NovaBot_IsOpen(), warps = instance_exists(oWarp), fights = bot.inside != undefined && bot.inside[0] == "fight";
    var gi = clamp(round(tx / NovaBot_Cell), 0, wide - 1), gj = clamp(round((ty - NovaBot_Down) / NovaBot_Cell), 0, high - 1);
    with (oLink) {
        // He stands beside the grid: the free point of it that is nearest to him, or to the place from which the way begins
        var bx = begins == undefined ? x - left : begins[0], by = begins == undefined ? y - top : begins[1] - NovaBot_Down, up = (begins == undefined ? FloorLevel : begins[2]) == UPPER;
        var si = round(bx / NovaBot_Cell), sj = round(by / NovaBot_Cell), start = -1, near = 1000;
        for (var i = si - 2; i <= si + 2; i++) for (var j = sj - 2; j <= sj + 2; j++) {
            if (i < 0 || j < 0 || i >= wide || j >= high) continue;
            var away = abs(i * NovaBot_Cell - bx) + abs(j * NovaBot_Cell - by);
            if (away < near && NovaBot_IsFreePlace(left + i * NovaBot_Cell, top + j * NovaBot_Cell, up ? UPPER : LOWER, list)) {
                near = away;
                start = (up ? one : 0) + j * wide + i;
            }
        }
        if (start < 0 && begins == undefined) {
            // Somebody has thrown him onto a ledge between a wall and a pit, too narrow for the grid. He goes straight along it, to the nearest free point in one of the four directions
            for (var way = 0; way < 4; way++) for (var gone = 2; gone <= 72 && gone < near; gone += 2) {
                var px = x + ((way == 3) - (way == 2)) * gone, py = y + ((way == 1) - (way == 0)) * gone;
                if (!NovaParty_CanStand(px, py)) break;
                var i = round((px - left) / NovaBot_Cell), j = round((py - top) / NovaBot_Cell);
                if (i < 0 || j < 0 || i >= wide || j >= high || !NovaBot_IsFreePlace(left + i * NovaBot_Cell, top + j * NovaBot_Cell, up ? UPPER : LOWER, list)) continue;
                near = gone;
                start = (up ? one : 0) + j * wide + i;
                ledge = [px - left, py - global.CurrentRoomY];
            }
        }
        if (start >= 0) {
            far[start] = 0;
            array_push(order, start);
        }
        while (head < array_length(order)) {
            var at = order[head++], floor_of = at >= one, cell = at mod one, i = cell mod wide, j = cell div wide;
            var away = abs(i - gi) + abs(j - gj);
            // Stairs carry him on. Whoever only comes near a place on them would go up and down for ever
            if (away < least && (away == 0 || OnStairs(left + i * NovaBot_Cell, top + j * NovaBot_Cell) == NONE)) {
                least = away;
                best = at;
                if (away == 0) break;
            }
            if (known[at] == 3) continue;  // no way leads over a warp, only onto it
            for (var way = 0; way < 5; way++) {
                var ni = i + (way == 3) - (way == 2), nj = j + (way == 1) - (way == 0), next;
                if (way < 4) {
                    // Not so far into a door that the next room would come
                    var nx = ni * NovaBot_Cell, ny = nj * NovaBot_Cell + NovaBot_Down, deep = floor_of || open ? 0 : 24;
                    if (nx < 18 + deep || nx > place.width - 18 - deep || ny < 30 + deep || ny > place.height - (open ? 32 : 8) - deep) continue;
                    next = (floor_of ? one : 0) + nj * wide + ni;
                    // The upper end of stairs belongs to the upper floor and the lower end to the lower one. He cannot go on under the stairs
                    if (way < 2) {
                        var stairs = OnStairs(left + i * NovaBot_Cell, top + j * NovaBot_Cell);
                        if (stairs != NONE && OnStairs(left + ni * NovaBot_Cell, top + nj * NovaBot_Cell) == NONE && ((way == 0) == (stairs == TOP)) != floor_of) continue;
                    }
                } else {
                    if (OnStairs(left + i * NovaBot_Cell, top + j * NovaBot_Cell) == NONE) continue;
                    next = (floor_of ? 0 : one) + cell;
                }
                if (far[next] >= 0) continue;
                if (known[next] == 0) {
                    known[next] = NovaBot_IsFreePlace(left + ni * NovaBot_Cell, top + nj * NovaBot_Cell, next >= one ? UPPER : LOWER, list) ? 1 : 2;
                    if (warps && known[next] == 1 && NovaBot_OnWarp(left + ni * NovaBot_Cell, top + nj * NovaBot_Cell, next >= one ? UPPER : LOWER)) known[next] = fights ? 2 : 3;
                }
                if (known[next] == 2) continue;
                far[next] = far[at] + 1;
                from[next] = at;
                array_push(order, next);
            }
        }
    }
    ds_list_destroy(list);
    var path = [];
    bot.far = far;
    bot.known = known;
    bot.wide = wide;
    bot.one = one;
    bot.goal = [tx, ty];
    bot.path = path;
    bot.leg = 0;
    bot.miss = least * NovaBot_Cell;
    if (best < 0) {
        if (bot.frame < bot.over_spikes) return false;
        bot.over_spikes = bot.frame + 90;  // he stands where nothing but spikes is around him
        return NovaBot_Plan(bot, tx, ty, begins);
    }
    // Backwards, straight on as long as that is one of the shortest ways
    var at = best, way = -1;
    while (at >= 0 && far[at] > 0) {
        var cell = at mod one, i = cell mod wide, j = cell div wide, chosen = -1;
        for (var turn = 0; turn < 5 && chosen < 0; turn++) {
            var try_way = turn == 0 ? way : turn - 1;
            if (try_way < 0) continue;
            var ni = i + (try_way == 3) - (try_way == 2), nj = j + (try_way == 1) - (try_way == 0);
            if (ni < 0 || nj < 0 || ni >= wide || nj >= high) continue;
            var next = (at >= one ? one : 0) + nj * wide + ni;
            if (far[next] == far[at] - 1 && known[next] != 3) {  // the end of a way may lie on a warp, but it cannot go on from there
                chosen = next;
                if (try_way != way) array_insert(path, 0, [i * NovaBot_Cell, j * NovaBot_Cell + NovaBot_Down]);
                way = try_way;
            }
        }
        if (chosen < 0) {  // over the stairs, to the other floor
            chosen = from[at];
            array_insert(path, 0, [i * NovaBot_Cell, j * NovaBot_Cell + NovaBot_Down]);
            way = -1;
        }
        at = chosen;
    }
    if (ledge != undefined) array_insert(path, 0, ledge);
    if (bot.tells) NovaBot_Say("way to " + string(tx) + "," + string(ty) + " misses " + string(bot.miss) + ": " + string(path));
    return array_length(path) > 0;
}
// The way to a place past everything that rolls to and fro or turns: where he has to be at which step. Every place is safe for a while, then it is not, and
// then it is again, and he may wait in it as long as it is. undefined if he does not get there
function NovaBot_Timed(bot, tx, ty) {
    static moved = [0, 0, 0];
    var goes = [], dangers = NovaBot_Dangers(bot), pace = NovaBot_MayRun(bot) ? 2 : 2.667, last = 480;
    for (var i = 0; i < array_length(dangers); i++) if (dangers[i].goes == 2 || dangers[i].goes == 5) {
        array_push(goes, dangers[i]);
        if (dangers[i].goes == 5) last = min(last, array_length(dangers[i].xs) - dangers[i].gone - 2);
    }
    last = floor(last / pace);
    if (array_length(goes) == 0 || last < 20) return undefined;
    NovaBot_Plan(bot, -1000, -1000);
    var far = bot.far, wide = bot.wide, one = bot.one, high = one div wide, start = -1, goal = -1, least = 5;
    for (var c = 0; c < one * 2; c++) if (far[c] >= 0) {
        if (far[c] == 0) start = c;
        var away = (abs((c mod one) mod wide * NovaBot_Cell - tx) + abs((c mod one) div wide * NovaBot_Cell + NovaBot_Down - ty)) / NovaBot_Cell;
        if (away < least) { least = away; goal = c; }
    }
    if (start < 0 || goal < 0) return undefined;
    // From when until when something is at a place
    var busy = array_create(one, undefined), box = oLink.HitBox, sl = box.bbox_left - box.x, st = box.bbox_top - box.y, sr = box.bbox_right + 1 - box.x, sb = box.bbox_bottom + 1 - box.y;
    var bl = oLink.bbox_left - oLink.x, bt = oLink.bbox_top - oLink.y, br = oLink.bbox_right + 1 - oLink.x, bb = oLink.bbox_bottom + 1 - oLink.y;
    for (var k = 0; k <= last; k++) for (var n = 0; n < array_length(goes); n++) {
        var it = goes[n];
        NovaBot_DangerMoves(it, round(k * pace), moved);
        var l = it.left + moved[0] - 5 - global.CurrentRoomX, r = it.right + moved[0] + 5 - global.CurrentRoomX, t = it.top + moved[1] - 5 - global.CurrentRoomY - NovaBot_Down, b = it.bottom + moved[1] + 5 - global.CurrentRoomY - NovaBot_Down;
        var i0 = max(0, floor((l - (it.body ? br : sr)) / NovaBot_Cell) + 1), i1 = min(wide - 1, ceil((r - (it.body ? bl : sl)) / NovaBot_Cell) - 1);
        var j0 = max(0, floor((t - (it.body ? bb : sb)) / NovaBot_Cell) + 1), j1 = min(high - 1, ceil((b - (it.body ? bt : st)) / NovaBot_Cell) - 1);
        for (var j = j0; j <= j1; j++) for (var i = i0; i <= i1; i++) {
            var c = j * wide + i, times = busy[c];
            if (far[c] < 0 && far[one + c] < 0) continue;
            if (times == undefined) busy[c] = [k, k + 1];
            else {
                var size = array_length(times);
                if (times[size - 1] >= k) times[size - 1] = k + 1; else array_push(times, k, k + 1);
                busy[c] = times;
            }
        }
    }
    // From place to place, the soonest first
    var states = [], due = array_create(last + 1, undefined), seen = array_create(one * 2, 0), first = busy[start mod one], found = -1;
    array_push(states, [start, first == undefined ? last + 1 : (first[0] > 0 ? first[0] : 2), -1, 0]);
    due[0] = [0];
    for (var k = 0; k <= last && found < 0; k++) {
        if (due[k] == undefined) continue;
        for (var n = 0; n < array_length(due[k]) && found < 0; n++) {
            var index = due[k][n], state = states[index], at = state[0], times = busy[at mod one], span = 0;
            if (times != undefined) while (span < array_length(times) && times[span] <= k) span++;
            var bit = 1 << min(span, 40);
            if (seen[at] & bit) continue;
            seen[at] |= bit;
            if (at == goal) { found = index; break; }
            var cell = at mod one, i = cell mod wide, j = cell div wide;
            for (var way = 0; way < 5; way++) {
                var ni = i + (way == 3) - (way == 2), nj = j + (way == 1) - (way == 0), next = way == 4 ? (at >= one ? cell : cell + one) : (at >= one ? one : 0) + nj * wide + ni;
                if (ni < 0 || nj < 0 || ni >= wide || nj >= high || far[next] < 0 || abs(far[next] - far[at]) != 1 || (bot.known[next] == 3 && next != goal)) continue;
                var other = busy[next mod one], spans = other == undefined ? 0 : array_length(other) div 2;
                for (var q = 0; q <= spans; q++) {
                    var opens = q == 0 ? 0 : other[2 * q - 1], shuts = q == spans ? last + 1 : other[2 * q], arrives = max(k + 1, opens);
                    if (arrives > last || arrives > state[1]) break;
                    if (arrives >= shuts || (seen[next] & (1 << min(2 * q, 40)))) continue;
                    array_push(states, [next, shuts, index, arrives]);
                    if (due[arrives] == undefined) due[arrives] = [array_length(states) - 1]; else { var list = due[arrives]; array_push(list, array_length(states) - 1); due[arrives] = list; }
                }
            }
        }
    }
    if (found < 0) return undefined;
    var steps = [];
    for (var index = found; index >= 0; index = states[index][2]) {
        var cell = states[index][0] mod one;
        array_insert(steps, 0, [(cell mod wide) * NovaBot_Cell, (cell div wide) * NovaBot_Cell + NovaBot_Down, states[index][3] * pace]);
    }
    NovaBot_Say("has a plan of " + string(round(states[found][3] * pace)) + " steps past " + object_get_name(goes[0].who.object_index) + ", " + NovaBot_Where());
    return {room: global.CurrentRoomIndex, tx: tx, ty: ty, at: bot.frame, until: bot.frame + ceil(states[found][3] * pace) + 30, steps: steps, next: 0, pace: pace};
}
// Goes after that plan. False if there is none, or if somebody else comes in between
function NovaBot_GoesTimed(bot, tx, ty) {
    var timed = bot.timed;
    if (timed != undefined && (timed.room != global.CurrentRoomIndex || timed.tx != tx || timed.ty != ty || timed.until < bot.frame)) timed = undefined;
    if (timed == undefined) {
        bot.timed = undefined;
        if (bot.frame < bot.timedagain) return false;
        timed = NovaBot_Timed(bot, tx, ty);
        bot.timed = timed;
        bot.timedagain = bot.frame + 60;
        if (timed == undefined) return false;
    }
    var now = bot.frame - timed.at, steps = timed.steps, count = array_length(steps);
    while (timed.next < count - 1 && steps[timed.next + 1][2] - timed.pace <= now) timed.next++;
    var aim = steps[timed.next], dx = aim[0] - (oLink.x - global.CurrentRoomX), dy = aim[1] - (oLink.y - global.CurrentRoomY), ends = timed.next >= count - 1 && abs(dx) <= 1 && abs(dy) <= 1;
    var others = [], dangers = NovaBot_Dangers(bot);
    for (var i = 0; i < array_length(dangers); i++) if (dangers[i].goes != 2 && dangers[i].goes != 5) array_push(others, dangers[i]);
    if (ends || abs(dx) + abs(dy) > 14 || (array_length(others) > 0 && NovaBot_HitIn(bot, others, abs(dx) > 1 ? sign(dx) * 2 : 0, abs(dy) > 1 ? sign(dy) * 2 : 0, max(abs(dx), abs(dy)), 0) < 14)) {
        bot.timed = undefined;
        if (ends) bot.heldup = 0;
        return false;
    }
    if (abs(dx) > 1) NovaBot_Press(dx < 0 ? "left" : "right");
    if (abs(dy) > 1) NovaBot_Press(dy < 0 ? "up" : "down");
    if (timed.pace == 2 && NovaBot_MayRun(bot)) NovaBot_Press("A");
    return true;
}
// Presses the way that leads on. 1 when he is there, -1 if he cannot get there, 0 on the way
function NovaBot_Walk(bot, tx, ty, near) {
    var px = oLink.x - global.CurrentRoomX, py = oLink.y - global.CurrentRoomY;
    if (abs(px - tx) <= near && abs(py - ty) <= near) return 1;
    if (!NovaBot_IsFreeToWalk()) {
        if (oLink.State == LinkState.AutoMove) bot.goal = [-1, -1];  // stairs and doors carry him: from there he looks anew
        return 0;
    }
    if (NovaBot_GetsOff(bot)) {
        bot.goal = [-1, -1];
        return 0;
    }
    if (bot.heldup > 60 && NovaBot_GoesTimed(bot, tx, ty)) return 0;
    if (abs(px - bot.was[0]) + abs(py - bot.was[1]) < 0.2) bot.still++; else bot.still = 0;
    bot.was = [px, py];
    var lost = bot.goal[0] != tx || bot.goal[1] != ty;
    if (!lost && bot.leg < array_length(bot.path)) {
        var aim = bot.path[bot.leg];
        lost = min(abs(px - aim[0]), abs(py - aim[1])) > 7;
    }
    if (lost || bot.still > 14) {
        if (bot.still > 14) bot.tries++;
        bot.still = 0;
        if (bot.tries > 4) return -1;
        NovaBot_Plan(bot, tx, ty);
    }
    if (bot.leg >= array_length(bot.path)) return abs(px - tx) + abs(py - ty) <= bot.miss + 5 && bot.miss <= 12 ? 1 : -1;
    var aim = bot.path[bot.leg];
    var dx = aim[0] - px, dy = aim[1] - py;
    if (abs(dx) <= 1 && abs(dy) <= 1) {
        bot.leg++;
        return bot.leg >= array_length(bot.path) && bot.miss <= 12 ? 1 : 0;
    }
    var near_by = bot.still > 4 ? 0.4 : 1;  // something holds him up: then he goes to the pixel, for some gaps are no wider than he is
    var goes_x = abs(dx) > near_by ? sign(dx) : 0, goes_y = abs(dy) > near_by && (abs(dx) <= 1 || abs(dx) > 3) ? sign(dy) : 0;
    // He gets no nearer, as before a side door on a floor that moves: only one button at a time, then the game itself leads him around the corner
    var away = abs(dx) + abs(dy);
    if (bot.leg != bot.legwas || away < bot.least - 1 || away > bot.least + 12) {
        bot.legwas = bot.leg;
        bot.least = away;
        bot.lazy = 0;
    } else if (++bot.lazy > 40) {
        if (abs(dx) > abs(dy)) goes_y = 0; else goes_x = 0;
        if (bot.lazy > 90) bot.lazy = 0;
    }
    if (bot.steers && bot.frame > bot.brave && array_length(NovaBot_Dangers(bot)) > 0) {
        if (NovaBot_Strikes(bot)) return 0;
        var speed = goes_x != 0 && goes_y != 0 ? 1.33 : 2;
        var looks = goes_y == 0 ? (goes_x < 0 ? LEFT : RIGHT) : (goes_x == 0 ? (goes_y < 0 ? UP : DOWN) : 0);
        if (NovaBot_IsNearDanger(bot) && NovaBot_HitIn(bot, NovaBot_Dangers(bot), goes_x * speed, goes_y * speed, max(abs(dx), abs(dy)), looks) <= NovaBot_Far) {
            if (!NovaBot_Shields(bot)) NovaBot_Steer(bot, dx, dy);
            // Somebody is in the way: he waits for his moment, but not for ever
            bot.still = 0;
            bot.heldup++;
            return 0;
        }
    }
    if (goes_x != 0) NovaBot_Press(goes_x < 0 ? "left" : "right");
    if (goes_y != 0) NovaBot_Press(goes_y < 0 ? "up" : "down");
    if (bot.steers && NovaBot_MayRun(bot) && abs(dx) + abs(dy) > 12) NovaBot_Press("A");
    return 0;
}
function NovaBot_WayOf(name) {
    switch (name) {
        case "up": case "Top": return UP;
        case "down": case "Bottom": return DOWN;
        case "left": case "Left": return LEFT;
    }
    return RIGHT;
}

function NovaBot_FindDoor(where) {
    var found = noone;
    with (oDoor) {
        if (RoomIndex != global.CurrentRoomIndex || Status == DoorStatus.Unused || Status == DoorStatus.Secret_Closed) continue;
        if (string_lower(Location) == where || string(ConnectedRoomIndex) == where || (where == "exit" && Status == DoorStatus.Exit) || where == "#" + string(real(id))) {
            if (found == noone || point_distance(x, y, oLink.x, oLink.y) < point_distance(found.x, found.y, oLink.x, oLink.y)) found = id;
        }
    }
    return found;
}
function NovaBot_DoorPlace(door) {
    var here = global.Level.Rooms[global.CurrentRoomIndex], deep = door.FloorLevel * 24;
    var px = door.x - here.x + 16, py = door.y - here.y + 22;
    switch (door.Location) {
        case "Left": return [64 - deep, py];
        case "Right": return [here.width - 64 + deep, py];
        case "Top": return [px, 76 - deep];
    }
    return [px, here.height - 54 + deep];
}
function NovaBot_Door(bot, where) {
    if (bot.phase == 0) {
        bot.target = NovaBot_FindDoor(where);
        if (bot.target == noone) {
            NovaBot_Say("no door " + where + ", " + NovaBot_Where());
            return true;
        }
        bot.phase = 1;
        bot.begun = bot.age;
    }
    var door = bot.target;
    if (bot.phase < 3 && oLink.ItemHolding != noone) {  // nobody gets through a door with something in his hands
        if (bot.age mod 12 < 3 && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking)) NovaBot_Press("A");
        return false;
    }
    if (bot.phase < 3 && (!instance_exists(door) || oLink.State == LinkState.Descending || oCamera.RoomTransition != NONE || oLink.House_Leaving)) {
        bot.phase = 3;
        bot.waits = 0;
    }
    if (bot.phase == 1 && NovaParty_IsOn() && oLink.NovaWaits == door) {  // he is on the stairs already, and goes no further before his friend is there
        bot.phase = 2;
        bot.waits = 0;
    }
    if (bot.phase == 1) {
        var place = door.Status == DoorStatus.Curtain ? NovaBot_DoorFront(door) : NovaBot_DoorPlace(door);
        var there = NovaBot_Walk(bot, place[0], place[1], 1);
        if (there < 0) {
            NovaBot_Say("cannot get to the door " + where + ", " + NovaBot_Where());
            return true;
        }
        if (there > 0) {
            bot.phase = 2;
            bot.waits = 0;
        }
        return false;
    }
    if (bot.phase == 2) {
        var keys = ["", "up", "down", "left", "right"];
        if (NovaBot_IsFreeToWalk()) NovaBot_Press(keys[NovaBot_WayOf(door.Location)]);
        if (door.Status == DoorStatus.Curtain && bot.waits > 8) {  // roots, that the sword cuts
            bot.keys = [];
            if (bot.waits mod 30 < 3) NovaBot_Press("B");
        }
        if (NovaParty_IsOn() && oLink.NovaWaits != noone) {  // on the stairs, until his friend is there as well
            bot.waits = 0;
            bot.begins = bot.age;
        }
        if (++bot.waits > 200) {
            NovaBot_Say("the door " + where + " stays closed, " + NovaBot_Where());
            return true;
        }
        return false;
    }
    bot.waits = NovaBot_IsFreeToWalk() ? bot.waits + 1 : 0;
    if (bot.waits > 4) NovaBot_Say("is in " + NovaBot_Where());
    return bot.waits > 4;
}

// The nearest of those whom the sword can hurt. Friends rather take one each
function NovaBot_Foe() {
    var found = noone, least = 1000000, taken = NovaBot_FriendsFoes();
    with (oEnemy) {
        if (!NovaBot_IsFoe(id) || Dungeon_GetRoomIndex(x, y) != global.CurrentRoomIndex) continue;
        if (FloorLevel != oLink.FloorLevel && FloorLevel != UPPERLOWER) continue;
        if (variable_struct_exists(global.NovaBot.bad, string(real(id)))) continue;
        // He stays with the one whom he has begun with, unless another one is much nearer. Between two frozen ones he once went to and fro for ever
        var away = point_distance(x, y, oLink.x, oLink.y) + (array_contains(taken, id) ? 80 : 0) - (id == global.NovaBot.target ? 24 : 0);
        if (away < least) {
            least = away;
            found = id;
        }
    }
    return found;
}
// Agahnim has nothing but his own bombs to fear. They fall while he stands at the top, five of them, and each burns for two seconds. He takes the one that
// he can carry back in time, and throws it from below. From everything else he keeps away
function NovaBot_Fuse(bomb) {
    with (bomb) return alarm[0] >= 0 ? alarm[0] + 60 : (alarm[1] >= 0 ? alarm[1] : 200);
    return 0;
}
function NovaBot_StepsTo(dx, dy) {
    var low = min(abs(dx), abs(dy)), high = max(abs(dx), abs(dy));
    return (high - low) / 1.5 + low;
}
// Where he waits for the shots of Agahnim: so far from him that there is time to run out of the way, with room for it at one side
function NovaBot_ShotPlace(bot, fx, fy, lx, ly) {
    var name = string(round(fx)) + "," + string(round(fy));
    if (bot.shotfor == name && bot.frame < bot.shotat) return bot.shotplace;
    var left = global.CurrentRoomX, top = global.CurrentRoomY, list = NovaBot_SpotsList(bot), level = oLink.FloorLevel, least = 100000;
    for (var py = 60; py <= 196; py += 8) for (var px = 48; px <= 208; px += 8) {
        var worth = NovaBot_StepsTo(px - lx, py - ly) + max(0, 112 - point_distance(fx, fy, px, py)) * 2;
        if (abs(fx - 128) < 8 && fy > 150) worth += max(0, 78 - point_distance(128, 122, px, py)) * 4;  // from there he makes the ball that blows him away
        if (worth >= least) continue;
        var way = point_direction(fx, fy, px, py), sides = 0, free = false;
        with (oLink) {
            free = NovaBot_CanStand(left + px, top + py, level, list);
            if (free) for (var side = -90; side <= 90; side += 180) {
                var open = true;
                for (var gone = 8; gone <= 32 && open; gone += 8) open = NovaBot_CanStand(left + px + lengthdir_x(gone, way + side), top + py + lengthdir_y(gone, way + side), level, list);
                if (open) sides++;
            }
        }
        if (!free) continue;
        worth += sides == 0 ? 60 : (sides == 1 ? 6 : 0);
        if (worth < least) { least = worth; bot.shotplace = [px, py]; }
    }
    bot.shotfor = name;
    bot.shotat = bot.frame + 20;
    return bot.shotplace;
}
function NovaBot_Agahnim(bot, foe) {
    if (!NovaBot_IsFreeToWalk()) return false;
    var left = global.CurrentRoomX, top = global.CurrentRoomY, lx = oLink.x - left, ly = oLink.y - top, fx = foe.x - left, fy = foe.y - top;
    if (oLink.ItemHolding != noone) {
        bot.phase = 0;
        bot.target = noone;
        if (NovaBot_Fuse(oLink.ItemHolding) < 5) NovaBot_Press("A");
        else if (abs(lx - fx) <= 18 && ly - fy >= 34 && ly - fy <= 62) {
            if (oLink.Facing != UP) NovaBot_Press("up");
            else if (bot.age mod 6 < 3) NovaBot_Press("A");
        } else NovaBot_Steer(bot, clamp(lx, fx - 12, fx + 12) - lx, fy + 50 - ly);
        return false;
    }
    var ball = instance_find(oAghanim_GravityBall, 0);
    if (ball != noone) {  // it blows him away, and there are spikes at the walls: he runs against it
        var dx = ball.x - oLink.x, dy = ball.y - oLink.y + 6;
        if (point_distance(0, 0, dx, dy) > 62) {
            if (abs(dx) > 6) NovaBot_Press(dx < 0 ? "left" : "right");
            if (abs(dy) > 6) NovaBot_Press(dy < 0 ? "up" : "down");
            NovaBot_Press("A");
        }
        return false;
    }
    // The bomb that is the first to reach him, before it burns down and before he goes away
    var found = noone, first = 100000, stays = foe.State == EnemyState.Shooting && foe.alarm[2] >= 0 ? foe.alarm[2] + (foe.BombsTotal - foe.BombIndex) * foe.BombDelay + 75 : (foe.alarm[0] >= 0 ? foe.alarm[0] : 0);
    with (oBomb) if (State == PickupObjState.Idle || State == PickupObjState.Stopped || State == PickupObjState.Travelling) {
        var bx = x - left, by = y_base - top, lands = State == PickupObjState.Travelling ? max(0, alarm[0] - 20) : 0;
        var needs = max(lands, NovaBot_StepsTo(bx - lx, by - ly) - 10) + 20 + NovaBot_StepsTo(max(0, abs(bx - fx) - 16), max(0, by - fy - 60)) + 16;
        if (NovaBot_Fuse(id) - needs < (id == bot.target ? 0 : 8) || needs > stays) continue;
        if (id == bot.target) needs -= 25;  // he does not turn round for the next one
        if (needs < first) { first = needs; found = id; }
    }
    if (found != bot.target) {
        bot.target = found;
        bot.phase = 0;
        bot.goal = [-1, -1];
        bot.tries = 0;
    }
    if (found != noone) {
        var side = found.y_base - oLink.y > 0 ? "above" : "below", place = NovaBot_BesidePlace(found, side);
        if (point_distance(lx, ly, place[0], place[1]) > 10) {
            bot.phase = 0;
            NovaBot_Steer(bot, place[0] - lx, place[1] - ly, found, 0);  // he will have thrown it by then
        } else if (NovaBot_GoBeside(bot, found, side) > 0 && found.State != PickupObjState.Travelling && bot.waits mod 8 < 3) NovaBot_Press("A");
        return false;
    }
    // After the place in the middle at the top come the bombs, after every other one shots
    var goal = foe.State == EnemyState.Sleep ? foe.MovePos : (abs(fx - 128) < 12 && fy < 80 ? 1 : -1), place = [128, 146];
    if (goal != 1) place = NovaBot_ShotPlace(bot, goal < 0 ? fx : foe.MovePosX[goal mod 3] - left, goal < 0 ? fy : foe.MovePosY[goal div 3] - top, lx, ly);
    if (abs(lx - place[0]) > 4 || abs(ly - place[1]) > 4 || NovaBot_IsNearDanger(bot)) NovaBot_Steer(bot, place[0] - lx, place[1] - ly);
    return false;
}
// While he waits for something: he stands still, but not when something comes at him
function NovaBot_KeepsAway(bot) {
    if (NovaBot_IsFreeToWalk() && !NovaBot_GetsOff(bot) && NovaBot_IsNearDanger(bot) && !NovaBot_Shields(bot) && !NovaBot_Strikes(bot)) NovaBot_Steer(bot, 0, 0);
}
function NovaBot_Fight(bot) {
    var foe = NovaBot_Foe();
    if (foe != noone && foe.object_index == oBoss_Aghanim) return NovaBot_Agahnim(bot, foe);
    if (foe == noone && NovaBot_HasWorms()) {
        bot.calm = 0;
        if (NovaBot_IsFreeToWalk()) NovaBot_WaitForWorm(bot);
        return false;
    }
    if (foe == noone) {
        NovaBot_KeepsAway(bot);
        return ++bot.calm > 30;
    }
    bot.calm = 0;
    var energies = 0;
    with (oEnemy) if (NovaBot_IsFoe(id) && Dungeon_GetRoomIndex(x, y) == global.CurrentRoomIndex) energies += Energy;
    if (bot.better < bot.begins || bot.better > bot.age || energies != bot.energies) { bot.better = bot.age; bot.energies = energies; }
    if (bot.age - bot.better > 700 && !NovaBot_IsTrapped()) {
        NovaBot_Say("gets no farther with " + object_get_name(foe.object_index) + ", " + NovaBot_Where());
        NovaBot_TellFight(bot);
        bot.bold[$ string(real(foe))] = true;  // the next time he does not wait for a better moment
        return true;
    }
    if (!NovaBot_IsFreeToWalk() || NovaBot_GetsOff(bot)) return false;
    if (bot.target != foe) {
        bot.target = foe;
        bot.since = bot.age;
        bot.tries = 0;
    }
    if (bot.age - bot.since > (foe.object_index == oEnemy_Soldier_Mace ? 2400 : 900)) {
        NovaBot_Say("leaves " + object_get_name(foe.object_index));
        NovaBot_TellFight(bot);
        if (NovaBot_LuresOut(bot, foe)) return false;
        bot.bad[$ string(real(foe))] = true;
        bot.bold[$ string(real(foe))] = true;
        return false;
    }
    if (NovaBot_Shields(bot) || (bot.lure == undefined && NovaBot_Strikes(bot))) return false;
    NovaBot_Region(bot);
    if (NovaBot_Lures(bot, foe)) return false;
    var left = global.CurrentRoomX, top = global.CurrentRoomY, at = NovaBot_Posture(foe), dx = at[0] - oLink.x, dy = at[1] - oLink.y, far = abs(dx) + abs(dy);
    if (bot.frame mod 64 == 0) {  // what he tells when it comes to nothing
        var ball = foe.object_index == oEnemy_Soldier_Mace ? foe.WeaponInst : noone;
        if (array_length(bot.diary) > 11) array_delete(bot.diary, 0, 1);
        array_push(bot.diary, string(bot.frame) + " wants " + string(at[0] - left) + "," + string(at[1] - top) + " way " + string(at[2]) + " is " + string(oLink.x - left) + "," + string(oLink.y - top) + " with " + object_get_name(foe.object_index) + " " + string(foe.x - left) + "," + string(foe.y - top)
            + " state " + string(foe.State) + " energy " + string(foe.Energy) + ", " + bot.why + ", box " + string(foe.bbox_left - left) + ".." + string(foe.bbox_right - left) + "," + string(foe.bbox_top - top) + ".." + string(foe.bbox_bottom - top)
            + (ball == noone ? "" : " ball " + string(ball.SpinDist) + (ball.SpinExtend ? " out" : "") + (ball.SpinContract ? " back" : "") + " alarms " + string(foe.alarm[2]) + "," + string(foe.alarm[3])));
    }
    if (far < 6) {  // here he waits for him, and looks at him
        if (oLink.Facing != at[2] && array_length(NovaBot_Dangers(bot)) > 0 && NovaBot_HitIn(bot, NovaBot_Dangers(bot), 0, 0, 0, at[2]) > 22) NovaBot_Press(global.NovaBotKeys[at[2]]);
        else NovaBot_Steer(bot, dx, dy, foe, 4);
        return false;
    }
    if (far < 72 && !collision_line(oLink.x, oLink.y - 4, at[0], at[1] - 4, oWall, false, true)) {  // straight to him
        bot.goal = [-1, -1];
        bot.path = [];
        NovaBot_Steer(bot, dx, dy, foe, far / 2 + 4);
        return false;
    }
    var aim = [at[0] - left, at[1] - top];
    if (bot.goal[0] >= 0 && abs(bot.goal[0] - aim[0]) + abs(bot.goal[1] - aim[1]) < 24) aim = bot.goal;
    var there = NovaBot_Walk(bot, aim[0], aim[1], 2);
    if (there != 0) {
        if (there < 0 || bot.miss > NovaBot_Cell) bot.missed[$ string(real(foe)) + " " + string(at[2])] = bot.frame + 240;  // something stands there: the next time from another side
        bot.goal = [-1, -1];
        bot.tries = 0;
        if (++bot.swing > 240) {
            bot.swing = 0;
            if (bot.frame >= bot.over_spikes && NovaBot_HasSpikes()) {  // they may lie right across the room, and its doors stay closed as long as somebody lives
                NovaBot_Say("goes over spikes to " + object_get_name(foe.object_index) + ", " + NovaBot_Where());
                bot.over_spikes = bot.frame + 900;
                bot.since = bot.age;
                return false;
            }
            NovaBot_Say("does not reach " + object_get_name(foe.object_index) + " at " + string(round(foe.x - left)) + "," + string(round(foe.y - top)) + " level " + string(foe.FloorLevel) + " state " + string(foe.State) + " energy " + string(foe.Energy) + ", " + NovaBot_Where());
            bot.bad[$ string(real(foe))] = true;
        }
    }
    return false;
}

// A fight that came to nothing: where he wanted to stand in the last steps, and what he thinks of the places around him
function NovaBot_TellFight(bot) {
    for (var i = 0; i < array_length(bot.diary); i++) NovaBot_Say("  " + bot.diary[i]);
    bot.diary = [];
    if (!NovaBot_IsFreeToWalk()) return;
    bot.shows = true;
    bot.steersuntil = 0;
    NovaBot_Steer(bot, 0, 0);
    bot.keys = [];
}

// The three worms of the desert are under the sand most of the time
function NovaBot_HasWorms() {
    return instance_exists(oBoss_Lanmola_C) && oBoss_Lanmola_C.BossCount > 0 && global.Level.Rooms[max(global.CurrentRoomIndex, 0)].x == oBoss_Lanmola_C.RoomX && global.Level.Rooms[max(global.CurrentRoomIndex, 0)].y == oBoss_Lanmola_C.RoomY;
}
// Where the sand moves one of them comes out: beside it, out of the way of the stones, and with a look at it
function NovaBot_WaitForWorm(bot) {
    var where = noone, soon = 100000, left = global.CurrentRoomX, top = global.CurrentRoomY, px = oLink.x, py = oLink.y;
    with (oBoss_Lanmola_Dirt2) { var away = point_distance(x, y, px, py) + max(0, 60 - alarm[0]); if (away < soon) { soon = away; where = id; } }
    if (where == noone) with (oBoss_Lanmola_Dirt1) { var away = point_distance(x, y, px, py); if (away < soon) { soon = away; where = id; } }
    var at = [left + 128, top + 140, oLink.Facing];
    if (where != noone) {
        var places = [[where.x + 4, where.y + 34, UP], [where.x + 34, where.y + 4, LEFT], [where.x - 34, where.y + 4, RIGHT], [where.x - 4, where.y - 24, DOWN]], least = 100000;
        for (var i = 0; i < 4; i++) {
            var away = point_distance(places[i][0], places[i][1], px, py) + (i == 3 ? 20 : 0), free = false;
            with (oLink) free = NovaBot_IsFreePlace(places[i][0], places[i][1], FloorLevel, NovaBot_SpotsList(global.NovaBot));
            if (free && away < least) { least = away; at = places[i]; }
        }
    }
    if (abs(at[0] - px) + abs(at[1] - py) < 5 && oLink.Facing != at[2] && NovaBot_HitIn(bot, NovaBot_Dangers(bot), 0, 0, 0, at[2]) > 22) NovaBot_Press(global.NovaBotKeys[at[2]]);
    else NovaBot_Steer(bot, at[0] - px, at[1] - py);
}

// Stands on one side of a thing and looks at it
function NovaBot_BesidePlace(thing, side) {
    var left = global.CurrentRoomX, top = global.CurrentRoomY;
    var mx = (thing.bbox_left + thing.bbox_right + 1) / 2 - left, my = (thing.bbox_top + thing.bbox_bottom + 1) / 2 - top;
    switch (side) {
        case "below": return [mx, thing.bbox_bottom + 1 - top + oLink.y - oLink.bbox_top + 1, "up"];
        case "above": return [mx, thing.bbox_top - top - (oLink.bbox_bottom + 1 - oLink.y) - 1, "down"];
        case "left": return [thing.bbox_left - left - (oLink.bbox_right + 1 - oLink.x) - 1, my + 4, "right"];
    }
    return [thing.bbox_right + 1 - left + oLink.x - oLink.bbox_left + 1, my + 4, "left"];
}
function NovaBot_GoBeside(bot, thing, side) {
    var place = NovaBot_BesidePlace(thing, side);
    if (bot.phase == 0) {
        var there = NovaBot_Walk(bot, place[0], place[1], 1);
        if (there == 0) return 0;
        if (there < 0) return -1;
        bot.phase = 1;
        bot.waits = 0;
    }
    if (++bot.waits <= 6) {  // touches it and looks at it
        NovaBot_Press(place[2]);
        return 0;
    }
    return bot.waits > 9 ? 1 : 0;
}
function NovaBot_Beside(bot, object, side) {
    if (bot.target == noone) bot.target = instance_nearest(oLink.x, oLink.y, object);
    if (bot.target == noone || !instance_exists(bot.target)) {
        NovaBot_Say("there is none, " + NovaBot_Where());
        return true;
    }
    var sides = side == "any" ? ["below", "left", "right", "above"] : [side];
    var there = NovaBot_GoBeside(bot, bot.target, sides[bot.side]);
    if (there >= 0) return there != 0;
    if (++bot.side < array_length(sides)) {
        bot.phase = 0;
        bot.goal = [-1, -1];
        bot.tries = 0;
        return false;
    }
    NovaBot_Say("cannot get beside it, " + NovaBot_Where());
    return true;
}
function NovaBot_FindChest() {
    var found = noone, least = 1000000;
    with (oItem_Treasure) {
        if (!visible || sprite_index == sItem_TreasureBlock || image_index != 0 || variable_struct_exists(global.NovaBot.bad, string(real(id)))) continue;
        var away = point_distance(x, y, oLink.x, oLink.y);
        if (Dungeon_GetRoomIndex(x, y) == global.CurrentRoomIndex && away < least) { least = away; found = id; }
    }
    with (oTreasureLarge) {
        if (!visible || image_index != 0 || variable_struct_exists(global.NovaBot.bad, string(real(id)))) continue;
        var away = point_distance(x, y, oLink.x, oLink.y);
        if (Dungeon_GetRoomIndex(x, y) == global.CurrentRoomIndex && away < least) { least = away; found = id; }
    }
    return found;
}
function NovaBot_Chest(bot) {
    if (bot.phase < 3) {
        if (bot.target == noone) bot.target = NovaBot_FindChest();
        if (bot.target == noone || !instance_exists(bot.target)) {
            NovaBot_Say("no chest, " + NovaBot_Where());
            return true;
        }
        var there = NovaBot_GoBeside(bot, bot.target, "below");
        if (there == 0) return false;
        if (there < 0) {
            NovaBot_Say("cannot get to the chest, " + NovaBot_Where());
            bot.bad[$ string(real(bot.target))] = true;
            return true;
        }
        bot.phase = 3;
        bot.waits = 0;
    }
    bot.waits++;
    if (bot.waits <= 4) NovaBot_Press("A");
    if (bot.waits < 12) return false;
    if (!NovaBot_IsFreeToWalk()) return false;
    if (instance_exists(bot.target) && bot.target.image_index == 0 && bot.target.visible) {
        NovaBot_Say("the chest stays closed, " + NovaBot_Where());
        bot.bad[$ string(real(bot.target))] = true;
    }
    return true;
}
function NovaBot_Take(bot, object) {
    if (bot.target == noone) bot.target = instance_nearest(oLink.x, oLink.y, object);
    if (bot.target == noone) {
        NovaBot_Say("there is none, " + NovaBot_Where());
        return true;
    }
    if (!instance_exists(bot.target)) return NovaBot_IsFreeToWalk();
    var there = NovaBot_Walk(bot, bot.target.x - global.CurrentRoomX, bot.target.y - global.CurrentRoomY, 1);
    var gives_up = bot.heldup > 240 || bot.age - bot.begins > 1200;  // it lies behind spikes, and he steps onto them and off again
    if (there != 0 || gives_up) {
        if (++bot.waits > 20 || gives_up) {
            NovaBot_Say("does not get " + object_get_name(bot.target.object_index) + ", " + NovaBot_Where());
            bot.bad[$ string(real(bot.target))] = true;
            return true;
        }
    }
    return false;
}

// Something in the bag that gives hearts: [bag, slot], or undefined
function NovaBot_Food() {
    var bags = global.Inventory.Bags;
    for (var bag = 0; bag < array_length(bags); bag++) for (var slot = 0; slot < bags[bag].SlotCount; slot++) {
        var item = bags[bag].Slots[slot];
        if (item.ItemClass == ItemClass.Food || item.ItemClass == ItemClass.Pop || (item.ItemClass == ItemClass.Potion && (item.ItemIndex == Potion.Health || item.ItemIndex == Potion.HealthMagic || item.ItemIndex == Potion.Milk))) {
            if (Item_CanUse(item.ItemClass, item.ItemIndex)) return [bag, slot];
        }
    }
    return undefined;
}
// Eats it: opens the bag, goes to it and takes "USE"
function NovaBot_Eat(bot) {
    if (bot.hold > 0) {
        if (--bot.hold > 3) NovaBot_Press(bot.tap);
        return false;
    }
    var bag = instance_find(oInventory, 0), open = bag != noone && global.Inventory.Bags[InventoryBag.Main].Status == InventoryBagStatus.Open, food = NovaBot_Food();
    if (bot.age - bot.begins > 900) {
        NovaBot_Say("cannot eat, " + NovaBot_Where());
        bot.eaten = bot.frame;
        return bag == noone;
    }
    bot.tap = "";
    if (bag == noone) {
        if (food == undefined || LinkHealth >= global.Inventory.ItemData[ItemClass.HeartPiece].Amount - 0.9) return NovaBot_IsFreeToWalk();
        if (NovaBot_IsFreeToWalk()) bot.tap = "START";
    } else if (open) {
        if (food == undefined || LinkHealth >= global.Inventory.ItemData[ItemClass.HeartPiece].Amount - 0.9) bot.tap = "B";
        else if (bag.MenuEnable) {
            if (bag.MenuSelectionIndex == 1) {
                NovaBot_Say("eats " + object_get_name(ObjIndexFromItemClass(global.Inventory.Bags[food[0]].Slots[food[1]].ItemClass)) + " " + string(global.Inventory.Bags[food[0]].Slots[food[1]].ItemIndex) + " with " + string(LinkHealth) + " hearts");
                bot.tap = "A";
            } else bot.tap = "right";
        } else {
            var goal = -1;
            for (var i = 0; i < array_length(bag.Cells); i++) if (bag.Cells[i][0] == food[0] && bag.Cells[i][1] == food[1]) goal = i;
            if (goal < 0) bot.tap = "R";
            else if (goal == bag.Cell) bot.tap = "A";
            else if (goal div bag.Columns != bag.Cell div bag.Columns) bot.tap = goal > bag.Cell ? "down" : "up";
            else bot.tap = goal > bag.Cell ? "right" : "left";
        }
    }
    if (bot.tap != "") bot.hold = 7;
    return false;
}

function NovaBot_LiesOnSpikes(thing) {
    with (thing) return OnSpikeTile(FloorLevel == UPPER ? global.TMID_Floor_Upper : global.TMID_Floor_Lower, x, y);
}
// What lies there to be taken by walking onto it
function NovaBot_Loot() {
    var found = noone, least = 1000000;
    with (oItem) {
        if (ShopItem || object_index == oItem_Treasure || object_index == oItem_Kinstone_Main || !Get_WhenLinkCollides || (FloorLevel != oLink.FloorLevel && FloorLevel != UPPERLOWER)) continue;
        if (variable_struct_exists(global.NovaBot.bad, string(real(id))) || Dungeon_GetRoomIndex(x, y) != global.CurrentRoomIndex) continue;
        var key = object_index == oItem_Key || object_index == oItem_Key_Master || object_index == oItem_Key_Special;
        if (!key && NovaBot_LiesOnSpikes(id)) continue;  // not worth it
        var away = point_distance(x, y, oLink.x, oLink.y);
        if (away < least) { least = away; found = id; }
    }
    return found;
}

// Somebody who wants to drop his bombs. Every second time he knows the way by heart: he neither waits until the bag is open nor looks where he stands,
// and so tells when a press was not heard
function NovaBot_Drops(bot, rounds) {
    if (bot.hold > 0) {
        if (--bot.hold > bot.gap) NovaBot_Press(bot.tap);
        return false;
    }
    var bag = instance_find(oInventory, 0), open = bag != noone && global.Inventory.Bags[InventoryBag.Main].Status == InventoryBagStatus.Open;
    bot.tap = "";
    if (bot.phase == 0) {  // before it
        if (bag != noone || !NovaBot_IsFreeToWalk()) {
            if (++bot.waits > 300) {
                NovaBot_Say("waits: bag " + string(bag != noone) + " box " + string(instance_exists(oDialogueBox)) + " paused " + string(global.Paused) + ", " + NovaBot_Where());
                return true;
            }
            return false;
        }
        bot.waits = 0;
        if (bot.round >= rounds) return true;
        with (oItem) if (!ShopItem && object_index != oItem_Treasure && Dungeon_GetRoomIndex(x, y) == global.CurrentRoomIndex) instance_destroy(id, false);
        if (global.Inventory.ItemData[ItemClass.Bombs].Amount[0] < 5) Inventory_Add(ItemClass.Bombs, 0, 5);
        bot.phase = bot.round mod 2 == 1 ? 5 : 1;
        bot.tap = "START";
    } else if (bot.phase == 5) {  // the whole way by heart
        if (bag == noone) {
            if (++bot.waits > 60) bot.phase = 0;
            return false;
        }
        var goal = 0;
        for (var i = 0; i < array_length(bag.Cells); i++) if (global.Inventory.Bags[bag.Cells[i][0]].Slots[bag.Cells[i][1]].ItemClass == ItemClass.Bombs) goal = i;
        bot.heart = array_concat(array_create(goal div bag.Columns, "down"), array_create(goal mod bag.Columns, "right"), ["A", "right", "right", "A"]);
        bot.tap = array_shift(bot.heart);
        bot.phase = 6;
    } else if (bot.phase == 6) {
        bot.tap = array_shift(bot.heart);
        if (array_length(bot.heart) == 0) bot.phase = 3;
    } else if (bot.phase == 1) {  // to the bombs
        if (!open) {
            if (++bot.waits > 60) bot.phase = 0;
            return false;
        }
        if (bag.MenuEnable) bot.tap = "B";
        else {
            var item = global.Inventory.Bags[bag.Cells[bag.Cell][0]].Slots[bag.Cells[bag.Cell][1]];
            if (item.ItemClass == ItemClass.Bombs) {
                bot.tap = "A";
                bot.phase = 2;
            } else bot.tap = choose("up", "down", "left", "right", "right", "R");
        }
    } else if (bot.phase == 2) {  // to "Drop"
        if (!open) return false;
        if (!bag.MenuEnable) {  // the press was not heard, or closed it again
            bot.phase = 1;
            return false;
        }
        if (bag.MenuSelectionIndex == 2) {
            bot.tap = "A";
            bot.phase = 3;
        } else bot.tap = "right";
    } else if (bot.phase == 3) {  // what lies there?
        var told = "", right = false;
        with (oItem) if (!ShopItem && object_index != oItem_Treasure && Dungeon_GetRoomIndex(x, y) == global.CurrentRoomIndex) {
            told += " " + object_get_name(object_index);
            if (object_index == oItem_Bombs) right = true;
        }
        if (!right || bot.round mod 50 == 0) NovaBot_Say("round " + string(bot.round) + (right ? "" : " WRONG") + (bot.round mod 2 == 1 ? " by heart" : "") + " dropped:" + told + ", gap " + string(bot.gap));
        bot.round++;
        bot.phase = 4;
        bot.tap = choose("START", "B");
    } else {
        if (bag == noone) bot.phase = 0;
        else if (open) bot.tap = "B";
    }
    if (bot.tap == "") return false;
    bot.gap = irandom_range(1, 6);
    bot.hold = irandom_range(2, 5) + bot.gap;
    return false;
}


// Whether he has got to a place of the room, after a look for the way to everywhere
function NovaBot_Reached(bot, px, py, level) {
    var ci = round(px / NovaBot_Cell), cj = round((py - NovaBot_Down) / NovaBot_Cell);
    for (var i = ci - 2; i <= ci + 2; i++) for (var j = cj - 2; j <= cj + 2; j++) {
        if (i < 0 || j < 0 || i >= bot.wide || (j + 1) * bot.wide > bot.one) continue;
        if (bot.far[(level == UPPER ? bot.one : 0) + j * bot.wide + i] >= 0) return true;
    }
    return false;
}
// "auto inside" goes through all rooms of the floor with the stage and tells for each which of its doors and things belong together: from any of them he
// can walk to the others. The pots are out of the way, for he can carry them
function NovaBot_Inside(bot) {
    if (bot.phase >= global.Level.RoomCount) return true;
    var index = bot.phase++, place = global.Level.Rooms[index];
    with (oLink) { x = place.x + place.width / 2; y = place.y + place.height / 2; HitBox.x = x; HitBox.y = y; }
    if (global.CurrentRoomIndex != index) oCamera.SetToRoomIndex(index, true);
    with (oPot) if (variable_instance_exists(id, "WallObj") && WallObj != noone && instance_exists(WallObj)) WallObj.BlockLink = false;
    var spots = [];
    with (oDoor) if (RoomIndex == index && Position > 0 && Status != DoorStatus.Unused) {
        // Before the wall of a door that is closed
        var at = NovaBot_DoorPlace(id), back = 14;
        if (Location == "Left") at[0] += back; else if (Location == "Right") at[0] -= back; else if (Location == "Top") at[1] += back; else at[1] -= back;
        array_push(spots, [(Status == DoorStatus.Secret_Closed ? "secret" : "door") + string(Position), at[0], at[1], FloorLevel, true]);
    }
    var things = [];
    with (oItem_Treasure) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, [ContentsObj == ItemClass.Key ? "KEYCHEST" : (visible ? "chest" : "hiddenchest"), id, InSection]);
    with (oTreasureLarge) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, ["largechest", id, -1]);
    with (oPot) if (Dungeon_GetRoomIndex(x, y) == index && ContentsObj == ItemClass.Key) array_push(things, ["KEYPOT", id, InSection]);
    with (oItem_Key) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, ["KEY", id, -1]);
    with (oFloorSwitch) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, [Action == SwitchAction.OpenDoors ? "SWITCH" : "switch", id, -1]);
    with (oTorch) if (Dungeon_GetRoomIndex(x, y) == index && IsSwitch) array_push(things, [Action == SwitchAction.OpenDoors ? "TORCH" : "torch", id, -1]);
    with (oCrystalSwitch) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, ["CRYSTAL", id, -1]);
    with (oWarp) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, ["WARP", id, -1]);
    with (oPrisoner) if (Dungeon_GetRoomIndex(x, y) == index) array_push(things, ["prisoner", id, -1]);
    with (oEnemy) if (Dungeon_GetRoomIndex(x, y) == index && variable_instance_exists(id, "ItemHolding") && ItemHolding == ItemClass.Key) array_push(things, ["KEYFOE", id, -1]);
    var text = "floor " + NovaBot_Level() + " plan " + string(global.Level.DungeonTemplate_Index) + " room " + string(index) + " size " + string(place.GridW) + "x" + string(place.GridH)
        + " section " + string(place.Section_ID) + " wall " + string(place.Section_WallType) + " special " + string(place.SpecialObject) + " in " + string(place.SpecialObject_InSection)
        + " class " + string(place.TemplateClass) + "." + string(place.TemplateSubClass) + " " + string(place.TemplateName) + " :";
    var found = {};
    for (var i = 0; i < array_length(spots); i++) {
        var spot = spots[i];
        if (!spot[4]) continue;
        with (oLink) { x = global.CurrentRoomX + spot[1]; y = global.CurrentRoomY + spot[2]; }
        with (oNovaStage) { oLink.FloorLevel = spot[3]; Settle(index); }
        NovaBot_Plan(bot, -1000, -1000);
        text += " {" + spot[0];
        if (!NovaBot_Reached(bot, spot[1], spot[2], spot[3])) {
            text += "?";
            if (bot.tells) with (oLink) {
                var list = ds_list_create(), walls = instance_place_list(x, y, oWall, list, false);
                text += "(" + string(round(spot[1])) + "," + string(round(spot[2])) + " level " + string(spot[3]) + " tile " + string(tilemap_get_at_pixel(spot[3] == UPPER ? global.TMID_Floor_Upper : global.TMID_Floor_Lower, x, y))
                    + " link " + string(bbox_left - x) + "," + string(bbox_top - y) + "," + string(bbox_right - x) + "," + string(bbox_bottom - y) + " state " + string(State) + " walls " + string(walls);
                for (var w = 0; w < walls; w++) text += " " + object_get_name(list[| w].object_index) + string(list[| w].FloorLevel) + "@" + string(list[| w].bbox_left - global.CurrentRoomX) + "," + string(list[| w].bbox_top - global.CurrentRoomY) + "-" + string(list[| w].bbox_right - global.CurrentRoomX) + "," + string(list[| w].bbox_bottom - global.CurrentRoomY);
                text += ")";
                ds_list_destroy(list);
            }
        }
        spot[4] = false;
        for (var k = i + 1; k < array_length(spots); k++) if (spots[k][4] && NovaBot_Reached(bot, spots[k][1], spots[k][2], spots[k][3])) {
            spots[k][4] = false;
            text += " " + spots[k][0];
        }
        // The tunnels of the mine carts are doors without a wall, and Link must not touch them
        with (oDoor) if (Position < 0 && Dungeon_GetRoomIndex(x + 16, y + 12) == index) {
            var touches = false, left = bbox_left - global.CurrentRoomX, top = bbox_top - global.CurrentRoomY, right = bbox_right - global.CurrentRoomX, bottom = bbox_bottom - global.CurrentRoomY;
            for (var j = 0; (j + 1) * bot.wide <= bot.one && !touches; j++) for (var m = 0; m < bot.wide && !touches; m++) {
                var px = m * NovaBot_Cell, py = j * NovaBot_Cell + NovaBot_Down;
                if (px + 8 < left || px - 8 > right || py + 2 < top || py - 14 > bottom) continue;
                touches = bot.far[j * bot.wide + m] >= 0 || bot.far[bot.one + j * bot.wide + m] >= 0;
            }
            text += touches ? " TOUCHES tunnel at " + string(left) + "," + string(top) : " tunnel";
        }
        for (var k = 0; k < array_length(things); k++) {
            var thing = things[k], sides = string_pos("chest", string_lower(thing[0])) > 0 ? ["below"] : ["below", "left", "right", "above"], gets = false;
            for (var s = 0; s < array_length(sides) && !gets; s++) {
                var beside = NovaBot_BesidePlace(thing[1], sides[s]);
                gets = NovaBot_Reached(bot, beside[0], beside[1], UPPER) || NovaBot_Reached(bot, beside[0], beside[1], LOWER);
            }
            if (gets) {
                text += " " + thing[0] + (thing[2] == -1 ? "" : (thing[2] ? "+" : "-"));
                found[$ string(k)] = true;
            }
        }
        text += "}";
    }
    for (var k = 0; k < array_length(things); k++) if (!variable_struct_exists(found, string(k))) text += " NEVER " + things[k][0] + " at " + string(round(things[k][1].x - global.CurrentRoomX)) + "," + string(round(things[k][1].y - global.CurrentRoomY));
    show_debug_message("[inside] " + text);
    if (array_length(spots) > 0) with (oNovaStage) { oLink.x = global.CurrentRoomX + spots[0][1]; oLink.y = global.CurrentRoomY + spots[0][2]; oLink.FloorLevel = spots[0][3]; Settle(index); }
    return false;
}
// "auto opens" goes into every room of the floor whose doors wait for a switch, and does with the buttons what a player does there: he lights the torches, or
// carries the pot away and steps on what was under it. Then all doors have to be open
function NovaBot_Opens(bot, chests) {
    if (bot.inside == undefined) {
        while (!chests && bot.tries_room < global.Level.RoomCount && global.Level.Rooms[bot.tries_room].SpecialObject != SpecialDungeonObj.DoorSwitch) bot.tries_room++;
        if (bot.tries_room >= global.Level.RoomCount) { bot.tries_room = 0; return true; }
        var index = bot.tries_room++;
        with (oNovaStage) { try { GoRoom(string(index)); Run([string(bot.frame), "clear"]); } catch (error) { NovaBot_Say("[opens] cannot stand in room " + string(index)); return false; } }
        bot.inside = {room: index, since: bot.age, what: "", shut: 0, done: 0};
        // He stands inside of a door that is open, as if he had come through it
        var way_in = undefined;
        with (oDoor) if (RoomIndex == index && Position > 0 && Status == DoorStatus.Open) {
            way_in = NovaBot_DoorPlace(id);
            if (Location == "Left") way_in[0] += 14; else if (Location == "Right") way_in[0] -= 14; else if (Location == "Top") way_in[1] += 14; else way_in[1] -= 14;
            array_push(way_in, FloorLevel);
        }
        if (way_in != undefined) with (oNovaStage) { oLink.x = global.CurrentRoomX + way_in[0]; oLink.y = global.CurrentRoomY + way_in[1]; oLink.FloorLevel = way_in[2]; Settle(index); }
        if (chests) {
            with (oItem_Treasure) if (!visible && Dungeon_GetRoomIndex(x, y) == index) bot.inside.shut++;
            if (bot.inside.shut == 0) { bot.inside = undefined; return false; }
        } else with (oDoor) if (RoomIndex == index && Status == DoorStatus.Closed) bot.inside.shut++;
        bot.phase = 0; bot.side = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.target = noone; bot.waits = 0;
        return false;
    }
    var own = bot.inside, end_text = "";
    if (own.done > 0) {
        if (++own.done < 90) return false;
        var shut = 0;
        if (chests) { with (oItem_Treasure) if (!visible && Dungeon_GetRoomIndex(x, y) == own.room) shut++; }
        else with (oDoor) if (RoomIndex == own.room && Status == DoorStatus.Closed) shut++;
        end_text = shut == 0 ? "opens" : "STAYS SHUT (" + string(shut) + ")";
    } else if (bot.age - own.since > 4000) end_text = "GIVES UP";
    if (end_text != "") {
        show_debug_message("[opens] floor " + NovaBot_Level() + " plan " + string(global.Level.DungeonTemplate_Index) + " room " + string(own.room) + " " + own.what + " shut " + string(own.shut) + " after " + string(bot.age - own.since) + " steps: " + end_text + ", " + NovaBot_Where());
        bot.inside = undefined;
        return false;
    }
    if (bot.target != noone && !instance_exists(bot.target)) { bot.target = noone; bot.phase = 0; bot.side = 0; }
    if (oLink.ItemHolding != noone) {  // away with the pot
        if (bot.age mod 12 < 3 && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking)) NovaBot_Press("A");
        bot.target = noone; bot.phase = 0; bot.side = 0; bot.goal = [-1, -1];
        return false;
    }
    if (oLink.State == LinkState.AutoMove) bot.goal = [-1, -1];  // stairs carry him, and from there he looks for the way again
    if (!NovaBot_IsFreeToWalk()) return false;
    if (bot.target == noone) {
        var goal = noone, over = noone;
        with (oTorch) if (IsSwitch && !Lit && !Lighting && Dungeon_GetRoomIndex(x, y) == own.room) goal = id;
        if (goal == noone) with (oFloorSwitch) if (!ActivatedDone && Dungeon_GetRoomIndex(x, y) == own.room) goal = id;
        if (goal == noone) with (oPushBlock) if (!Moved && !Move_Start && Dungeon_GetRoomIndex(x, y) == own.room) goal = id;
        if (goal == noone) { own.done = 1; return false; }
        if (goal.object_index == oFloorSwitch) {
            with (oPot) if (point_distance(x - 8, y - 12, goal.x, goal.y) < 6) over = id;
            own.what = over != noone ? "switch under a pot" : (own.what == "" ? "switch" : own.what);
        } else own.what = goal.object_index == oPushBlock ? "block to push" : "torches";
        bot.target = over != noone ? over : goal;
        bot.phase = 0; bot.side = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.waits = 0;
    }
    if (bot.target.object_index == oFloorSwitch) {
        if (bot.target.ActivatedDone) { bot.target = noone; return false; }
        var there = NovaBot_Walk(bot, bot.target.x + 8 - global.CurrentRoomX, bot.target.y + 10 - global.CurrentRoomY, 1);
        if (there != 0) { bot.goal = [-1, -1]; bot.tries = 0; }
        return false;
    }
    if (bot.target.object_index == oPushBlock) {
        if (bot.target.Moved) { bot.target = noone; return false; }
        if (bot.target.Move_Start) return false;
        if (bot.phase == 1) {  // leans against it
            NovaBot_Press(["up", "right", "left", "down"][bot.side]);
            if (++bot.waits < 120) return false;
            bot.phase = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.waits = 0; bot.side = (bot.side + 1) mod 4;
            return false;
        }
    }
    var sides = ["below", "left", "right", "above"], there = NovaBot_GoBeside(bot, bot.target, sides[bot.side]);
    if (there == 0) return false;
    bot.phase = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.waits = 0;
    if (there < 0) {
        bot.side = (bot.side + 1) mod 4;
        if (bot.side == 0 && bot.target.object_index == oPot) {  // other pots stand before it: first the one that is nearest to him
            var row = noone;
            with (oPot) if (Dungeon_GetRoomIndex(x, y) == own.room && id != bot.target && point_distance(x, y, bot.target.x, bot.target.y) < 70 && (row == noone || point_distance(x, y, oLink.x, oLink.y) < point_distance(row.x, row.y, oLink.x, oLink.y))) row = id;
            if (row != noone) bot.target = row;
        }
        return false;
    }
    NovaBot_Press("A");
    bot.side = (bot.side + 1) mod 4;  // from another side, if this one was no good
    if (bot.target.object_index == oTorch) bot.target = noone;
    return false;
}
// "auto keys" goes into every room of the floor that has a key for the way to the stairs, and gets it with the buttons: out of the pot, the chest or the enemy
function NovaBot_Keys(bot) {
    if (bot.inside == undefined) {
        while (bot.tries_room < global.Level.RoomCount && global.Level.Rooms[bot.tries_room].SpecialObject != SpecialDungeonObj.Key && global.Level.Rooms[bot.tries_room].SpecialObject != SpecialDungeonObj.JailKey) bot.tries_room++;
        if (bot.tries_room >= global.Level.RoomCount) { bot.tries_room = 0; return true; }
        var index = bot.tries_room++;
        with (oNovaStage) { try { GoRoom(string(index)); } catch (error) { NovaBot_Say("[keys] cannot stand in room " + string(index)); return false; } }
        var blocks = noone;
        with (oSwitchBlock) if (Dungeon_GetRoomIndex(x, y) == index) blocks = id;
        if (blocks != noone && global.Level.SwitchBlock_ActiveColor != blocks.Color) {  // as if he had struck the crystal
            global.Level.SwitchBlock_ActiveColor = blocks.Color;
            with (oSwitchBlock) Toggle = true;
        }
        global.Inventory.ItemData[ItemClass.Key].Amount = 0;  // he can carry no more than nine
        bot.inside = {room: index, since: bot.age, what: "", keys: 0, fails: 0, doors: []};
        with (oDoor) if (RoomIndex == index && Position > 0 && Status != DoorStatus.Unused) {
            var at = NovaBot_DoorPlace(id);
            if (Location == "Left") at[0] += 14; else if (Location == "Right") at[0] -= 14; else if (Location == "Top") at[1] += 14; else at[1] -= 14;
            array_push(bot.inside.doors, [at[0], at[1], FloorLevel]);
        }
        bot.phase = 0; bot.side = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.target = noone; bot.waits = 0;
        return false;
    }
    var own = bot.inside, end_text = "";
    if (global.Inventory.ItemData[ItemClass.Key].Amount > own.keys && NovaBot_IsFreeToWalk()) end_text = "has it";
    else if (bot.age - own.since > 4000) end_text = "GIVES UP";
    if (end_text != "") {
        show_debug_message("[keys] floor " + NovaBot_Level() + " plan " + string(global.Level.DungeonTemplate_Index) + " room " + string(own.room) + " section " + string(global.Level.Rooms[own.room].Section_ID) + " wall " + string(global.Level.Rooms[own.room].Section_WallType)
            + " " + own.what + " after " + string(bot.age - own.since) + " steps: " + end_text + ", " + NovaBot_Where());
        bot.inside = undefined;
        return false;
    }
    if (oLink.State == LinkState.AutoMove) bot.goal = [-1, -1];
    if (bot.target != noone && !instance_exists(bot.target)) { bot.target = noone; bot.phase = 0; bot.side = 0; }
    if (oLink.ItemHolding != noone) {
        if (bot.age mod 12 < 3 && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking)) NovaBot_Press("A");
        bot.target = noone; bot.phase = 0; bot.side = 0; bot.goal = [-1, -1];
        return false;
    }
    if (!NovaBot_IsFreeToWalk()) return false;
    if (bot.target == noone) {
        var goal = noone;
        with (oItem_Key) if (Dungeon_GetRoomIndex(x, y) == own.room && !ShopItem) goal = id;
        if (goal == noone) with (oItem_Treasure) if (ContentsObj == ItemClass.Key && visible && image_index == 0 && Dungeon_GetRoomIndex(x, y) == own.room) goal = id;
        if (goal == noone) with (oPot) if (ContentsObj == ItemClass.Key && Dungeon_GetRoomIndex(x, y) == own.room) goal = id;
        if (goal == noone) {
            own.what += own.what == "" ? "enemy" : "";
            NovaBot_Fight(bot);
            return false;
        }
        if (own.what == "") own.what = object_get_name(goal.object_index);
        bot.target = goal;
        bot.phase = 0; bot.side = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.waits = 0;
    }
    if (bot.target.object_index == oItem_Key) {
        var there = NovaBot_Walk(bot, bot.target.x - global.CurrentRoomX, bot.target.y - global.CurrentRoomY, 1);
        if (there != 0) { bot.goal = [-1, -1]; bot.tries = 0; }
        return false;
    }
    if (bot.target.object_index != oItem_Treasure && bot.target.object_index != oPot) { bot.target = noone; return false; }
    var sides = bot.target.object_index == oPot ? ["below", "left", "right", "above"] : ["below", "below", "below", "below"], there = NovaBot_GoBeside(bot, bot.target, sides[bot.side]);
    if (there == 0) return false;
    bot.phase = 0; bot.goal = [-1, -1]; bot.tries = 0; bot.waits = 0;
    if (there > 0) { NovaBot_Press("A"); own.fails = 0; }
    else if (++own.fails >= 4 && array_length(own.doors) > 0) {  // the room has parts, and he stands in the wrong one: in through another door
        var at = array_shift(own.doors);
        own.fails = 0;
        with (oNovaStage) { oLink.x = global.CurrentRoomX + at[0]; oLink.y = global.CurrentRoomY + at[1]; oLink.FloorLevel = at[2]; Settle(own.room); }
    }
    bot.side = (bot.side + 1) mod 4;
    return false;
}
