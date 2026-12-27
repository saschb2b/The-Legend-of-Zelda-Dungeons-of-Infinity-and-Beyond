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
    NovaUI_CheckLiftedButtons();
    NovaUI_CheckLines();
    NovaUI_CheckPages();
    NovaUI_CheckBreaks();
    NovaUI_CheckPlaces();
    NovaUI_CheckPeople();
    NovaUI_CheckItems();
    NovaUI_CheckOffers();
    NovaUI_CheckRoom();
    NovaUI_CheckFingers();
    NovaUI_CheckOver();
    NovaUI_CheckHearts();
    NovaUI_CheckHeartRows();
    NovaUI_CheckCounted();
    NovaUI_CheckBehind();
    NovaUI_CheckPageButtons();
    NovaUI_CheckHints();
    NovaUI_CheckKnown();
    NovaUI_CheckProfile();
    NovaUI_CheckStatusButton();
    NovaUI_CheckTags();
    NovaUI_CheckWares();
    NovaUI_CheckNotes();
    NovaUI_CheckBeyond();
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
        ["Press the action button.", "Press {@action}."],
        ["The Action button opens it.", "{@action} opens it."],
        ["Bathe action button", "Bathe {@action}"],
        ["Hold sword button to charge.", "Hold {@sword} to charge."],
        ["Hold sword\nbutton to charge.", "Hold\n{@sword} to charge."],
        ["Lights them with the\naction button.", "Lights them with\n{@action}."],
        ["Lights them with\nthe action button. Try", "Lights them with\n{@action}. Try"],
        ["Hold the action\nbutton while moving.\nAnd", "Hold\n{@action} while moving.\nAnd"],
        ["Bow, bombs and Bow", "{Bow}, {bombs} and {Bow}"],
        ["Oh No! You have been cursed!\nEffect: The map is hidden.", "Oh No! You have been {cursed}!\n{Effect:} The map is hidden."],
        ["You are now uncursed.", "You are now uncursed."],
        ["", ""],
    ];
    for (var i = 0; i < array_length(texts); i++) NovaUI_CheckThat("marks in \"" + texts[i][0] + "\"", NovaMessage_Mark(texts[i][0]), texts[i][1]);
}

// A button goes up to the words before it, where that has room, leaves no gap and does not leave its page
function NovaUI_CheckLiftedButtons() {
    var texts = [
        ["walking up to them and pressing/{@action}.", "walking up to them and pressing {@action}./"],
        ["You can run by holding/{@action} while moving.", "You can run by holding {@action}/while moving."],
        ["Helps you see in the dark./Lights torches with/{@action}./Try it.", "Helps you see in the dark./Lights torches with {@action}.//Try it."],
        ["Lights torches with/{@action}./Try it.", "Lights torches with/{@action}./Try it."],
        ["one/two/three/{@action} is four", "one/two/three/{@action} is four"],
        ["A line that already has as many words as it can hold/{@action} it.", "A line that already has as many words as it can hold/{@action} it."],
        ["{@action} it.", "{@action} it."],
    ];
    for (var i = 0; i < array_length(texts); i++) {
        NovaUI_CheckThat("buttons of \"" + texts[i][0] + "\"", string_join_ext("/", NovaMessage_LiftButtons(string_split(texts[i][0], "/"), NovaMessageLine * 1.05)), texts[i][1]);
    }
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

// Where a text of the game goes on to its next page, which is after three lines
function NovaUI_CheckPages() {
    var texts = [
        ["Spare me your hearts?/I give you/my rupees/in exchange.", true, "Spare me your hearts?/I give you//my rupees/in exchange."],
        ["Spare me your hearts?/I give you/my rupees/in exchange.", false, "Spare me your hearts?/I give you/my rupees/in exchange."],
        ["A beam/that turns enemies/into bombs. Needs to be/charged.", false, "A beam/that turns enemies//into bombs. Needs to be/charged."],
        ["one/two/three/four/five/six/seven", true, "one/two/three/four/five//six/seven"],
        ["Farewell...///my...///friend...", false, "Farewell...///my...///friend..."],
        ["one/two/three/four/five", true, "one/two/three/four/five"],
        ["one/two/three", true, "one/two/three"],
        ["one", true, "one"],
    ];
    for (var i = 0; i < array_length(texts); i++) {
        var lines = SplitStrToArray(texts[i][0], "/");
        NovaMessage_KeepTogether(lines, texts[i][1]);
        NovaUI_CheckThat("pages of \"" + texts[i][0] + "\"", string_join_ext("/", lines), texts[i][2]);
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

// A page ends with a sentence where one ends in its last line, and no word is lost
function NovaUI_CheckBreaks() {
    NovaUI_CheckThat("a sentence that ends in a line", NovaMessage_SentenceEnd("is lost. We have"), 8);
    NovaUI_CheckThat("the last of two", NovaMessage_SentenceEnd("No! Is it lost? We"), 15);
    NovaUI_CheckThat("one that ends with the line", NovaMessage_SentenceEnd("Go. It is lost."), 15);
    NovaUI_CheckThat("a line without an end", NovaMessage_SentenceEnd("we have 1.5 of"), 14);
    var texts = NovaUI_AllTexts();
    for (var i = 0; i < array_length(texts); i++) {
        if (string_count("\\", texts[i]) + string_count("^", texts[i]) > 0) continue;
        var lines = NovaMessage_BreakLines(texts[i], global.Font_Blue, 186);
        NovaUI_CheckThat("the words of \"" + texts[i] + "\"", string_join_ext(" ", lines), texts[i]);
        for (var j = 2; j < array_length(lines) - 1; j += 3) NovaUI_CheckThat("\"" + lines[j] + "\" ends its page", NovaMessage_SentenceEnd(lines[j]), string_length(lines[j]));
    }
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

// Wherever Link stands, there is a place for every kind of message that doesn't hide him: on 4:3, a phone, a tablet and with square pixels. The last two
// are played on the glass, where the answers are higher: a phone that is held across, and one that is held upright
function NovaUI_CheckRoom() {
    var message = NovaMessage_New();
    message.box = {CenterText: false};
    var screens = [[320, 240, 0], [324, 243.2, 0], [307.2, 230.4, 0], [274.3, 240, 0], [274.3, 240, 29.3], [308.6, 231.4, 37.7]];
    // The last three have a heading over the whole sheet
    for (var kind = 0; kind < 27; kind++) {
        var asks = (kind div 3) mod 2 == 1;
        var finds = kind >= 12 && kind < 24;
        message.find = finds ? {} : undefined;
        message.line = finds && asks ? 215 : NovaMessageLine;
        message.names = [kind >= 24 ? "Pezo's letter" : ((kind div 6) mod 2 == 1 ? "Shopkeeper" : "")];
        message.strip = asks ? 28.3 : 0; // with 640x480, where its letters are the largest beside the picture
        for (var i = 0; i < array_length(screens); i++) {
            message.across = screens[i][0];
            message.finger = screens[i][2];
            var tall = max(NovaMessage_Tall(message, 1 + kind mod 3, asks), finds ? NovaFindTall : 0);
            var hidden = 0;
            for (var x = 8; x <= 248; x += 24) for (var y = 24; y <= 220; y++) {
                message.strip_above = false;
                var least = min(NovaMessage_Hides(message, false, tall, screens[i][1], [x, y]), NovaMessage_Hides(message, true, tall, screens[i][1], [x, y]));
                message.strip_above = true;
                hidden = max(hidden, min(least, NovaMessage_Hides(message, false, tall, screens[i][1], [x, y])));
            }
            NovaUI_CheckThat("what a message of kind " + string(kind) + " hides of Link on screen " + string(i), hidden, 0);
        }
    }
}

// What takes a finger is as large as it has to be, also where things stand close to each other, and none of it lies over its neighbour
function NovaUI_CheckFingers() {
    var rows = [[0, 30], [0, 20, 60], [0, 90, 130], [0, 30, 60, 90], [-20, 40, 50, 160], [0, 40, 50, 100, 140], [0, 20, 90, 100, 120]];
    for (var i = 0; i < array_length(rows); i++) {
        for (var least = 0; least <= 60; least += 12) {
            var edges = NovaPress_Widen(array_concat(rows[i], []), least), last = array_length(edges) - 1, what = string(rows[i]) + " for a finger of " + string(least);
            for (var j = 0; j < last; j++) NovaUI_CheckThat(what + " has room at " + string(j), edges[j + 1] - edges[j] >= least - 0.01, true);
            NovaUI_CheckThat(what + " loses nothing", edges[0] <= rows[i][0] && edges[last] >= rows[i][last], true);
            if (least == 0) NovaUI_CheckThat(what + " stays", string(edges), string(rows[i]));
        }
    }
    var message = NovaMessage_New();
    for (message.finger = 0; message.finger <= 44; message.finger += 4) {
        for (message.page_rows = 1; message.page_rows <= 3; message.page_rows++) {
            var high = NovaMessage_AnswerHigh(message, message.page_rows), reach = NovaMessage_AnswerReach(message), what = "an answer below " + string(message.page_rows) + " lines, for a finger of " + string(message.finger);
            NovaUI_CheckThat(what + ", has room", reach[1] >= message.finger, true);
            NovaUI_CheckThat(what + ", takes it on all of its button", reach[0] <= -9 - high && reach[0] + reach[1] >= -9, true);
            NovaUI_CheckThat(what + ", ends above the strip", reach[0] + reach[1] < 0, true);
            NovaUI_CheckThat(what + ", has its usual height", high == 17, message.finger <= 25 || message.page_rows == 3);
        }
    }
}

// Wherever the hero falls, "Game Over" and what one can do then lie beside him and in the picture. With --touch 3 for the row of a phone
function NovaUI_CheckOver() {
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), scale = min(layout.world_height / 240, layout.world_width / 270);
    var over = NovaOver_New(), y_before = oLink.y;
    over.finger = NovaTouch_Finger() / scale;
    for (var y = 24; y <= 220; y += 4) {
        oLink.y = oCamera.Y + y;
        NovaOver_Place(over, layout, scale);
        var feet = NovaHD_Point(oLink.x, oLink.y)[1] * 240 / 224, words = [-70, over.words, 140, 31], what = "with the hero at " + string(y) + ", ";
        var hero = [-13, feet - 24, 26, 29];
        NovaUI_CheckThat(what + "\"Game Over\" lies on nothing", NovaUI_Room(words, [hero]) >= 0, true);
        for (var i = 0; i < 3; i++) {
            var button = NovaOver_Button(over, i), reach = NovaOver_Reach(over, i);
            what = "with the hero at " + string(y) + ", answer " + string(i);
            NovaUI_CheckThat(what + " lies on nothing", NovaUI_Room(button, [hero, words]) >= 0, true);
            NovaUI_CheckThat(what + " lies in the picture", button[1] + button[3] <= 238, true);
            NovaUI_CheckThat(what + " has room for a finger", reach[2] >= NovaPress_Wide(over.finger) && reach[3] >= over.finger, true);
            if (i == 0) continue;
            var before = NovaOver_Reach(over, i - 1);
            NovaUI_CheckThat(what + " keeps off the one before", reach[0] >= before[0] + before[2] - 0.01 || reach[1] >= before[1] + before[3] - 0.01, true);
        }
    }
    oLink.y = y_before;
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

// Whatever actions a player puts on whatever buttons and keys, one after the other: a page has three free ones besides those that it needs, and every
// action has a key of its own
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
                for (var k = 0; k < NovaRemap_Count(device); k++) {
                    NovaRemap_Swap(verbs[i], pad ? input_binding_gamepad_button(value) : input_binding_key(value), device, k);
                    if (!pad) NovaUI_CheckKeys(verbs[i] + " on " + string(value) + ", " + string(k));
                    NovaUI_CheckPageButtonsOf(profile, false);
                    if (pad) NovaUI_CheckPageButtonsOf(profile, true);
                }
            }
        }
        input_profile_import(before, profile);
    }
    NovaPage_Forget();
}

function NovaUI_CheckKeys(after) {
    NovaKeys_SettleNow();
    var items = NovaRemap_Items(Input_Index.Keyboard), seen = ["none"];
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action") continue;
        var first = NovaRemap_Key(NovaRemap_Binding(items[i].verb, Input_Index.Keyboard)), second = NovaRemap_Key(NovaRemap_Binding(items[i].verb, Input_Index.Keyboard, 1));
        NovaUI_CheckThat(items[i].label + " has a key after " + after, first != "none" || second != "none", true);
        NovaUI_CheckThat(items[i].label + " shares no key after " + after, (first != "none" && array_contains(seen, first)) || (second != "none" && (first == second || array_contains(seen, second))), false);
        array_push(seen, first, second);
    }
}

// They are not in the way of each other either, they lie on a touch screen, and a button that the player has chosen stays if it can
function NovaUI_CheckPageButtonsOf(profile, glass) {
    var verbs = ["item", "nova_bag_previous", "nova_bag_next"];
    var buttons = NovaPage_Choose(profile, glass);
    var taken = NovaPage_Taken(profile);
    for (var i = 0; i < 3; i++) {
        var button = variable_struct_get(buttons, verbs[i]);
        var key = NovaRemap_Key(button.binding), chosen = [], free = 0;
        for (var j = 0; j < 2; j++) {
            var own = input_binding_get(verbs[i], 0, j, profile);
            if (own.__type == undefined) continue;
            array_push(chosen, NovaRemap_Key(own));
            free += NovaPage_IsFree(own, NovaPage_Taken(profile), glass);
        }
        var what = "\"" + verbs[i] + "\" on " + string(chosen) + ", in pages on " + key;
        NovaUI_CheckThat(what + ", is free", array_contains(taken, key), false);
        NovaUI_CheckThat(what + ", stays", button.own, free > 0 && free == array_length(chosen));
        if (free > 0) NovaUI_CheckThat(what + ", is the player's", array_contains(chosen, key), true);
        if (glass) NovaUI_CheckThat(what + ", can be touched", NovaTouch_Of(button.binding) >= 0, true);
        array_push(taken, key);
    }
}

// The longest rows of hints have room on a page without being made smaller, with a pad and with keys
function NovaUI_CheckHints() {
    var rows = [
        [["item", "Random"], [NovaVerb_Confirm, "Begin"], [NovaVerb_Back, "Back"]],
        [["item", "Defaults"], [NovaVerb_Confirm, "Select"], [NovaVerb_Back, "Close"]],
        [["nova_bag_next", "Bet"], [NovaVerb_Confirm, "Spin"], [NovaVerb_Back, "Close"]],
        [["hud", "Status"]],
    ];
    var room = 350 * min(display_get_gui_width() / 400, display_get_gui_height() / 300);
    if (room < 350) return; // no letter can have whole pixels there
    for (var device = 0; device < 2; device++) {
        for (var i = 0; i < array_length(rows); i++) {
            var hints = [];
            for (var j = 0; j < array_length(rows[i]); j++) {
                var row = rows[i][j], profile = NovaRemap_Profile(device);
                hints[j] = {binding: input_binding_get(row[0], 0, 0, profile), label: row[1]};
            }
            NovaUI_CheckThat("pixels for one of a letter in the hints of row " + string(i + 1) + " on device " + string(device), NovaHint_Fit(hints, room), NovaHint_Pixels());
        }
    }
}

// A hint is known after two uses of its button, for no other word and no other button, and still is after it was written and read
function NovaUI_CheckKnown() {
    var was = global.NovaKnown;
    global.NovaKnown = {player: global.UserIndex, uses: {}, changed: false};
    for (var i = 0; i < NovaKnownUses; i++) {
        NovaUI_CheckThat("LIFT is known after " + string(i), NovaKnown_Is("LIFT", "action"), false);
        NovaKnown_Count("LIFT", "action");
    }
    NovaKnown_Count("STATUS", "hud");
    NovaUI_CheckThat("LIFT is known", NovaKnown_Is("LIFT", "action"), true);
    NovaUI_CheckThat("LIFT is known with another button", NovaKnown_Is("LIFT", "item"), false);
    NovaUI_CheckThat("THROW is known", NovaKnown_Is("THROW", "action"), false);
    var uses = NovaKnown_Read(NovaKnown_Text(NovaKnown_Uses()));
    NovaUI_CheckThat("uses of LIFT that were written", uses[$ NovaKnown_Key("LIFT", "action")], NovaKnownUses);
    NovaUI_CheckThat("uses of STATUS that were written", uses[$ NovaKnown_Key("STATUS", "hud")], 1);
    NovaUI_CheckThat("words from a broken file", array_length(variable_struct_get_names(NovaKnown_Read("=;LIFT;LIFT=x;A=2=3;;"))), 0);
    with (oRender) NovaUI_CheckStick();
    global.NovaKnown = was;
}

// What lies in the slot is counted there: its counter goes softly and comes back, and one that was not there yet does not come for it
function NovaUI_CheckCounted() {
    var equipped = global.Inventory.SlotEquiped, item = global.Inventory.Bags[0].Slots[0], was = item.ItemClass, bombs = NovaStatusPart.Bombs - NovaStatusPart.Rupees;
    global.Inventory.SlotEquiped = [0, 0];
    with (oRender) {
        var status = NovaStatus_New();
        status.seen = true;
        status.passed = 7;
        for (var i = 0; i < NovaStatusPart.Count; i++) status.parts[i] = 1;
        var held = [ItemClass.Boomerang, ItemClass.Bombs, ItemClass.Bombs, ItemClass.Bombs, ItemClass.Boomerang, ItemClass.Boomerang], there = [1, 0.5, 0, 0, 0.5, 1];
        for (var i = 0; i < array_length(held); i++) {
            item.ItemClass = held[i];
            var counters = NovaStatus_ReadCounters(status, 6);
            NovaUI_CheckThat("the counter of bombs in picture " + string(i), counters[bombs].part, there[i]);
            NovaUI_CheckThat("whether it moves in picture " + string(i), counters[bombs].goes, there[i] == 0.5);
            NovaUI_CheckThat("the counter of arrows in picture " + string(i), counters[bombs + 1].part, 1);
        }
        item.ItemClass = ItemClass.Bombs;
        status.parts[NovaStatusPart.Bombs] = 0.5;
        NovaUI_CheckThat("the counter of the first bombs in the slot", NovaStatus_ReadCounters(status, 6)[bombs].part, 0);
        item.ItemClass = ItemClass.Boomerang;
        NovaUI_CheckThat("the counter of the first bombs in the bag", NovaStatus_ReadCounters(status, 6)[bombs].part, 0.5);
    }
    item.ItemClass = was;
    global.Inventory.SlotEquiped = equipped;
}

// Its picture goes down and comes up again as long as "Status" was used less than twice
function NovaUI_CheckStick() {
    var was = Known;
    Known = NovaKnown_New();
    NovaUI_CheckThat("the stick is down without the word", NovaKnown_StatusIsPressed(), undefined);
    Known.time = 1;
    NovaUI_CheckThat("the stick is down at first", NovaKnown_StatusIsPressed(), false);
    Known.time = NovaKnownUp;
    NovaUI_CheckThat("the stick is down after a moment", NovaKnown_StatusIsPressed(), true);
    NovaKnown_Count("STATUS", "hud");
    NovaUI_CheckThat("the stick is down for who knows it", NovaKnown_StatusIsPressed(), undefined);
    Known = was;
}

// Only who has put something on another button counts as somebody with buttons of their own
function NovaUI_CheckProfile() {
    var profile = input_profile_export("gamepad",, false);
    NovaUI_CheckThat("the buttons are the player's own", NovaProfile_Custom(profile), false);
    profile.sword[0].__value = gp_shoulderlb;
    NovaUI_CheckThat("the buttons are the player's own after a change", NovaProfile_Custom(profile), true);
}

// On a handheld without sticks Status lies on ZL, until the player wants it elsewhere or something else there:
//   ANALOG_STICKS=0 engine/tools/scene.py check --at 1 --input 9:9:9 --do "215 call NovaUI_Check" --shots 216 -- --controller handheld
function NovaUI_CheckStatusButton() {
    if (NovaPad_Has(gp_stickr) || !NovaPad_Has(gp_shoulderlb)) return;
    var stands_in = input_binding_gamepad_button(gp_shoulderlb);
    var steps = [ // what is put where, and where the item, the map and Status are then
        [undefined, undefined, gp_face3, gp_face4, gp_shoulderlb], ["hud", stands_in, gp_face3, gp_face4, gp_shoulderlb],
        ["item", stands_in, gp_shoulderlb, gp_face4, gp_face3], ["item", input_binding_gamepad_button(gp_face3), gp_face3, gp_face4, gp_shoulderlb],
        ["hud", input_binding_gamepad_button(gp_face4), gp_face3, gp_shoulderlb, gp_face4], ["hud", stands_in, gp_face3, gp_face4, gp_shoulderlb],
        ["map", input_binding_gamepad_button(gp_shoulderl), gp_face3, gp_shoulderl, gp_shoulderlb]];
    var verbs = ["item", "map", "hud"];
    for (var i = 0; i < array_length(steps); i++) {
        if (steps[i][0] != undefined) NovaRemap_Swap(steps[i][0], steps[i][1], Input_Index.Gamepad);
        for (var k = 0; k < 3; k++) NovaUI_CheckThat("\"" + verbs[k] + "\" without a stick after change " + string(i), NovaRemap_Binding(verbs[k], Input_Index.Gamepad).__value, steps[i][2 + k]);
        NovaUI_CheckThat("Status counts as changed after change " + string(i), NovaRemap_Changed("hud", Input_Index.Gamepad), steps[i][4] != gp_shoulderlb);
    }
    input_profile_reset_bindings("gamepad");
    NovaPage_Forget();
}

// Wherever Link stands before a price tag, it does not lie on his figure, and it moves no further than it has to
function NovaUI_CheckTags() {
    for (var width = 14; width <= 34; width += 10) {
        for (var across = -30; across <= 30; across += 3) {
            for (var down = -30; down <= 30; down += 3) {
                var aside = NovaPrices_Aside(across, down, width);
                var before = sqrt(sqr(across / (9 + width / 2)) + sqr(down / 17));
                var after = sqrt(sqr((across + aside[0]) / (9 + width / 2)) + sqr((down + aside[1]) / 17));
                NovaUI_CheckThat("a tag " + string(across) + ", " + string(down) + " from Link's middle", string_format(after, 1, 3), string_format(max(1, before), 1, 3));
            }
        }
    }
}

// Whichever thing for sale in this room Link stands at, the sign with its name lies on none of them, nor on him or the status display (--at 6:12)
function NovaUI_CheckWares() {
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), scale = NovaStatus_Scale(layout);
    var across = layout.world_x / scale, down = layout.world_y / scale, x_before = oLink.x, y_before = oLink.y;
    var wares = NovaPrices_Boxes(across, down);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    with (oItem) {
        if (!ShowPrice || Price <= 1 || RoomIndex != global.CurrentRoomIndex) continue;
        oLink.x = x;
        oLink.y = y + 24;
        var label = NovaPrices_Before(""), size = NovaHint_StripSize([NovaPrompt_Hint(label)]), place = undefined, hero = undefined;
        with (oRender) place = NovaPrompt_Place(label, layout, scale);
        with (oLink) hero = NovaStatus_Body(across, down);
        var box = [place[0] * across - size[0] / 2, place[1] * down - size[1] / 2, size[0], size[1]];
        NovaUI_CheckThat("\"" + label + "\" lies on no thing", min(0, ceil(NovaUI_Room(box, wares))), 0);
        NovaUI_CheckThat("\"" + label + "\" lies on nothing else", min(0, ceil(NovaUI_Room(box, [hero, oRender.Status.places[0], oRender.Status.places[1], oRender.Status.places[2]]) + 1)), 0); // it may touch his shoes
    }
    NovaUI_End();
    oLink.x = x_before;
    oLink.y = y_before;
}

// Notes of a new version, each time with lines of other lengths: no page of them begins with an empty row or in the middle of a line, or ends
// with a heading, and no word is lost
function NovaUI_CheckNotes() {
    var signs = ["# ", "## ", "", "- ", "- ", "## ", "### ", "", "### ", "- ", "- ", "- ", ""];
    for (var way = 1; way <= 30; way++) {
        var notes = "";
        var words = "";
        for (var i = 0; i < 40; i++) {
            var sign = i < 39 ? signs[i % 13] : "";
            var line = "Line " + string(i) + (sign == "" || sign == "- " ? string_repeat(" with more words", (i * way) % 11) : "");
            notes += sign + line + (i % 3 > 0 ? "\n" : "\n\n");
            words += line + " ";
        }
        var pages = NovaUpdate_Arrange(NovaUpdate_ReadNotes(notes));
        var told = "";
        for (var i = 0; i < array_length(pages); i++) {
            var rows = array_length(pages[i]);
            var last = pages[i][rows - 1];
            var what = "page " + string(i + 1) + " of notes " + string(way);
            NovaUI_CheckThat(what + " is too long", rows > NovaUpdate_Rows, false);
            NovaUI_CheckThat(what + " begins with an empty row", pages[i][0].text == "", false);
            NovaUI_CheckThat(what + " begins in the middle of a line", pages[i][0].first, true);
            NovaUI_CheckThat(what + " ends with an empty row or a heading", last.text == "" || NovaUpdate_IsHeading(last.kind), false);
            for (var row = 0; row < rows; row++) told += pages[i][row].text;
        }
        NovaUI_CheckThat("words of notes " + string(way), string_replace_all(told, " ", ""), string_replace_all(words, " ", ""));
    }
}

// What a script draws behind the buttons of a phone, and after it, stays where its page is
function NovaUI_CheckBeyond() {
    NovaUI_Begin(10, 20, 2);
    var place = matrix_get(matrix_world);
    NovaHD_GoBeyond(true);
    NovaUI_CheckThat("the page's place behind the buttons", matrix_get(matrix_world), place);
    NovaHD_GoBeyond(false);
    NovaUI_CheckThat("the page's place after that", matrix_get(matrix_world), place);
    NovaUI_End();
}
