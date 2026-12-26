// "Game Over" over the HD-2D picture. The view takes the light from the room and leaves the last of it on the hero, who lies there
// (view/staging_states.cpp). Here come the words and what one can do now, above him and below him or on the side with more room.
// oLinkDeath decides when they come and which answer is chosen. The functions belong to oRender, which keeps `Over`.
// The answers stand one below the other. On the glass of a phone, where each of them is as high as a finger, they would hide the hero like that, so
// there they stand in a row.

function NovaOver_New() {
    var choices = ["Start over", "Quit to title"];
    if (beyond_can_quit()) array_push(choices, "Quit game");
    return {choices: choices, time: current_time, step: 0, words: 0, first: 0, screen: 0, finger: 0, in_row: false, wide: 116, high: 18, line: NovaUI_NewMotion(), answers: NovaUI_NewMotion(), cursor: NovaUI_NewCursor()};
}

// Left and right lead from one to the next there, too (oLinkDeath/Step_0)
function NovaOver_InRow() { return instance_exists(oRender) && is_struct(oRender.Over) && oRender.Over.in_row; }

function NovaOver_Draw(layout) {
    if (!instance_exists(oLinkDeath) || !(oLinkDeath.GameOver || oLinkDeath.ShowMenu)) {
        Over = undefined;
        return;
    }
    if (Over == undefined) Over = NovaOver_New();
    var over = Over;
    var scale = min(layout.world_height / 240, layout.world_width / 270), finger = NovaTouch_Finger() / scale;
    // The first time, when a phone is turned, and when somebody goes on with a controller
    if (over.screen != layout.screen_width || over.finger != finger) {
        over.screen = layout.screen_width;
        over.finger = finger;
        NovaOver_Place(over, layout, scale);
    }
    var passed = clamp((current_time - over.time) * 0.06, 0, 6);
    over.time = current_time;
    over.step += passed;
    var part = NovaUI_Move(over.answers, oLinkDeath.ShowMenu, 10);
    NovaTouch_Need(NovaMenu_Verbs());
    if (oLinkDeath.ShowMenu) NovaOver_DrawHint(layout, part);

    NovaUI_Begin(layout.world_left + layout.world_width / 2, layout.world_top, scale);
    var words = "Game Over";
    var size = 28;
    var width = NovaUI_HeadingWidth(words, size);
    NovaUI_Shade(-width / 2 + 14, over.words + 8, width - 28, 8, 60, 0.45 * NovaUI_Ease(over.step / 60));
    // They are written slowly, and the line shoots out of its diamond when the game lets us hear it
    global.NovaUI.written = over.step < 100 ? -width / 2 - 20 + (width + 80) * over.step / 90 : NovaWhole;
    NovaUI_Heading(0, over.words, words, size, 0.5);
    global.NovaUI.written = NovaWhole;
    var line = NovaUI_EaseOut(over.line.part);
    NovaUI_Move(over.line, oLinkDeath.ShowMenu || oLinkDeath.alarm[11] < 0, 14);
    if (line > 0) {
        NovaUI_Line(-width * 0.52 * line, over.words + 28, width * 1.04 * line);
        NovaUI_DrawLight(-width * 0.52 * line, over.words + 25, width * 1.04 * line, 6, 0, 0.6, c_white, NovaGold, 1.6, 1 - line);
    }

    if (part > 0) {
        var y = 4 * (1 - part), press = NovaPress.None;
        global.NovaUI.alpha = part;
        for (var i = 0; i < array_length(over.choices); i++) {
            var button = NovaOver_Button(over, i), reach = NovaOver_Reach(over, i);
            with (oLinkDeath) press = NovaTap_Fate(i, NovaTap_Place(reach[0], reach[1], reach[2], reach[3]));
            NovaUI_Button(button[0], button[1] + y, button[2], button[3], over.choices[i], i == oLinkDeath.Selector_Index, 1, 1, press);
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
        over.wide = min(74, NovaTouch_FreeWidth(layout.screen_width, layout.world_top + layout.world_height) / scale / array_length(over.choices) - 7);
        lowest = min(236 - over.high, 237 - NovaAnswer_Room(layout) / scale - (over.finger + over.high) / 2);
        beside = 8;
    }
    if (feet < 70) {
        over.words = feet + 26;
        over.first = min(feet + 68, lowest);
    } else if (feet <= lowest - beside) {
        over.words = max(12, feet - 66);
        over.first = min(feet + 22, lowest);
    } else {
        over.words = 14;
        over.first = 54;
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
    var hint = {binding: NovaConfirmBinding(), label: "Select"};
    if (!NovaTouch_There()) {
        NovaPrompt_DrawRow(layout, [hint], part);
        return;
    }
    NovaUI_BeginPage(0, 0, layout.screen_width, layout.screen_height);
    global.NovaUI.alpha = part;
    NovaMenu_Hints([hint], "");
    NovaUI_End();
}
