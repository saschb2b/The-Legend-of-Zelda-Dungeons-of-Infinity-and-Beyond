// Messages over the HD-2D picture: what people, signs and the game itself say, on dark glass with the name of who speaks above it.
//
// oDialogueBox goes on deciding everything: which lines stand in it, when the next one comes, what it waits for and which answer is
// chosen. This only reads that. The flat picture shows the box of the game itself (oDialogueBox/Draw_0).
// A page has three lines, as texts are broken for that. A line is written as soon as the game has uncovered it, one in four steps.
// Who speaks and which words stand out: NovaMessageText.gml. The picture of what it is about: NovaFind.gml. The functions belong to
// oRender, and to oMenu for the only message of the main menu. Both keep it in `Message`.

#macro NovaMessageLine 160   // the longest line in our letters, as the game breaks them

function NovaMessage_New() {
    return {motion: NovaUI_NewMotion(), time: current_time, box: noone, speaker: noone, script: -1, uncovered: 0,
        rows: [], per_page: 3, most_rows: 1, names: [], name: "", page: 0, page_rows: 0, find: undefined, leaving: undefined, left: 1,
        choices: [], answers: NovaUI_NewMotion(), cursor: NovaUI_NewCursor(), choice: 0,
        above: false, height: 0, spare: 0, side: 0, wait: 0, goes_on: false};
}

// Whether the box of the game leaves its drawing to this
function NovaMessage_Shows() { return instance_exists(oMenu) || (NovaHD_On() && instance_exists(oRender)); }

function NovaMessage_Draw(layout) {
    var box = noone;
    if (instance_exists(oDialogueBox) && NovaMessage_Shows() && is_array(oDialogueBox.DialogueArray)) {
        // It waits until the way through a door is over
        if (!instance_exists(oCamera) || (oCamera.RoomTransition == NONE && oLink.State != LinkState.AutoMove)) box = oDialogueBox.id;
    }
    var scale = round(layout.world_height / 120 + 0.02) / 2;
    scale = min(scale, layout.world_width / (NovaMessageLine + 44 + (Message.find == undefined ? 0 : NovaFindSide)));
    var height = layout.world_height / scale;
    if (box != noone) NovaMessage_Read(Message, box, height);
    NovaUI_Begin(layout.world_left + layout.world_width / 2, layout.world_top, scale);
    NovaMessage_DrawBox(Message, box, height);
    NovaUI_End();
}

// In the middle of a menu page, whose units end at y = 262
function NovaMessage_DrawMenu() {
    var scale = 1.2;
    var box = instance_exists(oDialogueBox) && is_array(oDialogueBox.DialogueArray) ? oDialogueBox.id : noone;
    if (box != noone) NovaMessage_Read(Message, box, 180 / scale);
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
    var tall = 20 + max(message.page_rows, 1.5) * 15 - 4 + (asks ? 23 : 0);
    message.spare = message.find == undefined ? 0 : max(0, 52 - tall);
    tall += message.spare;
    var follow = message.motion.part < 0.5 || message.height == 0 ? 1 : 1 - power(0.72, passed);
    message.height = lerp(message.height, tall, follow);
    message.side = lerp(message.side, message.find == undefined ? 0 : NovaFindSide, follow);
    var width = NovaMessageLine + 34 + message.side;
    var top = message.above ? 24 : height * 0.907 - message.height;
    top += (message.above ? -4 : 4) * (1 - part);
    NovaUI_Panel(-width / 2, top, width, message.height);

    // The page that goes, and the lines of the one that comes. The glass is there before the first letter
    message.left = min(1, message.left + passed / 5);
    var name = message.left < 0.7 ? message.leaving.name : message.name;
    if (name != "") NovaMessage_DrawName(-width / 2 + 12, top, name);
    var middle = top + message.height / 2;
    if (message.left < 1 && message.leaving.find != message.find) NovaFind_Draw(message.leaving.find, 31 - width / 2, middle, 1 - message.left);
    NovaFind_Draw(message.find, 31 - width / 2, middle, 1, message.motion.part >= 0.4);
    var text_x = (message.side - NovaMessageLine) / 2;
    if (message.left < 1) NovaMessage_DrawPage(message.leaving, message.leaving.page, text_x, top - 3 * message.left, 1 - message.left, 0);
    var written = NovaMessage_DrawPage(message, message.page, text_x, top, 1, message.motion.part < 0.4 ? 0 : passed);

    var ready = message.wait == DialogueBoxStatus.Input;
    var answers = NovaUI_Move(message.answers, ready || (asks && message.uncovered >= 48), 5);
    if (asks) NovaMessage_DrawChoices(message, message.side / 2, top + message.height - 26, answers);
    else if (written && message.wait == DialogueBoxStatus.NextLineWait && box != noone) {
        var edge = top + message.height;
        if (message.goes_on) NovaUI_Arrow(0, edge + 1.7 + 0.8 * sin(current_time / 190), 8.5);
        else NovaUI_DrawLight(-2.3, edge - 3, 4.6, 4.6, 0, 0, NovaGold, NovaGold, 0.45 + 0.2 * sin(current_time / 320), 1);
    }
}

function NovaMessage_DrawName(x, top, name) {
    var width = NovaUI_TextWidth(name, 0.9) + 17;
    NovaUI_Glass(NovaGlass.Name, x, top - 11, width, 15.5);
    NovaUI_Text(x + width / 2, top - 10.6, name, 0.9, NovaGold, 0.5);
}

// Its lines stand in the middle of the box, however many they are. Answers whether all of them are written
function NovaMessage_DrawPage(text, page, left, top, alpha, passed) {
    var rows = text.rows;
    var there = NovaMessage_RowsOf(text, page);
    var first = there.first;
    var count = there.count;
    if (first < 0) return true;
    var written = true;
    var y = top + 8.5 + (max(text.page_rows, 1.5) - count) * 7.5 + text.spare / 2;
    for (var i = first; i < first + count; i++) {
        var row = rows[i];
        if (row.width == 0) continue;
        if ((row.line + 1) * 16 <= text.uncovered) row.shown = min(1, row.shown + passed / 6);
        if (row.shown < 1) written = false;
        if (row.shown <= 0) continue;
        var x = left + (row.middle ? (NovaMessageLine - row.width) / 2 : 0);
        var row_y = y + (i - first) * 15;
        global.NovaUI.written = row.shown >= 1 ? NovaWhole : x + (row.width + 17) * row.shown;
        NovaUI_Runs(x, row_y + (1 - row.size) * 7.5, row.runs, row.size, row.colour, 0, alpha);
        global.NovaUI.written = NovaWhole;
        if (row.price != undefined) NovaPrices_DrawPrice(x + row.width - NovaPrices_Width(row.price, 1), row_y + 7.5, row.price, 1, alpha * row.shown);
    }
    return written;
}

function NovaMessage_DrawChoices(message, middle, y, alpha) {
    if (alpha <= 0) return;
    var labels = message.choices;
    var count = array_length(labels);
    var width = 46;
    for (var i = 0; i < count; i++) width = max(width, NovaUI_TextWidth(labels[i]) + 14);
    var x = middle - (count * width + (count - 1) * 7) / 2;
    for (var i = 0; i < count; i++) NovaUI_Button(x + i * (width + 7), y, width, 17, labels[i], i == message.choice, 1, alpha);
    NovaUI_Cursor(message.cursor, x + message.choice * (width + 7), y, width, 17, alpha);
}

// ---- What the box of the game says

function NovaMessage_Read(message, box, height) {
    // For one step the box has gone on and not read yet what comes, or that it closes: the text stays as it is
    if (message.box == box && box.ScriptNext) return;
    var uncovered = box.SurfaceH - box.SurfaceY;
    if (message.box != box || message.script != box.ScriptPos || uncovered < message.uncovered) NovaMessage_Open(message, box, height);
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
}

// The page on the glass begins to go
function NovaMessage_Leave(message) {
    message.leaving = {rows: message.rows, per_page: message.per_page, page_rows: message.page_rows, uncovered: message.uncovered, page: message.page,
        name: message.name, find: message.find, spare: message.spare};
    message.left = message.motion.part > 0 ? 0 : 1;
}

function NovaMessage_Open(message, box, height) {
    var fresh = message.box != box;
    NovaMessage_Leave(message);
    message.box = box;
    message.script = box.ScriptPos;
    message.choices = [];
    switch (box.ScriptCode) {
        case DBScriptCode.Dialogue_YesNo: message.choices = ["Yes", "No"]; break;
        case DBScriptCode.Dialogue_Buy: message.choices = ["Buy", "Cancel", "Info"]; break;
        case DBScriptCode.Dialogue_ChessEnd: message.choices = ["Cancel", "Quit", "New Game"]; break;
    }
    message.answers = NovaUI_NewMotion();
    message.cursor = NovaUI_NewCursor();
    if (fresh) {
        message.speaker = NovaMessage_SpeakerOf(box);
        message.above = NovaMessage_IsAbove(message.speaker, height);
    }
    message.find = NovaFind_Of(box, message.speaker, message.find);
    if (!NovaFind_ReadOffer(message, box)) NovaMessage_ReadRows(message, box);
    NovaMessage_TurnTo(message, 0);
}

// The box is as high as its fullest page. Only where answers stand below the lines it has no room to spare
function NovaMessage_TurnTo(message, page) {
    var asks = page == array_length(message.names) - 1 && array_length(message.choices) > 0;
    message.page = page;
    message.page_rows = asks ? NovaMessage_RowsOf(message, page).count : message.most_rows;
}

// Below, where the game has it, unless it hides Link or who speaks there and would not above
function NovaMessage_IsAbove(speaker, height) {
    var below = 0;
    var above = 0;
    var tall = 70 * 224 / height;
    var figures = [oLink, speaker];
    for (var i = 0; i < 2; i++) {
        if (!instance_exists(figures[i])) continue;
        var place = NovaHD_Point(figures[i].x, figures[i].y);
        if (abs(place[0] - 128) > 112) continue;
        below += clamp(place[1] + 4 - (203 - tall), 0, 30);
        above += clamp(12 + tall - (place[1] - 26), 0, 30);
    }
    return below > above;
}
