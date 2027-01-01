// The finished picture at the size of the screen: the room in the middle, the side panels, the strip over it and the hints.
// The game draws the room and the panels into application_surface, 1600x900, with the room at (288, 0). These are oRender's functions.

function NovaPicture_Init() {
    NovaFrame = -1; // the room, 1024x896
    NovaHUD = -1; // the strip
    NovaUI_Init();
    NovaPicture_InitEach();
    NovaCRTSource = shader_get_uniform(shd_NovaCRT, "SourceSize");
    NovaCRTBeam = shader_get_uniform(shd_NovaCRT, "hardScan");
    NovaPicture_Fit();
}

// The room begins at 288, 0 even when it came over the wire into a window of a different size.
function NovaPicture_Fit() {
    surface_resize(application_surface, 1600, 900);
    display_set_gui_maximise();
}

// What each of several heroes has for himself (NovaParty.gml)
function NovaPicture_InitEach() {
    NovaShownWidth = 0; // so large the room is shown, which the HD-2D view asks for
    NovaShownHeight = 0;
    NovaShownLeft = -1; // and there
    NovaShownTop = -1;
    NovaTransitionHUD = false;
    NovaContext = NovaContextMotion();
    Message = NovaMessage_New();
    Status = NovaStatus_New();
    Known = NovaKnown_New();
    Sides = NovaSides_New();
    PlaceAbove = undefined;
    PlaceFloor = -1;
    Over = undefined;
    Prices = {motion: NovaUI_NewMotion(), time: current_time, named: noone};
    Alerts = NovaAlert_New();
    Claw = {motion: NovaUI_NewMotion(), machine: noone};
    Tube = NovaUI_NewMotion();
    PromptBox = undefined;
    Passing = NovaPassing_New();
    PlaceMotion = NovaUI_NewMotion();
}

function NovaPicture_Free() {
    if (surface_exists(NovaFrame)) surface_free(NovaFrame);
    if (surface_exists(NovaHUD)) surface_free(NovaHUD);
    NovaPicture_FreeEach();
    display_set_gui_maximise(-1, -1);
}

function NovaPicture_FreeEach() {
    NovaSides_Free();
    NovaStatus_Free();
    if (surface_exists(Message.light)) surface_free(Message.light);
}

// Whether the room goes away: a circle closes around him, he goes down the stairs, or he dies. What is written beside things goes with them
function NovaPicture_RoomGoes() {
    return global.FadeOut || global.RoomFadeBlackOut || instance_exists(oLinkDeath) || (instance_exists(oLink) && oLink.DescendingPhase > 0);
}

// The room from above occupies the stage. Behind the player it fills the window.
function NovaPicture_PlaceView(layout) {
    var behind = NovaThird_On();
    NovaShownWidth = behind ? layout.world_width : layout.stage_width;
    NovaShownHeight = behind ? layout.world_height : layout.stage_height;
    NovaShownLeft = behind ? layout.world_left : layout.stage_left;
    NovaShownTop = behind ? layout.world_top : layout.stage_top;
}

function NovaPicture_Draw() {

    NovaTouch_SayUse();
    var screen_w = display_get_gui_width();
    var screen_h = display_get_gui_height();
    var layout = NovaHUDLayout(screen_w, screen_h);
    NovaPartySight_Place(layout);
    NovaSides_Follow(layout);
    var status = NovaSides_AreOpen(), own = NovaPartySight_Own(); // two heroes in one picture have their display around it (NovaPartySight_Over)
    var common = NovaPartySight_IsCommon() && beyond_party_only() < 0; // and all that stands in it there as well, unless it is only that of one of them

    // Going through a door, and doors that close behind Link, keep the game paused after the camera has stopped
    NovaTransitionHUD = instance_exists(oCamera) && (oCamera.RoomTransition != NONE || (NovaTransitionHUD && global.Paused));
    var travel = NovaTransitionHUD || (instance_exists(oLink) && oLink.StairsAutoMove);
    // Whoever moves the buttons of a touch screen sees all that lies over the picture, as if there was no pause
    var plays = NovaTouchPage_IsOpen();
    var menu = !plays && (instance_exists(oInventory) || instance_exists(oMenu_Game) || instance_exists(oDialogueBox) || instance_exists(oMap) || (NovaHD_On() && instance_exists(oChessBoard)));
    var modal = (global.Paused && !plays) || menu;

    // The room, with the panels over it where they don't fit beside it
    if (!surface_exists(NovaFrame)) {
        NovaFrame = surface_create(1024, 896);
        NovaHD_Fit(NovaFrame);
    }
    var pool = NovaPool_Paint();
    surface_set_target(NovaFrame);
    draw_clear_alpha(c_black, 1);
    draw_set_alpha(1);
    draw_set_color(c_white);
    // Whatever lies half transparent over all of the room, like the black before the first picture in the rain, has taken some of its alpha. The HD-2D view
    // goes on beside the room, and there it would be seen that the room is darker
    var whole = NovaHD_On();
    gpu_set_blendenable(!whole);
    gpu_set_colorwriteenable(true, true, true, !whole);
    // In hot rooms the air shimmers: every place is taken from a little further left. Where that would lie beside the room, in the dark, it stands still
    if (whole && HeatDo) {
        shader_set(shd_mosaic);
        shader_set_uniform_f(uMosaic_Size, HeatIndex);
        shader_set_uniform_f(uMosaic_First, 289 / 1600);
    }
    draw_surface_part(application_surface, 288, 0, 1024, 896, 0, 0);
    if (whole && HeatDo) shader_reset();
    gpu_set_colorwriteenable(true, true, true, true);
    gpu_set_blendenable(true);
    if (status && !modal && !layout.docked && !NovaHD_On() && own > 0) NovaPicture_DrawPanels(layout);
    NovaArcade_DrawScreen();
    NovaPool_DrawPicture(pool);
    surface_reset_target();

    var left = layout.world_left;
    var top = layout.world_top;
    var width = layout.world_width;
    var height = layout.world_height;
    NovaPicture_PlaceView(layout);
    var around = NovaHD_On() && NovaHD_DrawAround(0, 0, screen_w, screen_h);
    if (!around && (width < screen_w || height < screen_h)) {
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
    else {
        // NovaFrame already has its opaque black backing. Blending all 320 by 240 pixels again costs
        // the little software renderer about as much as lighting the whole room.
        if (global.NovaSmallHD) gpu_set_blendenable(false);
        draw_surface_stretched(NovaFrame, left, top, width, height);
        if (global.NovaSmallHD) gpu_set_blendenable(true);
    }

    var is_page = !plays && (instance_exists(oInventory) || instance_exists(oMenu_Game) || instance_exists(oMap));
    if (!is_page && !instance_exists(oChessBoard) && !global.ArcadeVP_Show) NovaTouch_LookBehind(layout);

    var filter = gpu_get_texfilter();
    gpu_set_texfilter(false);

    // Wide screens show the side panels beside the room, in whole pixels
    if (layout.docked && status && instance_exists(oHUD) && !modal && !global.ArcadeVP_Show && !NovaHD_On() && own > 0) {
        var scale = layout.panel_scale;
        var panel_x = floor((left - 72 * scale) / 2);
        var panel_y = layout.panel_y;
        draw_surface_part_ext(application_surface, 0, 304, 288, 592, panel_x, panel_y + 76 * scale, scale / 4, scale / 4, c_white, 1);
        draw_surface_part_ext(application_surface, 1312, 0, 288, 896, screen_w - panel_x - 72 * scale, panel_y, scale / 4, scale / 4, c_white, 1);
    }

    // The strip comes after the CRT shader, in pixels of its own size
    // A journey through the game to see how fast it runs shows none of what is said about it
    var is_told = !NovaBench_Runs();
    // The offers over the HD-2D picture say it themselves how many rupees he has (NovaMessage_DrawPurse)
    var sells = !NovaHD_On() && instance_exists(oDialogueBox) && oDialogueBox.NovaOffers;
    var strip = instance_exists(oHUD) && is_told && ((!menu && (!modal || travel)) || NovaInventory_ShowsHUD() || sells) && !global.ArcadeVP_Show;
    var ends = NovaEnd_Comes();
    if (strip && !ends && !NovaHD_On() && own > 0) {
        // A window may be one pixel wide for a moment, while somebody pulls it
        var strip_width = max(1, layout.width);
        if (surface_exists(NovaHUD) && surface_get_width(NovaHUD) != strip_width) surface_free(NovaHUD);
        if (!surface_exists(NovaHUD)) NovaHUD = surface_create(strip_width, 64);
        surface_set_target(NovaHUD);
        draw_clear_alpha(c_black, 0);
        NovaHUD_Draw(layout);
        surface_reset_target();
        NovaStatus_LookForNew(Status);
        draw_surface_ext(NovaHUD, layout.x, layout.y, layout.scale, layout.scale, 0, c_white, own);
        if (NovaTimer_Here() && !menu && !modal && !travel && !common) {
            var capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
            NovaUI_Begin(layout.x, layout.y, layout.scale);
            global.NovaUI.alpha = own * oHUD.MainAlpha;
            NovaTimer_Draw(layout.width - 95 + clamp(capacity, 5, 10) * 8, 26 + ceil(capacity / 10) * 8, NovaTimer_Elapsed(), layout);
            NovaUI_End();
        }
    }

    gpu_set_texfilter(filter);

    // Over the HD-2D picture everything is made of NovaUI's glass and letters
    if (NovaHD_On()) {
        var things = !travel && !is_page && !NovaPicture_RoomGoes();
        if (things) NovaThird_DrawMark(layout);
        NovaPrices_Draw(layout, !global.ArcadeVP_Show && things);
        NovaPassing_Draw(layout, strip && !ends && !travel && !modal && !NovaStatusCovers());
        NovaSides_Draw(layout, status && !ends, is_told && !modal && !global.ArcadeVP_Show && own > 0);
        if (!common) NovaStatus_Draw(layout, strip && !ends && own > 0, !menu && !modal && !travel);
        if (is_told) NovaPlace_Draw(layout, menu);
        NovaAlert_Draw(layout, !menu && !global.ArcadeVP_Show && is_told);
        NovaOver_Draw(layout);
        NovaEnd_Draw(layout);
        NovaClaw_DrawWindow(layout);
        NovaArcade_DrawFrame(layout);
        with (oInventory) NovaItems_DrawOver();
        with (oChessBoard) NovaChess_DrawOver();
    }

    // Hints at the size of the screen, so that their letters stay readable. The question of whoever closes the window has its own in their place
    var asks = NovaClose_Covers();
    if (instance_exists(oInventory) && !asks && !NovaHD_On() && (!instance_exists(oDialogueBox) || NovaInventory_Info())) with (oInventory) NovaInventory_Prompts(layout);
    with (oMap) if (HD) NovaMap_DrawOver();
    if (instance_exists(oMap) && !asks && !oMap.HD && !oMap.Close) {
        NovaPicture_DrawHint(NovaVerb_Back, beyond_capitals(Say("menus.hint.close")), layout, oMap.Alpha);
        if (oMap.Alpha >= 1 && NovaTap_Take(0, 0, screen_w, screen_h) >= 0) NovaTap_Press(NovaVerb_Back); // anywhere, like NovaMap_DrawOver
    }
    var prompts = instance_exists(oHUD) && is_told && !modal && !global.ArcadeVP_Show && !NovaStatusCovers() && !ends && !asks;
    if (common) prompts = false;
    if (prompts && NovaHD_On()) NovaPrompt_Draw(layout);
    else if (prompts) {
        // A touch screen has a button with that word, and many handhelds have none for it
        var hint = !NovaTouch_There() && own > 0 && NovaHint_CanPress(NovaBinding("hud"));
        var status_left = hint ? NovaPicture_DrawStatus(layout) : NovaHint_FlatRight(layout);
        draw_set_font(global.Font_Small);
        draw_set_alpha(oHUD.MainAlpha);
        NovaContextDraw(layout, status_left);
        draw_set_alpha(1);
    }
    if (prompts) NovaPartyLight_Invite(layout);
    NovaArcade_Prompts(layout);
    if (!common) {
        if (NovaParty_IsOn() && !modal) {
            // In a small room both halves may show the same fight. Mark the hero of each view as they join.
            if (global.NovaAlwaysSplit && !beyond_party_apart() && own == 1 && global.NovaSight != undefined) NovaPartySight_DrawSign(layout, global.NovaSight, beyond_party_now());
            NovaPartyCrystal_DrawHere(layout);
        }
        NovaPartySight_DrawWords(layout);
    }

    // The options lie over the finished picture and show at once what they change behind them
    with (oMenu_Game) NovaPause_DrawOver();
    // The game is saved as soon as there is the page, but that waits for the night in the tent
    var night = NovaHD_Lingers() && instance_exists(oSave);
    with (oSave) NovaSaved_Look();
    if (NovaHD_On()) with (oSaveTent) if (alarm[0] > 0 || night) NovaSaved_DrawSaving(layout, max(alarm[0], 0));
    if (!night) with (oSave) NovaSaved_DrawOver();
    NovaMenu_DrawLast(0, 0, screen_w, screen_h);
    if (!is_page && !plays) NovaDevice_ShowPlace();

    if (!asks && !is_page && !modal && !ends && beyond_net_host() && beyond_party_most_apart() > 2) NovaTogether_DrawKnock();

    // The guest already sees the room, but may have to wait for the host to leave a doorway.
    if (!asks && beyond_party_apart() && !beyond_net_host() && !NovaParty_Has(beyond_net_place())) {
        NovaUI_BeginOver();
        var joining = Say("together.joining"), wide = clamp(NovaUI_TextWidth(joining, 1.1) + 24, 132, 334);
        NovaUI_Panel(200 - wide / 2, 165, wide, 51);
        NovaTogether_DrawWait(joining, 175);
        NovaUI_End();
    }

}

// One hint in the lower right corner
function NovaPicture_DrawHint(verb, label, layout, alpha) {
    var scale = layout.scale;
    var size = 12 * scale;
    var binding = NovaBinding(verb);
    draw_set_font(global.Font_Small);
    draw_set_alpha(alpha);
    NovaPromptDraw(binding, label, layout.right - NovaPromptWidth(binding, label, scale, size), layout.footer_y, scale, scale, size);
    draw_set_alpha(1);
}

// "STATUS" there, unless it makes way for a door. Answers where it begins in that corner: the word for what Link can do always stands before that
function NovaPicture_DrawStatus(layout) {
    var scale = layout.scale;
    var size = 12 * scale;
    var binding = NovaBinding("hud");
    var label = beyond_capitals(Say("play.do.status"));
    draw_set_font(global.Font_Small);
    var width = NovaPromptWidth(binding, label, scale, size, 2);
    var lefts = [layout.right - width, layout.footer_left];
    var top = layout.footer_y - size / 2 - layout.world_top;
    var there = NovaPrompt_FindSide([[lefts[0] - layout.world_left, top, width, size], [lefts[1] - layout.world_left, top, width, size]], layout.world_x, layout.world_y);
    draw_set_alpha(oHUD.MainAlpha * there);
    if (there > 0) NovaPromptDraw(binding, label, lefts[Known.side], layout.footer_y, scale, scale, size, 2, NovaKnown_StatusIsPressed());
    draw_set_alpha(1);
    return lefts[0];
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

// The panels over the room, in its 1024x896 pixels. On a phone between its buttons and above those with a word
function NovaPicture_DrawPanels(layout) {
    var aside = 16;
    var bottom = 880;
    if (NovaTouch_There()) {
        var covered = (layout.screen_width - NovaTouch_FreeWidth(layout.screen_width, layout.world_top + layout.world_height)) / 2 - layout.world_left;
        aside = max(aside, covered * 1024 / layout.world_width + 8);
        bottom = min(bottom, (NovaTouch_Free([NovaTouch.Select, NovaTouch.Start], layout.screen_height)[1] - layout.world_top) * 896 / layout.world_height - 8);
    }
    var size = min(0.75, (bottom - 208) / 896);
    draw_surface_part_ext(application_surface, 0, 304, 288, 592, aside, bottom - 592 * size, size, size, c_white, 0.9);
    draw_surface_part_ext(application_surface, 1312, 0, 288, 896, 1024 - aside - 288 * size, bottom - 896 * size, size, size, c_white, 0.9);
}
