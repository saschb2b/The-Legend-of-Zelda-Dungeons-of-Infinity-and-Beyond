// The hint that says what the action button would do right now.

// Status panels cover the hint row only when they open over the playfield.
function NovaStatusCovers() {
    return global.Users[global.UserIndex].Prefs[Pref.HUD] && !NovaHUDLayout(display_get_gui_width(), display_get_gui_height()).docked;
}

function NovaContextBlocked() {
    return !instance_exists(oLink) || !instance_exists(oCamera) || global.Paused || global.AltTab || global.ArcadeVP_Show
        || instance_exists(oInventory) || instance_exists(oMap) || instance_exists(oMenu_Game) || instance_exists(oDialogueBox)
        || oCamera.RoomTransition != NONE || oLink.StairsAutoMove || oLink.BounceBack;
}

function NovaContextAction() {
    if (NovaContextBlocked() || (oLink.State != LinkState.Standing && oLink.State != LinkState.Walking && oLink.State != LinkState.Pushing)) return "";
    with (oLink) return Interact(true) ?? "";
    return "";
}

function NovaContextHint(layout, status_left, label = undefined) {
    if (label == undefined) label = NovaContextAction();
    var scale = layout.scale;
    var prompt = {binding: NovaBinding("action"), label: label, visible: label != ""};
    var hints = NovaHintRow([prompt], status_left - 8 * scale, layout.footer_y, scale, scale, 12 * scale, 0, layout.footer_width);
    return hints[0];
}

function NovaContextMotion() {
    return {visibility: 0, alpha: 0, label: "", shown_label: "", text_visibility: 1, text_alpha: 1};
}

function NovaContextAdvance(motion, label, seconds) {
    seconds = max(0, seconds);
    if (label != "") {
        if (motion.visibility == 0) {
            motion.shown_label = label;
            motion.text_visibility = 1;
        }
        motion.label = label;
    }
    // Fade through keeps pixel lettering legible without overlapping two words.
    var remaining = seconds;
    if (motion.shown_label != motion.label) {
        var fade_out = min(remaining, motion.text_visibility * 0.04);
        motion.text_visibility = max(0, motion.text_visibility - fade_out / 0.04);
        remaining -= fade_out;
        if (motion.text_visibility <= 0) {
            motion.text_visibility = 0;
            motion.shown_label = motion.label;
        }
    }
    if (motion.shown_label == motion.label) motion.text_visibility = min(1, motion.text_visibility + remaining / 0.08);
    motion.text_alpha = motion.text_visibility * motion.text_visibility * (3 - 2 * motion.text_visibility);
    motion.visibility = clamp(motion.visibility + seconds * (label == "" ? -1 / 0.10 : 1 / 0.12), 0, 1);
    motion.alpha = motion.visibility * motion.visibility * (3 - 2 * motion.visibility);
    if (motion.visibility == 0) {
        motion.label = "";
        motion.shown_label = "";
        motion.text_visibility = 1;
        motion.text_alpha = 1;
    }
}

function NovaContextUpdate(seconds) {
    if (NovaContextBlocked() || !instance_exists(oHUD) || NovaStatusCovers()) {
        oRender.NovaContext = NovaContextMotion();
        return;
    }
    var motion = oRender.NovaContext;
    var label = NovaContextAction();
    // Link finishes lifting before the button can throw.
    if (label == "" && oLink.State == LinkState.PickUp && instance_exists(oLink.ItemHolding) && motion.label == "LIFT") label = "LIFT";
    // Over the HD-2D picture the thing in a shop has its name and its price
    if (label == "INSPECT" && NovaHD_On()) label = NovaPrices_Before(label);
    NovaContextAdvance(motion, label, seconds);
}

function NovaContextDraw(layout, status_left) {
    var motion = oRender.NovaContext;
    if (motion.alpha <= 0 || NovaContextBlocked()) return;
    var prompt = NovaContextHint(layout, status_left, motion.label);
    var alpha = draw_get_alpha();
    draw_set_alpha(alpha * motion.alpha * motion.text_alpha);
    var text_x = prompt.icon_x - prompt.size / 4 - string_width(motion.shown_label) * prompt.scale_x;
    NovaPromptLabelDraw(motion.shown_label, text_x, prompt.y, prompt.scale_x, prompt.scale_y);
    draw_set_alpha(alpha * motion.alpha);
    NovaPromptDraw(prompt.binding, "", prompt.icon_x, prompt.y, prompt.scale_x, prompt.scale_y, prompt.size);
    draw_set_alpha(alpha);
    NovaTouch_Sign(prompt.binding, text_x, prompt.y - prompt.size / 2, prompt.icon_x + prompt.size - text_x, prompt.size);
}
