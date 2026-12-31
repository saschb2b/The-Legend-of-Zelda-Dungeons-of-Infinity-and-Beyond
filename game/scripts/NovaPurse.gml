// The last cell of Bags when friends play together. The choice lives on the giver's oInventory, never in the saved bags.
// Like a gift of gear it uses the usual inventory buttons. Nobody opens a page on the other side.

#macro NovaPurseCell 4

function NovaPurse_Selected() { return Page == NovaInventoryPage.Bags && Cell == NovaPurseCell; }

// The HUD counts purchases down and pickups up over several steps. A challenge discards any excess at the end of that count.
// Without a challenge a pickup can take the purse past four digits. Giving must leave those extra rupees alone.
function NovaPurse_Total() {
    var total = global.Inventory.ItemData[ItemClass.Rupee].Amount + oHUD.AddRupees;
    return ChallengeMax_Rupees == -1 ? total : min(total, NovaRupeeMax());
}

// Include friends further away for the way there from Items. The choice itself always requires a friend close by.
function NovaPurse_Friends(nearby = true) {
    var friends = [], mine = NovaPurse_Total();
    if (!NovaParty_IsOn() || mine < 1 || global.LinkDead || oLink.NovaParts || oLink.NovaAway || NovaPartyLight_IsOne(oLink.id) || NovaAssist_On(NovaAssist.Rupees)) return friends;
    var me = beyond_party_now(), room_index = global.CurrentRoomIndex;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        var hero = global.NovaParty.heroes[i];
        if (i == me || hero == noone || hero.NovaParts || hero.NovaAway || NovaPartyLight_IsOne(hero)) continue;
        var far = point_distance(oLink.x, oLink.y, hero.x, hero.y);
        if (nearby && (far > NovaPartyHandOver || hero.FloorLevel != oLink.FloorLevel)) continue;
        beyond_party_turn(i);
        var theirs = NovaPurse_Total(), room_left = NovaRupeeMax() - theirs;
        var takes = (!nearby || room_index == global.CurrentRoomIndex) && !global.LinkDead && !NovaAssist_On(NovaAssist.Rupees);
        beyond_party_turn(me);
        if (takes && theirs >= 0 && room_left > 0) array_push(friends, {hero: hero, who: i, far: far, mine: mine, theirs: theirs, limit: min(mine, room_left)});
    }
    return friends;
}

function NovaPurse_CanGive(nearby = true) { return NovaParty_IsOn() && array_length(NovaPurse_Friends(nearby)) > 0; }
function NovaPurse_Label() { return NovaPurse_CanGive(false) ? Say("play.bag.give_rupees") : Say("arcade.fair.price", {count: NovaPurse_Total()}); }
function NovaPurse_TooFar() { return NovaPurse_CanGive(false) && !NovaPurse_CanGive(); }

// The first page names the way to the purse. Its button still turns to Bags, with the purse already chosen.
function NovaPurse_ShowsWay() {
    return !MenuEnable && (Page == NovaInventoryPage.Items || (Page == NovaInventoryPage.Gear && !array_contains(Pages, NovaInventoryPage.Items))) && NovaPurse_CanGive(false);
}

function NovaPurse_Way() {
    return {binding: NovaPage_Binding("nova_bag_next"), label: Say("play.bag.give_rupees"), wire: NovaWireTap.Thing + NovaInventoryPage.Bags * 32 + NovaPurseCell};
}

function NovaPurse_Open() {
    var friends = NovaPurse_Friends();
    if (array_length(friends) == 0) return;
    var nearest = friends[0];
    for (var i = 1; i < array_length(friends); i++) if (friends[i].far < nearest.far) nearest = friends[i];
    Purse = {friend: nearest, several: array_length(friends) > 1, amount: 1, digit: 3, tap: -1};
    audio_play_sound(Sound_TextDone, 1, false);
}

// Settle both counts in this step. A gift isn't a pickup, and a shop checks the rupees in the bag itself.
function NovaPurse_Settle(total) {
    global.Inventory.ItemData[ItemClass.Rupee].Amount = total;
    oHUD.AddRupees = 0;
    oHUD.AddRupeesCount = 0;
}

function NovaPurse_Place(digit) {
    static places = [1000, 100, 10, 1];
    return places[digit];
}

function NovaPurse_Step(turn, tap) {
    var friends = NovaPurse_Friends(), count = array_length(friends), at = 0;
    // Keep the hero, not just a place that somebody else can take. Never cut the amount down on Confirm.
    while (at < count && friends[at].hero != Purse.friend.hero) at++;
    if (at == count || Purse.amount < 1 || Purse.amount > friends[at].limit) {
        Purse = undefined;
        audio_play_sound_stopall(Sound_Error);
        return;
    }
    Purse.friend = friends[at];
    Purse.several = count > 1;
    var choice = beyond_party_apart() ? tap - NovaWireTap.Purse : Purse.tap;
    Purse.tap = -1;
    if (choice == 11) {
        Purse = undefined;
        return;
    }
    if (choice == 8 || choice == 9) turn = choice == 8 ? -1 : 1;
    if (turn != 0) {
        if (count > 1) {
            Purse.friend = friends[(at + turn + count) mod count];
            Purse.amount = min(Purse.amount, Purse.friend.limit);
            audio_play_sound_stopall(Sound_Text);
        }
        return;
    }
    var way = NovaWay(), change = -way.y;
    if (choice >= 0 && choice < 8) {
        Purse.digit = choice div 2;
        change = choice mod 2 == 0 ? 1 : -1;
    }
    if (change != 0 || way.x != 0) {
        if (change != 0) Purse.amount = clamp(Purse.amount + change * NovaPurse_Place(Purse.digit), 1, Purse.friend.limit);
        else Purse.digit = clamp(Purse.digit + way.x, 0, 3);
        audio_play_sound_stopall(Sound_Text);
        return;
    }
    if (choice != 10 && !input_check_pressed(NovaVerb_Confirm)) return;
    var friend = Purse.friend;
    NovaPurse_Settle(friend.mine - Purse.amount);
    var before = beyond_party_turn(friend.who);
    NovaPurse_Settle(friend.theirs + Purse.amount);
    NovaPulse(0.4, 0.15);
    beyond_party_turn(before);
    Purse = undefined;
    audio_play_sound(Sound_RupeeGet, 1, false);
}

// Both views use the same small panel. A tap travels as a choice, just as a tap on a bag cell does.
function NovaPurse_Tap(choice, x, y, width, height) {
    if (!NovaTap_Reaches()) return NovaPress.None;
    var place = NovaTap_Place(x, y, width, height);
    if (beyond_party_apart()) return NovaTap_Choose(place, NovaWireTap.Purse + choice);
    var press = NovaPress_On(place);
    if (press == NovaPress.Up) Purse.tap = choice;
    return press;
}

function NovaPurse_DrawBalance(who, x, total, after) {
    // The same one to four stones as over the heroes in the room. Keep them clear of even matching hats.
    NovaUI_Keep();
    NovaUI_Shrink(x, 51, 1.6);
    NovaPartyStatus_Stones(0, who >= 2 ? 4 : 0, who, 1);
    NovaUI_End();
    NovaUI_Sprite(NovaPartyLook_Head(who), 0, x, 102, 1.75);
    if (beyond_party_apart()) {
        var name = NovaTogether_PlaceName(who);
        NovaUI_Text(x, 94, name, NovaUI_Fitting(name, 130, 1.05), NovaCream, 0.5);
    }
    var size = min(NovaUI_Fitting(string(total), 53, 1.45), NovaUI_Fitting(string(after), 53, 1.45));
    NovaUI_Icon(sItem_Rupee, 2, x - 74, 111, 21);
    NovaUI_Text(x - 2, 121 - 7.5 * size, string(total), size, NovaCream, 1);
    NovaUI_Arrow(x + 9, 121, 9, 3);
    NovaUI_Text(x + 21, 121 - 7.5 * size, string(after), size, NovaGold);
}

function NovaPurse_Draw() {
    NovaInventory_BeginPage();
    NovaMenu_Appear("purse", NovaInventory_Alpha());
    NovaUI_Panel(25, 12, 350, 206);
    var title = Say("play.bag.give_rupees"), friend = Purse.friend;
    NovaUI_Heading(200, 21, title, min(18, 18 * 310 / max(1, NovaUI_HeadingWidth(title, 18))), 0.5);
    NovaPurse_DrawBalance(beyond_party_now(), 117, friend.mine, friend.mine - Purse.amount);
    NovaPurse_DrawBalance(friend.who, 283, friend.theirs, friend.theirs + Purse.amount);
    NovaUI_Arrow(200, 82, 16, 3);
    if (Purse.several) {
        var size = min(28, NovaHint_Size()), previous = NovaPage_Binding("nova_bag_previous"), next = NovaPage_Binding("nova_bag_next");
        NovaUI_Glyph(previous, 241 - NovaUI_GlyphWidth(previous, size) / 2, 82, size);
        NovaUI_Glyph(next, 325 - NovaUI_GlyphWidth(next, size) / 2, 82, size);
        NovaPurse_Tap(8, 218, 57, 46, 45);
        NovaPurse_Tap(9, 302, 57, 46, 45);
    }
    NovaUI_Line(43, 139, 314, 0.6, NovaGold);
    NovaUI_Icon(sItem_Rupee, 2, 65, 165, 25);
    for (var i = 0; i < 4; i++) {
        var px = 122 + i * 58, chosen = i == Purse.digit, value = (Purse.amount div NovaPurse_Place(i)) mod 10;
        NovaUI_Arrow(px, 153, 10, 2, chosen ? 1 : 0.45);
        NovaUI_Text(px, 165, string(value), 1.7, chosen ? NovaGold : NovaCream, 0.5);
        NovaUI_Arrow(px, 201, 10, 1, chosen ? 1 : 0.45);
        NovaPurse_Tap(2 * i, px - 29, 140, 58, 37);
        NovaPurse_Tap(2 * i + 1, px - 29, 177, 58, 37);
        if (chosen) NovaMenu_Cursor(px - 22, 145, 44, 64);
    }
    var hints = [NovaHint_Select(Say("play.bag.give")), {binding: NovaBinding(NovaVerb_Back), label: Say("menus.hint.back")}];
    hints[0].price = {number: string(Purse.amount), change: 0};
    for (var i = 0; i < 2; i++) hints[i].wire = NovaWireTap.Purse + 10 + i;
    // Give and Back are the two touch targets below the panel. On an upright phone keep them as large as the balances above.
    var layout = NovaMenu_Layout(), least = NovaTouch_There() ? floor(1.5 * global.NovaUI.pixels) : 0;
    NovaHint_DrawStrip(hints, layout.hints_right, layout.hints_y, layout.hints_w, 1, true, 10000, least);
    NovaUI_End();
}
