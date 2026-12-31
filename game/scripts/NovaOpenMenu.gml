// Only on the internet choice page of the isolated trial. Invite and Join keep
// places 0 and 1 and still go through their own consent and four pictures.
function NovaOpen_Page() {
    return !Together.paused && beyond_net_internet() && beyond_open_info(NovaOpenField.Available)
        && (Together.page == "choose" || string_pos("open-", Together.page) == 1);
}

function NovaOpen_Go(page, focus = 0) {
    NovaTogether_Go(page);
    Focus = focus;
}

function NovaOpen_MenuStep(close) {
    var page = Together.page;
    if (page == "open-wait") {
        if (close) NovaOpen_Depart();
        var state = beyond_open_info(NovaOpenField.State);
        if (state < 0) {
            NovaOpen_Finish();
            NovaOpen_Go("open-failed");
        }
        if (state == 1) {
            NovaSetup_Open(0);
            NovaSetup_Begin();
        }
        return;
    }
    if (close || page == "open-failed") {
        if (!close && !NovaConfirmPressed()) return;
        if (page == "choose") NovaTogether_Back();
        else if (page == "open-host") NovaOpen_Go("open-team", Together.team ? 1 : 0);
        else if (page == "open-team") NovaOpen_Go("open-rows", Together.openRow);
        else NovaOpen_Go("choose", 2);
        return;
    }
    if (Together.delay > 0) {
        Together.delay--;
        return;
    }
    var way = NovaWay(), count = page == "choose" || page == "open-rows" ? 3 : 2;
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
            else NovaOpen_Go("open-rows");
            break;
        case "open-rows":
            Together.openRow = Focus;
            NovaOpen_Go("open-team");
            break;
        case "open-team":
            Together.team = Focus == 1;
            NovaOpen_Go("open-host");
            break;
        case "open-host":
            NovaOpen_Go(NovaOpen_Start(Together.openRow, Focus == 1, Together.team) ? "open-wait" : "open-failed");
            break;
    }
}

function NovaOpen_MenuDraw() {
    var page = Together.page;
    NovaMenu_Heading(page == "choose" ? Say("together.title") : Say("open.title"));
    if (page == "open-wait" || page == "open-failed") {
        NovaUI_Panel(30, 82, 340, 60);
        var note = NovaMenu_Block(page == "open-wait" ? Say("open.wait") : Say("open.failed"), 314, 46, 1);
        NovaMenu_DrawBlock(note, 200, 112 - note.height / 2, NovaCream, 0.5);
        NovaMenu_Hints([]);
        return;
    }
    var list = page == "choose" || page == "open-rows";
    var words = list ? (page == "choose" ? [Say("together.invite"), Say("together.join"), Say("open.title")] :
        [Say("open.rain"), Say("open.ember"), Say("open.frost")]) : [Say("menus.no"), Say("menus.yes")];
    var text = list ? Say("open.trial") : (page == "open-ask" ? Say("open.consent") :
        (page == "open-team" ? Say("open.team") : Say("open.host")));
    var step = list ? 44 : 33, first = list ? 35 : 138;
    NovaUI_Panel(29, 26, 342, 186);
    var note = NovaMenu_Block(text, 308, list ? 30 : 94, 1, 15);
    NovaMenu_DrawBlock(note, 200, (list ? 190 : 80) - note.height / 2, NovaCream, 0.5);
    NovaUI_Line(54, list ? 170 : 132, 292, 0.8, NovaGold);
    for (var i = 0; i < array_length(words); i++) {
        var py = first + i * step;
        NovaUI_Row(58, py + 2, 284, step - 4, words[i], Focus == i, "", NovaUI_Fitting(words[i], 270, 1.2));
        NovaTap_Row(i, 42, py, 316, step);
    }
    NovaMenu_Cursor(43, first + Focus * step + 2, 314, step - 4);
    NovaMenu_Hints([NovaHint_Select()]);
}
