// The benchmark: a journey of about a minute through the game that shows how fast it runs on this device. It begins in Options > Display, on the title,
// and ends on a page with the result (NovaBenchPage.gml).
//
// It is the game itself that plays there, in the quality that the player has set, and the hero does what NovaBenchScenes.gml tells him. Every journey is
// the same, on every device: the same rooms, the same dice, the same steps. A room is made in the dark between two places, and that time does not count.
//
// It is a film (NovaPassage.gml) from the menu through the room of the game back into the menu. Who travels is a player of his own, behind those of the
// file. Nothing is written meanwhile, and at the end everything that a journey changes is put back (NovaBench_Keep).
//
// The program has these functions (library/journey.cpp):
//   beyond_bench_asked()       whether it was started for this: --benchmark
//   beyond_bench_begin()       nothing is written from now on, and the quality stays. Gives it, 1 to 4 as in the options
//   beyond_bench_place(name)   the pictures from now on show this place, "" for one that does not count
//   beyond_bench_measure()     finds out how long the last picture takes to draw, while the game stands still and nobody sees it. Gives whether that goes on
//   beyond_bench_ready()       whether all is there that the next pictures need
//   beyond_bench_end(whole)    everything may be written again. With a result if the journey was whole
//   beyond_bench_result()      the numbers for the page, undefined without a result
//   beyond_bench_copy()        the same as a text, for a message

#macro NovaBench_Long 420     // steps at a place, with
#macro NovaBench_Fade 16      // so many until it is there, and until it is gone
#macro NovaBench_Settles 24   // steps that a room gets before it is shown
#macro NovaBench_Page 150     // steps that the first page stays at least,
#macro NovaBench_Dark 50      // and the name of the next place before that is seen
#macro NovaBench_Most 300     // so many it waits at most for what is still missing
#macro NovaBench_Named 105    // steps that the name stays over its place
#macro NovaBench_Asks 180     // steps that the question stays

enum NovaBenchPart {
    Page,      // what comes, while all that it needs gets ready
    Making,    // the next room,
    Ready,     // and stands in the dark until the view has everything for it
    Shown,
    Measured,  // It is dark again
    Leaves
}

global.NovaBench = undefined;

function NovaBench_Runs() { return global.NovaBench != undefined; }

// Of oMenu
function NovaBench_Begin() {
    var run = {
        part: NovaBenchPart.Page,
        time: 0,               // steps of this part
        place: 0,              // where it is
        scenes: NovaBench_Scenes(),
        order: 0, waited: 0,   // which of his orders the hero follows there, and for how long
        named: 0,              // steps since the name of the place is there
        asks: 0,               // so many more the question stays whether somebody wants to end it
        dark: 0, darkens: 0,   // how dark it is, and was when he did
        is_there: false,       // the place of the title
        is_whole: false,
        last: NovaFlight_KeepLast(),
        options: Options, memory: FocusMemory,
        quality: "",
        kept: NovaBench_Keep(),
    };
    run.quality = NovaOption_Info("hd2d_quality").names[beyond_bench_begin()];
    global.NovaBench = run;
    NovaBench_Dress();
    PlaceStays = true;
    audio_stop_all();
    audio_play_sound(Sound_TextDone, 1, false);
    input_player_ghost_set(true);
    NovaPassage_Begin(NovaBench_Step, NovaBench_DrawPlace, NovaBench_Show);
    room_goto(Room_Dungeon);
}

// ---- What is not his

// All that a journey changes and that would still be there after it
function NovaBench_Keep() {
    return {
        users: global.Users, user: global.UserIndex, to_add: global.StatsToAdd, known: global.NovaKnown,
        vibration: global.NovaVibration, pauses: global.AltTabPause, stairs: global.StairPause, day: global.NovaSeasonDay, hour: global.NovaHourSet, gore: global.Gore, lights: global.GlobalLighting,
        hero: global.LinkCharacterIndex, bonus: global.StartingGear, options: global.ChallengeOptions, challenges: global.Challenges,
        continues: global.Continue, saves: global.SaveLevel, lists: NovaBench_KeepLists(), stands: global.NovaVista_Who, noted: global.NovaVista_Noted, flown: global.NovaFlown
    };
}

function NovaBench_PutBack(kept) {
    global.Users = kept.users;
    global.UserIndex = kept.user;
    global.StatsToAdd = kept.to_add;
    global.NovaKnown = kept.known;
    global.NovaVibration = kept.vibration;
    global.AltTabPause = kept.pauses;
    global.StairPause = kept.stairs;
    global.Gore = kept.gore;
    global.GlobalLighting = kept.lights;
    global.LinkCharacterIndex = kept.hero;
    global.StartingGear = kept.bonus;
    global.ChallengeOptions = kept.options;
    global.Challenges = kept.challenges;
    global.Continue = kept.continues;
    global.SaveLevel = kept.saves;
    NovaBench_FreeLists();
    global.UnusedRoomTemplatesList = kept.lists.rooms;
    global.RoomTransformTypeList = kept.lists.turns;
    global.UnusedPrisoners = kept.lists.prisoners;
    global.Arcade_UsedPlayers = kept.lists.guests;
    global.NovaVista_Who = kept.stands;
    global.NovaVista_Noted = kept.noted;
    global.NovaFlown = kept.flown;
    global.NovaSeasonDay = kept.day;
    global.NovaHourSet = kept.hour;
    NovaSeasons_Apply();
    User_UpdateMusicSFX();
}

// The one who travels hears and sees as the player does. Everything else about him is always the same
function NovaBench_Dress() {
    var prefs = global.Users[global.UserIndex].Prefs, players = [], traveller = new User_Create();
    array_copy(players, 0, global.Users, 0, array_length(global.Users));
    array_copy(traveller.Prefs, 0, prefs, 0, array_length(prefs));
    traveller.Prefs[Pref.ItemMsg] = false;
    traveller.Name = "Link";
    array_push(players, traveller);
    global.Users = players;
    global.UserIndex = array_length(players) - 1;
    NovaBench_RenewLists();

    global.StatsToAdd = array_create(global.StatCount);
    global.NovaKnown = {player: -1, uses: {}, changed: false};
    global.NovaVibration = 0;
    global.AltTabPause = false;
    global.NovaSeasonDay = NovaSeasons_On(6, 1);  // a day like most others
    global.NovaHourSet = 12;
    NovaSeasons_Apply();
    global.Gore = true;
    global.GlobalLighting = true;
    global.StairPause = true;
    global.LinkCharacterIndex = 0;
    global.StartingGear = StartingGear.None;
    NovaChallenges_Apply(NovaChallenges_None());
    NovaRandom_Reset();
    global.Continue = false;
    global.SaveLevel = false;
    global.NovaVista_Who = 0;
    global.NovaFlown = true;
}

// ---- The way

function NovaBench_Step() {
    var run = global.NovaBench;
    run.time++;
    run.named++;
    NovaBench_Hush();
    if (run.part != NovaBenchPart.Leaves && NovaBench_IsStopped(run)) {
        run.darkens = run.dark;
        NovaBench_Go(run, NovaBenchPart.Leaves);
    }
    switch (run.part) {
        case NovaBenchPart.Page: return NovaBench_StepPage(run);
        case NovaBenchPart.Making: return NovaBench_StepRoom(run);
        case NovaBenchPart.Ready: return NovaBench_StepReady(run);
        case NovaBenchPart.Shown: return NovaBench_StepShown(run);
        case NovaBenchPart.Measured: return NovaBench_StepMeasured(run);
    }
    return NovaBench_StepLeaves(run);
}

// It begins in this step
function NovaBench_Go(run, part) {
    run.part = part;
    run.time = 1;
}

// It begins in the next one
function NovaBench_GoOn(run, part) {
    run.part = part;
    run.time = 0;
}

function NovaBench_StepPage(run) {
    // The game opens its room, and its first floor comes with that
    if (run.time <= 4) return NovaPassage_Unseen;
    NovaRain_Stop(global.RainSound);
    var is_there = !NovaBench_IsVista(run) || run.is_there;
    if (run.time >= NovaBench_Page && is_there && beyond_bench_ready()) NovaBench_GoOn(run, NovaBench_IsVista(run) ? NovaBenchPart.Shown : NovaBenchPart.Making);
    return NovaPassage_Stands;
}

// Always the same number of steps, and none of them is seen
function NovaBench_StepRoom(run) {
    var scene = run.scenes[run.place];
    if (run.time == 1) {
        run.named = 0;
        if (run.place > 0 && run.scenes[run.place - 1].floor == undefined) NovaVista_Close();
        // The game begins anew for every place, so nothing is left there from the one before. What sleeps in other rooms has to be awake to go
        instance_activate_all();
        random_set_seed(scene.seed);
        room_goto(Room_Dungeon);
    }
    if (run.time == 4) with (oGame) NovaBench_MakeFloor(scene.floor, scene.seed);
    if (run.time == 5) NovaBench_PutHero(scene);
    if (run.time == NovaBench_Settles) {
        random_set_seed(scene.seed);
        NovaBench_Arm(scene);
        NovaBench_GoOn(run, NovaBenchPart.Ready);
    }
    return NovaPassage_Unseen;
}

function NovaBench_StepReady(run) {
    NovaHD_Rest(true);
    var is_ready = run.time >= 3 && beyond_bench_ready();
    if ((is_ready || run.time >= NovaBench_Most) && run.named >= NovaBench_Dark) NovaBench_GoOn(run, NovaBenchPart.Shown);
    return NovaPassage_Seen;
}

function NovaBench_StepShown(run) {
    var scene = run.scenes[run.place];
    if (run.time == 1) {
        run.order = 0;
        run.waited = 0;
        if (run.place == 0) run.named = 0;
        beyond_bench_place(scene.name);
    }
    if (run.time > NovaBench_Long) {
        beyond_bench_place("");
        NovaBench_Go(run, NovaBenchPart.Measured);
        return NovaBench_StepMeasured(run);
    }
    if (NovaBench_IsVista(run)) {
        NovaBench_Play(run);
        return NovaPassage_Stands;
    }
    NovaBench_Lead(run, scene);
    return NovaPassage_GoesOn;
}

function NovaBench_StepMeasured(run) {
    if (beyond_bench_measure()) return NovaBench_IsVista(run) ? NovaPassage_Stands : NovaPassage_Seen;
    if (run.place + 1 < array_length(run.scenes)) {
        run.place++;
        NovaBench_GoOn(run, NovaBenchPart.Making);
    } else {
        run.is_whole = true;
        NovaBench_GoOn(run, NovaBenchPart.Leaves);
    }
    return NovaPassage_Stands;
}

// The way out of the game, as in oQuit
function NovaBench_StepLeaves(run) {
    var left = run.darkens < 1 && !run.is_whole ? 10 - run.time : 1 - run.time;
    if (left > 0) return NovaBench_IsVista(run) || run.time < 1 ? NovaPassage_Stands : NovaPassage_Seen;
    if (left == 0) instance_activate_all();
    if (left == -1) {
        audio_stop_all();
        with (oDialogueBox) instance_destroy();
        Inventory_ClearAll();
        Dungeon_Clear();
        Dungeon_DestroyLevel();
        TreasureLimiter_Reset();
        gc_collect();
        room_goto(Room_Menu);
    }
    if (left > -2 || !instance_exists(oMenu)) return NovaPassage_Unseen;
    NovaBench_End(run);
    return NovaPassage_GoesOn;
}

// The menu is there and has read its players
function NovaBench_End(run) {
    NovaBench_PutBack(run.kept);
    with (oMenu) {
        Options = run.options;
        FocusMemory = run.memory;
        Page = "options";
        if (run.is_whole) NovaMenu_Go("benchmark", 0);
    }
    if (surface_exists(run.last)) surface_free(run.last);
    input_player_ghost_set(false);
    input_clear_momentary(true);
    beyond_bench_end(run.is_whole);
    global.NovaBench = undefined;
    NovaPassage_End();
    if (beyond_bench_asked()) game_end();
}

// The game is told that every button is up, so whoever wants to end it is asked here. Back does so at once. Any other button only shows that
function NovaBench_IsStopped(run) {
    run.asks = max(0, run.asks - 1);
    if (run.time < 6 && run.part == NovaBenchPart.Page) return false;
    if (keyboard_check_pressed(vk_escape)) return true;
    for (var i = 0; i < 2; i++) if (NovaPage_Reads(input_binding_get(NovaVerb_Back, 0, i, NovaProfile()), true)) return true;
    if (run.part == NovaBenchPart.Page || !NovaAnything_Pressed()) return false;
    if (run.asks > 0) return true;
    run.asks = NovaBench_Asks;
    return false;
}

// ---- The place of the title, where it begins as the title does (NovaTitle.gml)

#macro NovaBench_From 200  // the step of the title

function NovaBench_IsVista(run) { return run.scenes[run.place].floor == undefined; }

// One piece of music for the whole way: that of the title, whose thunder belongs to the lightning over the castle
function NovaBench_Play(run) {
    var time = NovaBench_From + run.time;
    if (run.time == 1) audio_play_sound(Music_Title_Intro, 1, false, 1, (NovaBench_From - NovaTitle_Intro) / 60);
    if (time == NovaTitle_Rain) NovaTitleRain_Begin(105);
    if (time == NovaTitle_Theme) audio_play_sound(Music_Title_Main, 1, true);
    if (run.time == NovaBench_Long - 40) NovaTitleRain_Fade(40);
}

// The game has a piece for every floor
function NovaBench_Hush() {
    with (oMusic) {
        alarm[0] = -1;
        if (SongPlaying_Inst != noone) Music_Stop();
    }
}

function NovaBench_DrawPlace() {
    var run = global.NovaBench;
    if (!NovaBench_IsVista(run) || run.time == 0 && run.part == NovaBenchPart.Page) return;
    if (run.part != NovaBenchPart.Page && run.part != NovaBenchPart.Shown) return;
    run.is_there = NovaVista_Open();
    if (!run.is_there) return;
    NovaVista_OpenWall(false);
    // Behind the first page it goes the whole way once, so everything has been seen when it begins
    var time = run.time;
    if (run.part == NovaBenchPart.Page) time = run.time < NovaBench_Page - 10 ? (run.time * 7) mod NovaBench_Long : 0;
    time += NovaBench_From;
    NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY, -1, 0, NovaTitle_StrikeAfter(time - 66) <= time - 6, 0);
    NovaVista_Draw(NovaTitle_View(time));
}

// ---- What lies over it

function NovaBench_Show() {
    var run = global.NovaBench, width = window_get_width(), height = window_get_height();
    draw_set_alpha(1);
    draw_set_color(c_white);
    if (NovaBench_IsVista(run) && run.is_there && run.part != NovaBenchPart.Page) NovaVista_Show(0, 0, width, height);
    run.dark = NovaBench_Darkness(run);
    if (run.dark > 0) {
        draw_set_color(c_black);
        draw_set_alpha(run.dark);
        draw_rectangle(0, 0, width, height, false);
        draw_set_alpha(1);
        draw_set_color(c_white);
    }
    if (run.part == NovaBenchPart.Page || (run.part == NovaBenchPart.Shown && run.place == 0 && run.time < 12)) NovaBench_DrawFirst(run);
    if (run.part != NovaBenchPart.Page && run.part != NovaBenchPart.Leaves && run.part != NovaBenchPart.Measured) NovaBench_DrawName(run);
    NovaBench_DrawQuestion(run);
    if (run.part == NovaBenchPart.Page && run.time < 14 && surface_exists(run.last)) {
        draw_surface_stretched_ext(run.last, 0, 0, width, height, c_white, 1 - NovaTitle_Smooth(0, 14, run.time));
    }
}

function NovaBench_Darkness(run) {
    if (run.part == NovaBenchPart.Leaves) return run.is_whole ? 1 : lerp(run.darkens, 1, clamp(run.time / 8, 0, 1));
    if (run.part != NovaBenchPart.Shown) return 1;
    var comes = 1 - NovaTitle_Smooth(0, NovaBench_Fade, run.time), goes = NovaTitle_Smooth(NovaBench_Long - NovaBench_Fade, NovaBench_Long - 1, run.time);
    return max(comes, goes);
}

// The first page: what comes, and how it is drawn
function NovaBench_DrawFirst(run) {
    NovaUI_BeginOver();
    var alpha = run.part == NovaBenchPart.Page ? NovaTitle_Smooth(4, 24, run.time) : 1 - NovaTitle_Smooth(0, 10, run.time);
    global.NovaUI.alpha = alpha;
    NovaUI_Heading(200, 50, Say("options.benchmark"), 24, 0.5);
    NovaUI_Line(120, 80, 160, 1, NovaGold);
    NovaUI_Text(200, 92, Say("options.benchmark.intro"), 1, NovaCream, 0.5);
    NovaUI_Text(200, 108, !global.NovaHDView ? Say("options.benchmark.drawn_flat") : (global.NovaHDQuality == 0 ? Say("options.benchmark.drawn_automatic", {quality: run.quality}) : Say("options.benchmark.drawn", {quality: run.quality})), 1, NovaCream, 0.5);
    var y = 150;
    NovaLoading_DrawLight(200, y, 0.75 + 0.25 * cos(run.time * 2 * pi / 170));
    NovaUI_Text(200, y + 24, Say("options.benchmark.ready_first"), 0.9, NovaQuiet, 0.5);
    NovaUI_End();
}

// The name of the place, as the game shows it on a new floor (NovaPlace.gml). It is there first
function NovaBench_DrawName(run) {
    var time = run.named, goes = run.part == NovaBenchPart.Shown ? NovaTitle_Smooth(NovaBench_Named - 20, NovaBench_Named, run.time) : 0;
    if (goes >= 1) return;
    var name = run.scenes[run.place].name, shown = NovaTouch_Part();
    NovaUI_Begin(shown[0] + shown[2] / 2, shown[1] + shown[3] / 2, min(shown[3] / 240, shown[2] / 320));
    var wide = NovaUI_HeadingWidth(name, NovaPlaceSize), y = 58, line = NovaUI_EaseOut((time - 6) / 24), part = clamp((time - 14) / 22, 0, 1);
    global.NovaUI.alpha = 1 - goes;
    NovaUI_Shade(-wide / 2 + 10, y + 4, wide - 20, 14, 46, 0.45 * NovaTitle_Smooth(6, 30, time));
    global.NovaUI.written = part < 1 ? -wide / 2 - 4 + (wide + 60) * part : NovaWhole;
    if (part > 0) NovaUI_Heading(0, y, name, NovaPlaceSize, 0.5);
    global.NovaUI.written = NovaWhole;
    if (line > 0) NovaUI_Line(-wide * 0.5 * line, y + 22, wide * line, line);
    NovaUI_End();
}

function NovaBench_DrawQuestion(run) {
    var is_page = run.part == NovaBenchPart.Page, alpha = is_page ? NovaTitle_Smooth(4, 24, run.time) : min(1, run.asks / 12, (NovaBench_Asks - run.asks + 1) / 6);
    if (run.part == NovaBenchPart.Leaves) alpha = 0;
    if (alpha <= 0) {
        for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) if (NovaTouch_There()) NovaTouch_SetAside(button);
        return;
    }
    NovaTouch_Only(NovaBinding(NovaVerb_Back));
    NovaUI_BeginOver();
    global.NovaUI.alpha = alpha;
    var hint = {binding: NovaBinding(NovaVerb_Back), label: is_page ? Say("menus.hint.back") : Say("options.benchmark.stop")};
    NovaHint_DrawStrip([hint], NovaHintRight, NovaHintMiddle, 350);
    NovaUI_End();
}
