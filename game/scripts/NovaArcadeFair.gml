// Two attractions of the hall (NovaArcadeHall.gml) that have no screen. With his own blade the hero sends a puck up a tower, past a chicken, a soldier and a
// knight to the princess and her bell. And a cucco of wood rocks whoever climbs onto it. What a blow is good for lies in his hand alone, nothing here throws
// the dice. engine/tools/arcade_fair.py paints both, and engine/view/arcade_fair.cpp builds their bodies.

// Their rules, in rupees: what a blow or a ride costs, what the bell gives, and how often it does that while he is in the hall
#macro NovaFairPrice 1
#macro NovaFairPrize 2
#macro NovaFairPrizes 1

#macro NovaFairClimb 36     // steps: so long the light beside the plate climbs, and as long it falls
#macro NovaFairWeight 0.00045  // of the puck. So much slower it gets in every step up, as a part of its way to the bell, and down three times as much faster
#macro NovaFairHangs 16     // steps that it stays where it turns
#macro NovaFairCheers 170   // steps that somebody claps for him
#macro NovaFairLong 600     // steps of a ride, as many as its song has
#macro NovaFairBar 60       // and of a bar of that, in which the cucco rocks once
#macro NovaFairSaddle 32    // how high his feet are in it
#macro NovaFairLamp 0       // which of NovaArcade_Lamps the tower has

enum NovaFairState { Free, Aims, Strikes, Rides }

// ---- In the hall. NovaArcade_Furnish calls this when everything else stands

function NovaFair_Furnish(_RoomIndex, floor) {
    NovaFair_Put(_RoomIndex, floor, oNovaFairTower, 256, 214, 44, 20);
    NovaFair_Put(_RoomIndex, floor, oNovaFairCucco, 450, 264, 38, 18);
}

function NovaFair_Put(_RoomIndex, floor, object, x, y, wide, deep) {
    var light = NovaArcade_LightAt(x, y);
    instance_create_layer(Room.x + x, Room.y + y, "Objs_Upper", object, {RoomIndex: _RoomIndex, Floor: floor, NovaLight: light, NovaLit: NovaArcade_Shade(light)});
    WallObj_Create("Objs_Upper", Room.x + x - wide / 2, Room.y + y - deep, wide / 8, deep / 8);
}

// Something of one of the two that moves by itself, a little before it. How far it is on its way is its NovaMoved, which the HD-2D view knows
function NovaFair_AddPart(sprite, before) {
    return instance_create_layer(x, y + before, layer, oNovaFairPart, {RoomIndex: RoomIndex, Floor: Floor, NovaLight: NovaLight, NovaLit: NovaLit, sprite_index: sprite, NovaMoved: 0});
}

// ---- What the hero can do there

// The one that he stands before if it is free, or noone. A function of oLink
function NovaFair_Before() {
    if (Facing == UP) with (oNovaFairTower) if (NovaFair_IsReady() && abs(other.x - x) < 14 && other.y > y && other.y < y + 22) return id;
    var ahead = x + (Facing == RIGHT ? 14 : Facing == LEFT ? -14 : 0), down = y - 5 + (Facing == DOWN ? 12 : Facing == UP ? -14 : 0);
    with (oNovaFairCucco) if (State == NovaFairState.Free && abs(ahead - x) < 19 && down > y - 20 && down < y + 2) return id;
    return noone;
}

// What the button does there: the flat picture says what that costs, and over the other one this word gets its price (NovaPrices_Before)
function NovaFair_Word() { return NovaHD_On() ? "INSPECT" : Say("arcade.fair.price", {count: NovaFairPrice}); }

// He pays and begins. A function of the tower or of the cucco
function NovaFair_Begin() {
    if (object_index == oNovaFairTower && global.Inventory.ItemData[ItemClass.Sword].Index == -1) {
        MsgBox(Say("arcade.fair.no_sword"));
        return;
    }
    if (global.Inventory.ItemData[ItemClass.Rupee].Amount + oHUD.AddRupees < NovaFairPrice) {
        MsgBox(Say("play.machine.too_poor"));
        return;
    }
    oHUD.AddRupees -= NovaFairPrice;
    audio_play_sound(Sound_Arcade_InsertCoin, 1, false);
    global.Paused = true;
    input_clear_momentary(true); // the same press would strike already
    Time = 0;
    var rides = object_index == oNovaFairCucco;
    State = rides ? NovaFairState.Rides : NovaFairState.Aims;
    if (rides) NovaFair_Mount();
    else {
        Reached = 0; // what the last blow has lit
        Shown = 0;
    }
    with (oLink) {
        if (rides) Facing = LEFT;
        UpdateState(LinkState.Idle);
    }
}

function NovaFair_Release() {
    State = NovaFairState.Free;
    global.Paused = false;
    with (oLink) UpdateState(LinkState.Standing);
    input_clear_momentary(true);
}

function NovaFair_AddPrompts(prompts) {
    with (oNovaFairTower) if (State == NovaFairState.Aims) {
        NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.strike"));
        NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
    }
    with (oNovaFairCucco) if (State == NovaFairState.Rides && !Leaves) {
        NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.cluck"));
        NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
    }
}

// ---- The tower, functions of oNovaFairTower

// Not while the puck is still on its way
function NovaFair_IsReady() { return State == NovaFairState.Free && Puck == 0 && Speed == 0; }

function NovaFair_StepTower() {
    if (RoomIndex != global.CurrentRoomIndex) {
        Given = 0; // the next time he comes in it pays again
        return;
    }
    Timer++;
    if (State == NovaFairState.Aims) NovaFair_Aim();
    else if (State == NovaFairState.Strikes && (oLink.State != LinkState.Sword || oLink.image_index >= 5)) NovaFair_Hit();
    NovaFair_MovePuck();
    Swung++;
    Bell.NovaMoved = Swung < 400 ? exp(Swung / -75) * sin(Swung * 0.15) : 0;
    Bell.image_index = 6 + NovaFair_Shines(); // its paints. The flat picture has it in that of the tower
    if (Floor.Cheer > 0) Floor.Cheer--;
    Floor.Strikes = !NovaFair_IsReady() || Floor.Cheer > 0;
    Floor.Puck = Puck;
    NovaFair_Glow();
}

// The light beside the plate climbs through five lamps and falls again. One press strikes with as many of them as are lit
function NovaFair_Aim() {
    static heights = [1, 1.12, 1.26, 1.5, 2];
    oLink.x += clamp(x - oLink.x, -1, 1);
    if (NovaBackPressed()) {
        oHUD.AddRupees += NovaFairPrice;
        Lamps = 0;
        NovaFair_Release();
        return;
    }
    var part = (Time++ mod (2 * NovaFairClimb)) / NovaFairClimb;
    Light = part > 1 ? 2 - part : part;
    var lamps = 1 + (Light >= 0.08) + (Light >= 0.36) + (Light >= 0.64) + (Light >= 0.92);
    if (lamps > Lamps) audio_play_sound(Sound_NovaFair_Tick, 1, false, 1, 0, heights[lamps - 1]);
    Lamps = lamps;
    if (!input_check_pressed(NovaVerb_Confirm)) return;
    State = NovaFairState.Strikes;
    global.Paused = false;
    with (oLink) UpdateState(LinkState.Sword);
}

// His blade meets the plate. From now on the puck flies by itself, and he may go
function NovaFair_Hit() {
    // How high it flies with so many lamps, and how much higher just before the next one. One hardly moves it, two are good for the chicken, three for the
    // soldier and four for the knight, or even for the princess. But the bell needs all five
    static least = [0.04, 0.13, 0.37, 0.60, 1.03], more = [0, 0.20, 0.18, 0.37, 0];
    State = NovaFairState.Free;
    Climbs = true;
    Rang = false;
    Reached = 0;
    Shown = 90;
    Said = "EGG";
    audio_play_sound(Sound_NovaFair_Blow, 1, false, 0.5 + 0.1 * Lamps);
    NovaPulse(0.2 + 0.14 * Lamps, 0.4);
    instance_create_layer(x, y + 1, layer, oNovaFairStar, {RoomIndex: RoomIndex, Floor: Floor});
    Speed = sqrt(2 * NovaFairWeight * (least[Lamps - 1] + more[Lamps - 1] * frac((Light - 0.08) / 0.28)));
}

// It takes a second to the bell, and the slower it gets the less one knows. Each picture that it passes has its note
function NovaFair_MovePuck() {
    static fields = [0.10, 0.34, 0.57, 0.845];
    static names = ["CHICKEN", "SOLDIER", "KNIGHT", "ALMOST!"];
    static heights = [0.75, 1, 1.25, 1.5]; // G, C, E and G, and the bell is the C above them
    if (Puck == 0 && Speed == 0) {
        if (Shown > 0) Shown--;
        else if (State == NovaFairState.Free) {
            Reached = 0;
            Lamps = 0;
        }
        return;
    }
    if (Hangs > 0) {
        Hangs--;
        return;
    }
    Speed -= Climbs ? NovaFairWeight : 3 * NovaFairWeight;
    Puck += Speed;
    if (Climbs) {
        if (Reached < 4 && Puck >= fields[Reached]) {
            audio_play_sound(Sound_NovaFair_Note, 1, false, 0.7 + 0.1 * Reached, 0, heights[Reached]);
            Said = names[Reached++];
        }
        if (Puck >= 1) NovaFair_Ring();
        else if (Speed <= 0) {
            Climbs = false;
            Speed = 0;
            Hangs = NovaFairHangs;
            if (Reached == 1) audio_play_sound(Sound_Chicken, 1, false);
        }
        return;
    }
    if (Puck > 0) return;
    // It jumps once more where it lands
    Puck = 0;
    var hard = Speed < -0.012;
    if (hard) audio_play_sound(Sound_NovaFair_Landing, 1, false, clamp(-Speed * 22, 0.3, 1));
    Speed = hard ? -0.22 * Speed : 0;
}

function NovaFair_Ring() {
    Climbs = false;
    Rang = true;
    Said = "MY HERO!";
    Puck = 1;
    Speed = -0.35 * Speed;
    Swung = 0;
    Shown = 150;
    audio_play_sound(Sound_NovaFair_Bell, 1, false);
    NovaPulse(0.5, 1);
    Floor.Cheer = NovaFairCheers;
    if (Given++ < NovaFairPrizes) oHUD.AddRupees += NovaFairPrize;
}

// The word on its sign. As long as nobody strikes it says what that costs and what one can win
function NovaFair_Text() {
    if (State == NovaFairState.Aims || State == NovaFairState.Strikes) return "STRONG?";
    if (!NovaFair_IsReady() || Shown > 0) return Said;
    if ((Timer div 120) mod 2 == 0) return NovaFair_Price();
    return Given < NovaFairPrizes ? "WIN " + string(NovaFairPrize) : "FOR FUN";
}
function NovaFair_Price() { return string(NovaFairPrice) + (NovaFairPrice == 1 ? " RUPEE" : " RUPEES"); }

// Whether a field has light. All of them blink when the bell has rung
function NovaFair_IsLit(field) { return field < Reached && (!Rang || Shown < 30 || (Timer div 7 + field) mod 2 == 0); }

// Letters of three pixels, or as wide as this says, in the middle of 34. The sprite may have more pixels for each of those
function NovaFair_Say(text, left, top, sprite, size) {
    static letters = "0123456789ACDEFGHIKLMNOPRSTUWY?!";
    static shades = [#FFFAF0, #D2FF9E, #A4F8F4, #FF9CE4, #FFCE86];
    var wide = function(letter) { return letter == " " ? 2 : letter == "M" || letter == "W" ? 5 : letter == "N" ? 4 : letter == "I" || letter == "!" ? 1 : 3; };
    var long = -1, count = string_length(text);
    for (var i = 1; i <= count; i++) long += wide(string_char_at(text, i)) + 1;
    left += (34 - long) div 2;
    var shade = Shown > 0 ? shades[Reached] : shades[4];
    for (var i = 1; i <= count; i++) {
        var letter = string_char_at(text, i);
        if (letter != " ") draw_sprite_ext(sprite, string_pos(letter, letters) - 1, left, top, size, size, 0, shade, 1);
        left += wide(letter) + 1;
    }
}

// Which half of the lamps around the bell has light: they take turns, and after it has rung they hurry
function NovaFair_Shines() { return (Timer div (Swung < 150 ? 7 : 45)) mod 2; }

function NovaFair_DrawTower() {
    if (x + 24 < Floor.NearLeft || x - 24 > Floor.NearRight || y < Floor.NearTop || y - 94 > Floor.NearEnd) return;
    if (!Floor.IsFlat) {
        NovaFair_DrawTray();
        return;
    }
    NovaArcade_DrawLit(sNovaFair_Tower, 0, x, y);
    var left = x - 22, top = y - 94;
    for (var k = 0; k < 4; k++) if (NovaFair_IsLit(k)) draw_sprite(sNovaFair_Field, k, left, top + 59 - 11 * k);
    for (var k = 0; k < Lamps; k++) {
        draw_sprite(sNovaFair_Lamp, 5 + k, left + 4, top + 87 - 2 * k);
        draw_sprite(sNovaFair_Lamp, 5 + k, left + 36, top + 87 - 2 * k);
    }
    NovaFair_Say(NovaFair_Text(), left + 5, top + 72, sNovaFair_Letters, 1);
    draw_sprite_ext(sNovaFair_Puck, 0, left + 22, top + 70 - round(42 * Puck), 1, 1, 0, NovaLit, 1);
    draw_sprite(sNovaFair_Shine, NovaFair_Shines(), left, top);
    draw_sprite_ext(sNovaFair_Bell, 2 + round(2 * Bell.NovaMoved), left + 22, top + 24, 1, 1, 0, NovaLit, 1);
    // The game draws his blade behind everything that stands
    if (oLink.State == LinkState.Sword && abs(oLink.x - x) < 16 && oLink.y > y && oLink.y < y + 24) with (oSword) event_perform(ev_draw, 0);
}

// For the HD-2D view: only what its body takes its colours from (arcade_fair.py)
function NovaFair_DrawTray() {
    NovaArcade_DrawLit(sNovaFair_Tray, 0, x, y);
    var left = x - 24, top = y - 52;
    draw_sprite_ext(sNovaFair_Board, 0, left, top, 0.25, 0.25, 0, c_white, 1);
    NovaFair_Say(NovaFair_Text(), left, top + 1, sNovaFair_Shining, 0.25);
    for (var k = 0; k < Lamps; k++) draw_sprite_part(sNovaFair_Lamp, 5 + k, 2, 0, 2, 2, left + 36 + 2 * k, top);
    for (var k = 0; k < 4; k++) {
        if (!NovaFair_IsLit(k)) continue;
        draw_sprite_part(sNovaFair_Lamp, 6 + k, 2, 0, 2, 2, left + 36 + 2 * k, top + 3);
        draw_sprite_part(sNovaFair_Field, k, 8, 0, 11, 11, left, top + 41 - 11 * k);
        draw_sprite_part(sNovaFair_Field, k, 25, 0, 11, 11, left + 11, top + 41 - 11 * k);
        draw_sprite(sNovaFair_Paints, k, left + 24, top + 8 + 2 * k);
    }
}

// Its lamp in the HD-2D view gets brighter with every field, and the bell makes it golden for a while
function NovaFair_Glow() {
    var much = Floor.Cheer > 0 ? 1.6 + 0.5 * sin(Timer * 0.45) : 1 + 0.12 * (Shown > 0 ? Reached : Lamps);
    if (much == Glow) return;
    Glow = much;
    var hung = global.Level.Rooms[RoomIndex].NovaArcadeLamps, own = NovaArcade_Lamps()[NovaFairLamp];
    for (var k = 0; k < 3; k++) hung[@ 6 * NovaFairLamp + 3 + k] = own[3 + k] * much;
}

// ---- The cucco, functions of oNovaFairCucco

function NovaFair_Mount() {
    FromX = oLink.x;
    FromY = oLink.y;
    Up = 0;
    Rode = 0;
    Leaves = false;
}

function NovaFair_StepCucco() {
    if (RoomIndex != global.CurrentRoomIndex) return;
    Timer++;
    var rides = State == NovaFairState.Rides;
    Floor.Rides = rides && !Leaves;
    Strong = lerp(Strong, Floor.Rides && Up == 1 ? 1 : 0, 0.05);
    Kick *= 0.96;
    if (Strong > 0.02) Phase++;
    else Phase = 0;
    NovaMoved = Strong * (0.76 + 0.24 * Kick) * sin(2 * pi * Phase / NovaFairBar);
    Wing.NovaMoved = NovaMoved;
    Wing.image_index = Floor.IsFlat ? round(3 + 3 * NovaMoved) : 3;
    if (Strong > 0.3 && Phase mod (NovaFairBar / 2) == 0) audio_play_sound(Sound_NovaFair_Creak, 1, false, 0.5 * Strong, 0, Phase mod NovaFairBar == 0 ? 1 : 0.88);
    if (rides) NovaFair_Ride();
}

function NovaFair_Ride() {
    Up = clamp(Up + (Leaves ? -1 : 1) / 16, 0, 1);
    var hero = oLink;
    hero.x = lerp(FromX, x + 4 + 3.5 * NovaMoved, Up); // and rocks with it
    hero.y = lerp(FromY, y + 1.6, Up);
    hero.NovaUp = NovaFairSaddle * Up + 9 * sin(pi * Up);
    hero.NovaSits = Up == 1;
    if (Up == 0) {
        hero.x = FromX;
        hero.y = FromY;
        hero.NovaUp = 0;
        Music_Fade(1, 12);
        NovaFair_Release();
        return;
    }
    if (Leaves) return;
    if (Up == 1) {
        if (Rode == 0) {
            Song = audio_play_sound(Sound_NovaFair_Song, 1, false);
            Music_Fade(0.35, 12);
        }
        if (Rode++ mod 40 == 20) NovaFair_Shed();
        if (input_check_pressed(NovaVerb_Confirm) && Kick < 0.5) {
            Kick = 1;
            audio_play_sound(Sound_Chicken, 1, false, 1, 0, 1.1);
            repeat (4) NovaFair_Shed();
        }
    }
    if (Rode < NovaFairLong && !NovaBackPressed()) return;
    if (Rode < NovaFairLong) audio_sound_gain(Song, 0, 250);
    Leaves = true;
}

// One of its feathers of cloth gets loose, each somewhere else
function NovaFair_Shed() {
    var k = Shed++;
    instance_create_layer(x + 4 + (k * 7) mod 13, y + 3 + (k * 5) mod 9, layer, oNovaFairFeather,
        {RoomIndex: RoomIndex, Floor: Floor, Look: k mod 3, Up: 22 + (k * 11) mod 9, Drift: ((k * 3) mod 7 - 4) * 0.09});
}

function NovaFair_DrawCucco() {
    if (x + 24 < Floor.NearLeft || x - 24 > Floor.NearRight || y < Floor.NearTop || y - 42 > Floor.NearEnd) return;
    static rim = [[4, 34], [6, 36], [10, 37], [15, 38], [21, 38], [27, 38], [32, 37], [36, 36], [38, 34]];
    NovaArcade_DrawLit(sNovaFair_Ride, Floor.IsFlat ? round(3 + 3 * NovaMoved) : 3, x, y);
    // The lamps on its rim run around while somebody rides
    var step = Timer div (State == NovaFairState.Rides ? 6 : 40);
    for (var i = 0; i < array_length(rim); i++) draw_sprite(sNovaFair_Bulb, 2 * (i mod 3) + ((i + step) mod 3 == 0), x - 22 + rim[i][0], y - 42 + rim[i][1]);
}

// The hero above the floor, on the cucco or on his way there. The HD-2D view has him there by itself (Things::find_stand). A function of oLink
function NovaFair_DrawRider() {
    if (!variable_instance_exists(id, "NovaUp") || NovaUp <= 0) return false;
    var left = x - sprite_xoffset, top = y - sprite_yoffset - (NovaHD_On() ? 0 : round(0.74 * NovaUp)), sits = false;
    with (oNovaFairCucco) if (State == NovaFairState.Rides && Up == 1) sits = true;
    if (NovaOwn_DrawFlat(x, top + sprite_yoffset, true, sprite_index, image_index, sits ? NovaOwnFeet - 6 : NovaOwnPage)) return true;
    Link_PixelRender();
    if (sits) {
        // The wing does not hide all of him that is below his belt, and further back even less
        var high = sprite_yoffset - 6;
        draw_sprite_part(sprite_index, image_index, 0, 0, sprite_width, high, left, top);
        draw_sprite_part(sprite_index, image_index, 0, high, sprite_xoffset + 2, 3, left, top + high);
    } else draw_sprite(sprite_index, image_index, left + sprite_xoffset, top + sprite_yoffset);
    shader_reset();
    return true;
}

// ---- Whoever stands around them (NovaArcadeGuests.gml), functions of oNovaArcadePerson

// Somebody who waits near one of the two. He has two pictures, for when nothing happens and for when somebody plays, and turns to him then. `Way` says which of
// the two it is, how much later than others he does something, and to which side he looks (1 west, 2 east): a child hops along with the ride, and at the
// tower they follow the puck with their heads and clap at the bell
function NovaFair_Watch() {
    var at_cucco = Way[0] == 1;
    var busy = at_cucco ? Floor.Rides : Floor.Strikes;
    sprite_index = Poses[busy ? 1 : 0];
    image_index = 0;
    Claps = -1;
    Hop = 0;
    if (at_cucco) {
        var beat = (Floor.Timer + Way[1]) mod NovaFairBar;
        if (busy && beat < 16) Hop = 5 * sin(beat * pi / 16);
        return;
    }
    Looks = (Floor.Puck > 0.25) + (Floor.Puck > 0.6);
    var since = NovaFairCheers - Way[1] - Floor.Cheer;
    if (Floor.Cheer <= 0 || since < 0) return;
    if (since < 18) Hop = 6 * sin(since * pi / 18);
    var clap = (since + Way[1]) mod 13;
    Claps = 2 * Way[2] + (clap < 6);
    if (clap == 0) NovaArcade_Hear(Sound_NovaFair_Clap, 0.8, 0.94 + 0.02 * ((since + Way[1] * 3) mod 7));
}

// Whoever looks up to the puck has his head a pixel higher, and further back when that is far up. His neck gets as much longer
function NovaFair_DrawLooking(left, top) {
    var neck = 13, brow = 6;
    draw_sprite_part(sprite_index, image_index, 0, neck - 1, sprite_width, sprite_height - neck + 1, left, top + neck - 1);
    draw_sprite_part(sprite_index, image_index, 0, brow, sprite_width, neck - brow, left, top + brow - 1);
    draw_sprite_part(sprite_index, image_index, 0, 0, sprite_width, brow, left + (Looks < 2 ? 0 : Way[2] == 1 ? 1 : -1), top - 1);
}

// Everybody else hears that bell, one after the other, and hops
function NovaFair_Hears() {
    var since = NovaFairCheers - Floor.Cheer - point_distance(x, y, Floor.x + 256, Floor.y + 214) / 5;
    return Floor.Cheer > 0 && since > 0 && since < 13 && Lift == 0 ? 4 * sin(since * pi / 13) : 0;
}
