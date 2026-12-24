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
    NovaUI_CheckRoom();
    NovaUI_CheckHearts();
    NovaUI_CheckHeartRows();
    NovaUI_CheckBehind();
    NovaUI_CheckPageButtons();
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
    with (oNPC) {
        var before = DialogueIndex;
        for (DialogueIndex = 0; DialogueIndex < array_length(Dialogue); DialogueIndex++) NovaUI_CheckPassing(NovaPassing_WordsOf(id), NovaPassing_Plain(Dialogue[DialogueIndex]));
        DialogueIndex = before;
    }
}

// What somebody says to whoever passes is the beginning of his text, fits above his head and ends with a sentence or a thought
function NovaUI_CheckPassing(lines, text) {
    if (array_length(lines) == 0) return;
    var words = lines[0];
    if (array_length(lines) > 1) words += " " + lines[1];
    var last = lines[array_length(lines) - 1];
    NovaUI_CheckThat("\"" + words + "\" fits above a head", array_length(lines) < 3 && NovaPassing_Fits(lines[0]) && NovaPassing_Fits(last), true);
    var count = string_length(words);
    var falters = string_copy(text, 1, count) == words;
    if (!falters) count -= 3; // "..." stands for a comma
    NovaUI_CheckThat("\"" + words + "\" is said later too", string_copy(words, 1, count) == string_copy(text, 1, count), true);
    var after = string_char_at(text, falters ? count : count + 1);
    NovaUI_CheckThat("\"" + words + "\" is a whole thought", count == string_length(text) || string_pos(after, falters ? ".!?" : ",") > 0, true);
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
            NovaUI_CheckThat("an offer of " + name + " has three lines at most", array_length(NovaUI_Offer(name + ": 20 rupees", info).rows) <= 3, true);
        }
    }
}

function NovaUI_Offer(text, info, code = DBScriptCode.Dialogue_Buy) {
    var script = ds_grid_create(5, 2);
    script[# 4, 0] = 1;
    script[# 1, 1] = info;
    var message = NovaMessage_New();
    NovaFind_ReadOffer(message, {ScriptCode: code, Script: script, ScriptPos: 0, DialogueArray: [text]});
    ds_grid_destroy(script);
    return message;
}

// "Carrot: 20 rupees" gets a name, a price and what it does
function NovaUI_CheckOffers() {
    var message = NovaUI_Offer("Carrot: 120 rupees", "Replenishes 2 hearts.");
    NovaUI_CheckThat("lines of an offer", array_length(message.rows), 2);
    NovaUI_CheckThat("name of what is offered", message.rows[0].runs[0].text, "Carrot");
    NovaUI_CheckThat("its price", message.rows[0].price.number, "120");
    NovaUI_CheckThat("what it does", message.rows[1].runs[0].text, "Replenishes 2 hearts.");
    NovaUI_CheckThat("a price that a curse has raised", NovaPrices_Of({Price: 35, Price_Modified: 50}).change, 1);
    NovaUI_CheckThat("a price with a coupon", NovaPrices_Of({Price: 35, Price_Modified: 18}).change, -1);
    NovaUI_CheckThat("the usual price", NovaPrices_Of({Price: 35, Price_Modified: 35}).change, 0);
    NovaUI_CheckThat("a question that offers nothing", array_length(NovaUI_Offer("Carrot: 120 rupees", "", DBScriptCode.Dialogue_YesNo).rows), 0);
}

// Wherever Link stands, there is a place for every kind of message that doesn't hide him: on 4:3, a phone, a tablet and with square pixels
function NovaUI_CheckRoom() {
    var message = NovaMessage_New();
    message.box = {CenterText: false};
    var screens = [[320, 240], [324, 243.2], [307.2, 230.4], [274.3, 240]];
    // The last three have a heading over the whole sheet
    for (var kind = 0; kind < 27; kind++) {
        var asks = (kind div 3) mod 2 == 1;
        var finds = kind >= 12 && kind < 24;
        message.find = finds ? {} : undefined;
        message.line = finds && asks ? 215 : NovaMessageLine;
        message.names = [kind >= 24 ? "Pezo's letter" : ((kind div 6) mod 2 == 1 ? "Shopkeeper" : "")];
        var tall = max(NovaMessage_Tall(1 + kind mod 3, asks), finds ? NovaFindTall : 0);
        for (var i = 0; i < array_length(screens); i++) {
            message.across = screens[i][0];
            var hidden = 0;
            for (var x = 8; x <= 248; x += 24) for (var y = 24; y <= 220; y++) {
                hidden = max(hidden, min(NovaMessage_Hides(message, false, tall, screens[i][1], [x, y]), NovaMessage_Hides(message, true, tall, screens[i][1], [x, y])));
            }
            NovaUI_CheckThat("what a message of kind " + string(kind) + " hides of Link on screen " + string(i), hidden, 0);
        }
    }
}

// Quarters of a heart, never empty as long as anything is left
function NovaUI_CheckHearts() {
    var parts = [[1.5, 1], [1, 1], [0.99, 0.75], [0.5, 0.5], [0.3, 0.25], [0.01, 0.25], [0, 0], [-2, 0]];
    for (var i = 0; i < array_length(parts); i++) NovaUI_CheckThat(string(parts[i][0]) + " of a heart", NovaUI_Quarters(parts[i][0]), parts[i][1]);
}

// They have their usual size and stand ten in a row, unless the eye wants them larger. Then a row never needs more room than there is, eight
// are one row wherever they fit, and they are as large as that allows
function NovaUI_CheckHeartRows() {
    var usual = 9.8;
    for (var width = 60; width <= 200; width += 7) {
        for (var seen = 5; seen <= 20; seen += 1.5) {
            var rows = NovaStatus_HeartRows(width, usual, seen);
            var what = "hearts of " + string(seen) + " in " + string(width);
            if (seen <= usual) NovaUI_CheckThat(what, string(rows.columns) + " of " + string(rows.step), "10 of " + string(usual));
            else {
                NovaUI_CheckThat(what + " fit", rows.columns * rows.step <= width + 0.01, true);
                NovaUI_CheckThat(what + " are as large as they can be", rows.step >= min(seen, width / rows.columns) - 0.01, true);
                NovaUI_CheckThat(what + " in a row", rows.columns == 10 || rows.columns == min(8, floor(width / usual)), true);
                if (rows.columns == 10) NovaUI_CheckThat(what + " hardly get smaller for ten", rows.step >= seen * 0.93, true);
            }
        }
    }
}

// Hearts, and the word in the lower corner, turn clear for Link and for an enemy that can hurt him when they lie over him, and not when they
// lie elsewhere
function NovaUI_CheckBehind() {
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height());
    var scale = NovaStatus_Scale(layout);
    var across = layout.world_x / scale;
    var down = layout.world_y / scale;
    with (oLink) NovaUI_CheckBehindOne("Link", layout, scale, NovaStatus_Body(across, down), true);
    with (oEnemy) if (CanHurtLink) NovaUI_CheckBehindOne(object_get_name(object_index), layout, scale, NovaStatus_Body(across, down), true);
    NovaUI_CheckBehindOne("nobody", layout, scale, [-4000, 0, 50, 40], false);
}

function NovaUI_CheckBehindOne(who, layout, scale, body, wanted) {
    var feet = body[1] + body[3];
    if (feet < 20) return; // in the room above
    var status = NovaStatus_New();
    status.places[2] = [body[0], 0, body[2], feet];
    status.places[3] = [body[0], feet - 12, body[2], 16];
    NovaStatus_LookBehind(status, layout, scale);
    NovaUI_CheckThat("hearts in front of " + who + " turn clear", status.halves[1].waits > 0, wanted);
    NovaUI_CheckThat("the word in front of " + who + " turns clear", status.corner.waits > 0, wanted);
}

// Whatever actions a player puts on whatever buttons and keys, one after the other: a page has three free ones besides those that it needs
function NovaUI_CheckPageButtons() {
    var verbs = ["item", "nova_bag_previous", "nova_bag_next", "inventory", "action", "sword", "map"];
    for (var device = 0; device < 2; device++) {
        var pad = device == Input_Index.Gamepad;
        var profile = NovaRemap_Profile(device);
        var before = input_profile_export(profile,, false);
        var choices = NovaRemap_Choices(device);
        for (var i = 0; i < array_length(verbs); i++) {
            for (var j = 0; j < array_length(choices); j++) {
                var value = is_string(choices[j]) ? ord(choices[j]) : choices[j];
                NovaRemap_Swap(verbs[i], pad ? input_binding_gamepad_button(value) : input_binding_key(value), device);
                NovaUI_CheckPageButtonsOf(profile, false);
                if (pad) NovaUI_CheckPageButtonsOf(profile, true);
            }
        }
        input_profile_import(before, profile);
    }
    NovaPage_Forget();
}

// They are not in the way of each other either, they lie on a touch screen, and a button that the player has chosen stays if it can
function NovaUI_CheckPageButtonsOf(profile, glass) {
    var verbs = ["item", "nova_bag_previous", "nova_bag_next"];
    var buttons = NovaPage_Choose(profile, glass);
    var taken = NovaPage_Taken(profile);
    for (var i = 0; i < 3; i++) {
        var button = variable_struct_get(buttons, verbs[i]);
        var chosen = input_binding_get(verbs[i], 0, 0, profile);
        var key = NovaRemap_Key(button.binding);
        var what = "\"" + verbs[i] + "\" on " + NovaRemap_Key(chosen) + ", in pages on " + key;
        NovaUI_CheckThat(what + ", is free", array_contains(taken, key), false);
        NovaUI_CheckThat(what + ", stays", button.own, NovaPage_IsFree(chosen, NovaPage_Taken(profile), glass));
        if (button.own) NovaUI_CheckThat(what + ", is the player's", key, NovaRemap_Key(chosen));
        if (glass) NovaUI_CheckThat(what + ", can be touched", NovaTouch_Of(button.binding) >= 0, true);
        array_push(taken, key);
    }
}
