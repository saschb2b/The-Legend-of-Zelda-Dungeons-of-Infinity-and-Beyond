// The claw machine and the slot machine with our buttons: A plays, B leaves at any time. The games themselves are the author's.

// ---- Claw machine, functions of oClawMachine

// Before the grab a game costs nothing. After it the result, which was fixed from the start, counts at once
function NovaClaw_Close() {
    if (State == ClawMachineState.MoveClaw) {
        Win = false;
        oHUD.AddRupees += ClawMachineCost;
    } else if (Win && (State == ClawMachineState.Drop || State == ClawMachineState.Grab)) Prizes--; // otherwise counted when the claw goes up
    for (var i = 0; i < 4; i++) alarm[i] = -1;
    audio_stop_sound(Sound_ClawMachine_Motor);
    audio_stop_sound(Sound_ClawMachine_Raise);
    ClawX = 0;
    ClawY = 0;
    State = ClawMachineState.GameOver;
    input_clear_momentary(true);
}

// The HD-2D picture has the machine behind Link's head. So while he plays, its window hangs large on glass of its own beside him.
// A function of oRender, which keeps `Claw`
function NovaClaw_DrawWindow(layout) {
    var playing = noone;
    with (oClawMachine) if (State != ClawMachineState.Reset) playing = id;
    if (playing != noone) Claw.machine = playing;
    var part = NovaUI_Move(Claw.motion, playing != noone, 8);
    if (part <= 0 || !instance_exists(Claw.machine)) return;
    var machine = Claw.machine;
    var scale = NovaStatus_Scale(layout);
    var size = 5; // of a pixel of the machine
    var width = 18 * size;
    var height = 13 * size;
    var link = NovaHD_Point(oLink.x, oLink.y);
    var x = clamp(link[0] * layout.world_x / scale - width / 2, 20, layout.world_width / scale - width - 20);
    var y = link[1] * layout.world_y / scale + (link[1] < 120 ? 20 : -height - 48);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    global.NovaUI.alpha = part;
    y += 4 * (1 - part);
    NovaUI_Panel(x - 7, y - 7, width + 14, height + 14);
    NovaUI_Fill(x - 1, y - 1, width + 2, height + 2, #22242A);
    NovaUI_SpritePart(sClawMachine_Window, clamp(5 - machine.Prizes, 0, 5), 0, 0, 18, 13, x, y, size, size);
    var left = x + (machine.ClawX - 1) * size;
    var deep = machine.ClawY * size;
    // What it holds falls behind the lower edge
    if (machine.Win && (machine.State == ClawMachineState.RaiseClaw || machine.State == ClawMachineState.DropPrize)) {
        var top = machine.ClawY + 5 + machine.DropItemY;
        if (top < 13) NovaUI_SpritePart(sClawMachine_Item, 0, 0, 0, 6, min(6, 13 - top), left + 1.5 * size, y + top * size, size, size);
    }
    // Its stem gets longer, and an open claw goes behind the edge at the right
    var seen = min(9, 19 - machine.ClawX);
    NovaUI_SpritePart(sClawMachine_Claw, machine.ClawImg, 0, 0, seen, 2, left, y, size, size);
    NovaUI_SpritePart(sClawMachine_Claw, machine.ClawImg, 0, 1.4, seen, 0.2, left, y + 2 * size, size, deep / 0.2);
    NovaUI_SpritePart(sClawMachine_Claw, machine.ClawImg, 0, 2, seen, 6, left, y + 2 * size + deep, size, size);
    NovaUI_End();
}

// ---- Mothula's Money, functions of oArcade_Mothula

function NovaSlot_Step() {
    if (State == ArcadeState.UnUsed || State == ArcadeState.Unload) return;

    if (NovaBackPressed()) {
        NovaSlot_Close();
        return;
    }
    if (!GameReady || (State != ArcadeState.AttractScreen && State != ArcadeState.GameOver)) return;

    var change = input_check_pressed("nova_bag_next") - input_check_pressed("nova_bag_previous");
    if (change != 0) {
        Bet = (Bet + change + 5) mod 5;
        audio_play_sound(Sound_Poker_Blip, 1, false);
    }
    if (input_check_pressed(NovaVerb_Confirm)) {
        if (global.Inventory.ItemData[ItemClass.Rupee].Amount > Bet) State = ArcadeState.GameStartInit;
        else audio_play_sound_stopall(Sound_Error);
    }
}

// Pays what the running game has won, once
function NovaSlot_Settle() {
    GameState = SlotState.Win;
    State = ArcadeState.GameOver;

    audio_stop_sound(Sound_SlotSpin);
    WinSound = WinSounds[ReelSpinResult];
    if (ReelSpinResult != MothulaSlotSymbol.None) audio_play_sound(WinSound, 1, false);

    WinAmount = WinMul[ReelSpinResult] * (Bet + 1);
    var rupees = global.Inventory.ItemData[ItemClass.Rupee];
    rupees.Amount = min(rupees.Amount + WinAmount, max(rupees.Amount, NovaRupeeMax()));

    GameReady = false;
    alarm[4] = GameReadyDelay;
}

function NovaSlot_Close() {
    if (State == ArcadeState.GameStarted) {
        NovaSlot_Settle();
        WinSound = noone; // it plays to its end
    }
    for (var i = 0; i < 3; i++) ReelSpin[i] = false;
    for (var i = 1; i < 5; i++) alarm[i] = -1;
    GameReady = true;
    State = ArcadeState.Unload;
    input_clear_momentary(true);
}

// ---- Over the finished picture (NovaPicture)

// A line of gold around the screen of a machine
function NovaArcade_DrawFrame(layout) {
    if (!global.ArcadeVP_Show) return;
    var scale = NovaStatus_Scale(layout);
    var wide = layout.world_width / 1024 / scale;
    var high = layout.world_height / 896 / scale;
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    NovaUI_DrawGlass({glass: [0, 0, 0, 0], line: [0.973, 0.816, 0.376, 0.95], shape: [3.6, 0.6, 0.55, 0], shade: [0, 0, 0, 0], sheen: 0},
        (global.ArcadeVP_RenderX - 288) * wide - 3, global.ArcadeVP_RenderY * high - 3, global.ArcadeVP_RenderW * wide + 6, global.ArcadeVP_RenderH * high + 6, 1);
    NovaUI_End();
}

// The hints of both

function NovaArcade_Prompts(layout) {
    if (instance_exists(oDialogueBox)) return;
    var close = {binding: NovaBinding(NovaVerb_Back), label: "CLOSE"};
    var prompts = [];
    with (oArcade_Mothula) {
        if (State == ArcadeState.UnUsed) continue;
        if (GameReady && (State == ArcadeState.AttractScreen || State == ArcadeState.GameOver)) {
            array_push(prompts, {binding: NovaBinding("nova_bag_previous"), binding2: NovaBinding("nova_bag_next"), label: "BET"});
            array_push(prompts, {binding: NovaBinding(NovaVerb_Confirm), label: "SPIN"});
        }
        array_push(prompts, close);
    }
    with (oClawMachine) {
        if (State == ClawMachineState.Reset) continue;
        if (State == ClawMachineState.MoveClaw && ClawX > 6) array_push(prompts, {binding: NovaBinding(NovaVerb_Confirm), label: "GRAB"});
        array_push(prompts, close);
    }
    if (array_length(prompts) == 0) return;
    if (NovaHD_On()) {
        NovaPrompt_DrawRow(layout, prompts);
        return;
    }
    var scale = layout.scale;
    draw_set_font(global.Font_Small);
    draw_set_alpha(1);
    prompts = NovaHintRow(prompts, layout.right, layout.footer_y, scale, scale, 12 * scale, 8 * scale, layout.footer_width);
    for (var i = 0; i < array_length(prompts); i++) NovaHintDraw(prompts[i]);
}
