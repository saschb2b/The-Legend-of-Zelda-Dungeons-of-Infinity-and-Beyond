// "Game Over" over the HD-2D picture. The view takes the light from the room and leaves the last of it on the hero, who lies there
// (view/staging_states.cpp). Here come the words and what one can do now, above him and below him or on the side with more room.
// oLinkDeath decides when they come and which answer is chosen. The functions belong to oRender, which keeps `Over`.

function NovaOver_New() {
    return {time: current_time, step: 0, words: 0, screen: 0, line: NovaUI_NewMotion(), answers: NovaUI_NewMotion(), cursor: NovaUI_NewCursor()};
}

function NovaOver_Draw(layout) {
    if (!instance_exists(oLinkDeath) || !(oLinkDeath.GameOver || oLinkDeath.ShowMenu)) {
        Over = undefined;
        return;
    }
    if (Over == undefined) Over = NovaOver_New();
    var over = Over;
    if (over.screen != layout.screen_width) NovaOver_Place(over, layout); // the first time, and when a phone is turned
    var passed = clamp((current_time - over.time) * 0.06, 0, 6);
    over.time = current_time;
    over.step += passed;
    var part = NovaUI_Move(over.answers, oLinkDeath.ShowMenu, 10);
    NovaTouch_Need(NovaMenuVerbs);
    if (oLinkDeath.ShowMenu) NovaPrompt_DrawRow(layout, [{binding: NovaConfirmBinding(), label: "Select"}], part);

    var scale = min(layout.world_height / 240, layout.world_width / 270);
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
        var answers = ["Start over", "Quit to title", "Quit game"];
        var y = over.first + 4 * (1 - part);
        global.NovaUI.alpha = part;
        for (var i = 0; i < 3; i++) {
            NovaUI_Button(-58, y + i * 21, 116, 18, answers[i], i == oLinkDeath.Selector_Index, 1);
            with (oLinkDeath) NovaTap_Fate(i, NovaTap_At(-62, y + i * 21 - 1.5, 124, 21));
        }
        NovaUI_Cursor(over.cursor, -58, y + oLinkDeath.Selector_Index * 21, 116, 18);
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

// Where the words and the first answer begin, of 240 units, so that the hero stays free. On a phone buttons cover both edges
function NovaOver_Place(over, layout) {
    var feet = NovaHD_Point(oLink.x, oLink.y)[1] * 240 / 224;
    var phone = layout.covered_bottom > 0;
    var top = max(12, layout.covered_top * 240 / layout.world_height + 2);
    var lowest = min(172, 176 - layout.covered_bottom * 240 / layout.world_height);
    over.screen = layout.screen_width;
    if (feet < 70) {
        over.words = feet + 26;
        over.first = min(feet + 68, lowest);
    } else if (feet <= lowest - (phone ? 0 : 22)) {
        over.words = max(top, feet - 66);
        over.first = min(feet + 22, lowest);
    } else {
        over.words = top + (phone ? 0 : 2);
        over.first = top + (phone ? 36 : 42);
    }
}
