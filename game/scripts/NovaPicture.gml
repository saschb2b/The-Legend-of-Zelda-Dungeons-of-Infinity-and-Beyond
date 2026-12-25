// The finished picture at the size of the screen: the room in the middle, the side panels, the strip over it and the hints.
// The game draws the room and the panels into application_surface, 1600x900, with the room at (288, 0). These are oRender's functions.

function NovaPicture_Init() {
    NovaFrame = -1; // the room, 1024x896
    NovaShownWidth = 0; // so large it is shown, which the HD-2D view asks for
    NovaShownHeight = 0;
    NovaHUD = -1; // the strip
    NovaTransitionHUD = false;
    NovaContext = NovaContextMotion();
    NovaUI_Init();
    Message = NovaMessage_New();
    Status = NovaStatus_New();
    Known = NovaKnown_New();
    Sides = NovaSides_New();
    PlaceAbove = undefined;
    PlaceFloor = -1;
    Over = undefined;
    Prices = {motion: NovaUI_NewMotion(), time: current_time};
    Alerts = NovaAlert_New();
    Claw = {motion: NovaUI_NewMotion(), machine: noone};
    Tube = NovaUI_NewMotion();
    PromptPlace = undefined;
    PromptBelow = false;
    PromptBox = undefined;
    Passing = NovaPassing_New();
    PlaceMotion = NovaUI_NewMotion();
    NovaCRTSource = shader_get_uniform(shd_NovaCRT, "SourceSize");
    NovaCRTBeam = shader_get_uniform(shd_NovaCRT, "hardScan");
    surface_resize(application_surface, 1600, 900);
    display_set_gui_maximise();
}

function NovaPicture_Free() {
    if (surface_exists(NovaFrame)) surface_free(NovaFrame);
    if (surface_exists(NovaHUD)) surface_free(NovaHUD);
    NovaSides_Free();
    NovaStatus_Free();
    if (surface_exists(Message.light)) surface_free(Message.light);
    display_set_gui_maximise(-1, -1);
}

// Whether the room goes away: a circle closes around him, he goes down the stairs, or he dies. What is written beside things goes with them
function NovaPicture_RoomGoes() {
    return global.FadeOut || global.RoomFadeBlackOut || instance_exists(oLinkDeath) || (instance_exists(oLink) && oLink.DescendingPhase > 0);
}

function NovaPicture_Draw() {

    var screen_w = display_get_gui_width();
    var screen_h = display_get_gui_height();
    var layout = NovaHUDLayout(screen_w, screen_h);
    var status = global.Users[global.UserIndex].Prefs[Pref.HUD];

    // Going through a door, and doors that close behind Link, keep the game paused after the camera has stopped
    NovaTransitionHUD = instance_exists(oCamera) && (oCamera.RoomTransition != NONE || (NovaTransitionHUD && global.Paused));
    var travel = NovaTransitionHUD || (instance_exists(oLink) && oLink.StairsAutoMove);
    var menu = instance_exists(oInventory) || instance_exists(oMenu_Game) || instance_exists(oDialogueBox) || instance_exists(oMap) || (NovaHD_On() && instance_exists(oChessBoard));
    var modal = global.Paused || menu;

    // The room, with the panels over it where they don't fit beside it
    if (!surface_exists(NovaFrame)) {
        NovaFrame = surface_create(1024, 896);
        NovaHD_Fit(NovaFrame);
    }
    surface_set_target(NovaFrame);
    draw_clear_alpha(c_black, 1);
    draw_set_alpha(1);
    draw_set_color(c_white);
    draw_surface_part(application_surface, 288, 0, 1024, 896, 0, 0);
    if (status && !modal && !layout.docked && !NovaHD_On()) {
        draw_surface_part_ext(application_surface, 0, 304, 288, 592, 16, 436, 0.75, 0.75, c_white, 0.9);
        draw_surface_part_ext(application_surface, 1312, 0, 288, 896, 792, 208, 0.75, 0.75, c_white, 0.9);
    }
    NovaArcade_DrawScreen();
    surface_reset_target();

    var left = layout.world_left;
    var top = layout.world_top;
    var width = layout.world_width;
    var height = layout.world_height;
    NovaShownWidth = width;
    NovaShownHeight = height;
    if (width < screen_w || height < screen_h) {
        draw_set_color(c_black);
        draw_rectangle(0, 0, screen_w, top - 1, false);
        draw_rectangle(0, top + height, screen_w, screen_h, false);
        draw_rectangle(0, 0, left - 1, screen_h, false);
        draw_rectangle(left + width, 0, screen_w, screen_h, false);
        draw_set_color(c_white);
        if (NovaHD_On()) NovaSides_Light(layout);
    }
    // The CRT shader rebuilds the pixels of the game, which a tilted picture no longer has
    if (global.Users[global.UserIndex].Prefs[Pref.CRT] && !global.ArcadeVP_Show && !NovaHD_On()) NovaPicture_DrawCRT(NovaFrame, left, top, width, height);
    else draw_surface_stretched(NovaFrame, left, top, width, height);

    var filter = gpu_get_texfilter();
    gpu_set_texfilter(false);

    // Wide screens show the side panels beside the room, in whole pixels
    if (layout.docked && status && instance_exists(oHUD) && !modal && !global.ArcadeVP_Show && !NovaHD_On()) {
        var scale = layout.panel_scale;
        var panel_x = floor((left - 72 * scale) / 2);
        var panel_y = top + floor((height - 224 * scale) / 2);
        draw_surface_part_ext(application_surface, 0, 304, 288, 592, panel_x, panel_y + 76 * scale, scale / 4, scale / 4, c_white, 1);
        draw_surface_part_ext(application_surface, 1312, 0, 288, 896, screen_w - panel_x - 72 * scale, panel_y, scale / 4, scale / 4, c_white, 1);
    }

    // The strip comes after the CRT shader, in pixels of its own size
    // A journey through the game to see how fast it runs shows none of what is said about it
    var is_told = !NovaBench_Runs();
    var strip = instance_exists(oHUD) && is_told && ((!menu && (!global.Paused || travel)) || NovaInventory_ShowsHUD()) && !global.ArcadeVP_Show;
    if (strip && !NovaHD_On()) {
        if (surface_exists(NovaHUD) && surface_get_width(NovaHUD) != layout.width) surface_free(NovaHUD);
        if (!surface_exists(NovaHUD)) NovaHUD = surface_create(layout.width, 64);
        surface_set_target(NovaHUD);
        draw_clear_alpha(c_black, 0);
        NovaHUD_Draw(layout);
        surface_reset_target();
        NovaStatus_LookForNew(Status);
        draw_surface_ext(NovaHUD, layout.x, layout.y, layout.scale, layout.scale, 0, c_white, 1);
    }

    gpu_set_texfilter(filter);

    // Over the HD-2D picture everything is made of NovaUI's glass and letters
    var ends = NovaEnd_Comes();
    if (NovaHD_On()) {
        var things = !travel && !instance_exists(oInventory) && !instance_exists(oMenu_Game) && !instance_exists(oMap) && !NovaPicture_RoomGoes();
        NovaPrices_Draw(layout, !global.ArcadeVP_Show && things);
        NovaPassing_Draw(layout, strip && !ends && !travel && !modal && !NovaStatusCovers());
        NovaSides_Draw(layout, status && !ends, is_told && !modal && !global.ArcadeVP_Show);
        NovaStatus_Draw(layout, strip && !ends);
        if (is_told) NovaPlace_Draw(layout, menu);
        NovaAlert_Draw(layout, !menu && !global.ArcadeVP_Show && is_told);
        NovaOver_Draw(layout);
        NovaEnd_Draw(layout);
        NovaClaw_DrawWindow(layout);
        NovaArcade_DrawFrame(layout);
        with (oInventory) NovaItems_DrawOver();
        with (oChessBoard) NovaChess_DrawOver();
    }

    // Hints at the size of the screen, so that their letters stay readable
    if (instance_exists(oInventory) && !NovaHD_On() && (!instance_exists(oDialogueBox) || NovaInventory_Info())) with (oInventory) NovaInventory_Prompts(layout);
    with (oMap) if (HD) NovaMap_DrawOver();
    if (instance_exists(oMap) && !oMap.HD && !oMap.Close) {
        NovaPicture_DrawHint(NovaVerb_Back, "CLOSE", layout, oMap.Alpha);
        if (oMap.Alpha >= 1 && NovaTap_Take(0, 0, screen_w, screen_h) >= 0) NovaTap_Press(NovaVerb_Back); // anywhere, like NovaMap_DrawOver
    }
    var prompts = instance_exists(oHUD) && is_told && !modal && !global.ArcadeVP_Show && !NovaStatusCovers() && !ends;
    if (prompts && NovaHD_On()) NovaPrompt_Draw(layout);
    else if (prompts) {
        // A touch screen has a button with that word, and many handhelds have none for it
        var hint = !NovaTouch_There() && NovaHint_CanPress(NovaBinding("hud"));
        var status_left = hint ? NovaPicture_DrawHint("hud", "STATUS", layout, oHUD.MainAlpha, 2, NovaKnown_StatusIsPressed()) : layout.right;
        draw_set_font(global.Font_Small);
        draw_set_alpha(oHUD.MainAlpha);
        NovaContextDraw(layout, status_left);
        draw_set_alpha(1);
    }
    NovaArcade_Prompts(layout);
    NovaMessage_Draw(layout);

    // The options lie over the finished picture and show at once what they change behind them
    with (oMenu_Game) NovaPause_DrawOver();
    // The game is saved as soon as there is the page, but that waits for the night in the tent
    var night = NovaHD_Lingers() && instance_exists(oSave);
    with (oSave) NovaSaved_Look();
    if (NovaHD_On()) with (oSaveTent) if (alarm[0] > 0 || night) NovaSaved_DrawSaving(layout, max(alarm[0], 0));
    if (!night) with (oSave) NovaSaved_DrawOver();
    NovaMenu_DrawLast(0, 0, screen_w, screen_h);
    if (!instance_exists(oInventory) && !instance_exists(oMenu_Game) && !instance_exists(oMap)) NovaDevice_ShowPlace();

}

// One hint in the lower right corner. Answers where it begins.
function NovaPicture_DrawHint(verb, label, layout, alpha, gap = undefined, pressed = undefined) {
    var scale = layout.scale;
    var size = 12 * scale;
    var binding = NovaBinding(verb);
    draw_set_font(global.Font_Small);
    draw_set_alpha(alpha);
    var left = layout.right - NovaPromptWidth(binding, label, scale, size, gap);
    NovaPromptDraw(binding, label, left, layout.footer_y, scale, scale, size, gap, pressed);
    draw_set_alpha(1);
    return left;
}

function NovaPicture_DrawCRT(source, left, top, width, height) {
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(false);
    shader_set(shd_NovaCRT);
    // The room is already enlarged four times, the shader starts from the pixels of the game
    shader_set_uniform_f(NovaCRTSource, 256, 224);
    // Broader beams where a line of the game has less than three of the screen
    shader_set_uniform_f(NovaCRTBeam, -clamp(height / 224 * 2, 2, 6));
    draw_surface_stretched(source, left, top, width, height);
    shader_reset();
    gpu_set_texfilter(filter);
}
