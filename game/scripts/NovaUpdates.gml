// Which version this is, and the page that installs a newer one. These are functions of oMenu.
// The page only shows and asks. The program looks for the newest version, loads it, and puts it into its own place when it ends
// (engine/docs/PLATFORMS.md, "Updates").

#macro NovaUpdate_Rows 8
#macro NovaUpdate_Width 318

enum NovaNote { Text, Version, Heading, Point, More } // a line of the notes: More is the rest of a point

// "v2.3.0". A build that is no release has no number and is called "dev".
global.NovaVersion = beyond_version();
if (global.NovaVersion != "dev") global.NovaVersion = "v" + global.NovaVersion;

// Small beside the hints of the title and of the main menu
function NovaVersion_Draw(px, py, alpha, color) {
    draw_set_alpha(alpha);
    draw_set_font(global.MenuFont_Innactive);
    draw_set_halign(fa_left);
    draw_set_valign(fa_middle);
    draw_set_color(color);
    draw_text_transformed(px, py, global.NovaVersion, 0.75, 0.75, 0);
    draw_set_valign(fa_top);
    draw_set_color(c_white);
    draw_set_alpha(1);
}

// `now` is what the program says: state, message, percent, installed, available, notes
function NovaUpdate_State() { return {open: false, page: 0, notes: "", pages: [[]], now: beyond_update_state()}; }

function NovaUpdate_Open() {
    Update.open = true;
    Update.page = 0;
    beyond_update("check");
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
        NovaUpdate_WrapNotes();
        var turn = (input_check_pressed("nova_bag_next") || input_check_pressed("right")) - (input_check_pressed("nova_bag_previous") || input_check_pressed("left"));
        Update.page = clamp(Update.page + turn, 0, NovaUpdate_Pages() - 1);
    }
    if (!input_check_pressed("menu_input")) return;
    if (state == "available") beyond_update("install");
    else if (state != "checking" && state != "downloading") beyond_update("check");
    input_clear_momentary(true);
}

// Breaks the release notes into pages of lines
function NovaUpdate_WrapNotes() {
    var notes = Update.now.notes;
    if (notes == "") notes = "No release notes were provided.";
    if (notes == Update.notes) return;
    NovaUI_Init();
    Update.notes = notes;
    Update.pages = NovaUpdate_Arrange(NovaUpdate_ReadNotes(notes));
    Update.page = 0;
}

// A line begins with # if it is the number of a version, with ## if it is a heading, and with - if it is a point of a list.
// Answers {text, kind} for every line of the page
function NovaUpdate_ReadNotes(notes) {
    var lines = [];
    var parts = string_split(notes, "\n");
    for (var i = 0; i < array_length(parts); i++) {
        var text = parts[i];
        var kind = NovaNote.Text;
        switch (string_copy(text, 1, string_pos(" ", text))) {
            case "# ": kind = NovaNote.Version; break;
            case "## ": kind = NovaNote.Heading; break;
            case "- ": kind = NovaNote.Point; break;
        }
        if (kind != NovaNote.Text) text = string_delete(text, 1, string_pos(" ", text));
        text = string_replace_all(string_replace_all(text, "{", "("), "}", ")"); // curly brackets mark words in our own texts
        if (text == "") {
            var last = array_length(lines) - 1;
            if (last >= 0 && lines[last].text != "" && NovaUpdate_RowsBelow(lines[last]) == 0) array_push(lines, {text: "", kind: NovaNote.Text});
            continue;
        }
        if (NovaUpdate_StandsApart(lines, kind)) array_push(lines, {text: "", kind: NovaNote.Text});
        var rows = NovaUI_Lines(text, NovaUpdate_Width - (kind == NovaNote.Point ? 11 : 0), NovaUpdate_SizeOf(kind));
        for (var row = 0; row < array_length(rows); row++) array_push(lines, {text: rows[row], kind: kind == NovaNote.Point && row > 0 ? NovaNote.More : kind});
    }
    return lines;
}

function NovaUpdate_SizeOf(kind) { return kind == NovaNote.Version || kind == NovaNote.Heading ? 1.05 : 0.92; }

// Versions and headings have an empty line above them, only the first heading stands right below its version
function NovaUpdate_StandsApart(lines, kind) {
    if (array_length(lines) == 0 || (kind != NovaNote.Version && kind != NovaNote.Heading)) return false;
    var last = lines[array_length(lines) - 1];
    return last.text != "" && last.kind != NovaNote.Version;
}

// How many more rows have to fit on the page of a line. No heading stands alone at the end of one
function NovaUpdate_RowsBelow(line) { return line.kind == NovaNote.Version ? 2 : (line.kind == NovaNote.Heading ? 1 : 0); }

// A page never begins with an empty line
function NovaUpdate_Arrange(lines) {
    var pages = [[]];
    for (var i = 0; i < array_length(lines); i++) {
        var page = pages[array_length(pages) - 1];
        var rows = array_length(page);
        if (rows == 0 && lines[i].text == "") continue;
        if (rows >= NovaUpdate_Rows - NovaUpdate_RowsBelow(lines[i])) {
            if (lines[i].text == "") continue;
            page = [];
            array_push(pages, page);
        }
        array_push(page, lines[i]);
    }
    return pages;
}

function NovaUpdate_Draw() {
    Update.now = beyond_update_state(); // it may have answered since the step
    var state = Update.now.state;
    var menu = NovaMenu_Layout();
    var left = menu.left + 16;
    var right = menu.right - 16;
    NovaMenu_Heading("Updates");
    NovaUI_Panel(menu.left, menu.top, menu.width, 40);
    var available = Update.now.available;
    var py = menu.top + (available == "" ? 13 : 6);
    NovaUI_Text(left, py, "Installed", 0.9, NovaQuiet);
    NovaUI_Text(left + 56, py - 1, Update.now.installed, 1, c_white);
    if (available != "") {
        NovaUI_Text(left, py + 15, "Available", 0.9, NovaQuiet);
        NovaUI_Text(left + 56, py + 14, available, 1, NovaGold);
    }
    // The program says something here where it cannot install a version by itself
    var opens_page = state == "available" && Update.now.message != "";
    if (opens_page) {
        var said = NovaUI_Lines(Update.now.message, 130, 0.9);
        for (var i = 0; i < min(2, array_length(said)); i++) NovaUI_Text(right, menu.top + 6 + i * 15, said[i], 0.9, NovaCream, 1);
    } else if (state == "available") {
        NovaUI_Text(right, menu.top + 6, "Restarts to install.", 0.9, NovaCream, 1);
        NovaUI_Text(right, menu.top + 21, "Your saves stay.", 0.9, NovaCream, 1);
    }

    var top = menu.top + 48;
    NovaUI_Panel(menu.left, top, menu.width, menu.bottom - top);
    if (state == "available") NovaUpdate_DrawNotes(left, right, top + 7);
    else NovaUpdate_DrawState(left, right, top);

    var prompts = [];
    if (state == "available") array_push(prompts, NovaHint_Select(opens_page ? "Open page" : "Install"));
    else if (state == "current" || state == "error") array_push(prompts, NovaHint_Select("Check again"));
    NovaMenu_Hints(prompts);
}

function NovaUpdate_DrawNotes(left, right, py) {
    NovaUpdate_WrapNotes();
    NovaUI_Text(left, py, "What's new", 1.1, NovaGold);
    var pages = NovaUpdate_Pages();
    if (pages > 1) {
        var next = NovaBinding("nova_bag_next");
        var px = right - NovaUI_GlyphWidth(next, 15);
        NovaUI_Glyph(next, px, py + 8, 15);
        NovaUI_Text(px - 22, py + 1, string(Update.page + 1) + " / " + string(pages), 0.9, NovaCream, 0.5);
        var previous = NovaBinding("nova_bag_previous");
        NovaUI_Glyph(previous, px - 44 - NovaUI_GlyphWidth(previous, 15), py + 8, 15);
    }
    var lines = Update.pages[Update.page];
    for (var row = 0; row < array_length(lines); row++) {
        var line = lines[row];
        var line_y = py + 19 + row * 15.7;
        var indent = line.kind == NovaNote.Point || line.kind == NovaNote.More ? 11 : 0;
        if (line.kind == NovaNote.Point) NovaUI_Fill(left + 1.5, line_y + 5, 4.5, 4.5, NovaGold, 0.9, 2.25);
        var color = line.kind == NovaNote.Version ? NovaGold : (line.kind == NovaNote.Heading ? c_white : NovaCream);
        var size = NovaUpdate_SizeOf(line.kind);
        NovaUI_Text(left + indent, line_y + (1 - size) * 7.5, line.text, size, color);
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
        NovaUI_Text(200, py + 13, string(percent) + "%", 1, NovaGold, 0.5);
    } else if (busy) {
        // Three small lights, one after the other
        for (var i = 0; i < 3; i++) NovaUI_Fill(200 + (i - 1) * 14 - 3, py + 2, 6, 6, NovaGold, 0.25 + 0.75 * max(0, sin(current_time / 260 - i * 0.9)), 3);
    }
}
