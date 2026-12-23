// The pause menu: safe choices first, a summary of the run, and what each way out costs. These are functions of oMenu_Game, which has:
//   Focus         the row, Dialog whether the question about it is open, DialogFocus the row of the question
//   OptionsOpen   whether the options lie over it, Options is their state

enum NovaPauseRow {
    Resume,
    Options,
    Controls,
    StartOver,
    QuitTitle,
    QuitDesktop
}
global.NovaPauseRows = ["Resume", "Options", "Controls", "Start over", "Quit to title", "Quit to desktop"];
global.NovaPauseSurface = -1;

function NovaPause_Init() {
    Focus = NovaPauseRow.Resume;
    Dialog = false;
    DialogFocus = 0;
    Options = undefined;
    OptionsOpen = false;
    TimePlayed = Time_PlayingTotal();
}

function NovaPause_Close() {
    Close = true;
    Music_Fade(1, 6);
    input_clear_momentary(true);
}

function NovaPause_OpenOptions() {
    Options = NovaOptions_State("pause");
    OptionsOpen = true;
}

function NovaPause_Step() {
    var close = NovaBackPressed();
    if (OptionsOpen) {
        // SELECT leaves the whole menu from the options as well
        if (!close && !global.NovaRemapping && input_check_pressed("menu_access")) {
            OptionsOpen = false;
            User_Save();
            NovaPause_Close();
        } else if (NovaOptions_Step(Options, close) == "close") {
            OptionsOpen = false;
            User_Save();
        }
        return;
    }
    if (Dialog) {
        var answer = NovaMenu_DialogStep(DialogFocus, close);
        DialogFocus = answer.focus;
        if (answer.result != "") Dialog = false;
        if (answer.result == "confirm") {
            QuitTo = Focus - NovaPauseRow.StartOver; // as oQuit counts: 0 a new game, 1 the title, 2 the desktop
            Quitting = true;
            Music_Stop();
            audio_stop_all();
            audio_play_sound(Sound_TextDone, 1, false);
            alarm[0] = QuitDelay;
        }
        return;
    }
    if (close || input_check_pressed("menu_access")) {
        NovaPause_Close();
        audio_play_sound(Sound_Throw, 1, false);
        return;
    }
    var vertical = input_check_pressed("down") - input_check_pressed("up");
    if (vertical != 0) {
        var count = array_length(global.NovaPauseRows);
        Focus = (Focus + vertical + count) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    if (!NovaConfirmPressed()) return;
    input_clear_momentary(true);
    audio_play_sound(Sound_TextDone, 1, false);
    switch (Focus) {
        case NovaPauseRow.Resume: NovaPause_Close(); break;
        case NovaPauseRow.Options: NovaPause_OpenOptions(); break;
        case NovaPauseRow.Controls:
            // Straight to the buttons of the device in use, and Back returns from there to this menu
            NovaPause_OpenOptions();
            Options.origin = "controls";
            Options.tab = array_get_index(Options.tabs, "Controls");
            Options.focus = input_profile_get() == "keyboard" ? 1 : 0;
            NovaOptions_OpenDevice(Options, Options.focus == 1 ? Input_Index.Keyboard : Input_Index.Gamepad);
            break;
        default:
            Dialog = true;
            DialogFocus = 0;
            break;
    }
}

function NovaPause_Layout() {
    return {rows_x: 60, rows_y: [26, 48, 70, 106, 128, 150], panel_x: 196, panel_y: 20, panel_w: 164, panel_h: 152};
}

function NovaPause_Help() {
    switch (Focus) {
        case NovaPauseRow.Resume: return "Return to the adventure.";
        case NovaPauseRow.Options: return "Game, display, audio and control settings.";
        case NovaPauseRow.Controls: return "Check or change your " + (input_profile_get() == "keyboard" ? "keys." : "buttons.");
        case NovaPauseRow.StartOver: return "Begin again on floor 1 with the same character, bonus and challenges. This run ends.";
        case NovaPauseRow.QuitTitle: return "Progress since your last Save Tent is lost. Continue resumes from that tent.";
        case NovaPauseRow.QuitDesktop: return "Close the game. Progress since your last Save Tent is lost.";
    }
}

function NovaPause_DrawQuestion() {
    if (Focus == NovaPauseRow.StartOver) NovaMenu_Dialog("Start over?", "This run ends. You begin again on floor 1.", DialogFocus, "Start over");
    else NovaMenu_Dialog(Focus == NovaPauseRow.QuitTitle ? "Quit to title?" : "Quit to desktop?", "Progress since your last Save Tent is lost.", DialogFocus, "Quit");
}

function NovaPause_Footer() {
    return NovaMenu_FooterRow([NovaHint_Select()], Dialog ? "Back" : "Resume");
}

// The run that is being played
function NovaPause_DrawRun() {
    var layout = NovaPause_Layout();
    var left = layout.panel_x;
    var top = layout.panel_y;
    var right = left + layout.panel_w;
    draw_set_color(c_black);
    draw_set_alpha(0.22);
    draw_rectangle(left, top, right, top + layout.panel_h, false);
    draw_set_color(c_white);
    draw_set_alpha(0.25);
    draw_rectangle(left, top, right, top + layout.panel_h, true);
    draw_set_alpha(1);

    var name = global.Users[global.UserIndex].Name;
    NovaCharacter_Draw(global.LinkCharacterIndex, left + 8, top + 8, 2);
    NovaMenu_Text(name == "" ? "Link" : name, left + 48, top + 8, false, 0.85);
    NovaMenu_Text("Floor " + string(is_struct(global.Level) ? global.Level.Index : 0) + "   " + NovaPlayTime(TimePlayed), left + 48, top + 26, false, 0.6);
    draw_sprite(sHUD_Heart, 4, left + 48, top + 41);
    NovaMenu_Text(string(floor(LinkHealth)) + "/" + string(global.Inventory.ItemData[ItemClass.HeartPiece].Amount) + "   Bosses " + string(instance_exists(oHUD) ? oHUD.BossesDefeated : 0), left + 58, top + 39, false, 0.6);

    var line = top + 66;
    var bonus = global.StartingGear;
    if (bonus != StartingGear.None) {
        var gear = bonus * 4;
        draw_sprite(global.GearSprites[gear], global.GearSprites[gear + 1], left + 16 + global.GearSprites[gear + 2], line + 14 + global.GearSprites[gear + 3]);
        NovaMenu_Text(global.NovaBonuses[bonus].label, left + 30, line + 2, false, 0.6);
    } else {
        draw_set_alpha(0.6);
        NovaMenu_Text("No bonus", left + 8, line + 2, false, 0.6);
        draw_set_alpha(1);
    }
    var values = NovaChallenges_Join(global.ChallengeOptions, global.Challenges);
    var level = NovaChallenges_Level(values);
    var preset = NovaChallenges_Preset(values);
    NovaMenu_Text(preset < 0 ? "Custom challenges" : NovaChallenges_Label(preset), left + 8, line + 22, false, 0.6, fa_left, level > 0 ? NovaGold : c_white);
    if (level > 0) NovaMenu_Text("Level " + string(level), right - 8, line + 22, false, 0.6, fa_right, NovaGold);
    if (global.Cursed) {
        NovaMenu_Text("Curse: " + global.CurseEffectStr, left + 8, line + 42, false, 0.6, fa_left, NovaGold);
        draw_set_alpha(0.75);
        NovaMenu_Text(global.CurseTaskStr + (global.CurseTaskCount > 0 ? " " + string(global.CurseTaskCount) : ""), left + 8, line + 56, false, 0.55);
        draw_set_alpha(1);
    }
}

function NovaPause_Draw() {
    NovaMenu_Frame("Paused");
    var layout = NovaPause_Layout();
    for (var i = 0; i < array_length(global.NovaPauseRows); i++) {
        var focused = i == Focus && !Dialog;
        NovaMenu_Text(global.NovaPauseRows[i], layout.rows_x, layout.rows_y[i], focused, 0.9);
        if (focused) NovaMenu_Selector(layout.rows_x - 22, layout.rows_y[i]);
    }
    // What ends the run stands below a line, away from Resume
    draw_set_alpha(0.25);
    var line = layout.rows_y[NovaPauseRow.StartOver] - 9;
    draw_rectangle(layout.rows_x, line, layout.panel_x - 16, line, false);
    draw_set_alpha(1);
    NovaPause_DrawRun();
    NovaMenu_Help(NovaPause_Help());
    if (Dialog) NovaPause_DrawQuestion();
    NovaMenu_Footer(NovaPause_Footer());
}

// Draws the menu over the finished picture: at four times its size like the main menu, then scaled to the picture
function NovaPause_DrawOver(left, top, width, height) {
    if (!surface_exists(global.NovaPauseSurface)) global.NovaPauseSurface = surface_create(1600, 1200);
    surface_set_target(global.NovaPauseSurface);
    draw_clear_alpha(c_black, 0);
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build(0, 152, 0, 0, 0, 0, 4, 4, 1));
    // The alpha adds up, so a question darkens the page below it and doesn't let the game shine through
    gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
    if (OptionsOpen) NovaOptions_Draw(Options);
    else NovaPause_Draw();
    gpu_set_blendmode(bm_normal);
    matrix_set(matrix_world, world);
    surface_reset_target();
    draw_set_color(c_black);
    draw_set_alpha(0.35 * Alpha);
    draw_rectangle(left, top, left + width, top + height, false);
    draw_set_color(c_white);
    draw_surface_stretched_ext(global.NovaPauseSurface, left, top, width, height, c_white, Alpha);
    draw_set_alpha(1);
}
