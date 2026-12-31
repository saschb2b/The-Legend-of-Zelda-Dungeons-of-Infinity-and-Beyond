// A guest may turn through the same heroes as on New adventure while stepping in. The rest of the party plays on.
// Only the choice lasts for the visit. The host still owns the character of the adventure and all its usual poses.
#macro NovaGuestTime 360
global.NovaGuestCards = array_create(NovaPartyMost, undefined);
global.NovaGuestLooks = array_create(NovaPartyMost, -1);
global.NovaGuestDyes = array_create(NovaPartyMost, noone);

function NovaGuest_Offer() {
    var who = beyond_party_now();
    if (who == 0) return;
    NovaGuest_Close(who);
    global.NovaGuestCards[who] = {choice: -1, dye: noone, left: NovaGuestTime, ready: false, hidden: true};
}

// At home a replacement or an extra sheet may be in the line-up. An invitation has only the built-in heroes.
// The adventure's place means "as before", including an outfit already offered on this device.
function NovaGuest_Next(choice, turn) {
    var count = beyond_party_apart() ? LinkCharacters : NovaCustom_Count();
    var next = choice < 0 ? global.LinkCharacterIndex : choice;
    repeat (count) {
        next = (next + count + turn) mod count;
        if (next == global.LinkCharacterIndex) return -1;
        if (next >= LinkCharacters && next == global.NovaCustom.chosen) continue; // already in the first place
        if (sprite_exists(global.LinkCharacterSpr[next])) return next;
    }
    return -1;
}

function NovaGuest_Close(who) {
    var card = global.NovaGuestCards[who];
    if (card != undefined && card.dye != noone) sprite_delete(card.dye);
    global.NovaGuestCards[who] = undefined;
}

function NovaGuest_Clear(who) {
    NovaGuest_Close(who);
    global.NovaGuestLooks[who] = -1;
    if (global.NovaGuestDyes[who] != noone) sprite_delete(global.NovaGuestDyes[who]);
    global.NovaGuestDyes[who] = noone;
}

// Called after the guest's own buttons are ready. Over the wire these are the same page turns on every device.
// No input is owed. Moving, losing the controller or letting the card go by keeps the old look.
function NovaGuest_Step() {
    var who = beyond_party_now(), card = global.NovaGuestCards[who];
    if (card == undefined) return;
    if (!beyond_party_here() || !instance_exists(oLink) || oLink.NovaParts || global.LinkDead) return NovaGuest_Close(who);
    // Let a page or a conversation have all its buttons. The guest still has time to choose when the room returns.
    card.hidden = global.Paused || instance_exists(oDialogueBox) || global.FadeIn || global.FadeOut || global.RoomFadeBlackOut || global.MosaicDo
        || NovaPartySight_IsUnderDoor() || NovaPartySight_Reads() || instance_exists(oSave);
    if (card.hidden) {
        card.left = NovaGuestTime;
        card.ready = false;
        return;
    }
    if (--card.left <= 0) return NovaGuest_Close(who);
    if (!card.ready) {
        card.ready = !NovaPage_Down("nova_bag_previous") && !NovaPage_Down("nova_bag_next") && !input_check(["menu_input", NovaVerb_Confirm, NovaVerb_Back]);
        return;
    }
    var turn = NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous");
    if (turn != 0) {
        card.choice = NovaGuest_Next(card.choice, turn);
        if (card.dye != noone) sprite_delete(card.dye);
        card.dye = card.choice < 0 ? noone : NovaPartyLook_Tint(who, global.LinkCharacterPal[card.choice]);
        card.left = NovaGuestTime;
    } else {
        // Enter also opens the bag. Give it to the card while its hint is here. Only the local keyboard reads Alt and Escape directly.
        var keys = beyond_party_slot() == NovaPartyKeys, back = keys ? NovaBackPressed() : input_check_pressed(NovaVerb_Back);
        var take = keys ? NovaConfirmPressed() : input_check_pressed(["menu_input", NovaVerb_Confirm]);
        if (!back && !take) {
            var thumb = input_xy("left", "right", "up", "down", 0, true);
            var walk = input_check_pressed(["left", "right", "up", "down"]) && max(abs(thumb.x), abs(thumb.y)) >= 0.5;
            if (walk || input_check_pressed(["item", "action", "sword"])) NovaGuest_Close(who);
            return;
        }
        if (!back && card.choice >= 0) {
            global.NovaGuestLooks[who] = card.choice;
            global.NovaGuestDyes[who] = card.dye;
            card.dye = noone;
        }
        NovaGuest_Close(who);
    }
    input_clear_momentary(true);
    input_verb_consume(["sword", "action", "item", "inventory"]);
}

function NovaGuest_Character() {
    var choice = global.NovaGuestLooks[beyond_party_now()];
    return choice >= 0 && NovaOutfit_Wearing() ? choice : global.LinkCharacterIndex;
}

// Cards share a row, with the same coloured stones that mark each guest in the room. A separate screen has only its own.
function NovaGuest_Draw(only = -1) {
    var cards = global.NovaGuestCards, shown = [];
    for (var i = 1; i < NovaPartyMost; i++) if (cards[i] != undefined && !cards[i].hidden && (only < 0 || only == i)) array_push(shown, i);
    var count = array_length(shown);
    if (count == 0 || NovaEnd_Comes() || NovaPartySight_Covered() > 0) return;
    var width = display_get_gui_width(), height = display_get_gui_height(), layout = NovaHUDLayout(width, height);
    var scale = min(width / 400, height / 300), gap = 128, before = beyond_party_now(), highest = infinity;
    for (var i = 0; i < count; i++) {
        beyond_party_turn(shown[i]);
        var feet = NovaHD_Point(oLink.x, oLink.y);
        highest = min(highest, layout.world_top + (feet[1] - 33 * max(feet[2], 1)) * layout.world_y);
    }
    beyond_party_turn(before);
    var at = (1 - count) * gap / 2, edge = count == 1 ? 14 : 42, top = layout.stage_top + edge * scale;
    if (highest < top + 81 * scale) top = layout.stage_top + layout.stage_height - (edge + 81) * scale;
    NovaUI_BeginWorld(width / 2, top, scale);
    for (var i = 0; i < count; i++) {
        beyond_party_turn(shown[i]);
        NovaGuest_Card(shown[i], cards[shown[i]], at);
        at += gap;
    }
    beyond_party_turn(before);
    NovaUI_End();
}

function NovaGuest_Turn(verb, x, direction) {
    var key = NovaPage_Binding(verb), size = min(18, NovaHint_Size()), alpha = NovaHint_CanPress(key) ? 1 : 0.4;
    NovaUI_Glyph(key, x + direction * 38 - NovaUI_GlyphWidth(key, size) / 2, 27, size, alpha);
    NovaUI_Arrow(x + direction * 20, 27, 8, direction < 0 ? 4 : 3, alpha * 0.8);
}

function NovaGuest_Card(who, card, x) {
    var character = card.choice < 0 ? global.LinkCharacterIndex : card.choice;
    var own = card.choice < 0 && NovaOutfit_Wearing(who);
    var name = own ? Say("options.custom_outfit") : NovaCustom_Name(character);
    var play = NovaHint_Select(Say("together.hint.play")), room = min(NovaHint_AloneWidth(play), 52);
    var lines = NovaUI_TextWidth(name, 0.8) + room > 100 || NovaUI_TextWidth(play.label, 0.8) > 36;
    NovaUI_Panel(x - 61, 0, 122, lines ? 81 : 67);
    NovaPartyStatus_Stones(x - 44, 11, who, 1);
    NovaUI_Shade(x - 8, 15, 16, 16, 15, 0.4, NovaPartyLook_Colour(who));
    NovaGuest_Turn("nova_bag_previous", x, -1);
    NovaGuest_Turn("nova_bag_next", x, 1);
    NovaFigure_Ground(x, 41, 22);
    if (own) NovaUI_Sprite(NovaOutfit_Pose(who, global.LinkSpr_Stand_Down), 0, x, 37, 1.3);
    else {
        var dye = card.choice < 0 ? global.NovaPartyPalettes[who] : card.dye, filter = gpu_get_texfilter();
        gpu_set_texfilter(false);
        if (dye != undefined && dye != noone) PixelRender(false, false, true, dye, max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0) + 1, false, []);
        NovaFigure_Parts(character, NovaPose.Down, x - 9 * 1.3, 41 - 26 * 1.3, 1.3);
        shader_reset();
        gpu_set_texfilter(filter);
    }
    if (lines) {
        while (string_length(name) > 2 && NovaUI_TextWidth(name, 0.8) > 104) name = string_copy(name, 1, string_length(name) - 2) + "…";
        NovaUI_Text(x, 44, name, NovaUI_Fitting(name, 104, 0.9), NovaGold, 0.5);
        room = min(90, NovaHint_AloneWidth(play));
        NovaHint_DrawAlone(play, x + room / 2, 68, NovaCream, 1, room);
    } else {
        NovaUI_Text(x - 52, 48, name, NovaUI_Fitting(name, 100 - room, 0.9), NovaGold);
        NovaHint_DrawAlone(play, x + 52, 54, NovaCream, 1, room);
    }
}
