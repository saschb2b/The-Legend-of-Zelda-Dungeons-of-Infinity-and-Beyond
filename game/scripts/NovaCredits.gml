// The people behind the game, from the author's own list. The menu shows them like an open book with a page at each side, turned with
// L and R. The last one has all nine heroes.

enum NovaCreditSide { Left, Right, Both }

// What lies open at once: groups with their side, a heading and names. A group for both sides has three
// columns, and a name there that begins with a space goes on with the one above it
global.NovaCredits = [
    [{side: NovaCreditSide.Left, heading: [Say("menus.credits.original")], names: ["The Legend of Zelda:", "A Link to the Past", Say("menus.credits.nintendo"), "Hiroshi Yamauchi,",
        "Shigeru Miyamoto,", "Takashi Tezuka, Koji Kondo,", Say("menus.credits.more")]},
        {side: NovaCreditSide.Right, heading: ["The Legend of Zelda:", "Dungeons of Infinity"], names: [Say("menus.credits.made"), "Justin Bohemier"]}],
    [{side: NovaCreditSide.Left, heading: [Say("menus.credits.art")], names: ["Nintendo"]},
        {side: NovaCreditSide.Left, heading: [Say("menus.credits.manual")], names: ["Calico Stonewolf"]},
        {side: NovaCreditSide.Right, heading: [Say("menus.credits.tools")], names: ["Gamemaker Studio 2", "Tiled Editor", Say("menus.credits.tiled")]},
        {side: NovaCreditSide.Right, heading: [Say("menus.credits.libraries")], names: [Say("menus.credits.input"), "& Alynne Keith", Say("menus.credits.xzip")]}],
    [{side: NovaCreditSide.Both, heading: [Say("menus.credits.assets")], names: ["ALTTP Randomizer", " Community", "Justin Bohemier", "Riley O'Neail", "Errors", "Triston Tracy",
        "Glasus", "Castle", "Void42", "DJvenom", "ChaosMiles07", "IvyIvee", "Jamie Brownhill", "MalibuDarby", "Sascha Naderer", "Valenberg", "Havi Averilla Xavier",
        "Cheyenne Lysohirka", "Kyrise", "Deon", "Derekfcc"]}],
    [{side: NovaCreditSide.Both, heading: [Say("menus.credits.thanks")], names: [Say("menus.credits.staff"), Say("menus.credits.community"), "Riley O'Neail", "Shallow", "Nikose", "Triston Tracy", "Castle", "Errors",
        "Void42", "Charade", "Murder Who", "Xeonon", "Kim09", "TacoPete", "MATrethewey", "Mothula", "Lostflake", "ToDeleteAGeek", "Haru Zulux", "Brody Nekwinda",
        "Cheyenne Lysohirka", "Stephane Normandeau", "Dan Joseph"]}],
    [{side: NovaCreditSide.Both, heading: [Say("menus.credits.goodbye.1"), Say("menus.credits.goodbye.2")], names: ["Justin Bohemier 2024", "discord.gg/doi"]}]
];

// Who has put the game into other languages, as their files say it (docs/TRANSLATING.md): below the others on the left, or on a page of their own
// if they are more than fit there
function NovaCredits_AddTranslators() {
    var languages = beyond_languages(), names = [];
    for (var i = 0; i < array_length(languages); i++) {
        if (languages[i].by != "") array_push(names, Say("menus.credits.translation.by", {language: languages[i].name, names: languages[i].by}));
    }
    if (array_length(names) == 0) return;
    var heading = [Say("menus.credits.translation")];
    if (array_length(names) < 4) array_push(global.NovaCredits[1], {side: NovaCreditSide.Left, heading: heading, names: names});
    else array_insert(global.NovaCredits, 2, [{side: NovaCreditSide.Both, heading: heading, names: names}]);
}
NovaCredits_AddTranslators();

function NovaCredits_Pages() { return array_length(global.NovaCredits); }

function NovaCredits_Draw() {
    var menu = NovaMenu_Layout();
    NovaMenu_Heading([Say("menus.options"), Say("options.credits")]);
    NovaUI_Panel(menu.left, menu.top, menu.width, menu.height);
    var groups = global.NovaCredits[CreditPage];
    if (CreditPage == NovaCredits_Pages() - 1) NovaCredits_DrawFarewell(groups[0]);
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

    var middle = menu.bottom - 11;
    var previous = NovaPage_Binding("nova_bag_previous");
    NovaUI_Glyph(previous, 200 - 24 - NovaUI_GlyphWidth(previous, NovaHint_Size()), middle, NovaHint_Size(), CreditPage > 0 ? 1 : 0.35);
    NovaUI_Text(200, middle - 7, string(CreditPage + 1) + " / " + string(NovaCredits_Pages()), 0.9, NovaQuiet, 0.5);
    NovaUI_Glyph(NovaPage_Binding("nova_bag_next"), 224, middle, NovaHint_Size(), CreditPage < NovaCredits_Pages() - 1 ? 1 : 0.35);
    NovaTap_Turn(200 - 24 - NovaHint_Size(), 224, middle);
    NovaMenu_Hints([]);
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
    for (var i = 0; i < array_length(group.names); i++) NovaUI_Text(px, py + i * 15.5, group.names[i], NovaUI_Fitting(group.names[i], 156, 0.95), NovaCream, 0.5);
    return py + array_length(group.names) * 15.5;
}

function NovaCredits_DrawList(group) {
    var top = NovaCredits_DrawHeading(group.heading, 200, NovaMenu_Layout().top + 8);
    var count = array_length(group.names);
    var rows = ceil(count / 3);
    var step = min(19, 142 / rows);
    for (var i = 0; i < count; i++) {
        var nearer = NovaCredits_GoesOn(group.names, i + 1) * 3 - NovaCredits_GoesOn(group.names, i) * 3;
        NovaUI_Text(91 + (i div rows) * 109, top + 3 + (i mod rows) * step + nearer, string_trim(group.names[i]), NovaUI_Fitting(string_trim(group.names[i]), 104, 0.95), NovaCream, 0.5);
    }
}

function NovaCredits_GoesOn(names, at) { return at < array_length(names) && string_char_at(names[at], 1) == " "; }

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
