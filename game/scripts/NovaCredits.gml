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
    NovaMenu_Frame(["Options", "About", "Credits"]);
    NovaMenu_Text(string(CreditPage + 1) + " / " + string(NovaCredits_Pages()), 200, 22, false, 0.85, fa_center);
    NovaMenu_Pager(52, 332, 28);
    var lines = global.NovaCreditPages[CreditPage];
    for (var i = 0; i < array_length(lines); i++) NovaMenu_Text(lines[i], 200, 50 + i * 16, false, 0.65, fa_center);
    NovaMenu_Footer(NovaMenu_FooterRow([], "Back"));
}
