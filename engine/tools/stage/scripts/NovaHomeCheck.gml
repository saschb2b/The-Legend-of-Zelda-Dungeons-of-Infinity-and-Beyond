// "call NovaHome_Check": the rules that need no eyes for the main menu's first page in a window of this shape (NovaHome.gml). The name, the rows, the card, the hints
// and the hero lie on nothing else and on no button of the touch screen, all of them can be seen, and a row is high enough for a finger. Writes every mistake into
// the log, as NovaUI_Check does:
//   engine/tools/scene.py home --do "2 menu" "150 call NovaHome_Check" --shots 151 --size 1280x1440
// With `of_floor` it is the higher card: somebody with many hearts goes on from the beginning of a floor (NovaStairs.gml).

function NovaHome_Check(of_floor = false) {
    global.NovaChecks = {count: 0, wrong: 0};
    var items = [];
    items[ItemClass.Heart] = {Amount: 6};
    items[ItemClass.HeartPiece] = {Amount: 20};
    global.NovaStairs.runs[global.UserIndex] = !of_floor ? undefined : {save: {Level: DungeonLevel.Castle + 7, TimePlayed: 0, LinkCharacterIndex: 0, BossesDefeated: 2, BonusItem: 0,
        ChallengeOptions: StructCopy(global.ChallengeOptions), Challenges: StructCopy(global.Challenges), Inventory: {ItemData: items}, ItemData: []}};
    NovaUI_BeginMenu();
    var home = NovaHome_Layout(), fit = NovaMenu_FindFit(NovaHome_Boxes()), hints = [NovaHint_Item("Updates"), NovaHint_Select()], ui = global.NovaUI, scale = ui.pixels;
    NovaMenu_Fit(NovaHome_Boxes());
    NovaHome_MakeRoom();
    var count = array_length(NovaMenu_HomeRows()), rows = NovaHome_Rows(count, fit), strip = NovaHome_Strip(hints, fit), size = NovaHint_StripSize(hints), part = min(1, strip.width / size[0]);
    var width = window_get_width(), height = window_get_height();
    var things = [
        NovaHome_CheckBox("the name", home.name_x + 4, home.name_y, home.name_w - 8, home.name_end - home.name_y),
        NovaHome_CheckBox("the rows", home.rows_x, rows.top, home.rows_w, rows.high),
        NovaHome_CheckBox("the card", home.card_x, NovaHome_CardTop(fit), home.card_w, home.card_h),
        NovaHome_CheckBox("the hints", strip.right - size[0] * part, strip.y - size[1] * part / 2, size[0] * part, size[1] * part),
        // They stand there in every window
        {what: "the hero", box: [width / 2 + 78 * scale, height / 2 + (36 - home.up) * scale, 16 * scale, 19 * scale]},
        {what: "the light in the gate", box: [width / 2 + 23 * scale, height / 2 - (97 + home.up) * scale, 22 * scale, 18 * scale]},
    ];
    for (var i = 0; i < array_length(things); i++) {
        var what = things[i].what, box = things[i].box;
        NovaUI_CheckThat(what + " can be seen", box[0] >= -1 && box[1] >= -1 && box[0] + box[2] <= width + 1 && box[1] + box[3] <= height + 1 ? "all" : string(box), "all");
        for (var j = 0; j < i; j++) NovaHome_CheckFree(what + " and " + things[j].what, NovaUI_Apart(box, things[j].box));
        if (NovaTouch_There()) for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
            if (!NovaTouch_IsAway(button)) NovaHome_CheckFree(what + " and button " + string(button), NovaHome_CheckApart(box, button));
        }
    }
    NovaUI_CheckThat("a row is as high as a finger", rows.step >= 0.94 * NovaMenu_Finger(), true);
    NovaUI_CheckThat("the name can be read", home.name_w >= 120 && fit.scale > 0.75, true);
    var room = home.rows_w - 24 - NovaUI_TextWidth(NovaHome_RowName("player"), 0.8);
    var shown = NovaHome_PlayerName("WWWWWWWW", room);
    NovaUI_CheckThat("a wide name leaves room for Change player", NovaUI_TextWidth(shown, 0.95) <= room, true);
    NovaUI_CheckThat("a name that fits stays whole", NovaHome_PlayerName("Mira", NovaUI_TextWidth("Mira", 0.95)), "Mira");
    NovaUI_End();
    show_debug_message("[home] " + string(width) + "x" + string(height) + ": " + string(global.NovaChecks.count) + " rules, " + string(global.NovaChecks.wrong) + " wrong; the page " + string(fit.scale)
        + ", the name " + string(home.name_w) + ", a row " + string(rows.step) + (rows.step * count > rows.high + 0.1 ? ", to pull" : "") + ", the card " + string(home.card_h));
}

// In pixels of the window
function NovaHome_CheckBox(what, x, y, width, height) {
    var ui = global.NovaUI;
    return {what: what, box: [ui.x + x * ui.pixels, ui.y + y * ui.pixels, width * ui.pixels, height * ui.pixels]};
}

function NovaHome_CheckFree(what, apart) { NovaUI_CheckThat(what, apart >= -2 ? "free" : string(apart) + " pixels", "free"); }

// How far a button is from a box. A round one has nothing in its corners
function NovaHome_CheckApart(box, button) {
    var place = NovaTouch_Place(button);
    if (button > NovaTouch.Y && button != NovaTouch.Pad) return NovaUI_Apart(box, place);
    var x = place[0] + place[2] / 2, y = place[1] + place[3] / 2;
    return point_distance(x, y, clamp(x, box[0], box[0] + box[2]), clamp(y, box[1], box[1] + box[3])) - place[2] / 2;
}
