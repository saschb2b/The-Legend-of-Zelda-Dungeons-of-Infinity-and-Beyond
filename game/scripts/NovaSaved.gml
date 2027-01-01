// "Game saved": the place where the run goes on, as a picture that was just taken, and what one can do now. Both views show it, over the
// finished picture. oSave saves, takes the picture and decides what happens. These are its functions.
// If a full memory card did not take it, the page says so (NovaSave_Trouble, library/files.cpp). The program still has the run then, also for the title
// and Continue, and brings it there with the next thing that the game saves, if there is room by then.

global.NovaTentRefused = noone; // the player whose last run only the program has, because the disk did not take it

// Whether that one is lost with the program
function NovaSaved_IsOnlyHere(player = global.NovaTentRefused) {
    if (player == noone || player != global.NovaTentRefused || NovaSave_Trouble() == "") return false;
    return is_struct(global.Users[player].SaveData);
}

// Before the players are written again: if nothing was missing until now, no run was
function NovaSaved_Note() {
    if (NovaSave_Trouble() == "") global.NovaTentRefused = noone;
}

function NovaSaved_Init() {
    Summary = NovaSave_Summary(global.UserIndex);
    Light = NovaUI_NewCursor();
    Taken = NovaUI_NewMotion();
    Trouble = "";
}

// Whether it was saved is known in the picture after that. If two play, each on a device of his own, only that of the first one saves
function NovaSaved_Look() {
    var trouble = beyond_party_only() > 0 ? "" : NovaSave_Trouble();
    if (trouble == Trouble) return;
    Trouble = trouble;
    global.NovaTentRefused = trouble == "" ? noone : global.UserIndex;
    if (!beyond_party_apart()) SelectorPos = 0;
    audio_stop_sound(Sound_Antidote);  // oSave plays it before it can know
    audio_play_sound(trouble == "" ? Sound_Antidote : Sound_Error, 1, false);
}

function NovaSaved_TryAgain() {
    User_Save();
    Trouble = "asked";
}

// Whether the first answer is "Try again". The friend's device knows nothing of a full disk here, and there the same answer has to do the same
function NovaSaved_OffersAgain() { return Trouble != "" && !beyond_party_apart(); }

// Whoever quits the game after it was not saved would lose what the program still has
function NovaSaved_Answers() {
    if (NovaSaved_OffersAgain()) return SayAll("menus.saved.again");
    return NovaPartyWire_CanQuit() ? SayAll("menus.saved.answers") : [Say("menus.saved.answers.1"), Say("menus.saved.answers.2")];
}

function NovaSaved_Free() {
    NovaUI_FreeBackdrop();
    NovaPostcard_Forget(global.UserIndex);
}

// The run goes on right away, just as if he had quit and continued: he stands where Continue puts him. The page still covers how he gets there
function NovaSaved_Leave() {
    NovaTell_Tent("on");
    Close = true;
    with (oLink) {
        x = 912;
        y = 830;
        HitBox.x = x;
        HitBox.y = y;
        layer = FloorLevel == UPPER ? global.LayerID_Objs_Upper : global.LayerID_Objs_Lower;
        Facing = DOWN;
        UpdateState(LinkState.Idle);
    }
    NovaPartyDoors_WakeUp(false);
    input_clear_momentary(true);
}

// The page is gone
function NovaSaved_GoOn() {
    with (oLink) UpdateState(LinkState.Standing);
    global.Paused = false;
    NovaPartyDoors_WakeUp(true);
    Time_PauseEnd();
    input_clear_momentary(true);
    instance_destroy();
}

function NovaSaved_Draw() {
    var player = global.UserIndex;
    NovaUI_Heading(200, -6, Trouble == "" ? Say("menus.saved") : Say("menus.saved.not"), 26, 0.5);
    NovaUI_Line(115, 30, 170, 0.9, NovaGold);

    var layout = NovaSaved_Layout(), card = layout.card, run = layout.run;
    NovaUI_Panel(layout.x, layout.y, layout.width, layout.height);
    NovaPostcard_Draw(player, Summary, card.x, card.y, 107, 80);
    // The flash of the picture that was taken
    var flash = 1 - NovaUI_Move(Taken, Alpha > 0.5, 22);
    if (flash > 0) {
        gpu_set_blendmode(bm_add);
        NovaUI_Fill(card.x, card.y, 107, 80, #FFE8B8, 0.5 * flash);
        gpu_set_blendmode(bm_normal);
    }
    if (Trouble == "") NovaSaved_DrawRun(run.x, run.y, run.x + 143);
    else NovaSaved_DrawTrouble(run.x, run.y, 143);

    // Above the buttons of a phone
    var step = layout.step, answers = NovaSaved_Answers();
    if (beyond_party_only() > 0) { // the device of the second one: it is the first one's adventure, so they answer
        var waits = Say("menus.saved.waits");
        NovaUI_Text(layout.answers_x + 75, layout.answers_y + array_length(answers) * step / 2 - 6, waits, NovaUI_Fitting(waits, 150, 1.05), NovaCream, 0.5);
        return;
    }
    for (var i = 0; i < array_length(answers); i++) {
        var press = NovaPress_On(NovaTap_Place(layout.answers_x, layout.answers_y + i * step, 150, step));
        SelectorPos = NovaPress_Chosen(i, SelectorPos, press);
        if (press == NovaPress.Up) NovaTap_Confirm();
        NovaUI_Button(layout.answers_x, layout.answers_y + 2 + i * step, 150, step - 4, answers[i], i == SelectorPos, 1.05, 1, press);
    }
    NovaUI_Cursor(Light, layout.answers_x, layout.answers_y + 2 + SelectorPos * step, 150, step - 4);
    NovaMenu_Hints([NovaHint_Select()], Say("menus.hint.resume"));
}

// What can be done now stands below the run. On the glass of a phone each answer is as high as a finger, so there they stand beside it, and more than ten
// hearts make the card longer
function NovaSaved_Layout() {
    var step = NovaMenu_Finger();
    if (step <= 24) return {x: 58, y: 34, width: 284, height: 98, card: {x: 67, y: 43}, run: {x: 187, y: 34}, answers_x: 125, answers_y: 135, step: 24};
    var height = 164 + 12 * ceil(Summary.hearts / 10);
    return {x: 36, y: 38, width: 164, height: height, card: {x: 64.5, y: 47}, run: {x: 47, y: 124}, answers_x: 212, answers_y: 38 + (height - array_length(NovaSaved_Answers()) * step) / 2, step: step};
}

function NovaSaved_DrawRun(left, top, right) {
    // A guest may have received this card from the host. Read the name as this device should show it.
    var name = global.NovaStreamPrivacy && beyond_party_apart() ? NovaPrivacy_Player(0) : NovaPrivacy_Profile(global.UserIndex);
    NovaUI_Text(left, top + 4, name == "" ? "Link" : name, 1.25, c_white);
    NovaUI_Text(left, top + 24, NovaFloor_Name(Summary.floor), 0.95, NovaGold);
    NovaUI_Text(left, top + 38, NovaPlayTime(Summary.time), 0.9, NovaCream);
    if (Summary.floor > 0) NovaUI_Text(right, top + 38, Say("menus.floor", {number: Summary.floor}), 0.9, NovaQuiet, 1);
    NovaUI_Hearts(left - 1, top + 54, Summary.health, Summary.hearts, 12.5, 13.6, 10);
    // A price is told before somebody pays it
    NovaUI_Text(left, top + 59 + 12 * ceil(Summary.hearts / 10), global.NovaExplorer ? Say("menus.explorer.retries") : Say("menus.saved.if_you_die"), 0.85, NovaCream);
}

function NovaSaved_DrawTrouble(left, top, width) {
    var why = Trouble == "full" ? Say("menus.saved.full") : Say("menus.saved.unwritten");
    var height = NovaUI_Paragraph(left, top + 8, why, width, 0.95, NovaGold);
    NovaUI_Paragraph(left, top + 14 + height, Say("menus.saved.lost"), width, 0.95);
}

function NovaSaved_DrawOver() {
    var part = NovaUI_Ease(Alpha);
    NovaMenu_Backdrop(oRender.NovaFrame, part);
    NovaUI_BeginOver();
    NovaMenu_Fit();
    global.NovaUI.alpha = part;
    NovaSaved_Draw();
    NovaUI_End();
    if (QuitTo > 0) NovaMenu_DrawLeaving(1 - alarm[0] / 15);
}

// While the hero goes into the tent, where hints stand otherwise, with three marks that light up one after the other. `left` is how
// many of the 25 steps are left. At 0 it is done. Functions of oSaveTent
function NovaSaved_DrawSaving(layout, left) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_BeginWorld(layout.stage_left, layout.stage_top, scale);
    var corner = NovaPrompt_Corner(layout, scale);
    NovaUI_BeginPixels(corner[0], corner[1], NovaHint_Pixels());
    var passed = 25 - left;
    global.NovaUI.alpha = NovaUI_Ease(passed / 6);
    var words = left > 0 ? Say("menus.saving") : (NovaSave_Trouble() == "" ? Say("menus.saving.done") : Say("menus.saving.not"));
    var room = max(NovaUI_TextWidth(Say("menus.saving")), NovaUI_TextWidth(words));
    var width = room + 38;
    NovaUI_Breath(NovaHintEdge - width, 0, width - NovaHintEdge - 4);
    NovaUI_Text(NovaHintEdge - width, -7.5, words);
    var x = NovaHintEdge - width + room + 5;
    for (var i = 0; i < 3; i++) {
        var lit = clamp((passed - 5 - i * 6) / 5, 0, 1);
        NovaUI_Fill(x + i * 7, -2, 4, 4, merge_color(#5A5264, NovaGold, lit), 0.6 + 0.4 * lit, 2);
    }
    NovaUI_End();
    NovaUI_End();
}
