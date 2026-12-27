// The front of the machine that Link plays, over the HD-2D picture: painted boards with a grey edge, a glass with its name and lamps behind it,
// the dark frame around the screen, and the panel, whose stick and buttons move with what the player presses. Its colours and the ornament along
// the glass are those of the author's machine. The view keeps the place
// behind it dark and out of focus (Staging::play). The game and its screen stay the author's, as large and where they were
// (NovaArcade_DrawScreen). A window that goes on above and below the game's picture shows its top and its lower front as well.
//
// A unit is a 240th of the height of the picture. shd_NovaCabinet draws everything that stands still, shd_NovaKnob what somebody holds.

#macro NovaFrontHigh 240

enum NovaKnob {
    Shade,
    Plate,
    Shaft,
    Ball,
    Button
}

// boards, edges, glass: their colours. strip: which ornament, `above` the name, `below` it or both. name: what the glass says, beside it `left`
// and `right`: a picture of the game and its number. play: which controls are on the panel. button: the colour of the one that matters most, or
// which of the four beside a stick that is. rail: how high the roll of leather for the arms is, in the colour of the edges
function NovaArcadeFront_Looks() {
    if (!variable_struct_exists(global.NovaUI, "fronts")) {
        global.NovaUI.fronts = {
            oArcade_Pitfall: {name: "PITFALL", play: "stick", boards: [0.27, 0.44, 0.13], edges: [0.46, 0.45, 0.46], glass: [0.46, 0.66, 0.26], strip: 3, above: false, below: true,
                left: [sPitfall_Harry_Running, 1, 1], right: [sPitfall_Scorpion, 0, 1], button: 0, rail: 0},
            oArcade_Zerberk: {name: "ZERBERK", play: "stick", boards: [0.05, 0.37, 0.35], edges: [0.46, 0.45, 0.46], glass: [0.12, 0.56, 0.52], strip: 0, above: true, below: false,
                left: [sZerberk_Hero_Shooting, 1, 1], right: [sZerberk_Robot_Standing, 0, 1], button: 1, rail: 0},
            oArcade_Mothula: {name: "MOTHULA'S MONEY", play: "lever", boards: [0.31, 0.29, 0.60], edges: [0.62, 0.37, 0.39], glass: [0.42, 0.38, 0.80], strip: 5, above: true, below: true,
                left: [sArcade_Mothula_Icon_Bell, 0, 0.6], right: [sArcade_Mothula_Icon_Cherry, 0, 0.6], button: #FF9A20, rail: 6},
            oArcade_Poker: {name: "VIDEO POKER", play: "cards", boards: [0.27, 0.44, 0.13], edges: [0.62, 0.37, 0.39], glass: [0.40, 0.58, 0.22], strip: 3, above: true, below: true,
                left: [sPoker_CardBack, 0, 0.80], right: [sPoker_Cards, 12, 0.80], button: #F03038, rail: 6},
            // Somebody has a television in the sewers. Its glass has no lamps, only the name of who made it
            oArcade_ShredderTV: {name: "CUCCOVISION", play: "dials", boards: [0.34, 0.21, 0.12], edges: [0.78, 0.58, 0.34], glass: [0.17, 0.13, 0.11], strip: -1, above: false, below: false,
                left: [sEnemy_Chicken, 0, 0.9], right: [sEnemy_Chicken, 1, 0.9], button: #F03038, rail: 0}
        };
    }
    return global.NovaUI.fronts;
}

function NovaArcadeFront_Init() {
    var ui = global.NovaUI;
    if (variable_struct_exists(ui, "front")) return;
    ui.front = {middle: shader_get_uniform(shd_NovaCabinet, "u_Middle"), screen: shader_get_uniform(shd_NovaCabinet, "u_Screen"),
        boards: shader_get_uniform(shd_NovaCabinet, "u_Boards"), edges: shader_get_uniform(shd_NovaCabinet, "u_Edges"),
        glass: shader_get_uniform(shd_NovaCabinet, "u_Glass"), left: shader_get_uniform(shd_NovaCabinet, "u_Left"),
        right: shader_get_uniform(shd_NovaCabinet, "u_Right"), rail: shader_get_uniform(shd_NovaCabinet, "u_Rail"),
        ends: shader_get_uniform(shd_NovaCabinet, "u_Ends")};
    ui.knob = {middle: shader_get_uniform(shd_NovaKnob, "u_Middle"), knob: shader_get_uniform(shd_NovaKnob, "u_Knob"),
        colour: shader_get_uniform(shd_NovaKnob, "u_Colour"), to: shader_get_uniform(shd_NovaKnob, "u_To"), sign: shader_get_uniform(shd_NovaKnob, "u_Sign")};
}

// The front of the machine that oRender's `Tube` has shown last, or undefined if that has none
function NovaArcadeFront_Look() {
    if (instance_exists(global.Arcade_ActiveInst)) Tube.machine = global.Arcade_ActiveInst;
    if (!variable_struct_exists(Tube, "machine") || !instance_exists(Tube.machine) || !surface_exists(global.ArcadeVP_Surface)) return undefined;
    return NovaArcadeFront_Looks()[$ object_get_name(Tube.machine.object_index)];
}

// Draws it, and answers whether there is one
function NovaArcadeFront_Draw(layout) {
    var look = NovaArcadeFront_Look();
    if (look == undefined) return false;
    NovaArcadeFront_Init();
    var scale = layout.world_height / NovaFrontHigh;
    var there = NovaUI_Ease(clamp(Tube.part / 0.45, 0, 1));
    var front = {
        middle: layout.world_width / scale / 2, wide: global.ArcadeVP_RenderW / 2048 * layout.world_width / scale, high: global.ArcadeVP_RenderH / 1792 * NovaFrontHigh,
        look: look, pixel: 1 / scale, alpha: there, lamp: NovaArcadeFront_Flicker(),
        above: 0, below: 0 // so much more of it a window shows that goes on over and under the game's picture
    };
    var goes_on = NovaHD_GoesOn();
    if (goes_on) {
        var beyond = NovaHD_GoBeyond(true); // on a phone it goes on behind the buttons
        front.above = max(0, (layout.world_top + beyond[0]) / scale);
        front.below = max(0, (layout.screen_height + beyond[1] - layout.world_top) / scale - NovaFrontHigh);
    }
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    NovaArcadeFront_DrawBody(front);
    if (goes_on) NovaHD_GoBeyond(false);
    NovaArcadeFront_DrawName(front, layout.covered_bottom > 0);
    NovaArcadeFront_DrawPanel(front);
    NovaUI_End();
    return true;
}

// Where its panel ends on the right, in pixels, for the hints that stand on it. Without a machine that is the edge of the picture
function NovaArcadeFront_RightEnd(layout) {
    if (NovaArcadeFront_Look() == undefined) return layout.world_left + layout.world_width;
    return layout.world_left + (0.5 + global.ArcadeVP_RenderW / 2048) * layout.world_width + 19 * layout.world_height / NovaFrontHigh;
}

// The lamps behind the glass are old. Now and then one of them goes out for a moment
function NovaArcadeFront_Flicker() {
    var time = current_time mod 9100;
    return (time > 5200 && time < 5260) || (time > 5340 && time < 5380) ? 0.62 : 1;
}

function NovaArcadeFront_DrawBody(front) {
    var u = global.NovaUI.front;
    var look = front.look;
    var _RoomIndex = Tube.machine.RoomIndex;
    var hall = variable_struct_exists(Room, "NovaArcade");
    front.sign = min(30, NovaFrontHigh / 2 - front.high - 10); // how high its glass is
    front.panel = NovaFrontHigh / 2 + front.high + 8; // here its panel begins
    shader_set(shd_NovaCabinet);
    shader_set_uniform_f(u.middle, front.middle, NovaFrontHigh / 2);
    shader_set_uniform_f(u.screen, front.wide, front.high, front.pixel, front.alpha);
    shader_set_uniform_f(u.boards, look.boards[0], look.boards[1], look.boards[2], front.sign);
    shader_set_uniform_f(u.edges, look.edges[0], look.edges[1], look.edges[2], front.lamp);
    shader_set_uniform_f(u.glass, look.glass[0], look.glass[1], look.glass[2]);
    shader_set_uniform_f(u.rail, look.rail);
    shader_set_uniform_f(u.ends, front.above > 22 ? NovaFrontHigh / 2 + 10 : 1000, look.play == "dials" ? 0 : 1); // its top, if there is room for it
    if (hall) {
        shader_set_uniform_f(u.left, 0.85, 0.25, 0.75);
        shader_set_uniform_f(u.right, 0.20, 0.75, 0.80);
    } else {
        shader_set_uniform_f(u.left, 0.80, 0.50, 0.22);
        shader_set_uniform_f(u.right, 0.62, 0.42, 0.26);
    }
    draw_surface_stretched(global.ArcadeVP_Surface, 0, -front.above, front.middle * 2, front.above + NovaFrontHigh + front.below);
    shader_reset();
    if (look.above) NovaArcadeFront_DrawStrip(front, NovaFrontHigh / 2 - front.high - 6.2 - front.sign);
    if (look.below) NovaArcadeFront_DrawStrip(front, NovaFrontHigh / 2 - front.high - 9.8 - front.sign * 0.24);
}

// An ornament that runs along an edge of the glass, all over again from one side to the other
function NovaArcadeFront_DrawStrip(front, top) {
    var half_width = front.wide + 15.2;
    var high = front.sign * 0.24;
    var number = round(2 * half_width / (high * 96 / 18));
    var each = 2 * half_width / number;
    var light = merge_colour(c_black, c_white, 0.84 * front.lamp);
    for (var i = 0; i < number; i++) draw_sprite_ext(sNovaArcade_Strip, front.look.strip, front.middle - half_width + i * each, top, each / 96, high / 18, 0, light, front.alpha);
}

// What the glass above the screen says
function NovaArcadeFront_DrawName(front, covered) {
    if (covered) return; // on a phone that is held across the hints stand there
    var look = front.look;
    var ui = global.NovaUI;
    var middle = NovaFrontHigh / 2 - front.high - 8 - front.sign * (0.5 + 0.07 * (look.below - look.above));
    var size = min(front.sign * (look.above && look.below ? 0.76 : 0.86), front.wide * 11.2 / string_length(look.name) * 0.22);
    ui.alpha = front.alpha * front.lamp;
    var half_width = NovaUI_HeadingWidth(look.name, size) / 2;
    NovaUI_Shade(front.middle - half_width, middle - 1, half_width * 2, 2, front.sign * 0.5, 0.34);
    NovaUI_Heading(front.middle, middle - size * 0.35, look.name, size, 0.5, 1, #FFF6DC);
    var beside = [look.left, look.right];
    for (var i = 0; i < 2; i++) {
        var sprite = beside[i][0];
        var scale = min(1.45, front.sign * 1.06 / sprite_get_height(sprite)) * beside[i][2];
        var width = sprite_get_width(sprite) * scale;
        var height = sprite_get_height(sprite) * scale;
        var x = front.middle + (i == 0 ? -1 : 1) * (half_width + 16) - width / 2;
        NovaUI_Sprite(sprite, beside[i][1], x + sprite_get_xoffset(sprite) * scale, middle - height / 2 + sprite_get_yoffset(sprite) * scale, scale, 1, c_white, 0.7, 0);
    }
    ui.alpha = 1;
}

// ---- What somebody holds

function NovaArcadeFront_DrawKnob(front, kind, x, y, radius, colour = c_black, lit = 0, to_x = 0, to_y = 0, down = 0) {
    var u = global.NovaUI.knob;
    var reach = radius * 1.15 + front.pixel;
    var left = x + min(to_x, 0) - reach;
    var top = y + min(to_y, 0) - reach;
    shader_set_uniform_f(u.middle, x, y);
    shader_set_uniform_f(u.knob, kind, radius, front.pixel, front.alpha);
    shader_set_uniform_f(u.colour, color_get_red(colour) / 255, color_get_green(colour) / 255, color_get_blue(colour) / 255, lit);
    shader_set_uniform_f(u.to, to_x, to_y, down);
    draw_surface_stretched(global.ArcadeVP_Surface, left, top, abs(to_x) + 2 * reach, abs(to_y) + 2 * reach);
}

function NovaArcadeFront_DrawStick(front, x, y, aside, ahead, colour) {
    var tip_x = aside * 6.5;
    var tip_y = -14 + ahead * 4;
    NovaArcadeFront_DrawKnob(front, NovaKnob.Shade, x + 3 + tip_x / 2, y + 3, 15);
    NovaArcadeFront_DrawKnob(front, NovaKnob.Plate, x, y, 8.5);
    NovaArcadeFront_DrawKnob(front, NovaKnob.Shaft, x, y, 1.7, c_black, 0, tip_x, tip_y);
    NovaArcadeFront_DrawKnob(front, NovaKnob.Ball, x + tip_x, y + tip_y, 6.6 + ahead * 0.4, colour);
}

function NovaArcadeFront_DrawButton(front, x, y, radius, colour, lit, down) {
    NovaArcadeFront_DrawKnob(front, NovaKnob.Shade, x + 1.5, y + 2.5, radius * 1.5);
    NovaArcadeFront_DrawKnob(front, NovaKnob.Button, x, y, radius, colour, lit, 0, 0, down);
}

// How far each of them is moved, which follows the hand within a few steps
function NovaArcadeFront_Follow(name, to, quick = 0.5) {
    if (!variable_struct_exists(Tube, "hands")) Tube.hands = {};
    var at = Tube.hands[$ name] ?? 0;
    at = lerp(at, to, 1 - power(1 - quick, Tube.passed));
    Tube.hands[$ name] = at;
    return at;
}

function NovaArcadeFront_DrawPanel(front) {
    var u = global.NovaUI.knob;
    var look = front.look;
    var machine = Tube.machine;
    var time = Tube[$ "drawn"] ?? current_time;
    Tube.passed = clamp((current_time - time) * 0.06, 0, 6);
    Tube.drawn = current_time;
    shader_set(shd_NovaKnob);
    shader_set_uniform_f(u.sign, look.glass[0] * front.lamp, look.glass[1] * front.lamp, look.glass[2] * front.lamp);
    // Small panels have their controls closer to the screen
    var row = front.panel + min(19, (NovaFrontHigh - front.panel) * 0.56);
    var left = front.middle - front.wide;
    var beat = 0.5 + 0.5 * sin(current_time / 240);
    switch (look.play) {
        case "stick":
            var aside = NovaArcadeFront_Follow("aside", input_check("right") - input_check("left"));
            var ahead = NovaArcadeFront_Follow("ahead", input_check("down") - input_check("up"));
            var waits = machine.State == ArcadeState.AttractScreen;
            var acts = NovaArcadeFront_Follow("acts", machine.State == ArcadeState.GameStarted && (input_check(NovaVerb_Confirm) || input_check("sword")), 0.7);
            var starts = NovaArcadeFront_Follow("starts", input_check("inventory") || (waits && input_check(NovaVerb_Confirm)), 0.7);
            var x = left + front.wide * 0.16;
            NovaArcadeFront_DrawStick(front, x, row, aside, ahead, #3C3A48);
            // The four of the author's machines. The last one starts the game
            static buttons = [#FF9A20, #F03038, #40C030, #3878F0];
            for (var i = 0; i < 4; i++) {
                var lit = i == look.button ? 0.12 + 0.6 * acts : i == 3 && waits && machine.Credits > 0 ? 0.25 + 0.6 * beat : 0.04;
                NovaArcadeFront_DrawButton(front, x + 31 + 19 * (i mod 2) + 3 * (i div 2), row - 5.5 + 13.5 * (i div 2), 5.6, buttons[i], lit, i == look.button ? acts : i == 3 ? starts : 0);
            }
            break;
        case "lever":
            var less = NovaArcadeFront_Follow("less", NovaPage_Down("nova_bag_previous"), 0.7);
            var more = NovaArcadeFront_Follow("more", NovaPage_Down("nova_bag_next"), 0.7);
            var spins = machine.State == ArcadeState.GameStarted && machine.GameState == SlotState.Spin;
            if (spins && !(Tube[$ "spins"] ?? false)) Tube.pulled = current_time;
            Tube.spins = spins;
            var pulled = NovaArcadeFront_Follow("pulled", current_time - (Tube[$ "pulled"] ?? -1000) < 300, 0.22);
            var ready = machine.GameReady && !spins;
            NovaArcadeFront_DrawButton(front, left + 14, row, 6, #40D8F0, 0.12 + 0.5 * less, less);
            NovaArcadeFront_DrawButton(front, left + 31, row, 6, #40D8F0, 0.12 + 0.5 * more, more);
            NovaArcadeFront_DrawButton(front, left + 55, row + 1, 9, look.button, ready ? 0.12 + 0.35 * beat : 0.04, NovaArcadeFront_Follow("spin", input_check(NovaVerb_Confirm), 0.7));
            NovaArcadeFront_DrawLever(front, pulled);
            break;
        case "cards":
            for (var i = 0; i < 5; i++) {
                var held = NovaArcadeFront_Follow("held" + string(i), machine.HeldCards[i], 0.5);
                NovaArcadeFront_DrawButton(front, front.middle + ((26.5 + 37 * i) / 100 - 1) * front.wide, front.panel + 6.5, 5.4, #FFC838, 0.05 + 0.75 * held, held);
            }
            var open = machine.State == ArcadeState.GameStarted;
            NovaArcadeFront_DrawButton(front, left + 14, row + 5, 5, #40D8F0, 0.12, NovaArcadeFront_Follow("bets", !open && input_check("item"), 0.7));
            NovaArcadeFront_DrawButton(front, left + 32, row + 5, 7, look.button, machine.GameReady ? 0.12 + 0.35 * beat : 0.04, NovaArcadeFront_Follow("deals", input_check(open ? "item" : NovaVerb_Confirm), 0.7));
            break;
        case "dials": // which channel, and how loud. Nobody can turn them any more
            for (var i = 0; i < 2; i++) {
                var x = left + 16 + 27 * i;
                NovaArcadeFront_DrawKnob(front, NovaKnob.Shade, x + 2, row + 3, 13);
                NovaArcadeFront_DrawKnob(front, NovaKnob.Plate, x, row, 9);
                NovaArcadeFront_DrawKnob(front, NovaKnob.Ball, x, row, 5.4, #2C2430);
                var turned = i == 0 ? -0.9 : 2.2;
                NovaArcadeFront_DrawKnob(front, NovaKnob.Shaft, x + 1.5 * sin(turned), row - 1.5 * cos(turned), 0.8, c_black, 0, 3.4 * sin(turned), -3.4 * cos(turned));
            }
            NovaArcadeFront_DrawButton(front, front.middle + front.wide - 10, row, 2.6, look.button, 0.8, 0);
            break;
    }
    shader_reset();
}

// The arm at the side of a machine that takes money. It comes towards whoever pulls it
function NovaArcadeFront_DrawLever(front, pulled) {
    var x = front.middle + front.wide + 19;
    var y = NovaFrontHigh / 2 + 26;
    var tip_x = 5 + 2 * pulled;
    var tip_y = -46 + 78 * pulled;
    NovaArcadeFront_DrawKnob(front, NovaKnob.Plate, x, y, 6);
    NovaArcadeFront_DrawKnob(front, NovaKnob.Shaft, x, y, 1.9, c_black, 0, tip_x, tip_y);
    NovaArcadeFront_DrawKnob(front, NovaKnob.Ball, x + tip_x, y + tip_y, 7 + 2.4 * sin(pi * min(pulled, 1) * 0.8), #DC1C28);
}
