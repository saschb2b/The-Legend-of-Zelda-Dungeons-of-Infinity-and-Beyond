// The hint that says what the action button would do right now.

// Status panels cover the hint row only when they open over the playfield. The picture of the eye behind Link goes on below the stage, and there the low ones do.
function NovaStatusCovers() {
    if (!NovaSides_AreOpen()) return false;
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height());
    return !layout.docked || (layout.sides == NovaSidesLow && layout.low.y < layout.world_top + layout.world_height);
}

// Who has gone to another window has left only his own device: of two who play over the net the other one still plays, and both games go on
function NovaContextBlocked() {
    return !instance_exists(oLink) || !instance_exists(oCamera) || global.Paused || (global.AltTab && !beyond_party_apart()) || global.ArcadeVP_Show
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
    var prompt = {binding: NovaBinding("action"), label: beyond_capitals(NovaPrompt_Word(label)), visible: label != ""};
    var hints = NovaHintRow([prompt], status_left - 8 * scale, layout.footer_y, scale, scale, 12 * scale, 0, layout.footer_width);
    return hints[0];
}

function NovaContextMotion() {
    return {visibility: 0, alpha: 0, action: "", label: "", shown_label: "", text_visibility: 1, text_alpha: 1, found: noone, there: false, sign: NovaThing_NewSign()};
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

// It has to know what lies before him, and which wall is hit first hangs on every such question (engine/docs/PARTY.md). So of two who play over the net both devices ask
// the same, also where the word is not seen: below the panels, or without its price in the flat view
function NovaContextUpdate(seconds) {
    var apart = beyond_party_apart();
    if (NovaContextBlocked() || !instance_exists(oHUD) || (!apart && NovaStatusCovers())) {
        oRender.NovaContext = NovaContextMotion();
        return;
    }
    var motion = oRender.NovaContext;
    motion.found = noone;
    var label = NovaContextAction(), is_ware = NovaHD_On() && label == "INSPECT", ware = is_ware || (apart && label != "") ? NovaPrices_Before(label) : label;
    motion.action = label;
    if (apart && NovaStatusCovers()) {
        oRender.NovaContext = NovaContextMotion();
        return;
    }
    if (NovaHD_On()) {
        // The thing in a shop has its name and its price there
        NovaThing_Follow(motion, is_ware ? ware : label, seconds * 60);
        return;
    }
    // Link finishes lifting before the button can throw.
    if (label == "" && oLink.State == LinkState.PickUp && instance_exists(oLink.ItemHolding) && motion.label == "LIFT") label = "LIFT";
    NovaContextAdvance(motion, label, seconds);
    // In one shared picture there is no footer for each player. The word belongs to the crystal there, just as in HD.
    motion.there = label == "RAISE" && motion.shown_label == label;
    if (motion.shown_label != "RAISE") motion.sign.stand = undefined;
    else if (label == "RAISE") {
        motion.sign.thing = motion.found;
        motion.sign.stand = NovaPartyCrystal_Stand(motion.found);
    }
}

function NovaContextDraw(layout, status_left) {
    var motion = oRender.NovaContext;
    if (motion.alpha <= 0 || NovaContextBlocked()) return;
    var prompt = NovaContextHint(layout, status_left, motion.label);
    var alpha = draw_get_alpha();
    draw_set_alpha(alpha * motion.alpha * motion.text_alpha);
    var word = beyond_capitals(NovaPrompt_Word(motion.shown_label));
    var right = prompt.icon_x - prompt.size / 4;
    var cost = motion.shown_label == "RAISE" ? NovaPartyLight_Gift() : 0;
    if (cost > 0) {
        var opacity = draw_get_alpha();
        NovaUI_Begin(0, 0, 1);
        NovaUI_Heart(right - 8 * prompt.scale_x, prompt.y - 4 * prompt.scale_y, 8 * prompt.scale_x, cost, opacity);
        NovaUI_End();
        draw_set_alpha(opacity);
        right -= 10 * prompt.scale_x;
    }
    var text_x = right - string_width(word) * prompt.scale_x;
    NovaPromptLabelDraw(word, text_x, prompt.y, prompt.scale_x, prompt.scale_y);
    draw_set_alpha(alpha * motion.alpha);
    NovaPromptDraw(prompt.binding, "", prompt.icon_x, prompt.y, prompt.scale_x, prompt.scale_y, prompt.size);
    draw_set_alpha(alpha);
    NovaTouch_Sign(prompt.binding, text_x, prompt.y - prompt.size / 2, prompt.icon_x + prompt.size - text_x, prompt.size);
}
