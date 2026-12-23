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

// ---- Hints for both, drawn over the finished picture (NovaPicture)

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
    var scale = layout.scale;
    draw_set_font(global.Font_Small);
    draw_set_alpha(1);
    prompts = NovaHintRow(prompts, layout.right, layout.footer_y, scale, scale, 12 * scale, 8 * scale, layout.footer_width);
    for (var i = 0; i < array_length(prompts); i++) NovaHintDraw(prompts[i]);
}
