// The main menu. These are functions of oMenu, which has:
//   Page          "home", "setup", "challenges", "replace", "players", "player", "rename", "options", "credits" or "save-error"
//   Focus         the row of the page, FocusMemory remembers it for the other pages
//   Dialog        whether a question lies over the page, DialogFocus is its row
//   Draft         the new adventure that is being set up

// The last picture of the title. The menu begins with it, so that one becomes the other without a cut.
global.NovaTitleFrame = -1;

function NovaTitle_Keep() {
    NovaTitle_Forget();
    if (!surface_exists(application_surface)) return;
    global.NovaTitleFrame = surface_create(surface_get_width(application_surface), surface_get_height(application_surface));
    if (surface_exists(global.NovaTitleFrame)) surface_copy(global.NovaTitleFrame, 0, 0, application_surface);
}

function NovaTitle_Forget() {
    if (surface_exists(global.NovaTitleFrame)) surface_free(global.NovaTitleFrame);
    global.NovaTitleFrame = -1;
}

function NovaMenu_Init() {
    Page = "home";
    Focus = 0;
    FocusMemory = {};
    Dialog = false;
    DialogFocus = 0;
    Transition = surface_exists(global.NovaTitleFrame) ? 0 : 36;
    Options = NovaOptions_State("title");
    Update = NovaUpdate_State();
    Draft = NovaSetup_Empty();
    SetupParent = "home";
    SetupPlayer = 0;
    ChallengePage = 0;
    CreditPage = 0;
    TypedName = "";
    NameCell = 0;
    NameNotice = "";
    NovaMenu_RestorePlayer();
    input_clear_momentary(true);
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

function NovaMenu_HomeRows() {
    var rows = ["New adventure", "Change player", "Options", "Quit game"];
    if (is_struct(global.Users[global.UserIndex].SaveData)) array_insert(rows, 0, "Continue");
    return rows;
}

function NovaMenu_Continue() {
    var save = global.Users[global.UserIndex].SaveData;
    if (!NovaSave_Complete(save) || (global.SaveVersionCheck && save.GameVersion != VERSION)) {
        NovaMenu_Go("save-error", 0);
        return;
    }
    NovaMenu_RememberPlayer();
    NovaPlayed_Mark();
    Menu_ContinueGame();
}

function NovaMenu_RowCount() {
    switch (Page) {
        case "home": return array_length(NovaMenu_HomeRows());
        case "setup": return 4;
        case "challenges": return array_length(global.NovaChallengePages[ChallengePage]);
        case "players": return array_length(NovaPlayers_Rows());
        case "player": return 3;
        case "replace": return 2;
    }
    return 1;
}

function NovaMenu_Close() {
    switch (Page) {
        case "home":
            audio_stop_all();
            room_goto(Room_Title);
            break;
        case "setup":
            global.UserIndex = SetupPlayer;
            NovaMenu_Go(SetupParent);
            break;
        case "challenges": case "replace": NovaMenu_Go("setup"); break;
        case "player": NovaMenu_Go("players"); break;
        case "rename": NovaMenu_Go("player"); break;
        case "credits": NovaMenu_Go("options"); break;
        default: NovaMenu_Go("home"); break;
    }
    audio_play_sound(Sound_Throw, 1, false);
    input_clear_momentary(true);
}

function NovaMenu_Cycle(delta) {
    if (Page == "setup") NovaSetup_Cycle(delta);
    else if (Page == "challenges") NovaSetup_CycleChallenge(delta);
    audio_play_sound(Sound_Text, 1, false);
}

function NovaMenu_Confirm() {
    switch (Page) {
        case "home":
            switch (NovaMenu_HomeRows()[Focus]) {
                case "Continue": NovaMenu_Continue(); break;
                case "New adventure": NovaSetup_Open(); break;
                case "Change player": NovaMenu_Go("players", NovaPlayers_RowOf(global.UserIndex)); break;
                case "Options":
                    Options.page = "list";
                    NovaMenu_Go("options", 0);
                    break;
                case "Quit game": game_end(); break;
            }
            break;
        case "setup":
            // Every row begins the adventure, except the challenges, which open their page
            if (Focus == 2) {
                ChallengePage = 0;
                NovaMenu_Go("challenges", 0);
            } else if (is_struct(global.Users[global.UserIndex].SaveData)) NovaMenu_Go("replace", 0);
            else NovaSetup_Begin();
            break;
        case "replace":
            if (Focus == 0) NovaMenu_Close();
            else NovaSetup_Begin();
            break;
        case "challenges": NovaMenu_Cycle(1); break;
        case "players": NovaPlayers_Confirm(); break;
        case "player": NovaPlayer_Confirm(); break;
        case "rename": NovaRename_Confirm(); break;
        case "save-error": NovaMenu_Close(); break;
    }
    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
}

function NovaMenu_Step(close) {
    if (Transition < 36) {
        Transition++;
        if (Transition == 36) NovaTitle_Forget();
    }
    if (Update.open) {
        NovaUpdate_Step(close);
        return;
    }
    if (instance_exists(ErrorMsgInst) || global.AltTab) return;

    switch (Page) {
        case "options":
            switch (NovaOptions_Step(Options, close)) {
                case "close":
                    User_Save();
                    NovaMenu_Go("home");
                    break;
                case "updates": NovaUpdate_Open(); break;
                case "credits":
                    CreditPage = 0;
                    NovaMenu_Go("credits", 0);
                    break;
            }
            return;
        case "challenges": if (NovaSetup_ChallengeStep(close)) return; break;
        case "player": if (NovaPlayer_Step(close)) return; break;
    }
    if (close) {
        NovaMenu_Close();
        return;
    }
    if (Page == "rename") {
        if (NovaRename_Step()) return;
    } else {
        if (Page == "setup" && Focus == 0 && input_check_pressed("item")) {
            NovaSetup_Random();
            return;
        }
        if (Page == "players" && input_check_pressed("item")) {
            var player = NovaPlayers_Focused();
            if (global.Users[player].Name == "") return;
            NovaMenu_SelectPlayer(player);
            NovaMenu_Go("player", 0);
            return;
        }
        var vertical = input_check_pressed("down") - input_check_pressed("up");
        if (vertical != 0) {
            var count = NovaMenu_RowCount();
            Focus = (Focus + vertical + count) mod count;
            audio_play_sound(Sound_Text, 1, false);
        }
        var horizontal = input_check_pressed("right") - input_check_pressed("left");
        if (horizontal != 0) NovaMenu_Cycle(horizontal);
        var turn = input_check_pressed("nova_bag_next") - input_check_pressed("nova_bag_previous");
        if (turn != 0 && Page == "challenges") {
            var pages = array_length(global.NovaChallengePages);
            ChallengePage = (ChallengePage + turn + pages) mod pages;
            Focus = 0;
        }
        if (turn != 0 && Page == "credits") CreditPage = clamp(CreditPage + turn, 0, NovaCredits_Pages() - 1);
    }
    if (NovaConfirmPressed()) NovaMenu_Confirm();
}

function NovaMenu_Row(label, row, px, py) {
    NovaMenu_Text(label, px, py, Focus == row);
    if (Focus == row) NovaMenu_Selector(px - 22, py);
}

// The scene of the title behind all pages: mountains at the left edge of the widened view, the castle at the right one
function NovaMenu_DrawLandscape() {
    var left = -global.NovaMenuInset;
    var right = 400 + global.NovaMenuInset;
    draw_set_alpha(1);
    draw_clear(make_color_rgb(0, 150, 216));
    draw_sprite_stretched(sTitle_Foreground_Sky, 0, left, 176, right - left, 21);
    draw_sprite(sTitle_Foreground_Mountain, 0, left, 174);
    for (var px = left; px < right; px += 16) draw_sprite(sTitle_Foreground_Trees, 0, px, 193);
    draw_sprite(sTitle_Foreground_Cloud, 0, left + 1, 167);
    draw_sprite(sTitle_Foreground_Cloud, 0, left + 48, 167);
    draw_sprite(sTitle_Foreground_Cloud, 0, right - 63, 167);
    draw_sprite(sTitle_Foreground_Castle, 0, right - 40, 121);
    for (var px = left; px < right; px += 16) draw_sprite_stretched(sTitle_Water_Sky, 0, px, 215, 16, 47);
    for (var px = left; px < right; px += 16) draw_sprite(sTitle_Water_Trees, 0, px, 205);
    draw_sprite(sTitle_Water_Mountain, 0, left, 217);
    draw_sprite_stretched(sTitle_Water_Castle, 0, right - 40, 232, 41, 32);
    draw_set_color(make_color_rgb(8, 15, 27));
    draw_set_alpha(0.78);
    draw_rectangle(left, -38, right, 262, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

function NovaMenu_DrawHome() {
    // The logo moves from its place on the title while the rows appear
    var t = clamp((Transition - 12) / 24, 0, 1);
    t = t * t * (3 - 2 * t);
    var scale = lerp(4 / 3, 1, t);
    draw_sprite_ext(sTitle, 0, lerp(280 / 3, 32, t), lerp(64 / 3, 14, t) - 38, scale, scale, 0, c_white, 1);

    var summary = NovaSave_Summary(global.UserIndex);
    var rows = NovaMenu_HomeRows();
    draw_set_alpha(t);
    for (var i = 0; i < array_length(rows); i++) NovaMenu_Row(rows[i], i, 55, summary.saved && i > 0 ? 149 + (i - 1) * 20 : 113 + i * 24);
    if (summary.saved) {
        // Whose run it is and how far, below Continue
        draw_set_alpha(t * 0.8);
        NovaMenu_Text(summary.name, 55, 131, false, 0.75);
        var dot = 55 + NovaMenu_TextWidth(summary.name) * 0.75 + 6;
        draw_rectangle(dot, 136, dot + 1, 137, false);
        var floor_text = "Floor " + string(summary.floor);
        NovaMenu_Text(floor_text, dot + 8, 131, false, 0.75);
        if (summary.level > 0) NovaChallenges_Badge(dot + 16 + NovaMenu_TextWidth(floor_text) * 0.75, 131, summary.level);
        draw_set_alpha(t);
    }
    NovaMenu_Footer(NovaMenu_FooterRow([NovaHint_Select(Focus == 0 && summary.saved ? "Continue" : "Select", "Continue")]));
    var layout = NovaMenu_Layout();
    NovaVersion_Draw(layout.footer_left, layout.footer_y, t * 0.55, make_color_rgb(204, 204, 204));

    if (Transition < 12 && surface_exists(global.NovaTitleFrame)) draw_surface_ext(global.NovaTitleFrame, -global.NovaMenuInset, -38,
        (400 + 2 * global.NovaMenuInset) / surface_get_width(global.NovaTitleFrame), 300 / surface_get_height(global.NovaTitleFrame), 0, c_white, 1 - Transition / 12);
}

function NovaMenu_DrawReplace() {
    NovaMenu_Frame("New adventure");
    NovaMenu_Text("Replace your saved adventure?", 200, 52, false, 1, fa_center);
    NovaMenu_Text("Your player and records stay.", 200, 82, false, 0.8, fa_center);
    NovaMenu_Row("Keep save", 0, 60, 142);
    NovaMenu_Row("Begin adventure", 1, 60, 182);
    NovaMenu_Footer(NovaMenu_FooterRow([NovaHint_Select("Select", "Continue")]));
}

function NovaMenu_DrawSaveError() {
    NovaMenu_Frame("Saved adventure");
    NovaMenu_Text("This save uses a different game version.", 200, 72, false, 0.8, fa_center);
    NovaMenu_Text("Your saved adventure has been kept.", 200, 107, false, 0.8, fa_center);
    NovaMenu_Footer(NovaMenu_FooterRow([]));
}

function NovaMenu_Draw() {
    NovaMenu_DrawLandscape();
    if (instance_exists(ErrorMsgInst)) return;
    if (Update.open) NovaUpdate_Draw();
    else switch (Page) {
        case "home": NovaMenu_DrawHome(); break;
        case "setup": NovaSetup_Draw(); break;
        case "challenges": NovaSetup_DrawChallenges(); break;
        case "replace": NovaMenu_DrawReplace(); break;
        case "players": NovaPlayers_Draw(); break;
        case "player": NovaPlayer_Draw(); break;
        case "rename": NovaRename_Draw(); break;
        case "options": NovaOptions_Draw(Options); break;
        case "credits": NovaCredits_Draw(); break;
        case "save-error": NovaMenu_DrawSaveError(); break;
    }
    draw_set_alpha(1);
    draw_set_color(c_white);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
}
