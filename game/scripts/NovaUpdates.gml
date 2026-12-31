// Which version this is, and the page that installs a newer one. These are functions of oMenu.
// The page only shows and asks. The program looks for the newest version, loads it, and puts it into its own place when it ends
// (engine/docs/PLATFORMS.md, "Updates").

#macro NovaUpdate_Rows 8
#macro NovaUpdate_Width 318

// A line of the notes. A heading goes for all smaller ones after it: a version, a part of its notes, a thing in there
enum NovaNote { Text, Version, Part, Heading, Point }

// "v3.0.0", or "v3.0.0-beta.2" on the way there. A build that is no release has no number and is called "dev".
global.NovaVersion = beyond_version();
if (global.NovaVersion != "dev") global.NovaVersion = "v" + global.NovaVersion;

// `now` is what the program says: state, message, percent, installed, available, preview, notes, can_replace
function NovaUpdate_State() {
    var now = beyond_update_state();
    ini_open("options.ini");
    var day = ini_read_real("Updates", "LastCheck", -1), read = ini_read_string("Updates", "Read", "");
    // A restart on the same day must neither ask again nor lose an unread notice.
    var same = ini_read_string("Updates", "Installed", "") == now.installed && day == floor(date_current_datetime());
    var notice = same && now.can_replace && global.NovaCheckUpdates ? ini_read_string("Updates", "Unread", "") : "";
    ini_close();
    return {open: false, page: 0, notes: "", pages: [[]], now: now, last_check: day, read_version: read,
        watching: now.state == "checking" || now.state == "available", notice: notice};
}

// One quiet request per local calendar day. The normal updater chooses releases and files.
// Keep its answer until the player opens the notes. Never ask it to install anything here.
function NovaUpdate_Notice() {
    if (!Update.now.can_replace || !global.NovaCheckUpdates) {
        Update.notice = "";
        if (Update.watching) beyond_update("cancel");
        Update.watching = false;
        return;
    }
    if (Update.watching) {
        var now = beyond_update_state();
        if (now.state == "checking") return;
        Update.watching = false;
        Update.notice = now.state == "available" && now.available != Update.read_version ? now.available : "";
        if (Update.notice != "") NovaOption_Write("Updates", "Unread", Update.notice);
    }
    if (Page != "home") return;
    var today = floor(date_current_datetime());
    if (Update.last_check == today) return;
    Update.last_check = today;
    ini_open("options.ini");
    ini_write_real("Updates", "LastCheck", today);
    ini_write_string("Updates", "Installed", Update.now.installed);
    ini_key_delete("Updates", "Unread");
    ini_close();
    Update.watching = true;
    Update.notice = "";
    beyond_update("check");
}

function NovaUpdate_Open() {
    Update.open = true;
    Update.page = 0;
    Update.now = beyond_update_state();
    Update.watching = false;
    if (Update.now.state != "checking" && Update.now.state != "available") beyond_update("check");
    input_clear_momentary(true);
}

function NovaUpdate_Pages() { return array_length(Update.pages); }

function NovaUpdate_Step(close) {
    if (close) {
        beyond_update("cancel");
        Update.open = false;
        input_clear_momentary(true);
        return;
    }
    Update.now = beyond_update_state();
    var state = Update.now.state;
    if (state == "ready") {
        beyond_update("restart");
        game_end();
        return;
    }
    if (state == "available") {
        if (Update.notice != "") NovaOption_Forget("Updates", "Unread");
        Update.notice = "";
        if (Update.now.can_replace && global.NovaCheckUpdates && Update.read_version != Update.now.available) {
            Update.read_version = Update.now.available;
            NovaOption_Write("Updates", "Read", Update.read_version);
        }
        NovaUpdate_WrapNotes();
        var turn = clamp(NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous") + NovaWay().x, -1, 1);
        Update.page = clamp(Update.page + turn, 0, NovaUpdate_Pages() - 1);
    }
    if (!NovaConfirmPressed()) return;
    if (state == "available") beyond_update("install");
    else if (state != "checking" && state != "downloading") beyond_update("check");
    input_clear_momentary(true);
}

// Breaks the release notes into pages of lines
function NovaUpdate_WrapNotes() {
    var notes = Update.now.notes;
    if (notes == "") notes = Say("menus.updates.no_notes");
    if (notes == Update.notes && Update[$ "lettering"] == global.NovaMenuText) return;
    NovaUI_Init();
    Update.notes = notes;
    Update.lettering = global.NovaMenuText;
    // The step can break the lines before the first drawing of the page.
    var before = global.NovaUI.lettering;
    global.NovaUI.lettering = global.NovaMenuText;
    Update.pages = NovaUpdate_Arrange(NovaUpdate_ReadNotes(notes));
    global.NovaUI.lettering = before;
    Update.page = 0;
}

// Answers {kind, gap, rows} for every line of the notes: whether an empty row comes before it, and its text in rows of the page
function NovaUpdate_ReadNotes(notes) {
    var lines = [];
    var gap = false;
    var parts = string_split(notes, "\n");
    for (var i = 0; i < array_length(parts); i++) {
        var text = parts[i];
        var kind = NovaUpdate_KindOf(string_copy(text, 1, string_pos(" ", text)));
        if (kind != NovaNote.Text) text = string_delete(text, 1, string_pos(" ", text));
        text = string_replace_all(string_replace_all(text, "{", "("), "}", ")"); // curly brackets mark words in our own texts
        if (text == "") {
            gap = true;
            continue;
        }
        var rows = NovaUI_Lines(text, NovaUpdate_Width - NovaUpdate_IndentOf(kind), NovaUpdate_SizeOf(kind));
        array_push(lines, {kind: kind, gap: NovaUpdate_HasGap(lines, kind, gap), rows: rows});
        gap = false;
    }
    return lines;
}

// The sign that a line begins with (engine/app/plain_text.h)
function NovaUpdate_KindOf(sign) {
    switch (sign) {
        case "# ": return NovaNote.Version;
        case "## ": return NovaNote.Part;
        case "### ": return NovaNote.Heading;
        case "- ": return NovaNote.Point;
    }
    return NovaNote.Text;
}

function NovaUpdate_IsHeading(kind) { return kind >= NovaNote.Version && kind <= NovaNote.Heading; }
function NovaUpdate_IndentOf(kind) { return kind == NovaNote.Point ? 11 : 0; }
function NovaUpdate_SizeOf(kind) { return kind == NovaNote.Version || kind == NovaNote.Part ? 1.05 : (kind == NovaNote.Heading ? 1 : 0.92); }

// Where the notes have a gap and above every heading, but not below a heading: what it names stands right under it, also a smaller heading
function NovaUpdate_HasGap(lines, kind, gap) {
    if (array_length(lines) == 0) return false;
    var last = lines[array_length(lines) - 1].kind;
    if (NovaUpdate_IsHeading(last)) return NovaUpdate_IsHeading(kind) && kind <= last;
    return gap || NovaUpdate_IsHeading(kind);
}

// The pages with their rows {text, kind, first}. None begins with an empty row or ends with a heading, and a line that has room on one page
// is not torn
function NovaUpdate_Arrange(lines) {
    var pages = [[]];
    for (var i = 0; i < array_length(lines); i++) {
        var line = lines[i];
        var page = pages[array_length(pages) - 1];
        var below = i > 0 && NovaUpdate_IsHeading(lines[i - 1].kind);
        var needed = array_length(page) + line.gap + (below ? 1 : NovaUpdate_RowsTogether(lines, i));
        if (array_length(page) > 0 && needed > NovaUpdate_Rows) {
            page = [];
            array_push(pages, page);
        }
        if (line.gap && array_length(page) > 0) array_push(page, {text: "", kind: NovaNote.Text, first: true});
        for (var row = 0; row < array_length(line.rows); row++) {
            if (array_length(page) == NovaUpdate_Rows) {
                page = [];
                array_push(pages, page);
            }
            array_push(page, {text: line.rows[row], kind: line.kind, first: row == 0});
        }
    }
    return pages;
}

// How many rows a line has together with what it names: a heading with all smaller ones below it and the first line that is none
function NovaUpdate_RowsTogether(lines, first) {
    var rows = array_length(lines[first].rows);
    for (var i = first; i < array_length(lines) - 1 && NovaUpdate_IsHeading(lines[i].kind); i++) rows += lines[i + 1].gap + array_length(lines[i + 1].rows);
    return rows;
}

function NovaUpdate_Draw() {
    Update.now = beyond_update_state(); // it may have answered since the step
    var state = Update.now.state;
    var menu = NovaMenu_Layout();
    var left = menu.left + 16;
    var right = menu.right - 16;
    NovaMenu_Heading(Say("menus.updates.title"));
    NovaUI_Panel(menu.left, menu.top, menu.width, 40);
    var available = Update.now.available;
    var py = menu.top + (available == "" ? 13 : 6);
    NovaUpdate_DrawVersion(left, py, Say("menus.updates.installed"), Update.now.installed, string_pos("-", Update.now.installed) > 0, c_white);
    if (available != "") NovaUpdate_DrawVersion(left, py + 15, Say("menus.updates.available"), available, Update.now.preview, NovaGold);
    // The program says something here where it cannot install a version by itself
    var opens_page = state == "available" && Update.now.message != "";
    if (opens_page) {
        var said = NovaUI_Lines(Update.now.message, 130, 0.9);
        for (var i = 0; i < min(2, array_length(said)); i++) NovaUI_Text(right, menu.top + 6 + i * 15, said[i], 0.9, NovaCream, 1);
    } else if (state == "available") {
        NovaUI_Text(right, menu.top + 6, Say("menus.updates.restarts"), 0.9, NovaCream, 1);
        NovaUI_Text(right, menu.top + 21, Say("menus.updates.saves"), 0.9, NovaCream, 1);
    }

    var top = menu.top + 48;
    NovaUI_Panel(menu.left, top, menu.width, menu.bottom - top);
    if (state == "available") NovaUpdate_DrawNotes(left, right, top + 7);
    else NovaUpdate_DrawState(left, right, top);

    var prompts = [];
    if (state == "available") array_push(prompts, NovaHint_Select(opens_page ? Say("menus.updates.do.open") : Say("menus.updates.do.install")));
    else if (state == "current" || state == "error") array_push(prompts, NovaHint_Select(state == "error" ? Say("menus.updates.do.retry") : Say("menus.updates.do.check")));
    NovaMenu_Hints(prompts);
}

// One on the way to a release says so behind its number
function NovaUpdate_DrawVersion(px, py, name, number, preview, color) {
    NovaUI_Text(px, py, name, 0.9, NovaQuiet);
    px += max(56, 6 + 0.9 * max(NovaUI_TextWidth(Say("menus.updates.installed")), NovaUI_TextWidth(Say("menus.updates.available"))));
    NovaUI_Text(px, py - 1, number, 1, color);
    if (preview) NovaUI_Text(px + NovaUI_TextWidth(number) + 8, py, Say("menus.updates.preview"), 0.9, NovaQuiet);
}

function NovaUpdate_DrawNotes(left, right, py) {
    NovaUpdate_WrapNotes();
    NovaUI_Text(left, py, Say("menus.updates.news"), 1.1, NovaGold);
    var pages = NovaUpdate_Pages();
    if (pages > 1) {
        var next = NovaPage_Binding("nova_bag_next");
        var px = right - NovaUI_GlyphWidth(next, NovaHint_Size());
        NovaUI_Glyph(next, px, py + 8, NovaHint_Size());
        NovaUI_Text(px - 22, py + 1, string(Update.page + 1) + " / " + string(pages), 0.9, NovaCream, 0.5);
        var previous = NovaPage_Binding("nova_bag_previous");
        NovaUI_Glyph(previous, px - 44 - NovaUI_GlyphWidth(previous, NovaHint_Size()), py + 8, NovaHint_Size());
        NovaTap_Turn(px - 44 - NovaHint_Size(), px, py + 8);
    }
    var rows = Update.pages[Update.page];
    for (var i = 0; i < array_length(rows); i++) {
        var row = rows[i];
        var row_y = py + 19 + i * 15.7;
        if (row.kind == NovaNote.Point && row.first) NovaUI_Fill(left + 1.5, row_y + 5, 4.5, 4.5, NovaGold, 0.9, 2.25);
        var color = row.kind == NovaNote.Version ? NovaGold : (NovaUpdate_IsHeading(row.kind) ? c_white : NovaCream);
        var size = NovaUI_Fitting(row.text, right - left - NovaUpdate_IndentOf(row.kind), NovaUpdate_SizeOf(row.kind));
        var after = NovaUI_Text(left + NovaUpdate_IndentOf(row.kind), row_y + (1 - size) * 7.5, row.text, size, color) + 8;
        if (row.kind == NovaNote.Part && after < right) NovaUI_Fill(after, row_y + 8, right - after, 0.6, NovaGold, 0.4);
    }
}

// What is going on, over the chest with the update: a search, a download with its bar, or the result
function NovaUpdate_DrawState(left, right, top) {
    var state = Update.now.state;
    var busy = state == "checking" || state == "downloading" || state == "ready";
    var percent = state == "downloading" ? Update.now.percent : -1;
    var failed = state == "error";
    NovaStage_Draw(200, top + 122, 104, 31, 4, 0, 0, 52);
    NovaStage_Beam(200, top + 58, top + 125, 78, failed ? 0.3 : 1, 6);
    NovaOptions_DrawThing(sItem_Treasure, 0, 200, top + 122, 1.9, failed ? #80788C : c_white);

    var lines = NovaUI_Lines(Update.now.message, right - left - 20, 1.1);
    var py = top + (percent >= 0 ? 20 : 34) - array_length(lines) * 9;
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(200, py + i * 18, lines[i], 1.1, failed ? NovaKeyWord : c_white, 0.5);
    py += array_length(lines) * 18 + 10;
    if (percent >= 0) {
        NovaUI_Bar(90, py, 220, 8, percent / 100);
        NovaUI_Text(200, py + 13, Say("system.form.percent", {number: percent}), 1, NovaGold, 0.5);
    } else if (busy) {
        // Three small lights, one after the other
        for (var i = 0; i < 3; i++) NovaUI_Fill(200 + (i - 1) * 14 - 3, py + 2, 6, 6, NovaGold, 0.25 + 0.75 * max(0, sin(current_time / 260 - i * 0.9)), 3);
    }
}
