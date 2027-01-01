// The main menu. These are functions of oMenu, which has:
//   Page          "home", "together", "setup", "challenges", "randomizer", "seed", "replace", "players", "player", "rename", "options", "credits", "benchmark" or "save-error", and
//                 before all of them "statistics" as long as nobody has answered that question (NovaStatistics.gml). At the very first start there is
//                 none of them, only "first" on the way into the game (NovaFirst.gml)
//   Focus         the row of the page, FocusMemory remembers it for the other pages
//   Dialog        whether a question lies over the page, DialogFocus is its row
//   Draft         the new adventure that is being set up
//   Edited        the player whose page is open. Only who is chosen in the list becomes the one who plays, global.UserIndex

global.NovaMenuWasThere = false; // since the program began

function NovaMenu_Init() {
    global.NovaFlown = false;
    NovaCustom_Menu();
    NovaFigures_Dress(-1, 0);
    Page = NovaFirst_Comes() ? "first" : (NovaStatistics_Asks() ? "statistics" : "home");
    Statistics = NovaStatistics_New(true);
    Focus = 0;
    FocusMemory = {};
    Together = NovaTogether_New(false);
    Dialog = false;
    DialogFocus = 0;
    SteamAsked = false;
    QuitAsked = false;
    Transition = global.NovaTitle_Left == undefined ? 36 : 0;
    NovaMenuPlace_Init();
    Options = NovaOptions_State("title");
    Update = NovaUpdate_State();
    Draft = NovaSetup_Empty();
    SetupParent = "home";
    SaveErrorParent = "home";
    SetupPlayer = 0;
    ChallengePage = 0;
    ChallengeList = NovaList_New();
    RandomizerList = NovaList_New();
    SetupList = NovaList_New();
    CreditPage = 0;
    BehindMotion = NovaUI_NewMotion();
    CardMotion = NovaUI_NewMotion();
    Message = NovaMessage_New();
    Dissolving = undefined;
    Edited = 0;
    PlayersList = NovaList_New();
    HomeList = NovaList_New();
    HeroShown = -1;
    HeroPlace = 0;
    HeroTime = 0;
    HeroTurn = 0;
    TypedName = "";
    NameCell = 0;
    NameNotice = "";
    TypedSeed = "";
    SeedCell = 0;
    NovaMenu_RestorePlayer();
    if (global.NovaOpenReturn != "") {
        NovaMenu_Go("together", 0);
        NovaOpen_Go(global.NovaOpenReturn);
        global.NovaOpenReturn = "";
    } else if (Page == "home") NovaMenu_OnlineChoice();
    input_clear_momentary(true);
}

// The first adventure goes straight into the forest. Ask at the first real menu,
// separately from statistics. Returning here from Options edits the same answer.
function NovaMenu_OnlineChoice(change = false) {
    if (!beyond_net_internet() || (!change && global.NovaInternet != -1)) return;
    NovaMenu_Go("together", 0);
    Together.offer = change ? "options" : "first";
    NovaTogether_Go("internet");
    Together.answer = global.NovaInternet == 1 ? 1 : 0;
}

function NovaMenu_RememberPlayer() {
    ini_open("nova-menu.ini");
    ini_write_real("Menu", "Player", global.UserIndex);
    ini_close();
}

function NovaMenu_SelectPlayer(player) {
    global.UserIndex = player;
    User_VerifyIntegrity();
    input_profile_import(global.Users[player].InputProfile_Gamepad, "gamepad");
    input_profile_import(global.Users[player].InputProfile_Keyboard, "keyboard");
    NovaKeys_GiveWay();
    NovaMenuKeys_Put();
    NovaButtons_Select(player);
    NovaPage_Forget();
    NovaMenu_RememberPlayer();
}

// The player of the last time, or the first one there is
function NovaMenu_RestorePlayer() {
    ini_open("nova-menu.ini");
    var player = floor(ini_read_real("Menu", "Player", -1));
    ini_close();
    if (player < 0 || player >= global.MaxUsers || global.Users[player].Name == "") {
        player = 0;
        while (player < global.MaxUsers - 1 && global.Users[player].Name == "") player++;
        if (global.Users[player].Name == "") player = 0;
    }
    NovaMenu_SelectPlayer(player);
}

// Without a focus the page has the one it had last
function NovaMenu_Go(page, focus = undefined) {
    variable_struct_set(FocusMemory, Page, Focus);
    if (focus == undefined) focus = variable_struct_exists(FocusMemory, page) ? variable_struct_get(FocusMemory, page) : 0;
    Page = page;
    Focus = focus;
    Dialog = false;
    input_clear_momentary(true);
}

function NovaMenu_Ask() {
    Dialog = true;
    DialogFocus = 0;
    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
}

// A run that is only here is tried once more, and then somebody has to say whether it may be lost
function NovaMenu_Quit() {
    if (!NovaSaved_IsOnlyHere()) {
        game_end();
        return;
    }
    User_Save();
    QuitAsked = true;
    NovaMenu_Ask();
}

// Answers true when it has used the input
function NovaMenu_QuitStep(close) {
    if (!QuitAsked) return false;
    var answer = NovaMenu_DialogStep(DialogFocus, close);
    DialogFocus = answer.focus;
    if (answer.result != "cancel" && !NovaSaved_IsOnlyHere()) answer.result = "confirm"; // there was room for it now
    if (answer.result == "") return true;
    QuitAsked = false;
    Dialog = false;
    if (answer.result == "confirm") game_end();
    return true;
}

function NovaMenu_HomeRows() {
    var rows = ["new", "player"];
    if (beyond_couch_can()) array_push(rows, "couch");
    if (NovaTogether_Available()) array_push(rows, "network");
    array_push(rows, "options");
    if (beyond_can_quit()) array_push(rows, "quit");
    if (is_struct(NovaSave_Of(global.UserIndex))) array_insert(rows, 0, "continue");
    return rows;
}

function NovaMenu_Continue() {
    SaveErrorParent = Page;
    var save = NovaSave_Of(global.UserIndex);
    if (!NovaSave_Complete(save) || (global.SaveVersionCheck && save.GameVersion != VERSION)) {
        NovaMenu_Go("save-error", 0);
        return;
    }
    NovaMenu_RememberPlayer();
    NovaTell_Continue();
    NovaPlayed_Mark();
    if (NovaTrail_Has(global.UserIndex)) {
        if (!NovaTrail_Continue(false)) NovaMenu_Go("save-error", 0);
        return;
    }
    NovaStairs_Choose();
    NovaCustom_Continue();
    NovaMenu_Leave(Menu_ContinueGame);
}

function NovaMenu_RowCount() {
    switch (Page) {
        case "home": return array_length(NovaMenu_HomeRows());
        case "setup": return 5;
        case "challenges": return array_length(global.NovaChallengePages[ChallengePage]);
        case "randomizer": return 4;
        case "players": return array_length(NovaPlayers_Rows());
        case "player": return 3;
        case "replace": return 2;
    }
    return 1;
}

function NovaMenu_Close() {
    switch (Page) {
        case "home":
            NovaMenuPlace_GoBack();
            NovaTitle_Return();
            break;
        case "setup":
            global.UserIndex = SetupPlayer;
            NovaMenu_Go(SetupParent);
            break;
        case "challenges": case "randomizer": case "replace": NovaMenu_Go("setup"); break;
        case "seed": NovaMenu_Go("randomizer"); break;
        case "save-error": NovaMenu_Go(SaveErrorParent); break;
        case "player": NovaMenu_Go("players"); break;
        case "rename": NovaMenu_Go("player"); break;
        case "credits": case "benchmark": NovaMenu_Go("options"); break;
        default: NovaMenu_Go("home"); break;
    }
    audio_play_sound(Sound_Throw, 1, false);
    input_clear_momentary(true);
}

function NovaMenu_Cycle(delta) {
    if (Page == "setup") NovaSetup_Cycle(delta);
    else if (Page == "challenges") NovaSetup_CycleChallenge(delta);
    else if (Page == "randomizer") NovaRandomPage_Cycle(delta);
    audio_play_sound(Sound_Text, 1, false);
}

function NovaMenu_Confirm() {
    switch (Page) {
        case "home":
            switch (NovaMenu_HomeRows()[Focus]) {
                case "continue": NovaMenu_Continue(); break;
                case "new": NovaSetup_Open(); break;
                case "player": NovaMenu_Go("players", NovaPlayers_RowOf(global.UserIndex)); break;
                case "couch":
                    NovaMenu_Go("together", 0);
                    NovaTogether_Go("couch");
                    break;
                case "network": NovaMenu_Go("together", 0); break;
                case "options":
                    Options.page = "list";
                    NovaMenu_Go("options", 0);
                    break;
                case "quit": NovaMenu_Quit(); break;
            }
            break;
        case "setup":
            // Every row begins the adventure, except challenges and randomizer, which open their pages
            if (Focus == 2 && !Draft.explorer) {
                ChallengePage = 0;
                NovaMenu_Go("challenges", 0);
            } else if (Focus == 3) {
                NovaList_Begin(RandomizerList);
                NovaMenu_Go("randomizer", 0);
            } else if (is_struct(NovaSave_Of(global.UserIndex))) NovaMenu_Go("replace", 0);
            else NovaSetup_Begin();
            break;
        case "replace":
            if (Focus == 0) NovaMenu_Close();
            else NovaSetup_Begin();
            break;
        case "challenges": NovaMenu_Cycle(1); break;
        case "randomizer": NovaRandomPage_Confirm(); break;
        case "seed": NovaSeed_Confirm(); break;
        case "players": NovaPlayers_Confirm(); break;
        case "player": NovaPlayer_Confirm(); break;
        case "rename": NovaRename_Confirm(); break;
        case "save-error": NovaMenu_Close(); break;
    }
    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
}

// What is seen. When it changes, the picture before fades over the new one
function NovaMenu_Shown() {
    if (Update.open) return "updates " + Update.now.state + string(Update.page);
    if (Page == "options") return NovaOptions_Shown(Options);
    if (Page == "together") return Page + Together.page;
    if (Page == "statistics") return Page + NovaStatistics_Shown(Statistics);
    return Page + string(Dialog) + string(ChallengePage) + string(CreditPage);
}

function NovaMenu_Step(close) {
    if (Page == "first") {
        NovaFirst_Step();
        return;
    }
    // The way from the title to the menu begins when that question is answered
    var asks = Page == "statistics" || (Page == "together" && Together.offer == "first");
    if (Transition < 36 && !asks) Transition++;
    NovaMenuPlace_Step(asks);
    // As long as the place comes out of the dark, so does what is seen of it behind a page
    if (PlaceDark > 0 && PlaceSeen <= 50) NovaUI_FreeBackdrop();
    if (Dissolving != undefined) return;
    if (beyond_bench_asked() && PlaceSeen > 20) {
        NovaBench_Begin();
        return;
    }
    var before = NovaMenu_Shown();
    NovaMenu_Play(close);
    if (NovaMenu_Shown() != before) NovaMenu_KeepLast(application_surface);
}

function NovaMenu_Play(close) {
    if (Update.open) {
        NovaUpdate_Step(close);
        return;
    }
    if (instance_exists(ErrorMsgInst) || global.AltTab) return;
    NovaUpdate_Notice();
    if (Page == "home" && beyond_net_state() == "failed") {
        NovaTogether_Failed();
        return;
    }

    switch (Page) {
        case "options":
            switch (NovaOptions_Step(Options, close)) {
                case "close":
                    User_Save();
                    NovaMenu_Go("home");
                    break;
                case "online_play": NovaMenu_OnlineChoice(true); break;
                case "updates": NovaUpdate_Open(); break;
                case "benchmark": NovaBench_Begin(); break;
                case "credits":
                    CreditPage = 0;
                    NovaMenu_Go("credits", 0);
                    break;
            }
            return;
        case "together": NovaTogether_Step(close); return;
        case "home": if (NovaMenu_QuitStep(close) || NovaPadHelp_Step(close)) return; break;
        case "statistics":
            if (NovaStatistics_Step(Statistics, close)) {
                NovaMenu_Go("home", 0);
                NovaMenu_OnlineChoice();
            }
            return;
        case "challenges": if (NovaSetup_ChallengeStep(close)) return; break;
        case "randomizer": if (NovaRandomPage_Step(close)) return; break;
        case "seed": if (NovaSeed_Types()) return; break;
        case "player": if (NovaPlayer_Step(close)) return; break;
        case "rename": if (NovaRename_Types()) return; break;
        case "benchmark": if (NovaBenchPage_Step(close)) return; break;
    }
    if (close) {
        NovaMenu_Close();
        return;
    }
    if (Page == "rename") {
        if (NovaRename_Step()) return;
    } else if (Page == "seed") {
        if (NovaSeed_Step()) return;
    } else {
        if (Page == "setup" && Focus == 0 && NovaPage_Pressed("item")) {
            NovaSetup_Random();
            return;
        }
        if (Page == "home" && Update.now.supported && NovaPage_Pressed("item")) {
            NovaUpdate_Open();
            audio_play_sound(Sound_TextDone, 1, false);
            return;
        }
        if (Page == "players" && NovaPage_Pressed("item")) {
            var player = NovaPlayers_Focused();
            if (global.Users[player].Name == "") return;
            Edited = player;
            NovaMenu_Go("player", 0);
            return;
        }
        var way = NovaWay();
        if (way.y != 0) {
            var count = NovaMenu_RowCount();
            Focus = (Focus + way.y + count) mod count;
            audio_play_sound(Sound_Text, 1, false);
        }
        if (Page == "home" && NovaConfirmPressed()) NovaList_Return(HomeList);
        if (way.x != 0) NovaMenu_Cycle(way.x);
        if (Page == "challenges" && (way.x != 0 || way.y != 0 || NovaConfirmPressed())) NovaList_Return(ChallengeList);
        if (Page == "randomizer" && (way.x != 0 || way.y != 0 || NovaConfirmPressed())) NovaList_Return(RandomizerList);
        var turn = NovaPage_Turned();
        if (turn != 0 && Page == "challenges") {
            var pages = array_length(global.NovaChallengePages);
            ChallengePage = (ChallengePage + turn + pages) mod pages;
            Focus = 0;
            NovaList_Begin(ChallengeList);
        }
        if (turn != 0 && Page == "credits") CreditPage = clamp(CreditPage + turn, 0, NovaCredits_Pages() - 1);
    }
    if (NovaConfirmPressed()) NovaMenu_Confirm();
}

// The first page. Where its parts are: NovaHome.gml

// A shade that comes from the left, so that the rows can be read over any place. In a very wide window one sees the forest again beside it
function NovaHome_DrawShade(alpha) {
    var seen = global.NovaScreen, left = max(seen.left, -NovaHome_Widest), high = seen.bottom - seen.top;
    NovaSoft_Draw(NovaSoft.Ramp, left, seen.top, 270 - left, high, #0A0C1A, alpha * 0.82);
    if (seen.left < left) NovaSoft_Draw(NovaSoft.Ramp, left, seen.top, -240, high, #0A0C1A, alpha * 0.82);
}

// The run that Continue goes on with, below the hero, who stays where he is when the page gets smaller between the buttons of a phone
function NovaHome_DrawCard(summary, fit, alpha) {
    var layout = NovaHome_Layout();
    var left = layout.card_x;
    var top = NovaHome_CardTop(fit), more = NovaHome_CardMore(), note = NovaHome_CardNote(summary);
    // "Start of this floor" is a line more, so all of them stand closer then
    var lines = note == "" ? [3, 17, 31] : (more > 0 ? [2.4, 15, 27.2, 43.6] : [2.4, 15.8, 29.2, 37.3]);
    NovaUI_Panel(left, top, layout.card_w, layout.card_h, alpha);
    NovaPostcard_Draw(global.UserIndex, summary, left + 4, top + 4 + more / 2, 60, 45, alpha);
    var right = left + layout.card_w - 8;
    var time = NovaPlayTime(summary.time), width = right - left - 72, place = NovaFloor_Name(summary.floor);
    var size = min(1, (width - 5) / max(1, NovaUI_TextWidth(summary.name) + NovaUI_TextWidth(time, 0.85)));
    NovaUI_Text(left + 72, top + lines[0], summary.name, size, c_white, 0, alpha);
    NovaUI_Text(right, top + lines[0] + 1, time, size * 0.85, NovaQuiet, 1, alpha);
    NovaUI_Text(left + 72, top + lines[1], place, NovaUI_Fitting(place, width, 0.9), NovaGold, 0, alpha);
    NovaUI_Hearts(left + 71, top + lines[2], summary.health, summary.hearts, 8.6, 8.8, 10, alpha);
    if (note != "") NovaUI_Text(left + 72, top + lines[3], note, NovaUI_Fitting(note, width, 0.85), NovaCream, 0, alpha);
    else if (summary.level > 0 && summary.hearts <= 14) NovaUI_Text(right, top + 38.5, Say("menus.level", {number: summary.level}), 0.85, NovaGold, 1, alpha);
}

function NovaMenu_DrawHome() {
    // The logo moves from its place on the title while the rows appear
    var t = NovaUI_Ease((Transition - 12) / 24);
    NovaHome_DrawShade(t);
    NovaMenuPlace_DrawLogo();

    var fit = NovaMenu_FindFit(NovaHome_Boxes());
    NovaMenu_Fit(NovaHome_Boxes());
    NovaHome_MakeRoom();
    var summary = NovaSave_Summary(global.UserIndex);
    global.NovaUI.alpha *= t;
    NovaHome_DrawRows(summary, fit);
    // After the title the hero walks up to the gate first
    var passed = PlaceFrom == undefined || PlaceTime > 75;
    var shown = NovaUI_Move(CardMotion, summary.saved && Focus == 0 && passed, 8);
    if (shown > 0) NovaHome_DrawCard(summary, fit, shown);
    var updates = NovaHint_Item(Say("menus.hint.updates"));
    if (Update.notice != "") updates.notice = "v" + Update.notice;
    var hints = Update.now.supported ? [updates, NovaHint_Select()] : [NovaHint_Select()], strip = NovaHome_Strip(hints, fit);
    NovaHint_DrawStrip(hints, strip.right, strip.y, strip.width, 1, true);
    if (!NovaTouch_There()) NovaUI_Text(max(global.NovaScreen.left, -NovaHome_Widest) + 12, NovaHome_Layout().hints_y - 1, global.NovaVersion, 0.8, NovaQuiet, 0, 0.7);
    if (QuitAsked && NovaSaved_IsOnlyHere()) NovaMenu_Dialog(Say("menus.lost"), Say("menus.lost.detail"), DialogFocus, Say("menus.home.quit"));
    else if (!QuitAsked) NovaPadHelp_Draw();
}

function NovaHome_RowName(row) {
    switch (row) {
        case "continue": return Say("menus.home.continue");
        case "new": return Say("menus.home.new");
        case "player": return Say("menus.home.player");
        case "couch": return Say("together.couch");
        case "network": return NovaTogether_Title();
        case "options": return Say("menus.options");
        case "quit": return Say("menus.home.quit");
    }
}

// Leave Change player readable even beside eight wide letters. Only this row abbreviates the name.
function NovaHome_PlayerName(name, width) {
    if (NovaUI_TextWidth(name, 0.95) <= width) return name;
    var shown = "";
    for (var i = 1; i < string_length(name); i++) {
        var next = string_ord_at(name, i + 1);
        if (next >= $0300 && next <= $036F) continue; // keep an accent with its letter
        var short_name = string_copy(name, 1, i) + "…";
        if (NovaUI_TextWidth(short_name, 0.95) > width) break;
        shown = short_name;
    }
    return shown;
}

function NovaHome_DrawRows(summary, fit) {
    var rows = NovaMenu_HomeRows(), count = array_length(rows), layout = NovaHome_Layout(), list = HomeList, ui = global.NovaUI, before = ui.alpha;
    var place = NovaHome_Rows(count, fit), step = place.step, right = layout.rows_x + layout.rows_w - 10;
    NovaList_Move(list, layout.rows_x, place.top, layout.rows_w, place.high, count * step, Focus * step, step);
    for (var i = 0; i < count; i++) {
        var py = list.y + 1.5 + i * step - list.shown, seen = NovaList_Seen(list, py - 1.5, step), text_y = py + (step - 14.4) / 2;
        if (seen <= 0) continue;
        ui.alpha = before * seen;
        // The name of a row gives way to what stands at its end
        var name = NovaHome_RowName(rows[i]), goes_on = rows[i] == "continue", told = goes_on ? Say("menus.floor", {number: summary.floor}) : "";
        if (rows[i] == "player") told = NovaHome_PlayerName(summary.name, layout.rows_w - 24 - NovaUI_TextWidth(name, 0.8));
        var wide = layout.rows_w - 20 - (told == "" ? 0 : NovaUI_TextWidth(told, 0.95) + 4);
        NovaUI_Row(layout.rows_x + 10, py, layout.rows_w - 20, step - 3, name, i == Focus, "", NovaUI_Fitting(name, wide, 1.25));
        var rtl = beyond_right_to_left(name);
        NovaUI_Text(rtl ? layout.rows_x + 10 : right, text_y, told, 0.95, goes_on ? NovaGold : NovaQuiet, rtl ? 0 : 1, goes_on ? 1 : 0.9);
        ui.alpha = before;
        if (list.hears) NovaTap_Row(i, layout.rows_x, py - 1.5, layout.rows_w, step);
    }
    NovaList_DrawMore(list, layout.rows_x + layout.rows_w / 2, 3);
    // What a finger needs is more than the light around a word
    var light = min(step - 3, 36);
    NovaList_Cursor(list, layout.rows_x, Focus * step + (step - light) / 2, layout.rows_w, light);
}

// A question that has a page to itself: what it is about, and the safe answer first
function NovaMenu_DrawReplace() {
    var summary = NovaSave_Summary(global.UserIndex), menu = NovaMenu_Layout();
    // The answers of a phone need more room, and what is above them moves together
    var step = max(29, NovaMenu_Finger()), tall = step > 29, free = tall ? max(0, 95 - 2 * step) : 0;
    var top = tall ? 12 : 20, title = tall ? 17 + free * 0.25 : 30, card = tall ? 44 + free * 0.5 : 62, first = tall ? 214 - 2 * step : 143.5;
    NovaMenu_Heading(Say("menus.home.new"));
    NovaUI_Panel(menu.left, top, menu.width, tall ? 206 : 190);
    var question = Say("menus.replace");
    NovaUI_Text(200, title, question, NovaUI_Fitting(question, 234, 1.15), c_white, 0.5);
    NovaUI_Line(100, title + (tall ? 20 : 22), 200, 0.8, NovaGold);
    NovaPostcard_Draw(global.UserIndex, summary, 95, card, 76, 57);
    NovaUI_Text(180, card, summary.name, 1, c_white);
    NovaUI_Text(180, card + 15, NovaFloor_Name(summary.floor), 0.9, NovaGold);
    NovaUI_Text(180, card + 29, Say("menus.floor", {number: summary.floor}) + "   " + NovaPlayTime(summary.time), 0.9, NovaQuiet);
    NovaUI_Hearts(179, card + 45, summary.health, summary.hearts, 9, summary.hearts > 14 ? 8.6 : 9.2, 16);
    NovaUI_Text(200, tall ? 104 + free * 0.75 : 126, Say("menus.replace.detail"), 0.9, NovaCream, 0.5);
    var answers = SayAll("menus.replace.answers");
    for (var i = 0; i < 2; i++) {
        var press = NovaTap_Button(i, 110, first + i * step, 180, step);
        NovaUI_Button(110, first + 2.5 + i * step, 180, step - 5, answers[i], i == Focus, 1.1, 1, press);
    }
    NovaMenu_Cursor(110, first + 2.5 + Focus * step, 180, step - 5);
    NovaMenu_Hints([NovaHint_Select()]);
}

function NovaMenu_DrawSaveError() {
    var menu = NovaMenu_Layout();
    NovaMenu_Heading(Say("menus.broken"));
    NovaUI_Panel(menu.left, 56, menu.width, 96);
    var complete = NovaSave_Complete(NovaSave_Of(global.UserIndex));
    NovaUI_Text(200, 70, Say("menus.broken.what"), 1, c_white, 0.5);
    NovaUI_Line(100, 92, 200, 0.8, NovaGold);
    NovaUI_Text(200, 102, complete ? Say("menus.broken.version") : Say("menus.broken.missing"), 0.95, NovaCream, 0.5);
    NovaUI_Text(200, 122, Say("menus.broken.kept"), 0.9, NovaQuiet, 0.5);
    NovaMenu_Hints([]);
}

// Every page but the first lies over the same place out of focus
function NovaMenu_DrawBehind() {
    var there = Page != "home" || Update.open || instance_exists(ErrorMsgInst);
    if (NovaMenu_Fades()) BehindMotion.part = there;
    var part = Dissolving == undefined ? NovaUI_Move(BehindMotion, there, 9) : NovaUI_Move(BehindMotion, false, Dissolving.steps);
    if (Page == "options") part *= 1 - 0.999 * NovaOptions_Away(); // it is kept
    if (part <= 0) {
        NovaUI_FreeBackdrop();
        return;
    }
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build(global.NovaScreen.left, global.NovaScreen.top, 0, 0, 0, 0, 1 / global.NovaScreen.scale, 1 / global.NovaScreen.scale, 1));
    NovaMenu_Backdrop(application_surface, part, 0.42);
    matrix_set(matrix_world, world);
}

function NovaMenu_Draw() {
    if (NovaTouch_There()) NovaTouch_SayShoulders(); // they lie here as on the pages of an adventure
    NovaMenuPlace_Show();
    if (Page == "first") {
        NovaFirst_Draw();
        return;
    }
    NovaMenu_DissolveStep();
    NovaUI_BeginMenu();
    // The title goes out of focus with its logo
    if (Page == "statistics" && !NovaMenuPlace_IsHidden()) NovaMenuPlace_DrawLogo();
    NovaMenu_DrawBehind();
    if (PlaceFrom != undefined) NovaTitleWords_DrawAnswer();
    if (!instance_exists(ErrorMsgInst)) {
        if (Page != "home" || Update.open) NovaMenu_Fit();
        var shown = Page == "together" ? NovaMenu_Shown() : Page;
        NovaMenu_Appear(Update.open ? "updates" : (Page == "options" ? global.NovaMenuPage : shown), 1 - NovaMenu_Dissolved());
        global.NovaUI.lettering = global.NovaMenuText;
        if (Update.open) NovaUpdate_Draw();
        else switch (Page) {
            case "home": NovaMenu_DrawHome(); break;
            case "together": NovaTogether_Draw(); break;
            case "statistics": NovaStatistics_Draw(Statistics); break;
            case "setup": NovaSetup_Draw(); break;
            case "challenges": NovaSetup_DrawChallenges(); break;
            case "randomizer": NovaRandomPage_Draw(); break;
            case "seed": NovaSeed_Draw(); break;
            case "replace": NovaMenu_DrawReplace(); break;
            case "players": NovaPlayers_Draw(); break;
            case "player": NovaPlayer_Draw(); break;
            case "rename": NovaRename_Draw(); break;
            case "options": NovaOptions_Draw(Options); break;
            case "credits": NovaCredits_Draw(); break;
            case "benchmark": NovaBenchPage_Draw(); break;
            case "save-error": NovaMenu_DrawSaveError(); break;
        }
        global.NovaUI.lettering = NovaLettering.Classic;
    }
    NovaMessage_DrawMenu();
    NovaUI_End();

    var seen = global.NovaScreen;
    NovaMenu_DrawLast(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
}
