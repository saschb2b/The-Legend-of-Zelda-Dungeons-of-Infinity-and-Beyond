// Messages over the HD-2D picture: what people, signs and the game itself say, on dark glass with the name of who speaks above it.
//
// oDialogueBox goes on deciding everything: which lines stand in it, when the next one comes, what it waits for and which answer is
// chosen. This only reads that. The flat picture shows the box of the game itself (oDialogueBox/Draw_0).
// A page has three lines, as texts are broken for that. A line is written as soon as the game has uncovered it, one in four steps.
// Who speaks and which words stand out: NovaMessageText.gml. The picture of what it is about: NovaFind.gml. The functions belong to
// oRender, and to oMenu for the only message of the main menu. Both keep it in `Message`.

#macro NovaMessageLine 160   // the longest line in our letters, as the game breaks them
#macro NovaMessageName 11    // so far the name stands out above the glass
#macro NovaMessageReads 18   // steps until a question takes an answer: its last line is written in 6, and 12 more are for reading it
#macro NovaMessageEdges (NovaFindSide + 36)  // of the glass beside the line, with a picture
#macro NovaMessageApart 5    // from the edge of the window, where a box lies beside the picture
#macro NovaMessageFree 24    // units above or below the picture from which on it goes there

function NovaMessage_New() {
    return {motion: NovaUI_NewMotion(), time: current_time, box: noone, speaker: noone, script: -1, uncovered: 0,
        rows: [], buttons: "", per_page: 3, most_rows: 1, names: [], name: "", purse: false, on: NovaWritten.Not, page: 0, page_rows: 0, find: undefined, leaving: undefined, left: 1,
        choices: [], answers: NovaUI_NewMotion(), cursor: NovaUI_NewCursor(), choice: 0,
        line: NovaMessageLine, longest: 215, wide: NovaMessageLine, side: 0, height: 0, finger: 0, spare: 0, wait: 0, goes_on: false, light: -1, lit: false, sheet: 0,
        above: false, across: 320, picture: {across: 320, top: 0, high: 240}, covered_top: 0, covered_bottom: 0, over: 0, under: 0, tallest: 0, buttons_left: [], window: [0, 0], higher: 0, lower: 0,
        strip: 0, strip_above: false, hints: [], hints_motion: NovaUI_NewMotion()};
}

// Whether the box of the game leaves its drawing to this
function NovaMessage_Shows() { return instance_exists(oMenu) || (NovaHD_On() && instance_exists(oRender)); }

// And for the rules, whether whoever reads it has it in the box of the flat view. While two play apart that is the same on both devices
function NovaMessage_IsFlat() { return !instance_exists(oMenu) && !(NovaPartyWire_SeesHD() && instance_exists(oRender)); }

function NovaMessage_Draw(layout) {
    var box = noone;
    if (instance_exists(oDialogueBox) && is_array(oDialogueBox.DialogueArray)) {
        // It waits until the way through a door is over
        if (!instance_exists(oCamera) || (oCamera.RoomTransition == NONE && oLink.State != LinkState.AutoMove)) box = oDialogueBox.id;
    }
    var buttons = box == noone ? [] : NovaMessage_ClearButtons(box);
    if (!NovaMessage_Shows()) box = noone;
    var bottom = layout.stage_top + layout.stage_height;
    var scale = NovaMessage_Scale(layout);
    var height = layout.stage_height / scale;
    Message.longest = NovaMessage_Width(layout) / scale - NovaMessageEdges;
    Message.across = layout.stage_width / scale;
    Message.picture = {across: layout.world_width / scale, top: (layout.world_top - layout.stage_top) / scale, high: layout.world_height / scale};
    Message.finger = NovaTouch_Finger() / scale;
    if (box != noone) {
        var free = NovaTouch_Free(buttons, layout.screen_height);
        Message.covered_top = max(0, free[0] - layout.stage_top) / scale;
        Message.covered_bottom = max(0, bottom - free[1]) / scale;
        NovaMessage_LookAround(Message, layout, buttons, scale);
        // While it is open it stays where it is, unless somebody pulls the window to another shape or turns the phone
        var window = [layout.screen_width, layout.screen_height], is_pulled = Message.box == box && !array_equals(Message.window, window);
        if (Message.box != box || is_pulled) Message.strip = NovaMessage_CanAsk(box) ? NovaAnswer_Room(layout, Message.under > 0) / scale + 2.5 : 0;
        Message.window = window;
        NovaMessage_Read(Message, box, height);
        if (is_pulled) NovaMessage_ChoosePlace(Message, box, height);
    }
    NovaUI_Begin(layout.stage_left + layout.stage_width / 2, layout.stage_top, scale);
    NovaMessage_DrawBox(Message, box, height);
    NovaUI_End();
    NovaAnswer_Draw(layout, Message, scale);
}

// One with a picture has to fit between the buttons of a tablet
function NovaMessage_Width(layout) { return min(layout.stage_width, NovaTouch_FreeWidth(layout.screen_width, layout.stage_top + layout.stage_height)); }
function NovaMessage_Scale(layout) { return min(round(layout.stage_height / 120 + 0.02) / 2, NovaMessage_Width(layout) / (NovaMessageLine + NovaMessageEdges)); }

// How much of the window is free above and below the picture, as far as a box can go there. On an upright phone the cross and the two buttons that count now end
// it, on a tablet the box stands between them
function NovaMessage_LookAround(message, layout, buttons, scale) {
    var bottom = layout.stage_top + layout.stage_height, needed = array_concat(buttons, [NovaTouch.Pad, NovaTouch.A, NovaTouch.B]), stop = bottom + layout.below;
    for (var i = 0; i < array_length(needed); i++) {
        var place = NovaTouch_Place(needed[i]);
        if (place != undefined && place[1] >= bottom) stop = min(stop, place[1]);
    }
    message.buttons_left = needed;
    message.under = NovaMessage_FreeRoom((stop - bottom) / scale);
    message.over = message.covered_top > 0 ? 0 : NovaMessage_FreeRoom(layout.above / scale);
}
function NovaMessage_FreeRoom(room) { return room >= NovaMessageFree ? room : 0; }

// The game only reads four buttons while a box is open. On a touch screen all but the cross, A and B make room, also for the box of the
// flat picture (NovaTouch_SayMessage). Answers which of the others stay
function NovaMessage_ClearButtons(box) {
    var stay = NovaTouch_Need(box.IsMenu ? [NovaVerb_Confirm, NovaVerb_Back, "left", "right"] : ["sword", "action", "left", "right"]);
    if (NovaTouch_There()) for (var button = NovaTouch.X; button <= NovaTouch.R; button++) if (!NovaTouch_IsAway(button)) array_push(stay, button);
    return stay;
}

// In the middle of a menu page, whose units end at y = 262
function NovaMessage_DrawMenu() {
    var scale = 1.2;
    var box = instance_exists(oDialogueBox) && is_array(oDialogueBox.DialogueArray) ? oDialogueBox.id : noone;
    if (box != noone) {
        NovaMessage_ClearButtons(box);
        Message.finger = NovaMenu_Finger() / scale;
        NovaMessage_Read(Message, box, 180 / scale);
    }
    NovaUI_Begin(200, 0, scale, global.NovaUI.pixels * scale);
    global.NovaUI.x = (200 - global.NovaScreen.left) * global.NovaScreen.scale;
    global.NovaUI.y = -global.NovaScreen.top * global.NovaScreen.scale;
    NovaMessage_DrawBox(Message, box, 180 / scale);
    NovaUI_End();
}

// Around x = 0, its lower edge a little above `height`. `box` is noone when it goes
function NovaMessage_DrawBox(message, box, height) {
    var part = NovaUI_Move(message.motion, box != noone, box != noone ? 7 : 5);
    var passed = clamp((current_time - message.time) * 0.06, 0, 6);
    message.time = current_time;
    if (part <= 0) {
        message.box = noone;
        return;
    }
    global.NovaUI.alpha = part;
    var last = message.page == array_length(message.names) - 1;
    var asks = last && array_length(message.choices) > 0;
    var tall = NovaMessage_Tall(message, message.page_rows, asks);
    message.spare = message.find == undefined ? 0 : max(0, NovaFindTall - tall);
    tall += message.spare;
    var follow = message.motion.part < 0.5 || message.height == 0 ? 1 : 1 - power(0.72, passed);
    message.height = lerp(message.height, tall, follow);
    message.side = lerp(message.side, message.find == undefined ? 0 : NovaFindSide, follow);
    message.wide = lerp(message.wide, message.line, follow);
    var width = message.wide + 34 + message.side;
    var top = NovaMessage_Top(message, message.above, message.height, height) + (message.above ? -4 : 4) * (1 - part);
    // The page that goes, and the lines of the one that comes. What they stand on is there before the first letter
    message.left = min(1, message.left + passed / 5);
    if (message.left < 1 && message.leaving.on != message.on) {
        NovaMessage_DrawGround(message, message.leaving.on, message.leaving.name, top, width, min(1, 2 - 2 * message.left));
        NovaMessage_DrawGround(message, message.on, message.name, top, width, min(1, 2 * message.left));
    } else NovaMessage_DrawGround(message, message.on, message.left < 0.7 ? message.leaving.name : message.name, top, width, 1);
    var middle = top + message.height / 2;
    if (message.left < 1 && message.leaving.find != message.find) NovaFind_Draw(message.leaving.find, 31 - width / 2, middle, 1 - message.left);
    NovaFind_Draw(message.find, 31 - width / 2, middle, 1, message.motion.part >= 0.4);
    var text_x = (message.side - message.wide) / 2;
    if (message.left < 1) NovaMessage_DrawPage(message.leaving, message.leaving.page, text_x, top - 3 * message.left, 1 - message.left, 0);
    var written = NovaMessage_DrawPage(message, message.page, text_x, top, 1, message.motion.part < 0.4 ? 0 : passed);

    var ready = message.wait == DialogueBoxStatus.Input;
    var answers = NovaUI_Move(message.answers, ready || (asks && message.uncovered >= 48), 5);
    if (asks) NovaMessage_DrawChoices(message, message.side / 2, top + message.height, answers);
    else if (written && message.wait == DialogueBoxStatus.NextLineWait && box != noone) {
        var edge = top + message.height;
        if (message.on != NovaWritten.Not) NovaWritten_DrawMark(message.on, message.goes_on, 0, edge - 4.6);
        else if (message.goes_on) NovaUI_Arrow(0, edge + 1.7 + 0.8 * sin(current_time / 190), 8.5);
        else NovaUI_DrawLight(-2.3, edge - 3, 4.6, 4.6, 0, 0, NovaGold, NovaGold, 0.45 + 0.2 * sin(current_time / 320), 1);
    }
    NovaTap_GoOn(NovaTap_Place(-width / 2, top - NovaMessageName, width, message.height + NovaMessageName));
}

// Glass with a tag for the name on its upper edge, or a sheet that is as much higher, with the name as its heading
function NovaMessage_DrawGround(message, on, name, top, width, alpha) {
    var x = -width / 2;
    if (on == NovaWritten.Not) {
        NovaUI_Panel(x, top, width, message.height, alpha);
        if (message.purse) NovaMessage_DrawPurse(-x, top, alpha);
        if (name == "") return;
        var name_width = NovaMessage_NameWidth(name);
        var tag = !message.purse && beyond_right_to_left(name) ? -x - 12 - name_width : x + 12;
        NovaUI_Glass(NovaGlass.Name, tag, top - NovaMessageName, name_width, 15.5, alpha);
        NovaUI_Text(tag + name_width / 2, top - 10.6, name, 0.9, NovaGold, 0.5, alpha);
        return;
    }
    var head = name == "" ? 0 : NovaMessageName;
    // What has a name is a letter, and that was folded
    NovaWritten_Draw(on, message.light, x, top - head, width, message.height + head, alpha, 40 + message.sheet, name == "" ? 0 : 2);
    if (name != "") NovaWritten_DrawHeading(on, -message.wide / 2, top - 7.8, message.wide, name, alpha);
}

function NovaMessage_NameWidth(name) { return NovaUI_TextWidth(name, 0.9) + 17; }

// While something is for sale, a tag at the other end of that edge says what he can spend
function NovaMessage_Purse() { return {number: string(global.Inventory.ItemData[ItemClass.Rupee].Amount), change: 0}; }
function NovaMessage_PurseWidth() { return NovaUI_TextWidth(Say("play.purse"), 0.9) + 4 + NovaPrices_Width(NovaMessage_Purse(), 0.9) + 16; }
function NovaMessage_DrawPurse(right, top, alpha) {
    var width = NovaMessage_PurseWidth(), left = right - 12 - width;
    NovaUI_Glass(NovaGlass.Name, left, top - NovaMessageName, width, 15.5, alpha);
    var x = NovaUI_Text(left + 8, top - 10.6, Say("play.purse"), 0.9, NovaQuiet, 0, alpha);
    NovaPrices_DrawPrice(x + 4, top - 3.85, NovaMessage_Purse(), 0.9, alpha);
}

// Its lines stand in the middle of the box, however many they are. Answers whether all of them are written
function NovaMessage_DrawPage(text, page, left, top, alpha, passed) {
    var rows = text.rows;
    var there = NovaMessage_RowsOf(text, page);
    var first = there.first;
    var count = there.count;
    if (first < 0) return true;
    var ink = NovaWritten_Ink(text.on);
    global.NovaUI.ink = ink;
    var written = true;
    var y = top + 8.5 + (max(text.page_rows, 1.5) - count) * 7.5 + text.spare / 2;
    for (var i = first; i < first + count; i++) {
        var row = rows[i];
        if (row.width == 0) continue;
        if ((row.line + 1) * 16 <= text.uncovered) row.shown = min(1, row.shown + passed / 6);
        if (row.shown < 1) written = false;
        if (row.shown <= 0) continue;
        var free = max(0, NovaMessageLine - row.width);
        var x = left + (row.middle ? free / 2 : (row.rtl ? free : 0));
        var row_y = y + (i - first) * 15;
        var start = row.rtl ? x + row.width : x;
        var ui = global.NovaUI;
        ui.writing = row.rtl && row.shown < 1 ? -1 : 1;
        ui.written = row.shown >= 1 ? NovaWhole : start + ui.writing * (row.width + 17) * row.shown;
        var colour = ink == undefined ? row.colour : (row.colour == NovaGold ? ink.title : ink.colour);
        NovaUI_Runs(start, row_y + (1 - row.size) * 7.5, row.runs, row.size, colour, row.rtl ? 1 : 0, alpha);
        ui.written = NovaWhole;
        ui.writing = 1;
        if (row.price != undefined) NovaPrices_DrawPrice(row.rtl ? x : x + row.width - NovaPrices_Width(row.price, 1), row_y + 7.5, row.price, 1, alpha * row.shown);
    }
    global.NovaUI.ink = undefined;
    return written;
}

// `edge` is the lower one of the glass
function NovaMessage_DrawChoices(message, middle, edge, alpha) {
    if (alpha <= 0) return;
    var labels = message.choices;
    var count = array_length(labels);
    var width = 46, high = NovaMessage_AnswerHigh(message, message.page_rows);
    for (var i = 0; i < count; i++) width = max(width, NovaUI_TextWidth(labels[i]) + 14);
    var x = middle - (count * width + (count - 1) * 7) / 2, y = edge - 9 - high;
    var reach = NovaMessage_AnswerReach(message);
    for (var i = 0; i < count; i++) {
        var left = x + i * (width + 7);
        var press = NovaTap_Reply(i, NovaTap_Place(left - 3.5, edge + reach[0], width + 7, reach[1]));
        if (press != NovaPress.None) message.choice = oDialogueBox.InputChoice;
        NovaUI_Button(left, y, width, high, labels[i], i == message.choice, 1, alpha, press);
    }
    NovaUI_Cursor(message.cursor, x + message.choice * (width + 7), y, width, high, alpha);
}

// On the glass of a phone they are higher, unless three lines above them leave no room for that. What takes a finger around them is always as high as it
// needs that, and ends above the strip: [from the edge of the glass on, height]
function NovaMessage_AnswerHigh(message, rows) { return rows < 3 ? clamp(message.finger - 8, 17, 24) : 17; }
function NovaMessage_AnswerReach(message) {
    var high = max(27, message.finger), middle = -9 - NovaMessage_AnswerHigh(message, message.page_rows) / 2;
    return [min(middle + high / 2, -1) - high, high];
}

// ---- What the box of the game says

function NovaMessage_Read(message, box, height) {
    // For one step the box has gone on and not read yet what comes, or that it closes: the text stays as it is
    if (message.box == box && box.ScriptNext) return;
    var uncovered = box.SurfaceH - box.SurfaceY;
    if (message.box != box || message.script != box.ScriptPos || uncovered < message.uncovered) NovaMessage_Open(message, box, height);
    else if (message.buttons != NovaMessage_Buttons()) NovaMessage_ReadAgain(message, box);
    message.uncovered = uncovered;
    message.choice = box.InputChoice;
    message.wait = box.Status;
    message.goes_on = box.LinesLeft > 3 || box.Script[# 0, box.Script[# 2, box.ScriptPos]] != DBScriptCode.End;
    var page = min(ceil(-box.SurfaceY / 48), array_length(message.names) - 1);
    if (page != message.page) {
        NovaMessage_Leave(message);
        NovaMessage_TurnTo(message, page);
    }
    message.name = message.names[message.page];
    if (message.on != NovaWritten.Not && !(message.lit && surface_exists(message.light))) {
        message.light = NovaWritten_TakeLight(message.light, message.on, message.speaker);
        message.lit = true;
    }
}

// The page on the glass begins to go
function NovaMessage_Leave(message) {
    message.leaving = {rows: message.rows, per_page: message.per_page, page_rows: message.page_rows, uncovered: message.uncovered, page: message.page,
        name: message.name, on: message.on, find: message.find, spare: message.spare};
    message.left = message.motion.part > 0 ? 0 : 1;
}

function NovaMessage_Open(message, box, height) {
    var fresh = message.box != box;
    NovaMessage_Leave(message);
    message.box = box;
    message.script = box.ScriptPos;
    message.choices = NovaAnswer_Words(box.ScriptCode);
    message.answers = NovaUI_NewMotion();
    message.cursor = NovaUI_NewCursor();
    if (fresh) {
        message.speaker = NovaMessage_SpeakerOf(box);
        message.lit = false;
        message.sheet = (message.sheet + 1) mod 8;
    }
    message.purse = box.NovaOffers;
    message.find = NovaFind_Of(box, message.speaker, message.find);
    NovaMessage_ReadText(message, box);
    if (fresh) NovaMessage_ChoosePlace(message, box, height);
    NovaMessage_TurnTo(message, 0);
}

function NovaMessage_ReadText(message, box) {
    message.buttons = NovaMessage_Buttons();
    message.line = NovaMessageLine;
    if (!NovaFind_ReadOffer(message, box)) NovaMessage_ReadRows(message, box);
}

// How the two buttons look that a text may name, and its language
function NovaMessage_Buttons() { return NovaUI_GlyphKey(NovaBinding("action")) + " " + NovaUI_GlyphKey(NovaBinding("sword")) + " " + beyond_language(); }

// Whoever goes on with another controller, or with keys, sees those buttons in the open message at once, and so it is with another language. What is written
// already stays so
function NovaMessage_ReadAgain(message, box) {
    var before = message.rows;
    NovaMessage_ReadText(message, box);
    for (var i = 0; i < min(array_length(message.rows), array_length(before)); i++) message.rows[i].shown = before[i].shown;
    NovaMessage_TurnTo(message, min(message.page, array_length(message.names) - 1));
}

// The box is as high as its fullest page. Only where answers stand below the lines it has no room to spare
function NovaMessage_TurnTo(message, page) {
    var asks = page == array_length(message.names) - 1 && array_length(message.choices) > 0;
    message.page = page;
    var on = NovaWritten_On(message, message.names[page]);
    if (on != message.on) message.lit = false;
    message.on = on;
    message.page_rows = asks ? NovaMessage_RowsOf(message, page).count : message.most_rows;
}

// ---- Where the glass stands

function NovaMessage_Tall(message, rows, asks) { return 16 + max(rows, 1.5) * 15 + (asks ? 6 + NovaMessage_AnswerHigh(message, rows) : 0); }

function NovaMessage_ChoosePlace(message, box, height) {
    message.tallest = NovaMessage_Tallest(message, box);
    message.above = NovaMessage_IsAbove(message, message.tallest, height);
}

// As high as it gets until it closes: this text, and all that the game can come to from here
function NovaMessage_Tallest(message, box) {
    var last = NovaMessage_RowsOf(message, array_length(message.names) - 1).count;
    var tall = max(NovaMessage_Tall(message, message.most_rows, false), NovaMessage_Tall(message, last, array_length(message.choices) > 0));
    if (message.find != undefined) tall = max(tall, NovaFindTall);
    var script = box.Script, ahead = NovaMessage_RowsAhead(box);
    for (var i = 1; i < array_length(ahead); i++) {
        var text = script[# 1, ahead[i]];
        switch (script[# 0, ahead[i]]) {
            case DBScriptCode.Dialogue:
            case DBScriptCode.Dialogue_NoSound: tall = max(tall, NovaMessage_Tall(message, NovaMessage_LinesOf(text, box), false)); break;
            case DBScriptCode.Dialogue_YesNo:
            case DBScriptCode.Dialogue_Buy:
            case DBScriptCode.Dialogue_ChessEnd: tall = max(tall, NovaMessage_Tall(message, NovaMessage_LinesOf(text, box), true)); break;
        }
    }
    return tall;
}

// One that is higher than three lines also grows towards the edge of the picture, as far as there is room. The strip that a question brings lies
// below it. A button of a phone that is needed now may lie on its rim, not on its words. Above, it leaves the face of a tall speaker free.
// Where a window has room above and below the picture it goes there, until nothing of it lies over the picture any more
function NovaMessage_Top(message, above, tall, height) {
    if (above) {
        var top = max(24 - max(message.higher, clamp(tall - 61, 0, 8)), message.covered_top - 5);
        return message.over > 0 ? min(top, max(-tall - NovaMessageApart, NovaMessageApart + NovaMessageName - message.over)) : top;
    }
    var bottom = height * 0.907 + clamp(max(message.lower, tall - 61), 0, height * 0.06);
    if (message.under > 0) return max(bottom, min(height + NovaMessageApart + NovaMessageName + tall, height + NovaMessage_StripEnd(message) - message.strip)) - tall;
    return min(bottom, height - message.covered_bottom + 5, height - (message.strip_above ? 0 : message.strip)) - tall;
}

// How far below the picture the strip of a question ends. It lies right under the box when that is highest, not at the end of a high window
function NovaMessage_StripEnd(message) { return min(message.under - NovaMessageApart, NovaMessageApart + NovaMessageName + message.tallest + message.strip); }

// Below, where the game has it, unless that hides Link. If he is free in both places, it is decided by who speaks or what is for sale. But if it
// would hide who speaks above, like the king over his grave, and Link can be freed down to his shoes, it goes down as far as that takes. A question
// that hides him in both places takes the room of its strip, which lies in the upper corner then. The chess board hides him anyway
function NovaMessage_IsAbove(message, tall, height) {
    if (instance_exists(oChessBoard)) return false;
    var figures = [oLink, message.speaker];
    if (instance_exists(message.speaker) && message.speaker.object_index == oShop) figures[1] = oLink.ShopItemLook;
    // Most are as tall as Link. The queen of the fairies is not
    message.higher = instance_exists(figures[1]) && sprite_exists(figures[1].sprite_index) && sprite_get_yoffset(figures[1].sprite_index) > 32 ? 12 : 0;
    message.strip_above = false;
    if (NovaThird_ShowsFace(message, tall, height)) {
        message.lower = 0;
        return false;
    }
    var frees = 0;
    for (var i = 0; i < 2; i++) {
        if (!instance_exists(figures[i])) continue;
        // The picture of the king hangs from its corner
        var hangs = figures[i].object_index == oVillager_King;
        var place = NovaMessage_PlaceOf(message, figures[i].x + (hangs ? 16 : 0), figures[i].y + (hangs ? 30 : 0));
        message.lower = 0;
        var below = NovaMessage_Hides(message, false, tall, height, place);
        var above = NovaMessage_Hides(message, true, tall, height, place);
        if (frees > 0) {
            message.strip_above = above > below;
            message.lower = message.strip_above ? frees : 0;
            return !message.strip_above;
        }
        if (i == 0 && below > 0 && message.under == 0) {
            message.strip_above = true;
            if (above == 0) message.lower = height;
            var deep = NovaMessage_Hides(message, false, tall, height, place);
            if (above == 0 && deep <= height * 0.03) {
                frees = below + max(0, tall - 61);
                continue;
            }
            message.lower = 0;
            message.strip_above = above > deep;
            return !message.strip_above;
        }
        if (below != above) return below > above;
    }
    message.lower = 0;
    message.strip_above = false;
    return frees > 0;
}

// Where a point of the room is, in units of the box: how far to the right from the middle, how far down from the upper edge of the stage, and how large a pixel of
// the game is there
function NovaMessage_PlaceOf(message, x, y) {
    var point = NovaHD_Point(x, y), picture = message.picture;
    return [(point[0] - 128) * picture.across / 256, picture.top + point[1] * picture.high / 224, picture.high / 224];
}

// How much of somebody who stands at this place lies behind the glass or the name on it
function NovaMessage_Hides(message, above, tall, height, place) {
    var left = (message.find == undefined ? 0 : -NovaFindSide / 2) - message.line / 2 - 17;
    var x = place[0], pixel = place[2];
    if (abs(x) > 12 - left) return 0;
    var top = NovaMessage_Top(message, above, tall, height);
    var bottom = top + tall;
    var tag = message.purse && x > -left - 24 - NovaMessage_PurseWidth();
    for (var i = 0; i < array_length(message.names); i++) {
        var name = message.names[i];
        tag = tag || (name != "" && (x <= left + 24 + NovaMessage_NameWidth(name) || NovaWritten_On(message, name) != NovaWritten.Not));
    }
    if (tag) top -= NovaMessageName;
    // A figure is 23 pixels high in the picture, and its feet are a little below its place
    return max(0, min(place[1] + 4 * pixel, bottom) - max(place[1] - 23 * pixel, top));
}
