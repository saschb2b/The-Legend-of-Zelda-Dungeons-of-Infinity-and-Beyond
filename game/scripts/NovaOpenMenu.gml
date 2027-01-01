// A separate invitation to play with strangers. Opening this page never starts a search.
// Keep processing a cancellation or failure even if the service has gone away.
function NovaOpen_Page() {
    if (Together.paused) return false;
    return string_pos("open-", Together.page) == 1 ||
        (Together.page == "choose" && beyond_net_internet() && beyond_open_info(NovaOpenField.Available));
}

function NovaOpen_Go(page, focus = 0) {
    NovaTogether_Go(page);
    if (page == "open-ask") Together.team = false;
    Focus = focus;
}

function NovaOpen_Search() {
    Together.why = "";
    // Play lets this device start a public game or take over for this visit.
    if (!NovaOpen_Start(0, true, Together.team)) {
        NovaOpen_Go("open-failed");
        return;
    }
    global.NovaOpenGame.matching = true;
    NovaOpen_Go("open-wait");
}

function NovaOpen_Wait(close) {
    var game = global.NovaOpenGame;
    if (close) NovaOpen_Depart();
    beyond_open_step(0, 0, 0, 0, 0);
    var state = beyond_open_info(NovaOpenField.State);
    if (state < 0) {
        Together.why = beyond_open_why();
        NovaOpen_Finish();
        if (game.leaving) NovaOpen_Go("choose", 2);
        else NovaOpen_Go("open-failed");
    } else if (state == 1 && !game.leaving) {
        game.matching = false;
        // Keep the selected player's preferences and restore that player on return.
        NovaSetup_Open();
        NovaSetup_Begin();
    }
}

function NovaOpen_MenuStep(close) {
    var page = Together.page;
    if (page == "open-wait") {
        NovaOpen_Wait(close);
        return;
    }
    if (page == "open-privacy") {
        // Keep both the focused row and the choice of companions. No input here can start a search.
        if (close || NovaPage_Pressed("item")) NovaTogether_Go("open-ask");
        return;
    }
    if (close || page == "open-failed" || page == "open-ended") {
        if (!close && (Together.delay > 0 || !NovaConfirmPressed())) {
            if (Together.delay > 0) Together.delay--;
            return;
        }
        if (page == "choose") NovaTogether_Back();
        else NovaOpen_Go("choose", 2);
        return;
    }
    if (Together.delay > 0) {
        Together.delay--;
        return;
    }
    if (page == "open-ask" && !beyond_open_info(NovaOpenField.Local) && NovaPage_Pressed("item")) {
        NovaTogether_Go("open-privacy");
        return;
    }
    var way = NovaWay(), count = page == "choose" ? 3 : 2;
    if (NovaTogether_Diagonal()) return;
    if (way.y != 0) {
        Focus = (Focus + count + way.y) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    if (page == "open-ask" && Focus == 1) {
        if (way.x != 0 || NovaConfirmPressed()) {
            Together.team = !Together.team;
            input_clear_momentary(true);
            audio_play_sound(Sound_Text, 1, false);
        }
        return;
    }
    if (!NovaConfirmPressed()) return;
    input_clear_momentary(true);
    audio_play_sound(Sound_TextDone, 1, false);
    if (page == "choose") {
        if (Focus == 2) NovaOpen_Go("open-ask");
        else { Together.choice = Focus; NovaTogether_Request(); }
    } else if (page == "open-ask") NovaOpen_Search();
}

function NovaOpen_DrawPrivacy() {
    NovaMenu_Heading(Say("open.details"));
    var service = NovaMenu_Block(Say("open.privacy"), 324, 32, 1, 15);
    var players = NovaMenu_Block(Say("open.peers"), 324, 38, 1, 15);
    var hosting = NovaMenu_Block(Say("open.handoff"), 324, 60, 1, 15);
    var terms = NovaMenu_Block(Say("together.terms"), 324, 27, 0.95, 15);
    var high = service.height + players.height + hosting.height + terms.height + 48, top = 113 - high / 2;
    NovaUI_Panel(23, top, 354, high);
    NovaMenu_DrawBlock(service, 38, top + 9);
    NovaMenu_DrawBlock(players, 38, top + 16 + service.height);
    NovaMenu_DrawBlock(hosting, 38, top + 23 + service.height + players.height);
    NovaUI_Line(50, top + high - terms.height - 16, 300, 0.8, NovaGold);
    NovaMenu_DrawBlock(terms, 200, top + high - terms.height - 10, NovaQuiet, 0.5);
    NovaMenu_Hints([]);
}

function NovaOpen_DrawPlay() {
    var trialOnly = beyond_open_info(NovaOpenField.Local);
    var step = clamp(NovaMenu_Finger(), 42, 48);
    var trial = trialOnly ? NovaMenu_Block(Say("open.consent"), 324, 54, 1, 15) : undefined;
    var high = 2 * step + 30 + (trialOnly ? trial.height + 9 : 0), top = 112 - high / 2;
    var first = top + high - 2 * step - 20;
    NovaUI_Panel(25, top, 350, high);
    if (trialOnly) NovaMenu_DrawBlock(trial, 200, top + 10, NovaCream, 0.5);

    var press = Together.delay > 0 ? NovaPress.None : NovaTap_Button(0, 87, first, 226, step);
    NovaUI_Button(87, first + 3, 226, step - 6, Say("open.play"), Focus == 0, 1.25, 1, press);
    NovaUI_Line(50, first + step + 5, 300, 0.8, NovaGold);

    var label = Say("open.bosses"), value = Together.team ? Say("open.team") : Say("open.solo");
    var second = first + step + 10, middle = second + step / 2, rtl = beyond_right_to_left(label);
    var centre = rtl ? 121 : 279;
    var size = min(NovaUI_Fitting(label, 140, 1.08), NovaUI_Fitting(value, 120, 1.08));
    NovaUI_Text(rtl ? 344 : 56, middle - 7.5 * size, label, size, Focus == 1 ? NovaWhite : NovaCream, rtl ? 1 : 0);
    NovaUI_Text(centre, middle - 7.5 * size, value, size, Focus == 1 ? NovaGold : NovaCream, 0.5);
    NovaMenu_Arrows(centre - 67, centre + 67, middle, Focus == 1 ? 1 : 0.65);
    if (Together.delay <= 0) NovaTap_Row(1, 42, second, 316, step);
    if (Focus == 0) NovaMenu_Cursor(87, first + 3, 226, step - 6);
    else NovaMenu_Cursor(42, second + 3, 316, step - 6);

    var prompts = trialOnly ? [] : [NovaHint_Item(Say("open.details"))];
    array_push(prompts, NovaHint_Select(Focus == 0 ? Say("together.hint.play") : Say("options.layout.change")));
    NovaMenu_Hints(prompts);
}

function NovaOpen_MenuDraw() {
    var page = Together.page;
    if (page == "choose") {
        NovaMenu_Heading(Say("together.title"));
        NovaTogether_DrawChoice(true);
        return;
    }
    if (page == "open-privacy") {
        NovaOpen_DrawPrivacy();
        return;
    }
    NovaMenu_Heading(Say("open.title"));
    if (page == "open-wait" || page == "open-failed" || page == "open-ended") {
        NovaUI_Panel(30, 78, 340, 68);
        var message = page == "open-wait" ? Say("open.wait") :
            (Together.why == "" ? Say("open.failed") : NovaTogether_Error(Together.why));
        if (page == "open-ended") message = Say("open.ended");
        var note = NovaMenu_Block(message, 310, 52, 1);
        NovaMenu_DrawBlock(note, 200, 112 - note.height / 2, NovaCream, 0.5);
        NovaMenu_Hints([]);
        return;
    }
    NovaOpen_DrawPlay();
}
