// What the buttons do at a message and at the question that it ends in, the same in both views, and the strip that shows it.
//
// The button that Link acts with has opened the question, so it also takes the answer that is marked. So does what confirms on every page: A, or
// K, SPACE, CTRL and ENTER. B, J and ESC say no. On a keyboard ALT is "act" in the game and "back" on a page. A question belongs to the game: there ALT
// takes the answer. The names of the buttons on the strip follow from the same functions, so it never says anything else.
//
// All but the last three are functions of oDialogueBox, which asks them in its Step_2.

#macro NovaAnswerComes 5   // so many steps before an answer counts the strip begins to show
#macro NovaAnswerAbove -17 // its middle in the upper corner, as far from the edge as in the lower one

// "Info" among the items is a page like the bag around it, and ALT closes that one
function NovaAnswer_IsPage() { return IsMenu && instance_exists(oInventory); }

// What goes on through a text. Where goods are sold B leaves, so there it is not the button of the sword
function NovaAnswer_GoesOn() {
    if (!NovaAnswer_IsPage() && input_check_pressed("action")) return true;
    return input_check_pressed(IsMenu ? NovaVerb_Confirm : "sword") || NovaPartyScene_FriendGoesOn();
}

// Whoever goes on through the text does not mean an answer that has just come, also not with an ALT or a finger that leaves only now
function NovaAnswer_Begin() {
    InputDelay = NovaMessageReads;
    global.NovaAltTime = -10000;
    NovaPress_Forget();
}

function NovaAnswer_Takes() {
    var tapped = NovaAltTapped();
    if (keyboard_check(vk_alt) || keyboard_check_released(vk_alt)) return tapped && (NovaKeys_Has("action", vk_alt) || (NovaMenuKeys_Own(NovaVerb_Confirm) && NovaMenuKeys_Has(NovaVerb_Confirm, vk_alt)));
    return input_check_pressed("action") || input_check_pressed(NovaVerb_Confirm) || (keyboard_check_pressed(vk_enter) && !NovaMenuKeys_Leaves(vk_enter));
}

// What Link acts with does not say no, although it goes back on a page: ALT, or B if the player has put it there
function NovaAnswer_Declines() {
    if (keyboard_check_pressed(vk_escape)) return true;
    return input_check_pressed(NovaVerb_Back) && (NovaAnswer_IsPage() || !input_check_pressed("action"));
}

// Whoever has put "act" on the B of a controller has no button there that says no
function NovaAnswer_Hints() {
    var act = NovaBinding("action"), back = NovaBinding(NovaVerb_Back);
    if (act.__type == undefined) act = NovaBinding(NovaVerb_Confirm);
    var hints = [{binding: act, label: Say("menus.hint.select"), verb: NovaVerb_Confirm, answers: true}];
    if (NovaRemap_Key(act) != NovaRemap_Key(back)) array_push(hints, {binding: back, label: Say("menus.hint.back"), verb: NovaVerb_Back, answers: true});
    return hints;
}

// The offer over the HD-2D picture says itself what the thing does (NovaFind_ReadOffer), so nobody has to ask for it
function NovaAnswer_HasInfo() { return NovaMessage_IsFlat(); }

function NovaAnswer_Counts() { return Status == DialogueBoxStatus.Input && InputDelay <= NovaAnswerComes; }

// ---- The answers

// To a text that ends so (DBScriptCode), in their order. None if it is no question
function NovaAnswer_Words(code) {
    switch (code) {
        case DBScriptCode.Dialogue_YesNo: return [Say("menus.yes"), Say("menus.no")];
        case DBScriptCode.Dialogue_ChessEnd: return [Say("play.answers.cancel"), Say("play.answers.quit"), Say("play.answers.new_game")];
        case DBScriptCode.Dialogue_Buy:
            var words = [Say("play.answers.buy"), Say("play.answers.cancel")];
            if (NovaAnswer_HasInfo()) array_push(words, Say("play.answers.info"));
            return words;
    }
    return [];
}

// In the box of the flat view they stand side by side, with so many spaces in between, or fewer where long words would not have room. From the middle of
// that row: where the arrow of each one stands, and from where to where a finger finds it
function NovaAnswer_FlatRow(words, spaces) {
    draw_set_font(global.Font_Blue);
    while (spaces > 2 && string_width(string_join_ext(string_repeat(" ", spaces), words)) > SurfaceW - 16) spaces--;
    // Each answer is a label of its own. Its arrow, control and touch area stay at the same index.
    words = array_map(words, function(word) { return beyond_visual_line(word); });
    var apart = string_repeat(" ", spaces), row = string_join_ext(apart, words), half = string_width(row) / 2, gap = string_width(apart);
    var left = -half, outer = min(half + 23, BoxCenter), arrows = [], edges = [];
    for (var i = 0; i < array_length(words); i++) {
        array_push(arrows, left + 1 - gap * 0.375);
        array_push(edges, i == 0 ? -outer : arrows[i] - 5);
        left += string_width(words[i]) + gap;
    }
    array_push(edges, outer);
    return {text: row, arrows: arrows, edges: edges};
}

// ---- The strip, at the place that it has on a page, or right below the box where that goes below the picture

// How much of the lower edge of the picture it takes, or of that room, in pixels of the screen. Between the buttons of a long phone it lies above
function NovaAnswer_Room(layout, is_below = false) {
    if (is_below) return NovaHintHeight * NovaHint_Pixels();
    NovaUI_BeginOver();
    var place = NovaMenu_Layout();
    var top = global.NovaUI.y + place.hints_y * global.NovaUI.pixels - NovaHintHeight / 2 * NovaHint_Pixels();
    NovaUI_End();
    return place.crowded ? 0 : max(0, layout.stage_top + layout.stage_height - top);
}

// `message` is what oRender keeps of the open one (NovaMessage.gml), and `scale` how large its units are
function NovaAnswer_Draw(layout, message, scale) {
    var counts = false;
    with (oDialogueBox) {
        counts = NovaAnswer_Counts();
        if (counts) message.hints = NovaAnswer_Hints();
    }
    if (!NovaHD_On()) {
        if (counts) NovaHint_DrawFlat(message.hints, layout, true);
        return;
    }
    var part = NovaUI_Move(message.hints_motion, counts, NovaAnswerComes);
    if (part <= 0) return;
    NovaUI_BeginOver();
    var place = NovaAnswer_Place(layout, message, scale);
    global.NovaUI.alpha = part;
    NovaHint_DrawStrip(message.hints, place[0], place[1], place[2], 1, true);
    NovaUI_End();
}

// On the page: its right end, its middle, and how much room is to the left of that
function NovaAnswer_Place(layout, message, scale) {
    var place = NovaMenu_Layout(), ui = global.NovaUI;
    if (message.under == 0) return [place.hints_right, message.strip_above && !place.crowded ? NovaAnswerAbove : place.hints_y, place.hints_w];
    var half = NovaHintHeight * NovaHint_Pixels() / 2;
    var y = (layout.stage_top + layout.stage_height + NovaMessage_StripEnd(message) * scale - half - ui.y) / ui.pixels;
    var row = NovaMenu_Widest(NovaMenu_FreePieces(y - half / ui.pixels, y + half / ui.pixels, message.buttons_left)), right = min(NovaHintRight, row[1]);
    return [right, y, right - max(0, row[0])];
}
