// The author's credits for Dungeons of Infinity, through his farewell with all nine heroes.
// The book turns with L and R. Beyond has a page of its own after the original game.

enum NovaCreditSide { Left, Right, Both }

// The book names each tool. About thanks the people who made it.
function NovaCredits_Sources() {
    var tiledName = "Thorbjorn Lindeijer", juju = "Juju Adams", alynne = "Alynne Keith", xzipName = "XGASoft";
    return [{side: NovaCreditSide.Left, heading: [Say("menus.credits.art")], names: ["Nintendo"]},
        {side: NovaCreditSide.Left, heading: [Say("menus.credits.manual")], names: ["Calico Stonewolf"]},
        {side: NovaCreditSide.Right, heading: [Say("menus.credits.tools")], names: [tiledName],
            lines: ["Gamemaker Studio 2", "Tiled Editor", Say("menus.credits.tiled", {name: tiledName})]},
        {side: NovaCreditSide.Right, heading: [Say("menus.credits.libraries")], names: [juju, alynne, xzipName],
            lines: [Say("menus.credits.input", {name: juju}), "& " + alynne, Say("menus.credits.xzip", {name: xzipName})]}];
}

// About and the book share the names. A community stands above the three columns of its page.
global.NovaCredits = [
    [{side: NovaCreditSide.Left, heading: [Say("menus.credits.original")], intro: ["The Legend of Zelda:", "A Link to the Past", Say("menus.credits.nintendo")],
        names: ["Hiroshi Yamauchi", "Shigeru Miyamoto", "Takashi Tezuka", "Koji Kondo"], closing: [Say("menus.credits.more")]},
        {side: NovaCreditSide.Right, heading: ["The Legend of Zelda:", "Dungeons of Infinity"], intro: [Say("menus.credits.made")], names: ["Justin Bohemier"]}],
    NovaCredits_Sources(),
    [{side: NovaCreditSide.Both, heading: [Say("menus.credits.assets")], community: "ALTTP Randomizer Community", names: ["Justin Bohemier", "Riley O'Neail", "Errors", "Triston Tracy",
        "Glasus", "Castle", "Void42", "DJvenom", "ChaosMiles07", "IvyIvee", "Jamie Brownhill", "MalibuDarby", "Sascha Naderer", "Valenberg", "Havi Averilla Xavier",
        "Cheyenne Lysohirka", "Kyrise", "Deon", "Derekfcc"]}],
    [{side: NovaCreditSide.Both, heading: [Say("menus.credits.thanks")], community: Say("menus.credits.discord"), names: ["Riley O'Neail", "Shallow", "Nikose", "Triston Tracy", "Castle", "Errors",
        "Void42", "Charade", "Murder Who", "Xeonon", "Kim09", "TacoPete", "MATrethewey", "Mothula", "Lostflake", "ToDeleteAGeek", "Haru Zulux", "Brody Nekwinda",
        "Cheyenne Lysohirka", "Stephane Normandeau", "Dan Joseph"]}],
    [{side: NovaCreditSide.Both, heading: [Say("menus.credits.goodbye.1"), Say("menus.credits.goodbye.2")], names: ["Justin Bohemier 2024", "discord.gg/doi"]}]
];

// Who translated Beyond, as their files say it (docs/TRANSLATING.md).
function NovaCredits_Translators() {
    var languages = beyond_languages(), names = [];
    for (var i = 0; i < array_length(languages); i++) {
        if (languages[i].by != "") array_push(names, Say("menus.credits.translation.by", {language: languages[i].name, names: languages[i].by}));
    }
    return names;
}
global.NovaCreditsBeyond = NovaCredits_Translators();

function NovaCredits_Pages() { return array_length(global.NovaCredits) + 1; }

// Begin with Special Thanks. Read back through the groups, in the author's order within each.
// Each name appears once here, even when the book credits someone for several things.
function NovaCredits_Rows(width, size) {
    var rows = [], row = [], wide = 0, seen = [];
    for (var page = array_length(global.NovaCredits) - 2; page >= 0; page--) {
        var groups = global.NovaCredits[page];
        for (var g = 0; g < array_length(groups); g++) {
            var group = groups[g], names = group.names;
            if (group[$ "community"] != undefined) names = array_concat([group.community], names);
            for (var i = 0; i < array_length(names); i++) {
                var name = names[i];
                if (array_contains(seen, name)) continue;
                array_push(seen, name);
                var span = NovaUI_TextWidth(name, size);
                if (wide > 0 && wide + 16 + span > width) {
                    array_push(rows, row);
                    row = [];
                    wide = 0;
                }
                array_push(row, name);
                wide += (wide > 0 ? 16 : 0) + span;
            }
        }
    }
    if (wide > 0) array_push(rows, row);
    return rows;
}

// Only the names fade. Credits itself waits for a button on every page.
function NovaCredits_Thanks(state, top, height, width) {
    var size = 0.96, key = beyond_language() + string(global.NovaUI.lettering);
    if (state.roll == undefined || state.roll.key != key) {
        state.roll = {key: key, rows: NovaCredits_Rows(width, size), start: current_time};
    }
    var roll = state.roll, time = (current_time - roll.start) / 4200;
    var names = roll.rows[floor(time) mod array_length(roll.rows)];
    var alpha = min(1, (1 - frac(time)) * 24, time < 1 ? 1 : frac(time) * 24);
    var title = Say("options.about.thanks"), source = Say("options.about", {version: VERSION});
    var middle = top + height / 2, step = clamp((height - 19) / 2, 15, 19);
    var title_size = NovaUI_Fitting(title, width, 1.04);
    var line = (width - NovaUI_TextWidth(title, title_size)) / 2 - 7;
    if (line > 12) {
        NovaUI_Line(200 - width / 2, middle - step, line, 0.8, NovaGold);
        NovaUI_Line(200 + width / 2 - line, middle - step, line, 0.8, NovaGold);
    }
    NovaUI_Text(200, middle - step - 7.5 * title_size, title, title_size, NovaGold, 0.5);
    var wide = (array_length(names) - 1) * 16;
    for (var i = 0; i < array_length(names); i++) wide += NovaUI_TextWidth(names[i], size);
    var px = 200 - min(wide, width) / 2;
    for (var i = 0; i < array_length(names); i++) {
        if (i > 0) NovaUI_Fill(px - 10, middle - 2, 4, 4, NovaGold, 0.85 * alpha, 2);
        px = NovaUI_Text(px, middle - 7, names[i], NovaUI_Fitting(names[i], width, size), NovaCream, 0, alpha) + 16;
    }
    NovaUI_Text(200, middle + step - 6, source, NovaUI_Fitting(source, width, 0.85), NovaQuiet, 0.5);
}

function NovaCredits_Draw() {
    var menu = NovaMenu_Layout();
    NovaMenu_Heading([Say("menus.options"), Say("options.credits")]);
    NovaUI_Panel(menu.left, menu.top, menu.width, menu.height);
    if (CreditPage == array_length(global.NovaCredits)) NovaCredits_DrawBeyond();
    else NovaCredits_DrawOriginal(global.NovaCredits[CreditPage], menu);

    var middle = menu.bottom - 11;
    var previous = NovaPage_Binding("nova_bag_previous");
    NovaUI_Glyph(previous, 200 - 24 - NovaUI_GlyphWidth(previous, NovaHint_Size()), middle, NovaHint_Size(), CreditPage > 0 ? 1 : 0.35);
    NovaUI_Text(200, middle - 7, string(CreditPage + 1) + " / " + string(NovaCredits_Pages()), 0.9, NovaQuiet, 0.5);
    NovaUI_Glyph(NovaPage_Binding("nova_bag_next"), 224, middle, NovaHint_Size(), CreditPage < NovaCredits_Pages() - 1 ? 1 : 0.35);
    NovaTap_Turn(200 - 24 - NovaHint_Size(), 224, middle);
    NovaMenu_Hints([]);
}

function NovaCredits_DrawOriginal(groups, menu) {
    if (CreditPage == array_length(global.NovaCredits) - 1) NovaCredits_DrawFarewell(groups[0]);
    else if (groups[0].side == NovaCreditSide.Both) NovaCredits_DrawList(groups[0]);
    else {
        NovaUI_Fill(200, menu.top + 14, 0.6, menu.height - 50, NovaGold, 0.25);
        var py = [menu.top + 14, menu.top + 14];
        for (var i = 0; i < array_length(groups); i++) {
            var side = groups[i].side;
            py[side] = NovaCredits_DrawGroup(groups[i], side == NovaCreditSide.Left ? 114 : 286, py[side]) + 14;
        }
        // The author's own hero below his name
        if (CreditPage == 0) {
            NovaStage_Draw(286, 166, 84, 25, 4, 0, 0, 42);
            NovaStage_Beam(286, 104, 166, 62, 0.8, 5);
            NovaOptions_DrawHero(LinkCharacter.Link, NovaPose.Down, 286, 168, 1.5);
        }
    }
}

function NovaCredits_DrawHeading(lines, px, py) {
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(px, py + i * 15, lines[i], NovaUI_Fitting(lines[i], px == 200 ? 320 : 156, 1.05), NovaGold, 0.5);
    py += array_length(lines) * 15;
    NovaUI_Line(px - 55, py + 3, 110, 0.6, NovaGold);
    return py + 9;
}

// Answers where it ends
function NovaCredits_DrawGroup(group, px, py) {
    py = NovaCredits_DrawHeading(group.heading, px, py);
    var lines = group[$ "lines"] ?? array_concat(group[$ "intro"] ?? [], group.names, group[$ "closing"] ?? []);
    for (var i = 0; i < array_length(lines); i++) {
        NovaUI_Text(px, py, lines[i], NovaUI_Fitting(lines[i], 156, 0.95), NovaCream, 0.5);
        py += 15.5;
    }
    return py;
}

function NovaCredits_DrawList(group) {
    var top = NovaCredits_DrawHeading(group.heading, 200, NovaMenu_Layout().top + 8);
    var community = group[$ "community"];
    if (community != undefined) {
        NovaUI_Text(200, top, community, NovaUI_Fitting(community, 320, 1), NovaCream, 0.5);
        top += 20;
    }
    NovaCredits_DrawNames(group.names, top, 3);
}

function NovaCredits_DrawNames(names, top, columns) {
    var count = array_length(names), rows = ceil(count / columns), width = 333 / columns;
    var step = min(19, (NovaMenu_Layout().bottom - 32 - top) / rows);
    for (var i = 0; i < count; i++) {
        var px = 200 + ((i div rows) - (columns - 1) / 2) * width;
        NovaUI_Text(px, top + (i mod rows) * step, names[i], NovaUI_Fitting(names[i], width - 3, 0.95), NovaCream, 0.5);
    }
}

function NovaCredits_DrawBeyond() {
    var count = array_length(global.NovaCreditsBeyond);
    var top = NovaMenu_Layout().top + (count > 5 ? 7 : 20);
    top = NovaCredits_DrawHeading(["Dungeons of Infinity and Beyond"], 200, top);
    var thanks = Say("menus.credits.github");
    NovaUI_Text(200, top, thanks, NovaUI_Fitting(thanks, 320, 1), NovaCream, 0.5);
    if (count == 0) return;
    top = NovaCredits_DrawHeading([Say("menus.credits.translation")], 200, top + (count > 5 ? 19 : 35));
    NovaCredits_DrawNames(global.NovaCreditsBeyond, top, ceil(count / 6));
}

// All of them take their leave. One after the other turns around once
function NovaCredits_DrawFarewell(group) {
    var top = NovaMenu_Layout().top;
    NovaUI_Text(200, top + 14, group.heading[0], 1.15, NovaGold, 0.5);
    NovaUI_Text(200, top + 32, group.heading[1], 1.15, NovaGold, 0.5);
    NovaStage_Draw(200, 124, 318, 44, 4, 0, 4, 160);
    NovaStage_Beam(200, top + 48, 126, 250, 0.9, 11);
    var turning = (current_time / 420) mod 60;
    // From the back to the front, so that nobody in front is covered
    for (var away = 4; away >= 0; away--) {
        for (var side = -1; side <= 1; side += 2) {
            if (away == 0 && side > 0) break;
            var character = away == 0 ? 0 : away * 2 - (side < 0 ? 1 : 0);
            var turn = floor(turning - character * 5);
            var px = 200 + side * away * 33.5;
            var ground = 133 - away * away * 0.75;
            var pose = turn >= 0 && turn < 4 ? turn : NovaPose.Down;
            NovaFigure_Ground(px, ground - 1, 19);
            NovaFigure_Draw(character, pose, px, ground, 1.32);
        }
    }
    NovaUI_Text(200, 162, group.names[0], 1, NovaCream, 0.5);
    NovaUI_Text(200, 178, group.names[1], 0.95, NovaQuiet, 0.5);
}
