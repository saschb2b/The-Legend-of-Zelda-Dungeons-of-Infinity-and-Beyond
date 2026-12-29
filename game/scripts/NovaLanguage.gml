// The language of the game: Options > Game. The words of all languages stand in game/text (engine/docs/TEXT.md), and the program has these functions:
//
//   Say("village.guard.welcome", {name: value})   the text with this key, in the language of the player. SayAll gives a list of them
//   beyond_languages()        the languages that are there: [{code: "fr", name: "Français", by: "who has translated it", ours: true}, …]
//   beyond_language()         the code of the one that is spoken
//   beyond_speak(code)        from now on that one. False if it is not there
//
// Every text that a script keeps is in the new language at once, wherever it lies. Only what somebody has made of one, by cutting it into lines or by
// painting it into a picture, has to be made again. Whoever keeps such a thing adds it to NovaLanguage_Speak.

global.NovaLanguages = [];  // as the options show them

// There may be more than the last time: a translator puts a file into the folder `texts` beside the saves and looks at it here
function NovaLanguage_Find() { global.NovaLanguages = beyond_languages(); }

// Each by its own name, so everybody finds their own
function NovaLanguage_Names() { return array_map(global.NovaLanguages, function(language) { return language.name; }); }

function NovaLanguage_Index() {
    for (var i = 0; i < array_length(global.NovaLanguages); i++) if (global.NovaLanguages[i].code == beyond_language()) return i;
    return 0;
}

// The player wants this one, also the next time. Who has never chosen one has that of the device, and the defaults of the options leave it so
function NovaLanguage_Choose(index) {
    var code = global.NovaLanguages[index].code;
    if (code == beyond_language() || !NovaLanguage_Speak(code)) return;
    NovaOption_Write("Preferences", "Language", code);
}

function NovaLanguage_Speak(code) {
    if (!beyond_speak(code)) return false;
    // Each of those who play may have a message or a map open
    var before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        with (oDialogueBox) NovaMessage_BreakAgain();
        with (oMap) SheetPixels = 0;
        with (oRender) {
            Sides.scale = 0;
            Passing.person = noone;
        }
    }
    beyond_party_turn(before);
    return true;
}
