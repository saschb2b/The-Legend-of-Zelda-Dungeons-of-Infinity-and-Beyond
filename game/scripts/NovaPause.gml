// The pause menu: safe choices first, a summary of the adventure, and what each way out costs. These are functions of oMenu_Game, which has:
//   Rows          which rows there are
//   Focus         the row, Dialog whether the question about it is open, DialogFocus the row of the question
//   OptionsOpen   whether the options lie over it, Options is their state

enum NovaPauseRow {
    Resume,
    Options,
    Controls,
    StartOver,
    QuitTitle,
    QuitDesktop,
    Part, // of two who play together
    Invite,
    Goodbye,
    Leave,
    Code,
    LetFirst, LetSecond, LetThird,
    PartFirst, PartSecond, PartThird,
    Explore, Save, SaveQuit, Suspend
}
global.NovaPauseRows = SayAll("menus.pause.rows");
if (beyond_can_quit()) array_push(global.NovaPauseRows, Say("menus.home.quit"));

function NovaPause_Init() {
    Together = NovaTogether_New(true);
    NovaTogether_Listen();
    Rows = NovaPause_RowsNow();
    Focus = NovaPauseRow.Resume;
    Dialog = false;
    DialogFocus = 0;
    Options = undefined;
    OptionsOpen = false;
    PauseList = NovaList_New();
    TimePlayed = Time_PlayingTotal();
}

// Only the first player can write the shared adventure. A one-life run can be
// put down once. Explorer keeps a room to retry as well as a place to return to.
function NovaPause_Saves(rows) {
    if (beyond_party_now() != 0 || NovaBench_Runs()) return;
    if (global.NovaExplorer) array_push(rows, NovaPauseRow.Save, NovaPauseRow.SaveQuit);
    else {
        if (NovaChallenges_Level(NovaChallenges_Join(global.ChallengeOptions, global.Challenges)) == 0) array_push(rows, NovaPauseRow.Explore);
        array_push(rows, NovaPauseRow.Suspend);
    }
}

// With several, what ends the run is the affair of the first one. The others can step back, and friends whom nobody plays can be sent home
function NovaPause_RowsNow() {
    if (global.NovaOpenGame != undefined) return [NovaPauseRow.Resume, NovaPauseRow.QuitTitle];
    var rows = [NovaPauseRow.Resume, NovaPauseRow.Options, NovaPauseRow.Controls], parts = beyond_party_now() > 0;
    Together.places = NovaTogether_Places();
    if (Together.places != 0) return NovaTogether_Rows(Together.places);
    if (NovaTogether_Paired()) {
        // Both machines run both pages. While they share one adventure neither can change the other's settings.
        var host = beyond_party_apart() ? beyond_party_now() == 0 : beyond_net_host(); // a test friend plays without a second seat
        rows = [NovaPauseRow.Resume];
        if (host) NovaPause_Saves(rows);
        array_push(rows, host ? NovaPauseRow.Goodbye : NovaPauseRow.Leave);
        return rows;
    }
    if (!NovaParty_IsOn() && NovaTogether_Available()) array_push(rows, NovaPauseRow.Invite);
    else if (!parts) parts = array_length(NovaParty_WhoIsAway()) > 0;
    if (parts) array_push(rows, NovaPauseRow.Part);
    NovaPause_Saves(rows);
    if (beyond_party_now() == 0) array_push(rows, NovaPauseRow.StartOver, NovaPauseRow.QuitTitle);
    if (beyond_party_now() == 0 && beyond_can_quit()) array_push(rows, NovaPauseRow.QuitDesktop);
    return rows;
}

function NovaPause_Name(row) {
    switch (row) {
        case NovaPauseRow.Explore: return Say("menus.presets.explorer");
        case NovaPauseRow.Save: return Say("menus.explorer.save");
        case NovaPauseRow.SaveQuit: return Say("menus.explorer.leave");
        case NovaPauseRow.Suspend: return Say("menus.explorer.suspend");
    }
    if (row >= NovaPauseRow.PartFirst) return NovaTogether_PlaceName(row - NovaPauseRow.PartFirst + 1);
    if (row >= NovaPauseRow.LetFirst) return Say("together.let_in", {name: NovaTogether_PlaceName(row - NovaPauseRow.LetFirst + 1)});
    switch (row) {
        case NovaPauseRow.Invite: return Say("together.invite");
        case NovaPauseRow.Code: return Say("together.invite");
        case NovaPauseRow.Leave: return Say("together.leave");
        case NovaPauseRow.Goodbye: return NovaTogether_Count(Together.places) > 2 ? Say("together.all") : Say("together.goodbye");
    }
    if (row != NovaPauseRow.Part) return global.NovaPauseRows[row];
    return beyond_party_now() == 0 ? Say("menus.pause.alone") : Say("menus.pause.part");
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
function NovaPause_Shown() { return OptionsOpen ? NovaOptions_Shown(Options) : "pause" + string(Dialog) + Together.page; }

function NovaPause_Step() {
    var close = NovaBackPressed();
    var turns = close || NovaConfirmPressed() || NovaPage_Pressed("nova_bag_next") || NovaPage_Pressed("nova_bag_previous") || NovaPage_Pressed("item");
    if (turns && !NovaParty_IsOn()) NovaPause_KeepPicture(); // each of two has half of the window, and only while it is drawn somebody knows how wide that is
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
    // The guest can disconnect before this device gets the last press on the guest's page.
    if (beyond_party_now() > 0 && oLink.NovaParts && array_get_index(Rows, NovaPauseRow.Leave) >= 0) {
        NovaPause_Close();
        return;
    }
    if (OptionsOpen) {
        // SELECT leaves the whole menu from the options as well, but not while somebody only tries it
        if (!close && !global.NovaRemapping && !NovaTouchPage_IsOpen() && input_check_pressed("menu_access")) {
            OptionsOpen = false;
            NovaHDR_Leave();
            User_Save();
            NovaPause_Close();
        } else if (NovaOptions_Step(Options, close) == "close") {
            OptionsOpen = false;
            User_Save();
        }
        return;
    }
    if (!Dialog) NovaTogether_Listen();
    var pair = array_get_index(Rows, NovaPauseRow.Goodbye) >= 0 || array_get_index(Rows, NovaPauseRow.Leave) >= 0;
    if (Together.places != NovaTogether_Places() || (beyond_party_most_apart() == 2 && pair != NovaTogether_Paired())) {
        // A new visit can have the same place and name. Discard the old question and the press meant for it.
        Rows = NovaPause_RowsNow();
        Focus = NovaPauseRow.Resume;
        if (Together.page == "code" && Together.places == 0) NovaTogether_Go("");
        if (Dialog) {
            Dialog = false;
            NovaTap_AnswerOr(0);
            input_clear_momentary(true);
            return;
        }
    }
    if (Together.page != "") {
        NovaTogether_Step(close);
        return;
    }
    if (Dialog) {
        var answer = NovaMenu_DialogStep(DialogFocus, close);
        DialogFocus = answer.focus;
        if (answer.result != "") Dialog = false;
        if (Focus >= NovaPauseRow.Explore) {
            if (answer.result == "confirm") NovaTrail_Write(Focus == NovaPauseRow.Explore ? "explore" : (Focus == NovaPauseRow.Suspend ? "suspend" : "leave"));
        } else if (Together.places != 0) {
            if (answer.result != "") NovaTogether_Reply(answer.result == "confirm", close);
        } else if (pair) {
            if (answer.result == "confirm") {
                if (!beyond_party_apart() || (beyond_net_host() == 1) == (beyond_party_now() == 0)) beyond_net_leave();
                NovaPause_Close();
            }
        } else if (answer.result == "confirm" && Focus == NovaPauseRow.Part) {
            NovaParty_Part(beyond_party_now());
            NovaPause_Close();
        } else if (answer.result == "confirm") {
            if (beyond_net_host()) beyond_net_leave();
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
        var count = array_length(Rows);
        Focus = Rows[(array_get_index(Rows, Focus) + way.y + count) mod count];
        audio_play_sound(Sound_Text, 1, false);
    }
    if (!NovaConfirmPressed()) return;
    NovaList_Return(PauseList);
    input_clear_momentary(true);
    audio_play_sound(Sound_TextDone, 1, false);
    switch (Focus) {
        case NovaPauseRow.Save: NovaTrail_Write("save"); break;
        case NovaPauseRow.Resume: NovaPause_Close(); break;
        case NovaPauseRow.Code: NovaTogether_Go("code"); break;
        case NovaPauseRow.Invite:
            if (beyond_net_host()) NovaTogether_Go("host");
            else NovaTogether_Request();
            break;
        case NovaPauseRow.Options: NovaPause_OpenOptions(); break;
        case NovaPauseRow.Controls:
            // Straight to the buttons of the device in use, and Back returns from there to this menu
            NovaPause_OpenOptions();
            Options.origin = "controls";
            Options.tab = array_get_index(Options.tabs, "controls");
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
    var more = global.NovaUI.more, count = array_length(Rows);
    var layout = {rows_x: 35, rows_w: 155, rows_y: 18, rows_h: 192 + more, step: count > 6 ? min(25, 178 / count) : 29, apart: 14, top: 12, height: 206 + more, run_x: 212, run_w: 163, run_y: 0, help_y: 168 + more, air: more / NovaMenuList};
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
    if (Together.places != 0) {
        // One heading over the names keeps the goodbyes together, away from Resume and Code.
        layout.apart = array_get_index(Rows, NovaPauseRow.Goodbye) >= 0 && NovaTogether_Count(Together.places) > 2 ? 24 : 0;
        layout.step = max(NovaMenu_Finger(), min(layout.step, (layout.rows_h - layout.apart) / count));
        layout.rows_h = min(layout.rows_h, layout.step * count + layout.apart);
        layout.rows_y = layout.top + (layout.height - layout.rows_h) / 2;
        return layout;
    }
    if (NovaTogether_Paired()) {
        layout.rows_y = layout.top + layout.height / 2 + 12 - layout.step * count / 2;
        layout.rows_h = layout.step * count;
        return layout;
    }
    if (more <= 0) return layout;
    // All of them stand together in the middle of what they have
    layout.apart = clamp((layout.rows_h - count * layout.step) / 2, 0, 22);
    layout.rows_y += max(0, (layout.rows_h - count * layout.step - layout.apart) / 2);
    layout.rows_h = min(layout.rows_h, count * layout.step + layout.apart);
    return layout;
}

// `place`: the how manyth of the rows
function NovaPause_FirstFriend() {
    for (var i = 1; i < array_length(Rows); i++) if (Rows[i] == NovaPauseRow.Goodbye || (Rows[i] >= NovaPauseRow.PartFirst && Rows[i] <= NovaPauseRow.PartThird)) return i;
    return array_length(Rows);
}

function NovaPause_RowY(layout, place) {
    var ends = Together.places != 0 ? NovaPause_FirstFriend() : array_get_index(Rows, NovaPauseRow.StartOver);
    return place * layout.step + (ends < 0 || place < ends ? 0 : layout.apart);
}

function NovaPause_Help() {
    switch (Focus) {
        case NovaPauseRow.Explore: return Say("menus.explorer.switch_help");
        case NovaPauseRow.Save: return Say("menus.explorer.save_help");
        case NovaPauseRow.SaveQuit: return Say("menus.explorer.leave_help");
        case NovaPauseRow.Suspend: return Say("menus.explorer.suspend_help");
    }
    if (Focus >= NovaPauseRow.PartFirst) return Say("together.others");
    if (Focus >= NovaPauseRow.LetFirst) return Say("together.knock", {name: NovaTogether_PlaceName(Focus - NovaPauseRow.LetFirst + 1)});
    switch (Focus) {
        case NovaPauseRow.Resume: return Say("menus.pause.help.resume");
        case NovaPauseRow.Options: return Say("menus.pause.help.options");
        case NovaPauseRow.Controls: return input_profile_get() == "keyboard" ? Say("menus.pause.help.keys") : Say("menus.pause.help.buttons");
        case NovaPauseRow.StartOver: return Say("menus.pause.help.start_over");
        case NovaPauseRow.QuitTitle: return NovaPause_WhatIsLost(false);
        case NovaPauseRow.QuitDesktop: return NovaWords_Then(Say("menus.pause.help.quit"), NovaPause_WhatIsLost(true));
        case NovaPauseRow.Code: return Say(global.NovaStreamPrivacy ? "together.code_hidden" : "together.code_detail");
        case NovaPauseRow.Invite:
            if (!beyond_net_host()) return Say("together.invite_detail");
            return Say(global.NovaStreamPrivacy ? "together.code_hidden" : "together.code_detail");
        case NovaPauseRow.Goodbye: return Say("together.goodbye_detail");
        case NovaPauseRow.Leave: return NovaTogether_Count(Together.places) > 2 ? Say("together.others") : Say("together.leave_detail");
        case NovaPauseRow.Part: return NovaPause_WhoParts();
    }
}

// A run stays saved from one Save Tent to the next. The first tent stands before floor 4
function NovaPause_IsSaved() { return is_struct(global.Users[global.UserIndex].SaveData); }

function NovaPause_WhoParts() {
    return beyond_party_now() == 0 ? Say("menus.pause.alone.detail") : Say("menus.pause.part.detail");
}

function NovaPause_WhatIsLost(quits) {
    if (global.NovaExplorer) return Say("menus.explorer.lost");
    if (!NovaPause_IsSaved()) return Say("menus.pause.no_tent");
    if (NovaSaved_IsOnlyHere(global.UserIndex)) return quits ? Say("menus.pause.unwritten.quit") : Say("menus.pause.unwritten.title");
    return Say("menus.pause.last_tent");
}

function NovaPause_DrawQuestion() {
    if (Focus >= NovaPauseRow.Explore) {
        var ask = Focus == NovaPauseRow.Explore ? Say("menus.explorer.switch") : (Focus == NovaPauseRow.Suspend ? Say("menus.explorer.suspend_ask") : Say("menus.explorer.leave_ask"));
        NovaMenu_Dialog(ask, NovaPause_Help(), DialogFocus, NovaPause_Name(Focus));
    } else if (Together.places != 0) {
        var question, detail = NovaPause_Help();
        if (Focus == NovaPauseRow.Leave) question = Say("together.leave_question");
        else if (Focus == NovaPauseRow.Goodbye && NovaTogether_Count(Together.places) > 2) question = Say("together.all_question");
        else if (Focus >= NovaPauseRow.LetFirst && Focus <= NovaPauseRow.LetThird) {
            question = Say("together.let_question", {name: NovaTogether_PlaceName(Focus - NovaPauseRow.LetFirst + 1)});
            detail = "";
        } else {
            var who = Focus == NovaPauseRow.Goodbye ? NovaTogether_First(Together.places, NovaTogetherPlace.Playing) : Focus - NovaPauseRow.PartFirst + 1;
            question = Say("together.goodbye_question", {name: NovaTogether_PlaceName(who)});
        }
        NovaMenu_Dialog(question, detail, DialogFocus, Say("menus.yes"), Say("menus.no"));
    } else if (Focus == NovaPauseRow.Goodbye || Focus == NovaPauseRow.Leave) {
        var pair_question = Focus == NovaPauseRow.Leave ? Say("together.leave_question") : Say("together.goodbye_question", {name: NovaPrivacy_Friend()});
        NovaMenu_Dialog(pair_question, NovaPause_Help(), DialogFocus, Say("menus.yes"), Say("menus.no"));
    } else if (Focus == NovaPauseRow.Part) NovaMenu_Dialog(beyond_party_now() == 0 ? Say("menus.pause.alone.ask") : Say("menus.pause.part.ask"), NovaPause_WhoParts(), DialogFocus, NovaPause_Name(Focus));
    else if (Focus == NovaPauseRow.StartOver) NovaMenu_Dialog(Say("menus.pause.start_over"), (global.NovaExplorer || NovaPause_IsSaved()) ? Say("menus.pause.start_over.saved") : Say("menus.pause.start_over.detail"), DialogFocus, Say("menus.pause.rows.4"));
    else NovaMenu_Dialog(Focus == NovaPauseRow.QuitTitle ? Say("menus.pause.to_title") : Say("menus.pause.quit"), NovaPause_WhatIsLost(Focus == NovaPauseRow.QuitDesktop), DialogFocus, Say("menus.pause.quit.yes"));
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

    var name = global.NovaStreamPrivacy && NovaTogether_Paired() ? NovaPrivacy_Player(beyond_net_place()) : NovaPrivacy_Profile(global.UserIndex);
    NovaFigures_Dress(NovaGuest_Character(), max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0));
    NovaFigure_Ground(left + 16 + 5 * air, down + 64 + 17 * air, 29 + 9 * air);
    NovaFigure_Draw(NovaGuest_Character(), NovaPose.Down, left + 16 + 5 * air, down + 65 + 17 * air, 1.9 + 0.6 * air);
    var width = right - beside;
    if (name == "") name = "Link";
    NovaUI_Text(beside, down + 18 + 4 * air, name, NovaUI_Fitting(name, width, 1.25), c_white);
    var floor_index = is_struct(global.Level) ? global.Level.Index : 0;
    var place = NovaFloor_Name(floor_index);
    NovaUI_Text(beside, down + 38 + 8 * air, place, NovaUI_Fitting(place, width, 0.9), NovaGold);
    var number = floor_index > 0 ? Say("menus.floor", {number: floor_index}) : "", time = NovaPlayTime(TimePlayed);
    var size = min(0.85, (width - 4) / max(1, NovaUI_TextWidth(number) + NovaUI_TextWidth(time)));
    NovaUI_Text(beside, down + 52 + 12 * air, number, size, NovaQuiet);
    NovaUI_Text(right, down + 52 + 12 * air, time, size, NovaQuiet, 1);
    var hearts = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var step = hearts > 10 ? 13.2 : 13.6;
    NovaUI_Hearts(left - 1, down + 73 + 22 * air, LinkHealth, hearts, 12.5, step, 10);

    var values = NovaChallenges_Join(global.ChallengeOptions, global.Challenges);
    var level = NovaChallenges_Level(values);
    var geared = global.StartingGear != StartingGear.None;
    var randomizer = NovaRandom_IsOn();
    var extra_lines = geared + (level > 0 || global.NovaExplorer) + randomizer;
    // One line or two stand in the middle of the room for three
    var line = 16 + 3 * air, top_y = down + (hearts > 10 ? 102 : 91) + 30 * air;
    if (extra_lines >= 3 && hearts > 10) {
        line = min(line, 13.5 + 3 * air);
        top_y -= 4;
    }
    var py = top_y + max(0, 2 - extra_lines) * line / 2;
    var bosses = instance_exists(oHUD) ? oHUD.BossesDefeated : 0;
    var first = max(left + 46, NovaUI_Text(left, py, Say("menus.pause.bosses"), 0.9, NovaQuiet) + 8);
    for (var i = 0; i < 3; i++) NovaUI_Sprite(sHUD_DungeonIcons, 0, first + i * 15, py + 2, 1.25, i < bosses ? 1 : 0.3, i < bosses ? c_white : c_gray);
    if (geared) {
        py += line;
        NovaPause_DrawBonus(global.StartingGear, left, py);
    }
    if (global.NovaExplorer) {
        py += line;
        var path = NovaChallenges_Label(NovaExplorerPreset);
        NovaUI_Text(left, py, path, NovaUI_Fitting(path, right - left, 0.9), NovaGold);
    } else if (level > 0) {
        var preset = NovaChallenges_Preset(values);
        py += line;
        var challenge = preset < 0 ? Say("menus.custom_challenges") : NovaChallenges_Label(preset), rank = Say("menus.level", {number: level});
        size = min(0.9, (right - left - 5) / max(1, NovaUI_TextWidth(challenge) + NovaUI_TextWidth(rank)));
        NovaUI_Text(left, py, challenge, size, NovaGold);
        NovaUI_Text(right, py, rank, size, NovaGold, 1);
    }
    if (randomizer) {
        py += line;
        var code = NovaRandom_SeedCode(global.NovaRandom.run_seed);
        NovaUI_Icon(sItem_Compass, 0, left, py + 1, 11);
        NovaUI_Text(left + 14, py, code, NovaUI_Fitting(code, right - left - 68, 0.85), NovaGold);
        var icons = NovaRandom_HashIcons(global.NovaRandom.run_seed, NovaRandom_Flags(global.NovaRandom));
        for (var i = 0; i < 4; i++) NovaTogether_Icon(icons[i], right - 6 - (3 - i) * 13, py + 6.5, 11);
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
    var help = NovaMenu_Block(global.NovaTrail.failed ? Say("menus.saved.unwritten") : NovaPause_Help(), right - left, layout.top + layout.height - layout.help_y - 4, 0.85);
    NovaMenu_DrawBlock(help, left, layout.help_y);
}

// The controller that has gone, in the place of the help. NovaLost.gml has stopped the game for it
function NovaPause_DrawLost(left, right, y) {
    NovaUI_Line(left, y - 6, right - left, 0.55, NovaGold);
    NovaPad_DrawGamepad(left + 24, y + 22, 0.3);
    var words = Say("menus.pause.controller_lost");
    NovaUI_Text(left + 56, y + 14, words, NovaUI_Fitting(words, right - left - 56), NovaGold);
}

// These texts have line ends for the box of the game
function NovaCurse_Effect() { return NovaWords_Plain(string_replace_all(Say("play.curse.short", {effect: global.CurseEffectStr}), "\n", " ")); }

function NovaCurse_Task() {
    var count = global.CurseTaskCount, task = global.CurseTaskStr;
    return NovaWords_Plain(string_replace_all(count <= 0 ? Say("play.curse.done.short", {task: task}) : Say("play.curse.left", {task: task, count: count}), "\n", " "));
}

function NovaPause_Draw() {
    var layout = NovaPause_Layout();
    NovaMenu_Heading(global.NovaOpenGame == undefined ? Say("menus.paused") :
        Say("open.players", {count: beyond_open_info(NovaOpenField.Members)}));
    NovaUI_Panel(NovaMenu_Layout().left, layout.top, 175, layout.height);
    if (Together.places == 0 && NovaTogether_Paired()) {
        var label = Say("together.friend", {name: NovaPrivacy_Friend()});
        NovaUI_Text(112.5, layout.rows_y - 34, label, NovaUI_Fitting(label, 150, 1.15), NovaGold, 0.5);
        NovaUI_Line(50, layout.rows_y - 9, 125, 0.55, NovaGold);
    } else if (!global.NovaStreamPrivacy && beyond_net_host() && (Together.places == 0 || (array_get_index(Rows, NovaPauseRow.Code) >= 0 && !NovaMenu_Layout().crowded))) {
        for (var i = 0; i < 4; i++) NovaTogether_Icon(beyond_net_code(i), 282 + i * 25, -13, 19);
    }
    NovaPause_DrawRows(layout);
    if (Together.places != 0) NovaTogether_DrawPlayers(layout);
    else NovaPause_DrawRun();
    if (Dialog) NovaPause_DrawQuestion();
    NovaMenu_Hints([NovaHint_Select()], Dialog ? Say("menus.hint.back") : Say("menus.hint.resume"));
}

function NovaPause_DrawRows(layout) {
    var ui = global.NovaUI, before = ui.alpha, list = PauseList, step = layout.step, count = array_length(Rows), chosen = NovaPause_RowY(layout, array_get_index(Rows, Focus));
    NovaList_Move(list, layout.rows_x, layout.rows_y, layout.rows_w, layout.rows_h, NovaPause_RowY(layout, count), chosen, step);
    if (Together.places != 0 && layout.apart > 0) {
        var top = list.y + (NovaPause_FirstFriend()) * step - list.shown;
        var title = Say("together.goodbye");
        NovaUI_Text(layout.rows_x + 9, top + 5, title, NovaUI_Fitting(title, layout.rows_w - 16), NovaGold, 0, NovaList_Seen(list, top, layout.apart));
    }
    for (var i = 0; i < count; i++) {
        var py = list.y + NovaPause_RowY(layout, i) - list.shown, seen = NovaList_Seen(list, py, step);
        if (seen <= 0) continue;
        ui.alpha = before * seen;
        var label = NovaPause_Name(Rows[i]);
        var person = Rows[i] >= NovaPauseRow.PartFirst && Rows[i] <= NovaPauseRow.PartThird;
        NovaUI_Row(layout.rows_x + 9, py + 2, layout.rows_w - (person ? 50 : 18), step - 4, label, Rows[i] == Focus, "", NovaUI_Fitting(label, layout.rows_w - (person ? 50 : 16), 1.25));
        if (person) {
            var who = Rows[i] - NovaPauseRow.PartFirst + 1;
            NovaPartyStatus_Stones(layout.rows_x + layout.rows_w - 23, py + step / 2 + (who >= 2 ? 3.75 : 0), who, 1);
        }
        // What ends the run stands below a line, away from Resume
        if (Rows[i] == NovaPauseRow.StartOver) NovaUI_Line(layout.rows_x + 6, py - layout.apart / 2, layout.rows_w - 12, 0.55, NovaGold);
        ui.alpha = before;
        if (list.hears) NovaTap_Row(Rows[i], layout.rows_x, py, layout.rows_w, step);
    }
    NovaList_DrawMore(list, layout.rows_x + layout.rows_w / 2, 1);
    NovaList_Cursor(list, layout.rows_x, chosen + 2, layout.rows_w, step - 4, Dialog ? 0.4 : 1);
}

// Draws the menu over the finished picture, in the pixels of the window
function NovaPause_DrawOver() {
    NovaMenu_Backdrop(oRender.NovaFrame, NovaUI_Ease(Alpha) * (OptionsOpen ? 1 - NovaOptions_Away() : 1));
    NovaUI_BeginOver();
    NovaMenu_Fit();
    global.NovaUI.lettering = global.NovaMenuText;
    if (OptionsOpen) NovaOptions_Draw(Options, Alpha);
    else if (Together.page != "") {
        NovaMenu_Appear("pause" + Together.page, Alpha);
        NovaTogether_Draw();
    }
    else {
        NovaMenu_Grow(NovaMenuList);
        NovaMenu_Appear("pause", Alpha);
        NovaPause_Draw();
    }
    NovaUI_End();
    if (Quitting) NovaMenu_DrawLeaving(1 - alarm[0] / QuitDelay);
}
