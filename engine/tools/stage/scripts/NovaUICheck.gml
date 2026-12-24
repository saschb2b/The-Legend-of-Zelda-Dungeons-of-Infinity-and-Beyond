// "call NovaUI_Check": the rules of what lies over the HD-2D picture that need no eyes. Writes every mistake and how many there were
// into the log (engine/docs/INTERFACE.md):
//   engine/tools/scene.py check --at 1 --do "215 call NovaUI_Check" --shots 216, and with --at 6 for the people of the village

function NovaUI_CheckThat(what, got, wanted) {
    global.NovaChecks.count++;
    if (string(got) == string(wanted)) return;
    global.NovaChecks.wrong++;
    show_debug_message("[check] " + what + ": " + string(got) + " instead of " + string(wanted));
}

function NovaUI_Check() {
    NovaUI_Init();
    global.NovaChecks = {count: 0, wrong: 0};
    NovaUI_CheckMarks();
    NovaUI_CheckLines();
    NovaUI_CheckPlaces();
    NovaUI_CheckPeople();
    NovaUI_CheckItems();
    NovaUI_CheckOffers();
    NovaUI_CheckHearts();
    show_debug_message("[check] " + string(global.NovaChecks.count) + " rules of the interface, " + string(global.NovaChecks.wrong) + " wrong");
}

// Which words stand out in a message
function NovaUI_CheckMarks() {
    var texts = [
        ["You need a key.", "You need a {key}."],
        ["Monkeys like keys", "Monkeys like {keys}"],
        ["the magic\nmushroom!", "the {magic}\n{mushroom}!"],
        ["It costs 50 rupees.", "It costs {50 rupees}."],
        ["1 rupee", "{1 rupee}"],
        ["Many rupees", "Many rupees"],
        ["Press the action button.", "Press the {@action} button."],
        ["Hold sword button to charge.", "Hold {@sword} button to charge."],
        ["Bow, bombs and Bow", "{Bow}, {bombs} and {Bow}"],
        ["Oh No! You have been cursed!\nEffect: The map is hidden.", "Oh No! You have been {cursed}!\n{Effect:} The map is hidden."],
        ["You are now uncursed.", "You are now uncursed."],
        ["", ""],
    ];
    for (var i = 0; i < array_length(texts); i++) NovaUI_CheckThat("marks in \"" + texts[i][0] + "\"", NovaMessage_Mark(texts[i][0]), texts[i][1]);
}

// Lines never get wider than they may, no word gets lost, and a mark that a line breaks goes on in the next one
function NovaUI_CheckLines() {
    var text = "Colored gates will {automatically lower when you} walk up to them. No need to activate the crystal switches.";
    for (var width = 60; width <= 240; width += 45) {
        var lines = NovaUI_Lines(text, width);
        var together = "";
        for (var i = 0; i < array_length(lines); i++) {
            var line = lines[i];
            NovaUI_CheckThat("width of \"" + line + "\" up to " + string(width), NovaUI_RunsWidth(NovaUI_SplitRuns(line), 1) <= width, true);
            NovaUI_CheckThat("marks of \"" + line + "\"", string_count("{", line), string_count("}", line));
            together += (i > 0 ? " " : "") + line;
        }
        NovaUI_CheckThat("words of " + string(width), string_replace_all(together, "} {", " "), text);
    }
}

// On the narrowest picture, 8:7 at 640 x 480, every name of a place has room
function NovaUI_CheckPlaces() {
    var names = global.DungeonNames;
    var room = 480 * 8 / 7 / 2 - 16;
    for (var i = 0; i < array_length(names); i++) {
        NovaUI_CheckThat("\"" + names[i] + "\" fits", NovaUI_HeadingWidth(names[i], NovaPlaceSize) <= room, true);
        for (var j = 1; j <= string_length(names[i]); j++) {
            if (string_pos(string_char_at(names[i], j), NovaSerifCharacters) == 0) NovaUI_CheckThat("letters of \"" + names[i] + "\"", string_char_at(names[i], j), "one of the font");
        }
    }
}

// Whoever is on this floor has a name, and all that is said can be read
function NovaUI_CheckPeople() {
    var lines = NovaUI_AllLines();
    for (var i = 0; i < array_length(lines); i++) NovaUI_CheckThat("\"" + string(lines[i]) + "\" is readable", NovaUI_TextWidth(lines[i]) * 0.8 <= NovaMessageLine, true);
    with (oNPC) if (object_index != oVillager_Treeman) NovaUI_CheckThat("name of " + object_get_name(object_index), NovaMessage_NameOf(id, "") != "", true);
}

// Whatever can be found has a picture that fits beside the words
function NovaUI_CheckItems() {
    for (var item_class = 0; item_class < array_length(global.ItemData); item_class++) {
        if (ObjIndexFromItemClass(item_class) == -1 || !Item_GetDialogueClass(item_class)) continue;
        for (var item_index = 0; item_index < 60; item_index++) {
            var name = undefined;
            var info = undefined;
            try {
                name = Item_Name(item_class, item_index, 1);
                info = Item_Info(item_class, item_index);
            } catch (error) {}
            if (!is_string(name) || !is_string(info) || name == "") break;
            if (item_index >= sprite_get_number(object_get_sprite(ObjIndexFromItemClass(item_class)))) break;
            var find = NovaFind_Picture(item_class, item_index);
            NovaUI_CheckThat("picture of " + name, find.width > 3 && find.width <= 18 && find.height > 3 && find.height <= 18, true);
            var lines = SplitSentenceToArray(info, global.Font_Blue, DialogueBoxW - 14);
            array_push(lines, "You got a " + name + "!");
            for (var i = 0; i < array_length(lines); i++) NovaUI_CheckThat("\"" + lines[i] + "\" is readable", NovaMessageLine / NovaUI_TextWidth(lines[i]) >= 0.8, true);
        }
    }
}

// "Carrot: 20 rupees" gets a name, a price and what it does
function NovaUI_CheckOffers() {
    var script = ds_grid_create(5, 2);
    script[# 4, 0] = 1;
    script[# 1, 1] = "Replenishes 2 hearts.";
    var message = NovaMessage_New();
    var box = {ScriptCode: DBScriptCode.Dialogue_Buy, Script: script, ScriptPos: 0, DialogueArray: ["Carrot: 120 rupees"]};
    NovaUI_CheckThat("an offer", NovaFind_ReadOffer(message, box), true);
    NovaUI_CheckThat("lines of an offer", array_length(message.rows), 2);
    NovaUI_CheckThat("name of what is offered", message.rows[0].runs[0].text, "Carrot");
    NovaUI_CheckThat("its price", message.rows[0].price.number, "120");
    NovaUI_CheckThat("what it does", message.rows[1].runs[0].text, "Replenishes 2 hearts.");
    box.ScriptCode = DBScriptCode.Dialogue_YesNo;
    NovaUI_CheckThat("a question that offers nothing", NovaFind_ReadOffer(message, box), false);
    ds_grid_destroy(script);
}

// Quarters of a heart, never empty as long as anything is left
function NovaUI_CheckHearts() {
    var parts = [[1.5, 1], [1, 1], [0.99, 0.75], [0.5, 0.5], [0.3, 0.25], [0.01, 0.25], [0, 0], [-2, 0]];
    for (var i = 0; i < array_length(parts); i++) NovaUI_CheckThat(string(parts[i][0]) + " of a heart", NovaUI_Quarters(parts[i][0]), parts[i][1]);
}
