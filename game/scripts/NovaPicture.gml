// The finished picture at the size of the screen: the room in the middle, the side panels, the strip over it and the hints.
// The game draws the room and the panels into application_surface, 1600x900, with the room at (288, 0). These are oRender's functions.

function NovaPicture_Init() {
    NovaFrame = -1; // the room, 1024x896
    NovaHUD = -1; // the strip
    NovaTransitionHUD = false;
    NovaContext = NovaContextMotion();
    NovaCRTSource = shader_get_uniform(shd_NovaCRT, "SourceSize");
    NovaCRTBeam = shader_get_uniform(shd_NovaCRT, "hardScan");
    surface_resize(application_surface, 1600, 900);
    display_set_gui_maximise();
}

function NovaPicture_Free() {
    if (surface_exists(NovaFrame)) surface_free(NovaFrame);
    if (surface_exists(NovaHUD)) surface_free(NovaHUD);
    display_set_gui_maximise(-1, -1);
}

function NovaPicture_Draw() {

    var screen_w = display_get_gui_width();
    var screen_h = display_get_gui_height();
    var layout = NovaHUDLayout(screen_w, screen_h);
    var status = global.Users[global.UserIndex].Prefs[Pref.HUD];

    // Going through a door, and doors that close behind Link, keep the game paused after the camera has stopped
    NovaTransitionHUD = instance_exists(oCamera) && (oCamera.RoomTransition != NONE || (NovaTransitionHUD && global.Paused));
    var travel = NovaTransitionHUD || (instance_exists(oLink) && oLink.StairsAutoMove);
    var menu = instance_exists(oInventory) || instance_exists(oMenu_Game) || instance_exists(oDialogueBox) || instance_exists(oMap);
    var modal = global.Paused || menu;

    // The room, with the panels over it where they don't fit beside it
    if (!surface_exists(NovaFrame)) NovaFrame = surface_create(1024, 896);
    surface_set_target(NovaFrame);
    draw_clear_alpha(c_black, 1);
    draw_set_alpha(1);
    draw_set_color(c_white);
    draw_surface_part(application_surface, 288, 0, 1024, 896, 0, 0);
    if (status && !modal && !layout.docked) {
        draw_surface_part_ext(application_surface, 0, 304, 288, 592, 16, 436, 0.75, 0.75, c_white, 0.9);
        draw_surface_part_ext(application_surface, 1312, 0, 288, 896, 792, 208, 0.75, 0.75, c_white, 0.9);
    }
    if (global.ArcadeVP_Show) {
        draw_set_color(c_black);
        draw_set_alpha(0.5);
        draw_rectangle(0, 0, 1023, 895, false);
        draw_set_color(c_white);
        draw_set_alpha(1);
        CRT_Do_Stretch(global.ArcadeVP_Surface, global.ArcadeVP_RenderX - 288, global.ArcadeVP_RenderY, global.ArcadeVP_RenderW, global.ArcadeVP_RenderH, global.ArcadeVP_Sizes, true, 0.2, true, 0.025, 80, true, true, true, 0.04);
    }
    surface_reset_target();

    var left = layout.world_left;
    var top = layout.world_top;
    var width = layout.world_width;
    var height = layout.world_height;
    if (width < screen_w || height < screen_h) {
        draw_set_color(c_black);
        draw_rectangle(0, 0, screen_w, top - 1, false);
        draw_rectangle(0, top + height, screen_w, screen_h, false);
        draw_rectangle(0, 0, left - 1, screen_h, false);
        draw_rectangle(left + width, 0, screen_w, screen_h, false);
        draw_set_color(c_white);
    }
    // The CRT shader rebuilds the pixels of the game, which a tilted picture no longer has
    if (global.Users[global.UserIndex].Prefs[Pref.CRT] && !global.ArcadeVP_Show && !NovaHD_On()) NovaPicture_DrawCRT(NovaFrame, left, top, width, height);
    else draw_surface_stretched(NovaFrame, left, top, width, height);

    var filter = gpu_get_texfilter();
    gpu_set_texfilter(false);

    // Wide screens show the side panels beside the room, in whole pixels
    if (layout.docked && status && instance_exists(oHUD) && !modal && !global.ArcadeVP_Show) {
        var scale = layout.panel_scale;
        var panel_x = floor((left - 72 * scale) / 2);
        var panel_y = top + floor((height - 224 * scale) / 2);
        draw_surface_part_ext(application_surface, 0, 304, 288, 592, panel_x, panel_y + 76 * scale, scale / 4, scale / 4, c_white, 1);
        draw_surface_part_ext(application_surface, 1312, 0, 288, 896, screen_w - panel_x - 72 * scale, panel_y, scale / 4, scale / 4, c_white, 1);
    }

    // The strip comes after the CRT shader, in pixels of its own size
    if (instance_exists(oHUD) && ((!menu && (!global.Paused || travel)) || NovaInventoryHUD()) && !global.ArcadeVP_Show) {
        if (surface_exists(NovaHUD) && surface_get_width(NovaHUD) != layout.width) surface_free(NovaHUD);
        if (!surface_exists(NovaHUD)) NovaHUD = surface_create(layout.width, 64);
        surface_set_target(NovaHUD);
        draw_clear_alpha(c_black, 0);
        NovaHUD_Draw(layout);
        surface_reset_target();
        draw_surface_ext(NovaHUD, layout.x, layout.y, layout.scale, layout.scale, 0, c_white, 1);
    }

    gpu_set_texfilter(filter);

    // Hints at the size of the screen, so that their letters stay readable
    if (instance_exists(oInventory) && (!instance_exists(oDialogueBox) || NovaInventoryInfo())) NovaInventoryPrompts(oInventory, layout);
    if (instance_exists(oMap) && !oMap.Close) NovaPicture_DrawHint(NovaVerb_Back, "CLOSE", layout, oMap.Alpha);
    if (instance_exists(oHUD) && !modal && !global.ArcadeVP_Show && !NovaStatusCovers()) {
        var status_left = NovaPicture_DrawHint("hud", "STATUS", layout, oHUD.MainAlpha, 2);
        draw_set_alpha(oHUD.MainAlpha);
        NovaContextDraw(layout, status_left);
        draw_set_alpha(1);
    }
    NovaArcadePrompts(layout);

    // The options lie over the finished picture and show at once what they change behind them
    if (instance_exists(oMenu_Game)) NovaPauseOverlay(oMenu_Game, width, height, left, top);

}

// One hint in the lower right corner. Answers where it begins.
function NovaPicture_DrawHint(verb, label, layout, alpha, gap = undefined) {
    var scale = layout.scale;
    var size = 12 * scale;
    var binding = NovaBinding(verb);
    draw_set_font(global.Font_Small);
    draw_set_alpha(alpha);
    var left = layout.right - NovaPromptWidth(binding, label, scale, size, gap);
    NovaPromptDraw(binding, label, left, layout.footer_y, scale, scale, size, gap);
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
