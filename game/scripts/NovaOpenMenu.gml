// A separate invitation to play with strangers. Opening this page never starts a search.
// Keep processing a cancellation or failure even if the service has gone away.
function NovaOpen_Page() {
    if (Together.paused) return false;
    return string_pos("open-", Together.page) == 1 ||
        (Together.page == "choose" && beyond_net_internet() && beyond_open_info(NovaOpenField.Available));
}

function NovaOpen_Go(page, focus = 0) {
    NovaTogether_Go(page);
    Focus = focus;
}

function NovaOpen_Search(willing) {
    Together.why = "";
    if (!NovaOpen_Start(0, willing, Together.team)) {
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
        else if (!game.willing && Together.why == "no_game") NovaOpen_Go("open-empty");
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
    if (close || page == "open-failed" || page == "open-ended") {
        if (!close && (Together.delay > 0 || !NovaConfirmPressed())) {
            if (Together.delay > 0) Together.delay--;
            return;
        }
        if (page == "choose") NovaTogether_Back();
        else if (page == "open-host") NovaOpen_Go("open-team", Together.team ? 1 : 0);
        else if (page == "open-team") NovaOpen_Go("open-ask");
        else NovaOpen_Go("choose", 2);
        return;
    }
    if (Together.delay > 0) {
        Together.delay--;
        return;
    }
    var way = NovaWay(), count = page == "choose" ? 3 : 2;
    if (NovaTogether_Diagonal()) return;
    if (way.y != 0) {
        Focus = (Focus + count + way.y) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    if (!NovaConfirmPressed()) return;
    input_clear_momentary(true);
    audio_play_sound(Sound_TextDone, 1, false);
    switch (page) {
        case "choose":
            if (Focus == 2) NovaOpen_Go("open-ask");
            else { Together.choice = Focus; NovaTogether_Request(); }
            break;
        case "open-ask":
            if (Focus == 0) NovaOpen_Go("choose", 2);
            else NovaOpen_Go("open-team");
            break;
        case "open-team":
            Together.team = Focus == 1;
            NovaOpen_Go("open-host");
            break;
        case "open-host":
            NovaOpen_Search(Focus == 1);
            break;
        case "open-empty":
            if (Focus == 0) NovaOpen_Go("choose", 2);
            else NovaOpen_Search(true);
            break;
    }
}

function NovaOpen_MenuDraw() {
    var page = Together.page;
    if (page == "choose") {
        NovaMenu_Heading(Say("together.title"));
        NovaTogether_DrawChoice(true);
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
    var network = page == "open-ask" && !beyond_open_info(NovaOpenField.Local);
    var words = [Say("menus.no"), Say("menus.yes")];
    var text = page == "open-ask" ? (network ? Say("open.public") : Say("open.consent")) :
        (page == "open-team" ? Say("open.team") : (page == "open-empty" ? Say("open.empty") : Say("open.host")));
    var step = clamp(NovaMenu_Finger(), 33, 40), first = 208 - 2 * step;
    NovaUI_Panel(29, 22, 342, 192);
    if (network) {
        text += "\n" + Say("together.privacy") + "\n" + Say("together.terms");
    }
    var note = NovaMenu_Block(text, 310, first - 42, 1, 15);
    NovaMenu_DrawBlock(note, 200, (first + 22 - note.height) / 2, NovaCream, 0.5);
    NovaUI_Line(54, first - 4, 292, 0.8, NovaGold);
    for (var i = 0; i < 2; i++) {
        var py = first + i * step;
        NovaUI_Row(58, py + 2, 284, step - 4, words[i], Focus == i, "", NovaUI_Fitting(words[i], 270, 1.2));
        NovaTap_Row(i, 42, py, 316, step);
    }
    NovaMenu_Cursor(43, first + Focus * step + 2, 314, step - 4);
    NovaMenu_Hints([NovaHint_Select()]);
}
