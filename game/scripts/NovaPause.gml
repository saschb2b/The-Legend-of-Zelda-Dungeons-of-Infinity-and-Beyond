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
    PauseList = NovaList_New();
    TimePlayed = Time_PlayingTotal();
}

function NovaPause_Close() {
    Close = true;
    // A house that has the song of the street plays it at a quarter, and does so after the menu too
    var is_quiet = oLink.House_Inside && global.Level.Rooms[oLink.House_OldRoomIndex].RoomSongIndex == oMusic.SongPlaying_Index;
    Music_Fade(is_quiet ? 0.25 : 1, 6);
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
    // The window has no alpha, so this picture is opaque as well, or the next one would shine through its glass at once
    gpu_set_colorwriteenable(false, false, false, true);
    draw_clear_alpha(c_black, 1);
    gpu_set_colorwriteenable(true, true, true, true);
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
    NovaList_Return(PauseList);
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
            var keys = input_profile_get() == "keyboard";
            Options.focus = array_get_index(NovaOptions_Rows(Options), keys ? "keyboard" : "gamepad");
            NovaOptions_OpenDevice(Options, keys ? Input_Index.Keyboard : Input_Index.Gamepad);
            break;
        default:
            Dialog = true;
            DialogFocus = 0;
            break;
    }
}

// `apart` is what lies between the rows and those that end the run. On the glass of a phone each row is as high as a finger, and the panels as the page.
// `air` is what a high window gives to the things of the run, 0 to 1
function NovaPause_Layout() {
    var more = global.NovaUI.more, count = array_length(global.NovaPauseRows);
    var layout = {rows_x: 35, rows_w: 155, rows_y: 18, rows_h: 192 + more, step: 29, apart: 14, top: 12, height: 206 + more, run_x: 212, run_w: 163, run_y: 0, help_y: 168 + more, air: more / NovaMenuList};
    if (NovaMenu_Finger() > layout.step) {
        layout.top = 2;
        layout.height = NovaMenu_Bottom() - layout.top;
        layout.rows_y = 4.5;
        layout.rows_h = layout.height - 4;
        layout.step = NovaList_RowHeight(count, layout.rows_h);
        layout.apart = 0;
        layout.run_y = -5;
        layout.help_y += layout.run_y;
    } else layout.step += 6 * layout.air;
    if (more <= 0) return layout;
    // All of them stand together in the middle of what they have
    layout.apart = clamp((layout.rows_h - count * layout.step) / 2, 0, 22);
    layout.rows_y += max(0, (layout.rows_h - count * layout.step - layout.apart) / 2);
    layout.rows_h = min(layout.rows_h, count * layout.step + layout.apart);
    return layout;
}

function NovaPause_RowY(layout, row) { return row * layout.step + (row < NovaPauseRow.StartOver ? 0 : layout.apart); }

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
    if (NovaSaved_IsOnlyHere(global.UserIndex)) return "Your last save could not be written. It is lost when you " + (Focus == NovaPauseRow.QuitDesktop ? "quit." : "close the game.");
    return "Next time you continue from your last Save Tent. What came after it is lost.";
}

function NovaPause_DrawQuestion() {
    if (Focus == NovaPauseRow.StartOver) NovaMenu_Dialog("Start over?", (NovaPause_IsSaved() ? "This adventure ends, together with its save." : "This adventure ends.") + " You begin again on floor 1.", DialogFocus, "Start over");
    else NovaMenu_Dialog(Focus == NovaPauseRow.QuitTitle ? "Quit to title?" : "Quit game?", NovaPause_WhatIsLost(), DialogFocus, "Quit");
}

// A bonus with its picture
function NovaPause_DrawBonus(bonus, px, py) {
    NovaUI_Icon(global.GearSprites[bonus * 4], global.GearSprites[bonus * 4 + 1], px - 1, py - 1, 15);
    NovaUI_Text(px + 19, py, global.NovaBonuses[bonus].label, 0.9, NovaCream);
}

// The run that is being played. Gear and challenges are there when somebody has chosen some
function NovaPause_DrawRun() {
    var layout = NovaPause_Layout();
    var left = layout.run_x + 14, air = layout.air;
    var right = layout.run_x + layout.run_w - 14, down = layout.run_y + 4 * air, beside = left + 41 + 11 * air;
    NovaUI_Panel(layout.run_x, layout.top, layout.run_w, layout.height);

    var name = global.Users[global.UserIndex].Name;
    NovaFigures_Dress(global.LinkCharacterIndex, max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0));
    NovaFigure_Ground(left + 16 + 5 * air, down + 64 + 17 * air, 29 + 9 * air);
    NovaFigure_Draw(global.LinkCharacterIndex, NovaPose.Down, left + 16 + 5 * air, down + 65 + 17 * air, 1.9 + 0.6 * air);
    NovaUI_Text(beside, down + 18 + 4 * air, name == "" ? "Link" : name, 1.25, c_white);
    var floor_index = is_struct(global.Level) ? global.Level.Index : 0;
    NovaUI_Text(beside, down + 38 + 8 * air, NovaFloor_Name(floor_index), 0.9, NovaGold);
    if (floor_index > 0) NovaUI_Text(beside, down + 52 + 12 * air, "Floor " + string(floor_index), 0.85, NovaQuiet);
    NovaUI_Text(right, down + 52 + 12 * air, NovaPlayTime(TimePlayed), 0.85, NovaQuiet, 1);
    var hearts = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var step = hearts > 10 ? 13.2 : 13.6;
    NovaUI_Hearts(left - 1, down + 73 + 22 * air, LinkHealth, hearts, 12.5, step, 10);

    var values = NovaChallenges_Join(global.ChallengeOptions, global.Challenges);
    var level = NovaChallenges_Level(values);
    var geared = global.StartingGear != StartingGear.None;
    // One line or two stand in the middle of the room for three
    var line = 16 + 3 * air, py = down + (hearts > 10 ? 102 : 91) + 30 * air + (2 - geared - (level > 0)) * line / 2;
    var bosses = instance_exists(oHUD) ? oHUD.BossesDefeated : 0;
    NovaUI_Text(left, py, "Bosses", 0.9, NovaQuiet);
    for (var i = 0; i < 3; i++) NovaUI_Sprite(sHUD_DungeonIcons, 0, left + 46 + i * 15, py + 2, 1.25, i < bosses ? 1 : 0.3, i < bosses ? c_white : c_gray);
    if (geared) {
        py += line;
        NovaPause_DrawBonus(global.StartingGear, left, py);
    }
    if (level > 0) {
        var preset = NovaChallenges_Preset(values);
        py += line;
        NovaUI_Text(left, py, preset < 0 ? "Custom challenges" : NovaChallenges_Label(preset), 0.9, NovaGold);
        NovaUI_Text(right, py, "Level " + string(level), 0.9, NovaGold, 1);
    }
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
    NovaMenu_Heading("Paused");
    NovaUI_Panel(NovaMenu_Layout().left, layout.top, 175, layout.height);
    NovaPause_DrawRows(layout);
    NovaPause_DrawRun();
    if (Dialog) NovaPause_DrawQuestion();
    NovaMenu_Hints([NovaHint_Select()], Dialog ? "Back" : "Resume");
}

function NovaPause_DrawRows(layout) {
    var ui = global.NovaUI, before = ui.alpha, list = PauseList, step = layout.step, count = array_length(global.NovaPauseRows);
    NovaList_Move(list, layout.rows_x, layout.rows_y, layout.rows_w, layout.rows_h, NovaPause_RowY(layout, count), NovaPause_RowY(layout, Focus), step);
    for (var i = 0; i < count; i++) {
        var py = list.y + NovaPause_RowY(layout, i) - list.shown, seen = NovaList_Seen(list, py, step);
        if (seen <= 0) continue;
        ui.alpha = before * seen;
        NovaUI_Row(layout.rows_x + 9, py + 2, layout.rows_w, step - 4, global.NovaPauseRows[i], i == Focus);
        // What ends the run stands below a line, away from Resume
        if (i == NovaPauseRow.StartOver) NovaUI_Line(layout.rows_x + 6, py - layout.apart / 2, layout.rows_w - 12, 0.55, NovaGold);
        ui.alpha = before;
        if (list.hears) NovaTap_Row(i, layout.rows_x, py, layout.rows_w, step);
    }
    NovaList_DrawMore(list, layout.rows_x + layout.rows_w / 2, 1);
    NovaList_Cursor(list, layout.rows_x, NovaPause_RowY(layout, Focus) + 2, layout.rows_w, step - 4, Dialog ? 0.4 : 1);
}

// Draws the menu over the finished picture, in the pixels of the window
function NovaPause_DrawOver() {
    NovaMenu_Backdrop(oRender.NovaFrame, NovaUI_Ease(Alpha) * (OptionsOpen ? 1 - NovaOptions_Away() : 1));
    NovaUI_BeginOver();
    NovaMenu_Fit();
    if (OptionsOpen) NovaOptions_Draw(Options, Alpha);
    else {
        NovaMenu_Grow(NovaMenuList);
        NovaMenu_Appear("pause", Alpha);
        NovaPause_Draw();
    }
    NovaUI_End();
    if (Quitting) NovaMenu_DrawLeaving(1 - alarm[0] / QuitDelay);
}
