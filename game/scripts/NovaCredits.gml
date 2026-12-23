// The people behind the game, from the author's own list. The menu shows them in pages.

#macro NovaCredits_Rows 10

global.NovaCredits = [
    ["Original Game:", "The Legend of Zelda: A Link to the Past", "Created by Nintendo 1991", "Hiroshi Yamauchi, Shigeru Miyamoto,",
        "Takashi Tezuka, Koji Kondo, and more..."],
    ["The Legend of Zelda: Dungeons of Infinity", "Design, Programming, Dialogue:", "Justin Bohemier"],
    ["Original Art and Sounds:", "Nintendo"],
    ["Manual by:", "Calico Stonewolf"],
    ["Additional Assets:", "ALTTP Randomizer Community", "Justin Bohemier", "Riley O'Neail", "Errors", "Triston Tracy", "Glasus", "Castle", "Void42",
        "DJvenom", "ChaosMiles07", "IvyIvee", "Jamie Brownhill", "MalibuDarby", "Sascha Naderer", "Valenberg", "Havi Averilla Xavier",
        "Cheyenne Lysohirka", "Kyrise", "Deon", "Derekfcc"],
    ["Created Using:", "Gamemaker Studio 2", "Tiled Editor by Thorbjorn Lindeijer"],
    ["Additional Libraries:", "Input by Juju Adams & Alynne Keith", "Xzip by XGASoft"],
    ["Special Thanks to:", "Discord Staff & Community", "Riley O'Neail", "Shallow", "Nikose", "Triston Tracy", "Castle", "Errors", "Void42",
        "Charade", "Murder Who", "Xeonon", "Kim09", "TacoPete", "MATrethewey", "Mothula", "Lostflake", "ToDeleteAGeek", "Haru Zulux",
        "Brody Nekwinda", "Cheyenne Lysohirka", "Stephane Normandeau", "Dan Joseph"],
    ["This has been an incredible journey,", "thank you very much for playing!"],
    ["Justin Bohemier 2024", "discord.gg/doi"]
];

global.NovaCreditPages = NovaCredits_Arrange(global.NovaCredits);

// A group that does not fit on the rest of a page begins on the next one
function NovaCredits_Arrange(groups) {
    var page = [];
    var pages = [page];
    for (var g = 0; g < array_length(groups); g++) {
        var group = groups[g];
        if (array_length(page) > 0) {
            if (array_length(page) + 1 + array_length(group) > NovaCredits_Rows) {
                page = [];
                array_push(pages, page);
            } else array_push(page, "");
        }
        for (var i = 0; i < array_length(group); i++) {
            if (array_length(page) == NovaCredits_Rows) {
                page = [];
                array_push(pages, page);
            }
            array_push(page, group[i]);
        }
    }
    return pages;
}

function NovaCredits_Pages() { return array_length(global.NovaCreditPages); }

function NovaCredits_Draw() {
    var menu = NovaMenu_Layout();
    NovaMenu_Heading(["Options", "Credits"]);
    NovaUI_Panel(menu.left, menu.top, menu.width, menu.height);
    var lines = global.NovaCreditPages[CreditPage];
    for (var i = 0; i < array_length(lines); i++) {
        var heading = i == 0 || lines[i - 1] == "";
        NovaUI_Text(200, menu.top + 10 + i * 17, lines[i], heading ? 1.05 : 0.95, heading ? NovaGold : NovaCream, 0.5);
    }
    var py = menu.bottom - 11;
    var previous = NovaBinding("nova_bag_previous");
    NovaUI_Glyph(previous, 200 - 24 - NovaUI_GlyphWidth(previous, 15), py, 15, CreditPage > 0 ? 1 : 0.35);
    NovaUI_Text(200, py - 7, string(CreditPage + 1) + " / " + string(NovaCredits_Pages()), 0.9, NovaQuiet, 0.5);
    NovaUI_Glyph(NovaBinding("nova_bag_next"), 224, py, 15, CreditPage < NovaCredits_Pages() - 1 ? 1 : 0.35);
    NovaMenu_Hints([]);
}
