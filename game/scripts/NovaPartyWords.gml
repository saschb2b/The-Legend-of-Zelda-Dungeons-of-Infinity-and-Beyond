// Several who share a picture and stand at one thing have one word there, with the buttons of all of them before it. The first of them draws it (NovaPrompt_DrawAction), and it stays as long
// as one of them stands there. The words at other things keep away from it.
// Functions of oRender, in the moment of the one whose word it is.

// The others of these places who have the same word at the same thing. Undefined if somebody before him draws it
function NovaPartyWords_With(who) {
    var me = beyond_party_now(), mine = NovaContext, word = NovaPartyWords_Mine(), others = [];
    for (var i = 0; i < array_length(who) && others != undefined; i++) if (who[i] != me) {
        beyond_party_turn(who[i]);
        with (oRender) if (NovaPartyWords_IsThere() && NovaContext.sign.thing == mine.sign.thing && NovaPartyWords_Mine() == word) array_push(others, who[i]);
        beyond_party_turn(me);
        if (array_length(others) > 0 && (who[i] < me || !NovaPartyWords_IsThere())) others = undefined;
    }
    return others;
}

// Not one that goes, because he has turned away or knows it
function NovaPartyWords_IsThere() { return NovaContext.there && Known.word > 0; }

// Whoever has less than others gives less to somebody who has fallen, and that heart stands beside the word
function NovaPartyWords_Mine() { return NovaContext.shown_label + (NovaContext.shown_label == "RAISE" ? string(NovaPartyLight_Gift()) : ""); }

// How much of it is there, for the one who sees the most of it
function NovaPartyWords_Shown(others) {
    var me = beyond_party_now(), shown = 0;
    for (var i = -1; i < array_length(others); i++) {
        beyond_party_turn(i < 0 ? me : others[i]);
        with (oRender) shown = max(shown, NovaContext.alpha * NovaUI_Ease(Known.word));
    }
    beyond_party_turn(me);
    return shown;
}

// The buttons of those who have another one than he and than one before them, as [whose, binding]. What a button looks like hangs on what they hold in their hands
function NovaPartyWords_Buttons(others) {
    var me = beyond_party_now(), seen = [NovaPartyWords_Look()], buttons = [];
    for (var i = 0; i < array_length(others); i++) {
        beyond_party_turn(others[i]);
        var look = NovaPartyWords_Look();
        if (!array_contains(seen, look)) {
            array_push(seen, look);
            array_push(buttons, [others[i], NovaBinding("action")]);
        }
    }
    beyond_party_turn(me);
    return buttons;
}
function NovaPartyWords_Look() {
    var binding = NovaBinding("action"), frame = NovaGlyph(binding);
    return frame >= 0 ? string(frame) : NovaKeyLabel(binding);
}

// Where they stand, so that it covers nobody's face
function NovaPartyWords_Bodies(others, across, down) {
    var me = beyond_party_now(), boxes = [];
    for (var i = 0; i < array_length(others); i++) {
        beyond_party_turn(others[i]);
        array_push(boxes, NovaThing_Hero(across, down));
    }
    beyond_party_turn(me);
    return boxes;
}
