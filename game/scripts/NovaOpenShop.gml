// A shop in an open dungeon. The answer of the one who runs the adventure takes a moment, and meanwhile Link may press again, talk to somebody or leave.
// So the shop only takes the order. Nothing else waits for it: Link gets this one ware as soon as the answer is there and he has his hands free.

// Of the shop, after his Yes
function NovaOpen_Buy(thing) {
    var game = global.NovaOpenGame;
    if (game.sale == undefined && instance_exists(thing)) game.sale = {shop: id, thing: thing, asked: false, granted: false};
}

// Of Link, in every step
function NovaOpen_Trade() {
    var game = global.NovaOpenGame, sale = game.sale;
    if (sale == undefined || sale.asked && !sale.granted) return;
    if (sale.granted) {
        if ((State != LinkState.Standing && State != LinkState.Walking) || instance_exists(ItemHolding) || global.DB_Inst != noone || oCamera.RoomTransition != NONE) return;
        game.sale = undefined;
        instance_activate_object(sale.shop); // he may have left its room
        instance_activate_object(sale.thing);
        if (!instance_exists(sale.shop) || !instance_exists(sale.thing)) return;
        game.delivered++;
        with (sale.shop) NovaShop_HandOver(sale.thing);
        return;
    }
    if (game.pending != undefined) return;
    var thing = sale.thing;
    if (!instance_exists(thing) || !NovaOpen_Fits(thing, thing.Amount) || global.Inventory.ItemData[ItemClass.Rupee].Amount < thing.Price_Modified) {
        game.sale = undefined;
        return;
    }
    sale.asked = NovaOpen_Request(NovaOpenAct.Sale, NovaOpen_Spot(thing), thing, thing.Class + 256 * max(0, thing.Index), max(1, thing.Amount), thing.Price_Modified);
}

// Of the shop: he pays and holds it up, in every game
function NovaShop_HandOver(_Item) {
	oHUD.AddRupees -= _Item.Price_Modified;

	if(Inventory_ItemIsEquiped){
		if(Inventory_EquipedItem.ItemClass == ItemClass.Coupon){
			if(_Item.Price_CouponApplied){
				Inventory_EquipedItem.Amount--;
				if(Inventory_EquipedItem.Amount <= 0) Inventory_DeleteSlot(Inventory_EquipedSlot);
				Inventory_Update();
			}
		}
	}

	if(_Item.object_index == oItem_Treasure){
		HoldUpItem(_Item, _Item.From, false);
		Treasure_Open(_Item);
	}else{
		HoldUpItem(_Item, _Item.From);
	}

	global.Paused = true;

	ItemsSold++;
}
