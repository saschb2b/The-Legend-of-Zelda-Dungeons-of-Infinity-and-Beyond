// Explorer's Path and one-use suspensions. A room entrance is safe to retry. A pause can
// be in the middle of a fight, so it only takes precedence when continuing from the title.
global.NovaTrail = {cards: array_create(global.MaxUsers, undefined), here: "", solo: -1, writing: "", left: false, elapsed: 0, failed: false};

function NovaTrail_Wins(player) {
    var count = global.Users[player][$ "NovaExplored"];
    return NovaShape_IsNumber(count, 0, infinity) ? count : 0;
}

function NovaTrail_Begin() {
    var trail = global.NovaTrail;
    trail.cards = array_create(global.MaxUsers, undefined);
    trail.here = "";
    trail.solo = -1;
    trail.writing = "";
    trail.left = false;
    trail.failed = false;
}

function NovaTrail_Forget(player) {
    if (NovaBench_Runs()) return;
    global.NovaTrail.cards[player] = undefined;
    global.NovaTrail.here = "";
    global.NovaTrail.solo = -1;
    NovaBook_Remove(player, false);
    NovaBook_Remove(player, true);
}

function NovaTrail_Has(player) {
    return player >= 0 && player < global.MaxUsers && is_struct(global.NovaTrail.cards[player]);
}

function NovaTrail_Read() {
    for (var i = 0; i < global.MaxUsers; i++) {
        var card = undefined;
        if (global.Users[i].Name != "" && !NovaSaved_IsOnlyHere(i)) {
            card = NovaTrail_Card(i, false);
            if (card == undefined) card = NovaTrail_Card(i, true);
        }
        global.NovaTrail.cards[i] = card;
    }
}

// Read the summary once on arrival at Home, never during drawing. Old counts mean an
// adventure has ended, even if the device shut down before its files were removed.
function NovaTrail_Card(player, entrance) {
    var text = NovaBook_Read(player, entrance);
    if (text == "") return undefined;
    try {
        var card = json_parse(text);
        if (!is_struct(card) || !is_struct(card[$ "save"]) || !is_array(card[$ "counts"])) return undefined;
        if (!array_equals(card.counts, NovaStairs_Counts(global.Users[player]))) return undefined;
        if (!NovaRun_Fits(card.save, DungeonLevel.Aghanim2, DungeonLevel.Start)) return undefined;
        card.entrance = entrance;
        return card;
    } catch (_problem) {
        return undefined;
    }
}

// A different room for even one friend is a new checkpoint. Wait for the last
// threshold to clear, and never replace it with a fall, a menu or a transition.
function NovaTrail_Step() {
    if (!global.NovaExplorer || beyond_party_now() != 0 || global.LinkDead || global.GameBeaten ||
        global.SaveLevel || global.DisableMenus || NovaBench_Runs() || !is_struct(global.Level)) return;
    var trail = global.NovaTrail;
    if (trail.writing != "" || trail.left || instance_exists(oQuit) || instance_exists(oLinkDeath)) return;
    // A lone player normally stays in the same room for many steps.
    var solo = NovaParty_IsOn() ? -1 : global.Level.Index * 1000 + global.CurrentRoomIndex;
    if (solo >= 0 && solo == trail.solo) return;
    var here = string(global.Level.Index);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        var ready = !global.Paused && !global.FadeOut && !global.RoomFadeBlackOut && instance_exists(oLink) &&
            oCamera.RoomTransition == NONE && global.CurrentRoomIndex >= 0 && !instance_exists(oMenu_Game) &&
            !instance_exists(oDialogueBox) && !instance_exists(oInventory) && !instance_exists(oMap) &&
            (!NovaParty_IsOn() || !oLink.NovaFallen) && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking || (NovaParty_IsOn() && NovaPartyLight_IsOne(oLink.id)));
        here += "/" + string(i) + "." + string(global.CurrentRoomIndex);
        beyond_party_turn(0);
        if (!ready) return;
    }
    if (here == trail.here) return;
    trail.solo = solo;
    trail.here = here;
    NovaTrail_Write("room");
}

// The engine collects the room at the end of this step, after all its events.
// Only the host has files. A guest sees the host's decision through the shared controls.
function NovaTrail_Write(way) {
    var trail = global.NovaTrail;
    if (trail.writing != "") return;
    trail.writing = way;
    if (way == "explore") global.NovaExplorer = true;
    if (beyond_party_only() > 0) return NovaTrail_Written(true);
    var save = new User_SaveDataStruct();
    save.Level = global.Level.Index;
    User_FillSaveData(save);
    trail.elapsed = global.Time_PausedStart < 0 ? save.TimePlayed : save.TimePlayed - (get_timer() - global.Time_PausedStart);
    save.TimePlayed = max(0, trail.elapsed);
    var card = json_stringify({save: save, counts: NovaStairs_Counts(global.Users[global.UserIndex])});
    if (!NovaBook_Save(global.UserIndex, way == "room" || way == "explore", card)) NovaTrail_Written(false);
}

function NovaTrail_Written(saved) {
    var trail = global.NovaTrail, way = trail.writing;
    trail.writing = "";
    trail.failed = !saved;
    if (saved && (way == "room" || way == "explore")) NovaBook_Remove(global.UserIndex, false);
    if (way == "room") return;
    if (!saved && way == "explore") global.NovaExplorer = false;
    if (saved && way == "explore" && beyond_party_only() <= 0) {
        // If a later build has to resume from the stairs, the switch still holds.
        var stairs = NovaStairs_Of(global.UserIndex);
        if (stairs != undefined) {
            stairs.save.NovaExplorer = true;
            global.NovaStairs.texts[global.UserIndex] = json_stringify(stairs);
            NovaStairs_Write(global.UserIndex);
        }
    }
    with (oMenu_Game) {
        if (!saved) {
            audio_play_sound(Sound_Error, 1, false);
            return;
        }
        if (way == "explore" || way == "save") {
            audio_play_sound(Sound_Antidote, 1, false);
            NovaPause_Close();
        } else {
            trail.left = true;
            if (beyond_net_host()) beyond_net_leave();
            QuitTo = 1;
            Quitting = true;
            Music_Stop();
            audio_stop_all();
            alarm[0] = QuitDelay;
        }
    }
}

function NovaTrail_Kept() { return global.NovaExplorer || global.NovaTrail.left; }

function NovaTrail_Fell() {
    // Leaving on the retry screen goes to the same entrance as Retry.
    if (beyond_party_only() <= 0 && NovaBook_Read(global.UserIndex, true) != "") NovaBook_Remove(global.UserIndex, false);
}

function NovaTrail_Continue(retry) {
    if (beyond_party_only() > 0) return true; // the host sends the new room
    var player = global.UserIndex;
    var entrance = retry || global.NovaTrail.cards[player].entrance;
    var keep = {users: global.Users, strange: global.NovaStrangeRuns, retry: retry, player: player,
        tell: global.NovaTell, statistics: global.NovaStatistics, language: beyond_language()};
    var single = !retry && global.NovaTrail.cards[player].save[$ "NovaExplorer"] != true;
    return NovaBook_Load(player, entrance, keep, single);
}

// Called between steps, after the room has replaced the old one. Never roll another
// player's progress, this player's preferences or the device's input settings back with it.
function NovaTrail_Back(keep) {
    global.NovaSight = undefined; // a fresh split or the host’s own view on the next picture
    global.Users = keep.users;
    global.NovaStrangeRuns = keep.strange;
    global.UserIndex = keep.player;
    global.NovaTell = keep.tell;
    global.NovaStatistics = keep.statistics;
    if (beyond_language() != keep.language) NovaLanguage_Speak(keep.language);
    var trail = global.NovaTrail;
    trail.writing = "";
    trail.left = false;
    trail.failed = false;
    trail.cards = array_create(global.MaxUsers, undefined);
    Time_PlayingStart();
    global.Time_PlayingTotalSaved = max(0, trail.elapsed);
    global.Time_PausedStart = -1;
    if (!beyond_party_apart()) NovaPartyWire_Arrive();
    if (!keep.retry) {
        // Visitors from a previous evening can return to their places as at a tent.
        if (global.NovaPartyWire.here != undefined) {
            variable_struct_set(NovaPartyPads_Player(), "__verb_state_dict", global.NovaPartyWire.here);
            global.NovaPartyWire = NovaPartyWire_New();
        }
    }
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (keep.retry) global.Inventory.ItemData[ItemClass.Heart].Amount = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
        if (i > 0 && !keep.retry) {
            NovaPartyPads_Take(-1);
            with (oLink) NovaAway = true;
        }
        with (oMenu_Game) NovaPause_Close();
        input_clear_momentary(true);
    }
    beyond_party_turn(0);
    if (instance_exists(oMenu_Game)) Time_PauseStart();
    global.NovaClose = undefined;
    NovaMenu_FreeLast();
    NovaUI_FreeBackdrop();
    NovaPage_Forget();
}

// A full card can leave the first room without a retry point. Keep the hero
// alive in that room if no entrance was readable.
function NovaTrail_Failed(keep = undefined) {
    if (instance_exists(oLinkDeath)) {
        global.LinkDead = false;
        global.NovaTrail.here = "";
        global.NovaTrail.solo = -1;
        with (oLinkDeath) {
            ShowMenu = false;
            Quit = false;
            alarm[9] = 1;
        }
    } else with (oMenu) NovaMenu_Go("save-error", 0);
}
