// A guest may turn through the same heroes as on New adventure while stepping in. The rest of the party plays on.
// Only the choice lasts for the visit. The host still owns the character of the adventure and all its usual poses.
#macro NovaGuestTime 360
global.NovaGuestCards = array_create(NovaPartyMost, undefined);
global.NovaGuestLooks = array_create(NovaPartyMost, -1);
global.NovaGuestDyes = array_create(NovaPartyMost, noone);

function NovaGuest_Offer() {
    var who = beyond_party_now();
    if (who == 0) return;
    global.NovaGuestCards[who] = {choice: global.NovaGuestLooks[who], left: NovaGuestTime, ready: false};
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

function NovaGuest_Clear(who) {
    global.NovaGuestCards[who] = undefined;
    global.NovaGuestLooks[who] = -1;
    if (global.NovaGuestDyes[who] != noone) sprite_delete(global.NovaGuestDyes[who]);
    global.NovaGuestDyes[who] = noone;
}

// Called after the guest's own buttons are ready. Over the wire these are the same page turns on every device.
// No input is owed. Moving, opening a page, losing the controller or letting the card go by keeps the old look.
function NovaGuest_Step() {
    var who = beyond_party_now(), card = global.NovaGuestCards[who];
    if (card == undefined) return;
    if (--card.left <= 0 || !beyond_party_here() || oLink.NovaParts || global.Paused || global.LinkDead || instance_exists(oDialogueBox)
        || input_check_pressed(["inventory", "menu_access", "map"])) {
        global.NovaGuestCards[who] = undefined;
        return;
    }
    // A held join button, including a direction, never chooses or dismisses the card.
    if (!card.ready) {
        card.ready = !NovaPage_Down("nova_bag_previous") && !NovaPage_Down("nova_bag_next") && !input_check([NovaVerb_Confirm, NovaVerb_Back]);
        return;
    }
    var turn = NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous");
    if (turn != 0) {
        card.choice = NovaGuest_Next(card.choice, turn);
        card.left = NovaGuestTime;
    } else {
        var back = NovaBackPressed(), take = !back && input_check_pressed(NovaVerb_Confirm);
        if (!take && !back) {
            if (input_check_pressed(["left", "right", "up", "down", "item", "action", "sword"])) global.NovaGuestCards[who] = undefined;
            return;
        }
        global.NovaGuestCards[who] = undefined;
        if (take && card.choice != global.NovaGuestLooks[who]) {
            NovaGuest_Clear(who);
            if (card.choice >= 0) {
                global.NovaGuestLooks[who] = card.choice;
                global.NovaGuestDyes[who] = NovaPartyLook_Tint(who, global.LinkCharacterPal[card.choice]);
            }
        }
    }
    input_clear_momentary(true);
    input_verb_consume(["sword", "action", "item"]);
}

function NovaGuest_Character() {
    var choice = global.NovaGuestLooks[beyond_party_now()];
    return choice >= 0 && NovaOutfit_Wearing() ? choice : global.LinkCharacterIndex;
}

// Cards share a row, with the same coloured stones that mark each guest in the room. A separate screen has only its own.
function NovaGuest_Draw(only = -1) {
    var cards = global.NovaGuestCards, count = 0;
    for (var i = 1; i < NovaPartyMost; i++) if (cards[i] != undefined && (only < 0 || only == i)) count++;
    if (count == 0 || NovaEnd_Comes() || NovaPartySight_Covered() > 0) return;
    var width = display_get_gui_width(), height = display_get_gui_height(), layout = NovaHUDLayout(width, height);
    var scale = min(width / 400, height / 300), gap = 128, before = beyond_party_now(), at = (1 - count) * gap / 2;
    NovaUI_BeginWorld(width / 2, layout.stage_top + scale * (count == 1 ? 14 : 42), scale);
    for (var i = 1; i < NovaPartyMost; i++) {
        if (cards[i] == undefined || (only >= 0 && only != i)) continue;
        beyond_party_turn(i);
        NovaGuest_Card(i, cards[i], at);
        at += gap;
    }
    beyond_party_turn(before);
    NovaUI_End();
}

function NovaGuest_Card(who, card, x) {
    var character = card.choice < 0 ? global.LinkCharacterIndex : card.choice;
    var own = card.choice < 0 && global.NovaGuestLooks[who] < 0 && NovaOutfit_Wearing(who);
    var name = own ? Say("options.custom_outfit") : NovaCustom_Name(character);
    var previous = NovaPage_Binding("nova_bag_previous"), next = NovaPage_Binding("nova_bag_next"), size = NovaHint_Size();
    NovaUI_Panel(x - 61, 0, 122, 67);
    NovaPartyStatus_Stones(x - 44, 13, who, 1);
    NovaUI_Shade(x - 8, 15, 16, 16, 15, 0.4, NovaPartyLook_Colour(who));
    NovaUI_Glyph(previous, x - 30 - NovaUI_GlyphWidth(previous, size) / 2, 26, size);
    NovaUI_Glyph(next, x + 30 - NovaUI_GlyphWidth(next, size) / 2, 26, size);
    NovaFigure_Ground(x, 41, 22);
    if (own) NovaUI_Sprite(NovaOutfit_Pose(who, global.LinkSpr_Stand_Down), 0, x, 37, 1.3);
    else {
        NovaFigures_Dress(-1, 0);
        NovaFigure_Draw(character, NovaPose.Down, x, 41, 1.3);
    }
    var play = NovaHint_Select(Say("together.hint.play")), room = min(52, NovaHint_AloneWidth(play));
    NovaUI_Text(x - 52, 48, name, NovaUI_Fitting(name, 100 - room, 0.9), NovaGold);
    NovaHint_DrawAlone(play, x + 52, 54, NovaCream, 1, room);
}
