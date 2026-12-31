// "Game Over" over the HD-2D picture. The view takes the light from the room and leaves the last of it on the hero, who lies there
// (view/staging_states.cpp). Here come the words and what one can do now, above him and below him or on the side with more room.
// oLinkDeath decides when they come and which answer is chosen. The functions belong to oRender, which keeps `Over`, the first ones to oLinkDeath.
// The answers stand one below the other. On the glass of a phone, where each of them is as high as a finger, they would hide the hero like that, so
// there they stand in a row.

#macro NovaOver_Swift 8  // so many times as fast the words come when something has been pressed
#macro NovaOver_Rest 20  // and for so many steps after the ways have come nothing is one: whoever wants to go on presses twice

function NovaOver_Init() {
    Hurries = false;
    Rests = NovaOver_Rest;
    Told = NovaOver_Told();
}

// Nobody has to wait who has seen him fall. Whatever is pressed from then on, and a finger anywhere, leads on to the words and the ways at once: all of
// it goes on as it would, only faster. If a pendant brings him back, that begins as much earlier
function NovaOver_Step() {
    // Somebody may have come since the hero began to fall
    if (beyond_party_apart() && array_length(MenuText) > 2 && !Quit) {
        array_resize(MenuText, 2);
        if (Selector_Index >= 2) Selector_Index = 0;
    }
    if (ShowMenu) Rests = max(0, Rests - 1);
    if (!Hurries && (Falling || alarm[2] >= 0 || FadeToGameOver || GameOver)) Hurries = NovaAnything_Pressed() || NovaPartyPads_FriendPresses("action", "sword");
    if (!Hurries) return;
    if (alarm[2] > 1) alarm[2] = 1;
    if (!GameOver) return;
    layer_sequence_speedscale(GameOverSeq, NovaOver_Swift);
    if (alarm[11] > 98 / NovaOver_Swift) alarm[11] = ceil(alarm[11] / NovaOver_Swift);
}

// How far he came: "Castle Basement, 12 minutes". The flat view does not say it, its page is the author's
function NovaOver_Told() {
    var minutes = max(1, floor(Time_PlayingTotal() / 60000000)), hours = minutes div 60, time = Say("menus.over.minutes", {count: minutes mod 60});
    if (hours > 0) {
        var whole = Say("menus.over.hours", {count: hours});
        time = minutes mod 60 == 0 ? whole : Say("menus.over.time", {hours: whole, minutes: time});
    }
    return Say("menus.over.told", {place: NovaFloor_Name(global.Level.Index), time: time});
}

function NovaOver_New(answer_count) {
    var choices = SayAll("menus.over.answers");
    if (global.NovaExplorer) choices[0] = Say("menus.explorer.retry");
    if (answer_count > 2) array_push(choices, Say("menus.home.quit")); // as many as the arrows know, also when the friend has gone since then
    return {choices: choices, time: current_time, step: 0, words: 0, first: 0, screen: 0, finger: 0, in_row: false, wide: 116, high: 18, line: NovaUI_NewMotion(), answers: NovaUI_NewMotion(), cursor: NovaUI_NewCursor()};
}

// Left and right lead from one to the next there, too (oLinkDeath/Step_0). Of two who play apart one may have them in a row and the other below each other: then they always do
function NovaOver_InRow() { return beyond_party_apart() || (instance_exists(oRender) && is_struct(oRender.Over) && oRender.Over.in_row); }

function NovaOver_Draw(layout) {
    if (!instance_exists(oLinkDeath) || !(oLinkDeath.GameOver || oLinkDeath.ShowMenu)) {
        Over = undefined;
        return;
    }
    if (Over == undefined || array_length(Over.choices) != array_length(oLinkDeath.MenuText)) Over = NovaOver_New(array_length(oLinkDeath.MenuText));
    var over = Over;
    var scale = min(layout.stage_height / 240, layout.stage_width / 270), finger = NovaTouch_Finger() / scale;
    // The first time, when a phone is turned, and when somebody goes on with a controller
    if (over.screen != layout.screen_width || over.finger != finger) {
        over.screen = layout.screen_width;
        over.finger = finger;
        NovaOver_Place(over, layout, scale);
    }
    var passed = clamp((current_time - over.time) * 0.06, 0, 6);
    over.time = current_time;
    over.step += passed * (oLinkDeath.Hurries ? NovaOver_Swift : 1);
    var part = NovaUI_Move(over.answers, oLinkDeath.ShowMenu, 10);
    NovaTouch_Need(NovaMenu_Verbs());
    if (oLinkDeath.ShowMenu) NovaOver_DrawHint(layout, part);

    NovaUI_Begin(layout.stage_left + layout.stage_width / 2, layout.stage_top, scale);
    if (global.NovaExplorer) global.NovaUI.lettering = global.NovaMenuText;
    var words = global.NovaExplorer ? Say("menus.explorer.fallen") : Say("menus.over");
    var size = 28;
    var width = NovaUI_HeadingWidth(words, size);
    NovaUI_Shade(-width / 2 + 14, over.words + 8, width - 28, 18, 60, 0.45 * NovaUI_Ease(over.step / 60));
    // They are written slowly, and the line shoots out of its diamond when the game lets us hear it
    global.NovaUI.written = over.step < 100 ? -width / 2 - 20 + (width + 80) * over.step / 90 : NovaWhole;
    NovaUI_Heading(0, over.words, words, size, 0.5);
    global.NovaUI.written = NovaWhole;
    var line = NovaUI_EaseOut(over.line.part);
    NovaUI_Move(over.line, oLinkDeath.ShowMenu || oLinkDeath.alarm[11] < 0, 14);
    if (line > 0) {
        NovaUI_Line(-width * 0.52 * line, over.words + 28, width * 1.04 * line);
        NovaUI_DrawLight(-width * 0.52 * line, over.words + 25, width * 1.04 * line, 6, 0, 0.6, c_white, NovaGold, 1.6, 1 - line);
        NovaUI_Text(0, over.words + 32, oLinkDeath.Told, 0.95, NovaQuiet, 0.5, line);
    }

    if (part > 0) {
        var y = 4 * (1 - part), press = NovaPress.None;
        var letters = 1; // between large buttons on the glass there is less room
        for (var i = 0; i < array_length(over.choices); i++) letters = NovaUI_Fitting(over.choices[i], over.wide - 8, letters);
        global.NovaUI.alpha = part;
        for (var i = 0; i < array_length(over.choices); i++) {
            var button = NovaOver_Button(over, i), reach = NovaOver_Reach(over, i);
            with (oLinkDeath) press = NovaTap_Fate(i, NovaTap_Place(reach[0], reach[1], reach[2], reach[3]));
            NovaUI_Button(button[0], button[1] + y, button[2], button[3], over.choices[i], i == oLinkDeath.Selector_Index, letters, 1, press);
        }
        var chosen = NovaOver_Button(over, oLinkDeath.Selector_Index);
        NovaUI_Cursor(over.cursor, chosen[0], chosen[1] + y, chosen[2], chosen[3]);
        global.NovaUI.alpha = 1;
    }
    NovaUI_End();

    // The answer is taken: everything goes dark until the next room begins
    if (oLinkDeath.Quit) {
        draw_set_color(c_black);
        draw_set_alpha(NovaUI_Ease(1 - max(0, oLinkDeath.alarm[4]) / 40));
        draw_rectangle(0, 0, layout.screen_width, layout.screen_height, false);
        draw_set_alpha(1);
        draw_set_color(c_white);
    }
}

// Where the words and the first answer begin, of 240 units, so that the hero stays free. A row ends above the hint in the corner, and between the buttons
// of a phone that lie over the picture
function NovaOver_Place(over, layout, scale) {
    var feet = NovaHD_Point(oLink.x, oLink.y)[1] * 240 / 224, lowest = 172, beside = 22;
    over.in_row = over.finger > 21;
    over.wide = 116;
    over.high = 18;
    if (over.in_row) {
        over.high = clamp(over.finger - 5, 18, 30);
        over.wide = min(74, NovaTouch_FreeWidth(layout.screen_width, layout.stage_top + layout.stage_height) / scale / array_length(over.choices) - 7);
        lowest = min(236 - over.high, 237 - NovaAnswer_Room(layout) / scale - (over.finger + over.high) / 2);
        beside = 8;
    }
    if (feet < 74) {
        over.words = feet + 22;
        over.first = min(feet + 74, lowest);
    } else if (feet <= lowest - beside) {
        over.words = max(12, feet - 74);
        over.first = min(feet + 22, lowest);
    } else {
        over.words = 14;
        over.first = 66;
    }
}

// [x, y, width, height], and the same with what takes a finger around it
function NovaOver_Button(over, i) {
    var middle = (array_length(over.choices) - 1) / 2;
    return over.in_row ? [(i - middle) * (over.wide + 7) - over.wide / 2, over.first, over.wide, over.high] : [-58, over.first + i * 21, 116, 18];
}
function NovaOver_Reach(over, i) {
    var button = NovaOver_Button(over, i), high = max(21, over.finger), beside = over.in_row ? 3.5 : 4;
    return [button[0] - beside, button[1] + (button[3] - high) / 2, button[2] + 2 * beside, high];
}

// On the glass it lies where that of a question does, and takes a finger like that
function NovaOver_DrawHint(layout, part) {
    var hint = {binding: NovaConfirmBinding(), label: Say("menus.hint.select")};
    if (!NovaTouch_There()) {
        NovaPrompt_DrawRow(layout, [hint], part, false, true, global.NovaExplorer);
        return;
    }
    NovaUI_BeginOver();
    if (global.NovaExplorer) global.NovaUI.lettering = global.NovaMenuText;
    global.NovaUI.alpha = part;
    NovaMenu_Hints([hint], "");
    NovaUI_End();
}
