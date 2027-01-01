// The randomizer sub-page ("randomizer") and its 6-digit seed keypad ("seed").
// These are functions of oMenu.

function NovaRandomPage_Row(index) {
    switch (index) {
        case 0: return {label: Say("menus.randomizer.seed"), icon: sItem_Compass, frame: 0, help: Say("menus.randomizer.seed.help")};
        case 1: return {label: Say("menus.randomizer.enemies"), icon: sHUD_Icon_Attack, frame: 0, help: Say("menus.randomizer.enemies.help")};
        case 2: return {label: Say("menus.randomizer.bosses"), icon: sHUD_DungeonIcons, frame: 0, help: Say("menus.randomizer.bosses.help")};
        case 3: return {label: Say("menus.randomizer.items"), icon: sItem_Treasure, frame: 0, help: Say("menus.randomizer.items.help")};
    }
    return undefined;
}

function NovaRandomPage_ModeLabel(mode) {
    if (mode == 2) return Say("menus.presets.custom");
    var toggle = SayAll("options.toggle");
    return toggle[mode];
}

function NovaRandomPage_Layout() {
    var layout = NovaOptions_Layout(60);
    var lift = layout.list_y - 14;
    layout.list_y = 14;
    layout.list_h += lift;
    layout.picture_h += lift;
    return layout;
}

function NovaRandomPage_Step(close) {
    if (Dialog) {
        var answer = NovaMenu_DialogStep(DialogFocus, close);
        DialogFocus = answer.focus;
        if (answer.result == "confirm") {
            Draft.randomizer = NovaRandom_Off();
            Draft.randomizer_custom = undefined;
        }
        if (answer.result != "") Dialog = false;
        return true;
    }
    if (NovaPage_Pressed("item")) {
        NovaMenu_Ask();
        return true;
    }
    return false;
}

function NovaRandomPage_RollSeed(avoid = 0) {
    var pick = irandom_range(1, NovaRandom_SeedMax);
    if (pick == avoid) pick = (pick mod NovaRandom_SeedMax) + 1;
    Draft.last_seed = pick;
    return pick;
}

function NovaRandomPage_Cycle(delta) {
    var cfg = Draft.randomizer;
    switch (Focus) {
        case 0:
            if (cfg.seed == 0) cfg.seed = delta > 0 && Draft.last_seed > 0 ? Draft.last_seed : NovaRandomPage_RollSeed();
            else if (delta < 0) {
                Draft.last_seed = cfg.seed;
                cfg.seed = 0;
            } else cfg.seed = NovaRandomPage_RollSeed(cfg.seed);
            break;
        case 1: cfg.enemies = !cfg.enemies; break;
        case 2: cfg.bosses = !cfg.bosses; break;
        case 3: cfg.items = !cfg.items; break;
    }
}

function NovaRandomPage_Confirm() {
    if (Focus == 0) {
        TypedSeed = NovaRandom_SeedText(Draft.randomizer.seed);
        SeedCell = 0;
        NovaMenu_Go("seed", 0);
        return;
    }
    NovaMenu_Cycle(1);
}

// On the seed row, arrows step between random and seeded while tapping the label
// or code opens the keypad.
function NovaRandomPage_TapSeed(x, y, width, height, middle, far) {
    var at = NovaTap_At(x, y, width, height);
    if (at < 0) return;
    if (Focus != 0) {
        Focus = 0;
        audio_play_sound(Sound_Text, 1, false);
        return;
    }
    var tx = x + at * width;
    if (abs(tx - (middle - far)) < 14) NovaTap_Press("left");
    else if (abs(tx - (middle + far)) < 14) NovaTap_Press("right");
    else NovaTap_Confirm();
}

function NovaRandomPage_DrawIcons(icons, cx, cy, size, step) {
    var start = cx - (array_length(icons) - 1) * step / 2;
    for (var i = 0; i < array_length(icons); i++) NovaTogether_Icon(icons[i], start + i * step, cy, size);
}

function NovaRandomPage_Draw() {
    NovaMenu_Heading([Say("menus.home.new"), Say("menus.setup.randomizer")]);
    var layout = NovaRandomPage_Layout(), below = layout.list_y + layout.picture_h;
    NovaUI_Panel(layout.list_x, layout.list_y, layout.list_w, layout.list_h);
    NovaRandomPage_DrawRows(layout);

    var cfg = Draft.randomizer;
    var row = NovaRandomPage_Row(Focus);
    var mode = NovaRandom_Mode(cfg);
    var active = (Focus == 0 && cfg.seed > 0) || (Focus == 1 && cfg.enemies) || (Focus == 2 && cfg.bosses) || (Focus == 3 && cfg.items);

    NovaUI_Panel(layout.picture_x, layout.list_y, layout.picture_w, layout.picture_h);
    var stage_h = max(36, layout.picture_h - 54);
    var stage = NovaOptions_DrawStage(layout.picture_x + 5, layout.list_y + 5, layout.picture_w - 10, stage_h);
    if (Focus == 0 && cfg.seed > 0) {
        var icons = NovaRandom_HashIcons(cfg.seed, NovaRandom_Flags(cfg));
        var icon_size = clamp(floor((stage_h - 16) / 2.2), 14, 24);
        var gap = icon_size + 7;
        var mid_y = layout.list_y + 5 + stage_h * 0.46;
        for (var i = 0; i < 4; i++) {
            var gx = stage.x + ((i mod 2) - 0.5) * gap;
            var gy = mid_y + ((i div 2) - 0.5) * gap;
            NovaTogether_Icon(icons[i], gx, gy, icon_size);
        }
    } else {
        var large = max(1, floor(min(40, stage_h * 0.55) / max(sprite_get_width(row.icon), sprite_get_height(row.icon)) * 4) / 4);
        NovaOptions_DrawThing(row.icon, row.frame, stage.x, stage.y, large, active ? c_white : #8A7F98);
    }

    var mode_text = NovaRandomPage_ModeLabel(mode);
    NovaUI_Text(stage.x, below - 47, mode_text, NovaUI_Fitting(mode_text, layout.picture_w - 12), mode > 0 ? NovaGold : NovaCream, 0.5);
    var show_rules = Focus == 0 || cfg.seed == 0;
    if (cfg.seed > 0) {
        var code = NovaRandom_SeedCode(cfg.seed);
        NovaUI_Text(stage.x, below - 31, code, NovaUI_Fitting(code, layout.picture_w - 12, 0.9), NovaGold, 0.5);
    } else if (mode > 0) {
        var random_label = Say("menus.randomizer.seed.random");
        NovaUI_Text(stage.x, below - 31, random_label, NovaUI_Fitting(random_label, layout.picture_w - 12, 0.85), NovaQuiet, 0.5);
    }
    if (cfg.seed > 0 && !show_rules) {
        NovaRandomPage_DrawIcons(NovaRandom_HashIcons(cfg.seed, NovaRandom_Flags(cfg)), stage.x, below - 11, 13, 18);
    } else if (mode > 0) {
        var rule_icons = [sHUD_Icon_Attack, sHUD_DungeonIcons, sItem_Treasure];
        var rule_on = [cfg.enemies, cfg.bosses, cfg.items];
        for (var i = 0; i < 3; i++) NovaUI_Icon(rule_icons[i], 0, stage.x - 26.5 + i * 20, below - 17, 13, rule_on[i] ? 1 : 0.3);
    }

    if (layout.tall) NovaMenu_HelpBeside(row.label, row.help, layout.picture_x, layout.help_y, layout.picture_w, layout.help_h);
    else NovaMenu_HelpPanel(row.label, row.help);
    if (Dialog) NovaMenu_Dialog(Say("menus.randomizer.restore"), Say("menus.randomizer.restore.detail"), DialogFocus);
    var select_label = Focus == 0 ? Say("menus.hint.edit") : Say("menus.hint.select");
    NovaMenu_Hints(Dialog ? [NovaHint_Select()] : [NovaHint_Item(Say("options.hint.defaults")), NovaHint_Select(select_label)]);
}

function NovaRandomPage_DrawRows(layout) {
    var ui = global.NovaUI, before = ui.alpha, list = RandomizerList;
    var cfg = Draft.randomizer, toggle = SayAll("options.toggle");
    var count = 4, height = max(31, NovaMenu_Finger()), edge = layout.tall ? 4 : 11;
    NovaList_Move(list, layout.list_x, layout.list_y + edge, layout.list_w, layout.list_h - edge - 4, count * height, Focus * height, height);
    for (var i = 0; i < count; i++) {
        var py = list.y + i * height - list.shown, middle = py + height / 2, seen = NovaList_Seen(list, py, height);
        if (seen <= 0) continue;
        var row = NovaRandomPage_Row(i);
        var active = (i == 0 && cfg.seed > 0) || (i == 1 && cfg.enemies) || (i == 2 && cfg.bosses) || (i == 3 && cfg.items);
        var value = i == 0 ? (cfg.seed > 0 ? NovaRandom_SeedCode(cfg.seed) : Say("menus.randomizer.seed.random")) : toggle[active ? 1 : 0];
        var focused = i == Focus;
        ui.alpha = before * seen;
        NovaUI_Icon(row.icon, row.frame, layout.row_x + 5, middle - 8, 16, active || focused ? 1 : 0.6);
        var label_w = layout.value_center - 35 - (layout.row_x + 27);
        NovaUI_Row(layout.row_x + 27, py, label_w, height, row.label, focused, "", NovaUI_Fitting(row.label, label_w, 1.05));
        var value_x = (layout.value_center - 29 + layout.value_right - 1) / 2;
        var size = NovaUI_Fitting(value, 54);
        NovaUI_Text(value_x, middle - 7.5 * size, value, size, active || focused ? NovaGold : NovaQuiet, 0.5);
        if (focused) NovaMenu_Arrows(layout.value_center - 29, layout.value_right - 1, middle);
        else if (active) NovaUI_Fill(layout.value_right - 3, middle - 2.2, 4.4, 4.4, NovaGold, 1, 2.2);
        ui.alpha = before;
        if (list.hears) {
            if (i == 0) NovaRandomPage_TapSeed(layout.row_x, py, layout.row_w, height, value_x, 32);
            else if (NovaTap_Setting(i, layout.row_x, py, layout.row_w, height, value_x, 32)) NovaTap_Confirm();
        }
    }
    NovaList_DrawMore(list, layout.list_x + layout.list_w / 2, 1);
    NovaList_Cursor(list, layout.row_x, Focus * height + 1, layout.row_w, height - 2, Dialog ? 0.4 : 1);
}

// ---- 6-digit seed entry keypad ("seed")

#macro NovaSeedDigits "1234567890"

function NovaSeed_Value() {
    var clean = string_digits(TypedSeed);
    if (clean == "") return 0;
    return clamp(floor(real(clean)), 0, NovaRandom_SeedMax);
}

function NovaSeed_Add(digit) {
    if (string_length(TypedSeed) < NovaRandom_SeedDigits) TypedSeed += digit;
}

function NovaSeed_Erase() {
    if (string_length(TypedSeed) > 0) TypedSeed = string_delete(TypedSeed, string_length(TypedSeed), 1);
}

function NovaSeed_Types() {
    if (!keyboard_check(vk_anykey)) return false;
    var digit = "";
    for (var i = 0; i < 10; i++) {
        if (keyboard_check_pressed(NovaKeyPlaces + ord("0") + i) || keyboard_check_pressed(vk_numpad0 + i)) {
            digit = string(i);
            break;
        }
    }
    if (keyboard_check_pressed(vk_backspace)) digit = "\b";
    if (digit == "") return false;
    if (digit == "\b") NovaSeed_Erase();
    else NovaSeed_Add(digit);
    SeedCell = 12;
    audio_play_sound(Sound_Text, 1, false);
    input_clear_momentary(true);
    return true;
}

function NovaSeed_Step() {
    var erase = NovaPage_Pressed("nova_bag_previous");
    if (erase || NovaPage_Pressed("nova_bag_next")) {
        if (erase) NovaSeed_Erase();
        else TypedSeed = NovaRandom_SeedText(NovaRandomPage_RollSeed(NovaSeed_Value()));
        audio_play_sound(Sound_Text, 1, false);
        input_clear_momentary(true);
        return true;
    }
    var way = NovaWay(true);
    if (way.x != 0) {
        if (SeedCell < 5) SeedCell = (SeedCell + way.x + 5) mod 5;
        else if (SeedCell < 10) SeedCell = 5 + ((SeedCell - 5 + way.x + 5) mod 5);
        else SeedCell = 10 + ((SeedCell - 10 + way.x + 3) mod 3);
    }
    if (way.y > 0) {
        if (SeedCell < 5) SeedCell += 5;
        else if (SeedCell < 10) {
            var col = SeedCell - 5;
            SeedCell = col <= 1 ? 10 : (col == 2 ? 11 : 12);
        } else SeedCell = SeedCell == 10 ? 0 : (SeedCell == 11 ? 2 : 3);
    } else if (way.y < 0) {
        if (SeedCell >= 10) SeedCell = SeedCell == 10 ? 5 : (SeedCell == 11 ? 7 : 8);
        else if (SeedCell >= 5) SeedCell -= 5;
        else SeedCell = SeedCell <= 1 ? 10 : (SeedCell == 2 ? 11 : 12);
    }
    return false;
}

function NovaSeed_Confirm() {
    if (SeedCell < 10) NovaSeed_Add(string_char_at(NovaSeedDigits, SeedCell + 1));
    else if (SeedCell == 10) TypedSeed = NovaRandom_SeedText(NovaRandomPage_RollSeed(NovaSeed_Value()));
    else if (SeedCell == 11) NovaSeed_Erase();
    else {
        var value = NovaSeed_Value();
        Draft.randomizer.seed = value;
        if (value > 0) Draft.last_seed = value;
        NovaMenu_Go("randomizer");
    }
}

function NovaSeed_Cell(cell) {
    var finger = clamp(NovaMenu_Finger(), 34, 39);
    var gap = finger > 36 ? 4 : 5;
    var top = NovaMenu_Layout().bottom - 8 - 3 * finger - 2 * gap;
    var step = 63;
    if (cell < 10) {
        var row = cell div 5, col = cell mod 5;
        return {x: 45 + col * step, y: top + row * (finger + gap), width: 58, height: finger};
    }
    var py = top + 2 * (finger + gap);
    if (cell == 10) return {x: 45, y: py, width: 121, height: finger};
    if (cell == 11) return {x: 171, y: py, width: 58, height: finger};
    return {x: 234, y: py, width: 121, height: finger};
}

function NovaSeed_TapCell(index, place) {
    if (!NovaTap_On(place.x - 2, place.y - 2, place.width + 4, place.height + 4)) return;
    SeedCell = index;
    NovaTap_Confirm();
}

function NovaSeed_Draw() {
    var menu = NovaMenu_Layout();
    NovaMenu_Heading([Say("menus.setup.randomizer"), Say("menus.randomizer.seed")]);
    NovaUI_Panel(menu.left, menu.top, menu.width, menu.height + (NovaTouch_There() ? 1 : 0));

    var pad_top = NovaSeed_Cell(0).y;
    var line = min(56, pad_top - 34);
    var start_x = 200 - 73;
    for (var i = 0; i < NovaRandom_SeedDigits; i++) {
        var px = start_x + i * 22 + (i >= 3 ? 14 : 0);
        var next = i == string_length(TypedSeed);
        NovaUI_Fill(px + 2, line, 18, 1.4, next ? NovaGold : NovaQuiet, next ? 1 : 0.5);
        if (i < string_length(TypedSeed)) NovaUI_Text(px + 11, line - 25, string_char_at(TypedSeed, i + 1), 1.6, c_white, 0.5);
    }
    NovaUI_Text(200, line - 25, "-", 1.5, NovaGold, 0.5);

    var erase = NovaPage_Binding("nova_bag_previous"), roll = NovaPage_Binding("nova_bag_next"), gsize = NovaHint_Size();
    if (erase.__type == "key") erase = input_binding_key(vk_backspace);
    NovaUI_Glyph(erase, 86 - NovaUI_GlyphWidth(erase, gsize), line - 10, gsize);
    NovaRename_DrawErase(96, line - 10, NovaCream);
    NovaUI_Icon(sItem_Compass, 0, 300, line - 17, 14);
    NovaUI_Glyph(roll, 318, line - 10, gsize);

    var seed_val = NovaSeed_Value();
    var info_y = line + (pad_top - line) * 0.5;
    if (seed_val > 0) {
        NovaRandomPage_DrawIcons(NovaRandom_HashIcons(seed_val, NovaRandom_Flags(Draft.randomizer)), 200, info_y, 17, 24);
    } else {
        var hint = Say("menus.randomizer.seed.help_pad");
        NovaUI_Text(200, info_y - 7, hint, NovaUI_Fitting(hint, 310, 0.85), NovaQuiet, 0.5);
    }

    for (var i = 0; i <= 11; i++) {
        var cell = NovaSeed_Cell(i);
        var colour = i == SeedCell ? c_white : NovaCream;
        var middle = cell.x + cell.width / 2;
        NovaSeed_TapCell(i, cell);
        NovaUI_Glass(i == SeedCell ? NovaGlass.Chosen : NovaGlass.Slot, cell.x, cell.y, cell.width, cell.height);
        if (i < 10) NovaUI_Text(middle, cell.y + cell.height / 2 - 9.5, string_char_at(NovaSeedDigits, i + 1), 1.25, colour, 0.5);
        else if (i == 10) {
            var rlabel = Say("menus.hint.random");
            NovaUI_Text(middle, cell.y + cell.height / 2 - 8, rlabel, NovaUI_Fitting(rlabel, cell.width - 12, 1.05), colour, 0.5);
        } else NovaRename_DrawErase(middle, cell.y + cell.height / 2, colour);
    }
    var save = NovaSeed_Cell(12);
    NovaUI_Button(save.x, save.y, save.width, save.height, Say("menus.randomizer.seed.save"), SeedCell == 12, 1.05);
    NovaSeed_TapCell(12, save);

    var chosen = NovaSeed_Cell(SeedCell);
    NovaMenu_Cursor(chosen.x, chosen.y, chosen.width, chosen.height);
    NovaMenu_Hints([NovaHint_Select()]);
}
