// The pause menu: safe choices first, a summary of the adventure, and what each way out costs. These are functions of oMenu_Game, which has:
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
global.NovaPauseRows = ["Resume", "Options", "Controls", "Start over", "Quit to title", "Quit game"];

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

// What is seen. When it changes, the picture before fades over the new one
function NovaPause_Shown() { return OptionsOpen ? NovaOptions_Shown(Options) : "pause" + string(Dialog); }

function NovaPause_Step() {
    var close = NovaBackPressed();
    var turns = close || NovaConfirmPressed() || NovaPage_Pressed("nova_bag_next") || NovaPage_Pressed("nova_bag_previous") || NovaPage_Pressed("item");
    if (turns) NovaPause_KeepPicture();
    var before = NovaPause_Shown();
    NovaPause_Play(close);
    if (turns && (Close || NovaPause_Shown() == before)) NovaMenu_FreeLast();
}

// The menu lies on the window itself, which cannot be copied. So it is drawn once more
function NovaPause_KeepPicture() {
    NovaMenu_FreeLast();
    var picture = surface_create(display_get_gui_width(), display_get_gui_height());
    if (!surface_exists(picture)) return;
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build_identity());
    surface_set_target(picture);
    draw_clear_alpha(c_black, 1);
    NovaPause_DrawOver();
    surface_reset_target();
    matrix_set(matrix_world, world);
    global.NovaMenuLast.picture = picture;
}

function NovaPause_Play(close) {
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
    var way = NovaWay();
    if (way.y != 0) {
        var count = array_length(global.NovaPauseRows);
        Focus = (Focus + way.y + count) mod count;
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
    return {rows_x: 35, rows_w: 155, row_h: 25, rows_y: [20, 49, 78, 121, 150, 179], line_y: 112, run_x: 212, run_w: 163, help_y: 168};
}

function NovaPause_Help() {
    switch (Focus) {
        case NovaPauseRow.Resume: return "Return to the adventure.";
        case NovaPauseRow.Options: return "Game, display, audio and control settings.";
        case NovaPauseRow.Controls: return "Check or change your " + (input_profile_get() == "keyboard" ? "keys." : "buttons.");
        case NovaPauseRow.StartOver: return "Begin again on floor 1 with the same hero, gear and challenges. This adventure ends.";
        case NovaPauseRow.QuitTitle: return NovaPause_WhatIsLost();
        case NovaPauseRow.QuitDesktop: return "Close the game. " + NovaPause_WhatIsLost();
    }
}

// A run stays saved from one Save Tent to the next. The first tent stands before floor 4
function NovaPause_IsSaved() { return is_struct(global.Users[global.UserIndex].SaveData); }

function NovaPause_WhatIsLost() {
    if (!NovaPause_IsSaved()) return "You have not reached a Save Tent yet, so this adventure is lost.";
    if (NovaSaved_IsOnlyHere(global.UserIndex)) return "Your last save could not be written. " + (Focus == NovaPauseRow.QuitDesktop ? "It is lost when you quit." : "You can continue from it until you close the game.");
    return "You can continue from your last Save Tent. What came after it is lost.";
}

function NovaPause_DrawQuestion() {
    if (Focus == NovaPauseRow.StartOver) NovaMenu_Dialog("Start over?", (NovaPause_IsSaved() ? "This adventure ends, together with its save." : "This adventure ends.") + " You begin again on floor 1.", DialogFocus, "Start over");
    else NovaMenu_Dialog(Focus == NovaPauseRow.QuitTitle ? "Quit to title?" : "Quit game?", NovaPause_WhatIsLost(), DialogFocus, "Quit");
}

// A bonus or challenge with its picture. Answers how high it is
function NovaPause_DrawBonus(bonus, px, py) {
    if (bonus == StartingGear.None) {
        NovaUI_Text(px, py, "No starting gear", 0.9, NovaQuiet);
        return;
    }
    NovaUI_Icon(global.GearSprites[bonus * 4], global.GearSprites[bonus * 4 + 1], px - 1, py - 1, 15);
    NovaUI_Text(px + 19, py, global.NovaBonuses[bonus].label, 0.9, NovaCream);
}

// The run that is being played
function NovaPause_DrawRun() {
    var layout = NovaPause_Layout();
    var menu = NovaMenu_Layout();
    var left = layout.run_x + 14;
    var right = layout.run_x + layout.run_w - 14;
    NovaUI_Panel(layout.run_x, menu.top, layout.run_w, menu.height);

    var name = global.Users[global.UserIndex].Name;
    NovaFigures_Dress(global.LinkCharacterIndex, max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0));
    NovaFigure_Ground(left + 16, 64, 29);
    NovaFigure_Draw(global.LinkCharacterIndex, NovaPose.Down, left + 16, 65, 1.9);
    NovaUI_Text(left + 41, 18, name == "" ? "Link" : name, 1.25, c_white);
    var floor_index = is_struct(global.Level) ? global.Level.Index : 0;
    NovaUI_Text(left + 41, 38, NovaFloor_Name(floor_index), 0.9, NovaGold);
    if (floor_index > 0) NovaUI_Text(left + 41, 52, "Floor " + string(floor_index), 0.85, NovaQuiet);
    NovaUI_Text(right, 52, NovaPlayTime(TimePlayed), 0.85, NovaQuiet, 1);
    var hearts = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var step = hearts > 10 ? 13.2 : 13.6;
    NovaUI_Hearts(left - 1, 73, LinkHealth, hearts, 12.5, step, 10);

    var py = hearts > 10 ? 102 : 91;
    var bosses = instance_exists(oHUD) ? oHUD.BossesDefeated : 0;
    NovaUI_Text(left, py, "Bosses", 0.9, NovaQuiet);
    for (var i = 0; i < 3; i++) NovaUI_Sprite(sHUD_DungeonIcons, 0, left + 46 + i * 15, py + 2, 1.25, i < bosses ? 1 : 0.3, i < bosses ? c_white : c_gray);
    py += 16;
    NovaPause_DrawBonus(global.StartingGear, left, py);
    py += 16;
    var values = NovaChallenges_Join(global.ChallengeOptions, global.Challenges);
    var level = NovaChallenges_Level(values);
    var preset = NovaChallenges_Preset(values);
    NovaUI_Text(left, py, preset < 0 ? "Custom challenges" : NovaChallenges_Label(preset), 0.9, NovaGold);
    if (level > 0) NovaUI_Text(right, py, "Level " + string(level), 0.9, NovaGold, 1);
    if (NovaPad_Lost() > 0) {
        NovaPause_DrawLost(left, right, layout.help_y);
        return;
    }
    if (global.Cursed) {
        // What the curse does and how to get rid of it, in the place of the help
        NovaUI_Line(left, layout.help_y - 6, right - left, 0.7, #E070D0);
        var below = layout.help_y + 1 + NovaUI_Paragraph(left, layout.help_y, NovaCurse_Effect(), right - left, 0.85, #F0A0E8, 0, 1, 14);
        NovaUI_Paragraph(left, below, NovaCurse_Task(), right - left, 0.8, NovaCream, 0, 1, 14);
        return;
    }
    NovaUI_Line(left, layout.help_y - 6, right - left, 0.55, NovaGold);
    NovaUI_Paragraph(left, layout.help_y, NovaPause_Help(), right - left, 0.85, NovaCream, 0, 1, 14);
}

// The controller that has gone, in the place of the help. NovaLost.gml has stopped the game for it
function NovaPause_DrawLost(left, right, y) {
    NovaUI_Line(left, y - 6, right - left, 0.55, NovaGold);
    NovaPad_DrawGamepad(left + 24, y + 22, 0.3);
    NovaUI_Text(left + 56, y + 14, "Controller lost", 1, NovaGold);
}

// The game begins a new line of these texts with a backslash
function NovaCurse_Effect() { return "Curse: " + string_replace_all(global.CurseEffectStr, "\\", " "); }

function NovaCurse_Task() {
    var task = string_replace_all(global.CurseTaskStr, "\\", " ");
    if (global.CurseTaskCount <= 0) return task;
    return string_replace(task, ".", "") + " (" + string(global.CurseTaskCount) + " left)";
}

function NovaPause_Draw() {
    var layout = NovaPause_Layout();
    var menu = NovaMenu_Layout();
    NovaMenu_Heading("Paused");
    NovaUI_Panel(menu.left, menu.top, 175, menu.height);
    for (var i = 0; i < array_length(global.NovaPauseRows); i++) {
        NovaUI_Row(layout.rows_x + 9, layout.rows_y[i], layout.rows_w, layout.row_h, global.NovaPauseRows[i], i == Focus);
        NovaTap_Row(i, layout.rows_x, layout.rows_y[i] - 2, layout.rows_w, layout.row_h + 4);
    }
    // What ends the run stands below a line, away from Resume
    NovaUI_Line(layout.rows_x + 6, layout.line_y, layout.rows_w - 12, 0.55, NovaGold);
    NovaMenu_Cursor(layout.rows_x, layout.rows_y[Focus], layout.rows_w, layout.row_h, Dialog ? 0.4 : 1);
    NovaPause_DrawRun();
    if (Dialog) NovaPause_DrawQuestion();
    NovaMenu_Hints([NovaHint_Select()], Dialog ? "Back" : "Resume");
}

// Draws the menu over the finished picture, in the pixels of the window
function NovaPause_DrawOver() {
    NovaMenu_Backdrop(oRender.NovaFrame, NovaUI_Ease(Alpha));
    NovaUI_BeginPage(0, 0, display_get_gui_width(), display_get_gui_height());
    NovaMenu_Fit();
    if (OptionsOpen) NovaOptions_Draw(Options, Alpha);
    else {
        NovaMenu_Appear("pause", Alpha);
        NovaPause_Draw();
    }
    NovaUI_End();
    if (Quitting) NovaMenu_DrawLeaving(1 - alarm[0] / QuitDelay);
}
