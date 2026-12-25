// "Game saved": the place where the run goes on, as a picture that was just taken, and what one can do now. Both views show it, over the
// finished picture. oSave saves, takes the picture and decides what happens. These are its functions.

function NovaSaved_Init() {
    Summary = NovaSave_Summary(global.UserIndex);
    Light = NovaUI_NewCursor();
    Taken = NovaUI_NewMotion();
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
    input_clear_momentary(true);
}

// The page is gone
function NovaSaved_GoOn() {
    with (oLink) UpdateState(LinkState.Standing);
    global.Paused = false;
    Time_PauseEnd();
    input_clear_momentary(true);
    instance_destroy();
}

function NovaSaved_Draw() {
    var player = global.UserIndex;
    NovaUI_Heading(200, -6, "Game saved", 26, 0.5);
    NovaUI_Line(115, 30, 170, 0.9, NovaGold);

    var top = 34;
    NovaUI_Panel(58, top, 284, 98);
    NovaPostcard_Draw(player, Summary, 67, top + 9, 107, 80);
    // The flash of the picture that was taken
    var flash = 1 - NovaUI_Move(Taken, Alpha > 0.5, 22);
    if (flash > 0) {
        gpu_set_blendmode(bm_add);
        NovaUI_Fill(67, top + 9, 107, 80, #FFE8B8, 0.5 * flash);
        gpu_set_blendmode(bm_normal);
    }
    var left = 187;
    var right = 330;
    NovaUI_Text(left, top + 6, Summary.name == "" ? "Link" : Summary.name, 1.25, c_white);
    NovaUI_Text(left, top + 27, NovaFloor_Name(Summary.floor), 0.95, NovaGold);
    NovaUI_Text(left, top + 43, NovaPlayTime(Summary.time), 0.9, NovaCream);
    if (Summary.floor > 0) NovaUI_Text(right, top + 43, "Floor " + string(Summary.floor), 0.9, NovaQuiet, 1);
    NovaUI_Hearts(left - 1, top + 64, Summary.health, Summary.hearts, 12.5, 13.6, 10);

    var answers = ["Keep playing", "Quit to title", "Quit game"];
    // Above the buttons of a phone
    for (var i = 0; i < 3; i++) {
        NovaUI_Button(125, 137 + i * 24, 150, 20, answers[i], i == SelectorPos, 1.05);
        if (!NovaTap_On(125, 135 + i * 24, 150, 24)) continue;
        SelectorPos = i;
        NovaTap_Confirm();
    }
    NovaUI_Cursor(Light, 125, 137 + SelectorPos * 24, 150, 20);
    NovaMenu_Hints([NovaHint_Select()], "Resume");
}

function NovaSaved_DrawOver() {
    var part = NovaUI_Ease(Alpha);
    NovaMenu_Backdrop(oRender.NovaFrame, part);
    NovaUI_BeginPage(0, 0, display_get_gui_width(), display_get_gui_height());
    NovaMenu_Fit();
    global.NovaUI.alpha = part;
    NovaSaved_Draw();
    NovaUI_End();
    if (QuitTo > 0) NovaMenu_DrawLeaving(1 - alarm[0] / 15);
}

// While the hero goes into the tent, on a strip where hints stand otherwise, with three marks that light up one after the other. `left` is how
// many of the 25 steps are left. At 0 it is done. Functions of oSaveTent
function NovaSaved_DrawSaving(layout, left) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var corner = NovaPrompt_Corner(layout, scale);
    NovaUI_BeginPixels(corner[0], corner[1], NovaHint_Pixels());
    var passed = 25 - left;
    global.NovaUI.alpha = NovaUI_Ease(passed / 6);
    var width = NovaUI_TextWidth("Saving") + 38;
    NovaUI_Glass(NovaGlass.Tag, -width, -NovaHintHeight / 2, width, NovaHintHeight);
    NovaUI_Text(NovaHintEdge - width, -7.5, left > 0 ? "Saving" : "Saved");
    var x = NovaHintEdge - width + NovaUI_TextWidth("Saving") + 5;
    for (var i = 0; i < 3; i++) {
        var lit = clamp((passed - 5 - i * 6) / 5, 0, 1);
        NovaUI_Fill(x + i * 7, -2, 4, 4, merge_color(#5A5264, NovaGold, lit), 0.6 + 0.4 * lit, 2);
    }
    NovaUI_End();
    NovaUI_End();
}
