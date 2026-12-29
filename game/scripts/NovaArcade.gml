// The machines with our buttons: A plays, B leaves and never costs anything. The games themselves are the author's.
//
//   between two games   A plays the next one, B leaves, X changes the bet or puts in one more rupee
//   a running game      A does what there is to do. Whoever still knows the author's buttons can jump and shoot with B, so there only SELECT leaves
//   cards on the table  A holds one, X takes new ones for the others, B does nothing

// ---- All machines with a screen, functions of oArcades

function NovaArcade_Rests() { return State == ArcadeState.AttractScreen || (State == ArcadeState.GameOver && NovaRest >= NovaWait); }
function NovaArcade_Plays() { return NovaArcade_Rests() && input_check_pressed(NovaVerb_Confirm); }
function NovaArcade_Leaves() {
    if (!NovaArcade_Rests() || !NovaBackPressed()) return false;
    input_clear_momentary(true);
    return true;
}

// To jump and to shoot in a running game
function NovaArcade_Acts() { return input_check_pressed(NovaVerb_Confirm) || input_check_pressed("sword"); }

// What a round costs, and the round. Of Mothula's Money and of Video Poker
function NovaBet_Step() {
    if (!GameReady || (State != ArcadeState.AttractScreen && State != ArcadeState.GameOver)) return;

    var change = NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous") + input_check_pressed("item");
    if (change != 0) {
        Bet = (Bet + change + 5) mod 5;
        audio_play_sound(Sound_Poker_Blip, 1, false);
    }
    if (input_check_pressed(NovaVerb_Confirm)) {
        if (global.Inventory.ItemData[ItemClass.Rupee].Amount > Bet) State = ArcadeState.GameStartInit;
        else audio_play_sound_stopall(Sound_Error);
    }
}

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
    with (oClawMachine) if (State != ClawMachineState.Reset && NovaPartyScene_IsMine(id)) playing = id;
    if (playing != noone) Claw.machine = playing;
    var part = NovaUI_Move(Claw.motion, playing != noone, 8);
    if (part <= 0 || !instance_exists(Claw.machine)) return;
    var machine = Claw.machine;
    var scale = NovaStatus_Scale(layout);
    var size = 5; // of a pixel of the machine
    var width = 18 * size;
    var height = 13 * size;
    var link = NovaHD_Point(oLink.x, oLink.y);
    // Beside the buttons of a touch screen, for the claw begins at the left
    var covered = (layout.screen_width - NovaTouch_FreeWidth(layout.screen_width, layout.world_top + layout.world_height)) / 2 - layout.world_left;
    var aside = max(20, covered / scale + 11);
    var x = clamp(link[0] * layout.world_x / scale - width / 2, aside, layout.world_width / scale - width - aside);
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

    if (NovaBackPressed()) NovaSlot_Close(); // also while it spins
    else NovaBet_Step();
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

// The screen of a machine, large over the room. In the HD-2D view it goes on like a tube: a bright line gets wide, and then the picture opens.
// When Link steps back it falls together again. The game does not wait for either. A function of oRender, which keeps `Tube`
function NovaArcade_DrawScreen() {
    NovaUI_Move(Tube, global.ArcadeVP_Show, global.ArcadeVP_Show ? 15 : 9);
    if (!NovaHD_On()) Tube.part = global.ArcadeVP_Show;
    if (Tube.part <= 0 || !surface_exists(global.ArcadeVP_Surface)) return;
    var across = NovaUI_Ease(clamp(Tube.part / 0.45, 0, 1));
    var open = NovaArcade_Opens();
    var width = global.ArcadeVP_RenderW * (0.04 + 0.96 * across);
    var height = max(4, global.ArcadeVP_RenderH * open);
    var x = global.ArcadeVP_RenderX - 288 + (global.ArcadeVP_RenderW - width) / 2;
    var y = global.ArcadeVP_RenderY + (global.ArcadeVP_RenderH - height) / 2;
    draw_set_color(c_black);
    draw_set_alpha(NovaHD_GoesOn() ? 0 : NovaHD_On() ? 0.22 * across : 0.5); // the view darkens all that the window shows (Staging::play)
    draw_rectangle(0, 0, 1023, 895, false);
    if (NovaHD_On() && NovaArcadeFront_Look() != undefined) { // the dark glass of its machine, before there is a picture on it
        draw_set_color(#08070D);
        draw_set_alpha(across);
        draw_rectangle(global.ArcadeVP_RenderX - 288, global.ArcadeVP_RenderY, global.ArcadeVP_RenderX - 289 + global.ArcadeVP_RenderW, global.ArcadeVP_RenderY + global.ArcadeVP_RenderH - 1, false);
    }
    draw_set_color(c_white);
    draw_set_alpha(1);
    CRT_Do_Stretch(global.ArcadeVP_Surface, x, y, width, height, global.ArcadeVP_Sizes, true, 0.2, true, 0.025, 80, true, true, true, 0.04);
    if (open >= 1) return;
    gpu_set_blendmode(bm_add);
    draw_set_color(#DCEEFF);
    draw_set_alpha(0.85 * power(1 - open, 4));
    draw_rectangle(x + width * 0.03, y, x + width * 0.97, y + height - 1, false);
    gpu_set_blendmode(bm_normal);
    draw_set_color(c_white);
    draw_set_alpha(1);
}

// How far its picture is open, from 0 to 1
function NovaArcade_Opens() { return NovaUI_Ease(clamp((Tube.part - 0.45) / 0.55, 0, 1)); }

// The machine around it (NovaArcadeFront.gml), or a line of gold
function NovaArcade_DrawFrame(layout) {
    if (Tube.part <= 0 || NovaArcadeFront_Draw(layout)) return;
    var open = NovaArcade_Opens();
    if (open <= 0) return;
    var scale = NovaStatus_Scale(layout);
    var wide = layout.world_width / 1024 / scale;
    var high = layout.world_height / 896 / scale;
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    NovaUI_DrawGlass({glass: [0, 0, 0, 0], line: [0.973, 0.816, 0.376, 0.95], shape: [3.6, 0.6, 0.55, 0], shade: [0, 0, 0, 0], sheen: 0},
        (global.ArcadeVP_RenderX - 288) * wide - 3, global.ArcadeVP_RenderY * high - 3, global.ArcadeVP_RenderW * wide + 6, global.ArcadeVP_RenderH * high + 6,
        open * open);
    NovaUI_End();
}

// What the buttons do at a machine

function NovaArcade_Prompts(layout) {
    if (instance_exists(oDialogueBox)) return;
    if (NovaHD_On() && global.ArcadeVP_Show) NovaTouch_Need([NovaVerb_Confirm, NovaVerb_Back, "item", "menu_access"]); // neither bag nor status there
    var prompts = [];
    with (oClawMachine) {
        if (State == ClawMachineState.Reset || !NovaPartyScene_IsMine(id)) continue;
        if (State == ClawMachineState.MoveClaw && ClawX > 6) NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.grab"));
        NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
    }
    with (oArcades) if (NovaPartyScene_DrawsGame()) NovaArcade_AddPrompts(prompts);
    NovaFair_AddPrompts(prompts);
    NovaPool_AddPrompts(prompts);
    NovaIce_AddPrompts(prompts);
    if (NovaPlay_Plays(oNovaDance)) {
        with (oNovaDance) NovaDance_Over(layout);
        if (NovaHD_On()) NovaTouch_Need([NovaVerb_Confirm, NovaVerb_Back]);
        NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
    }
    if (array_length(prompts) == 0) return;
    if (NovaHD_On()) NovaPrompt_DrawRow(layout, prompts, 1, global.ArcadeVP_Show);
    else NovaHint_DrawFlat(prompts, layout);
}

function NovaArcade_AddPrompt(prompts, verb, label) { array_push(prompts, {binding: NovaBinding(verb), label: label}); }

// A function of oArcades
function NovaArcade_AddPrompts(prompts) {
    var plays = State == ArcadeState.GameStarted;
    var rests = NovaArcade_Rests();
    switch (object_index) {
        case oArcade_Mothula:
        case oArcade_Poker:
            if (rests && GameReady) {
                NovaArcade_AddPrompt(prompts, "item", Say("arcade.do.bet"));
                NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, object_index == oArcade_Poker ? Say("arcade.do.deal") : Say("arcade.do.spin"));
            }
            if (object_index == oArcade_Poker && plays && GameState == PokerState.Hold) {
                NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.hold"));
                if (GameReady) NovaArcade_AddPrompt(prompts, "item", Say("arcade.do.draw"));
            }
            break;

        case oArcade_Pitfall:
        case oArcade_Zerberk:
            if (plays) {
                NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, object_index == oArcade_Pitfall ? Say("arcade.do.jump") : Say("arcade.do.shoot"));
                NovaArcade_AddPrompt(prompts, "menu_access", Say("arcade.do.quit"));
            } else if (rests) NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, State == ArcadeState.GameOver ? Say("arcade.do.again") : (Credits > 0 ? Say("arcade.do.start") : Say("arcade.do.insert")));
            if (object_index == oArcade_Zerberk) with (oZerberk_MiniArcade_Game) { // the little machine in one of its rooms
                NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, State == MiniArcadeState.Start ? Say("arcade.do.shoot") : (State == MiniArcadeState.GameOver ? Say("arcade.do.again") : Say("arcade.do.start")));
                if (State == MiniArcadeState.Start) NovaArcade_AddPrompt(prompts, "menu_access", Say("arcade.do.quit"));
                else NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
            }
            break;
    }
    if (rests || (plays && object_index == oArcade_Mothula)) NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
}
