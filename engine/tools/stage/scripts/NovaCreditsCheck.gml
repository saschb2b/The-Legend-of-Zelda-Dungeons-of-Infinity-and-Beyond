// On About after moving down. A phone could choose Credits even when only Updates was visible.
function NovaCreditsCheck() {
    var state = oMenu.Options;
    if (state.list.most > 0) throw "About does not show both choices";
    if (state.roll == undefined) throw "About did not show the original credits";
    var rows = state.roll.rows, names = [];
    for (var i = 0; i < array_length(rows); i++) {
        for (var j = 0; j < array_length(rows[i]); j++) {
            var name = rows[i][j];
            if (array_contains(names, name)) throw "About thanked someone twice: " + name;
            array_push(names, name);
        }
    }
    // The original credits name 46 distinct people, studios and communities.
    if (array_length(names) != 46) throw "About changed the original roster: " + string(array_length(names));
    var expected = [Say("menus.credits.discord"), "Dan Joseph", "ALTTP Randomizer Community", "Derekfcc",
        "Calico Stonewolf", "Thorbjorn Lindeijer", "Juju Adams", "Alynne Keith", "XGASoft", "Koji Kondo", "Justin Bohemier"];
    for (var i = 0; i < array_length(expected); i++) {
        if (!array_contains(names, expected[i])) throw "About missed " + expected[i];
    }
    for (var i = 0; i < array_length(global.NovaCreditsBeyond); i++) {
        if (array_contains(names, global.NovaCreditsBeyond[i])) throw "a translation of Beyond is in the original credits";
    }
}
