enum ItemClass {ArrowQuiver, Arrows, BagSlot, Book, BombBag, Bombs, Boomerang, Bow, Cane, Cape,				//0-9
				Compass, Crystal, Fairy, Food, Gem, GemBag, Gloves, Heart, HeartPiece, Hookshot,			//10-19
				Key, MasterKey, SpecialKey, Kinstone, Lamp, Letter, Magic, MagicLarge, Map, Medallion,		//20-29
				Mirror, MoonPearl, Mushroom, Orb, Pendant, Pop, Potion, Powder, Ring, Rod,					//30-39
				Rupee, Shield, Star, Stopwatch, Sword, Treasure, Tunic, WishStone, Coupon, FoodBag,			//40-49
				PendantBag}																					//50+

#macro ItemClasses 51

//Item Types
//Pickup: (hearts, rupees, star, etc)
//Inventory_Boolean:(Compass, Map, MoonPearl..)
//Inventory_Upgradeable:(Sword, Tunic, Gloves..)
//Inventory_Stackable(Arrows, Bombs, Potion, food..)
enum ItemType {Pickup, Inv_Bool, Inv_Upg, Inv_Stk, Inv_Chrg, Inv_NoStk}

enum ItemFrom {Pot, PotSimple, Treasure, LargeTreasure, Shop, KinstoneGreen, KinstoneBlue, KinstoneRed, KinstoneGold, WeaponStore, TreasureStore, MagicStore, FoodStore, WishPond, TreasureRupees, Enemy, EnemyTiny, EnemySmall, EnemyMedium, EnemyLarge, Inventory, Zora, RupeeCane, Anywhere}

enum ItemSpawnType {None, DropShort, DropHigh, DropVeryHigh, DropScatter, DropSky, DropInventory, DropTreasure, DropZora, Float, Appear}


#macro RandomItem -99

global.Font_ItemValues = font_add_sprite_ext(sFont_ItemValues, "0123456789O-+", true, 0);

//Stores shop and dropped items that exist in the current dungeon level that can't have duplicates.
//Example, if a shop has a level 3 sword, or there's a dropped map somewhere, then those items should be in this list and shouldn't be picked for opened treasures
//Clear this list at the beginning of each level init
global.NonDuplicatableItemsThatExist = ds_grid_create(2, 0);

#macro ItemDropDist 20
global.ItemDropPosTable = [[-ItemDropDist, 0], [ItemDropDist, 0], [0, -ItemDropDist], [-ItemDropDist, ItemDropDist], [ItemDropDist, ItemDropDist], [-ItemDropDist, -ItemDropDist], [ItemDropDist, -ItemDropDist], [0, ItemDropDist]]


function ItemDataInit(_ItemClass, _ItemType, _CanEquip, _CanUse, _CanDrop, _LimitMin, _LimitStart) {

	global.ItemData[_ItemClass] = {};

	global.ItemData[_ItemClass][$ "Type"] = _ItemType;
	global.ItemData[_ItemClass][$ "CanEquip"] = (_CanEquip == 0 ? false : true);	//If item can be equiped from the inventory (hookshot, potion, etc)
	global.ItemData[_ItemClass][$ "CanUse"] = (_CanUse == 0 ? false : true);		//If item can be used from the inventory(potion, food, etc).
	global.ItemData[_ItemClass][$ "CanDrop"] = (_CanDrop == 0 ? false : true);		//If item can be dropped from the inventory(bags can't, etc)

	//The Limiter variables prevent certain items from appearing in treasures. Once one of those items
	//get collected, the corresponding variable has a number added, let's say 10.
	//Every treasure that is collected these get counted down by 1.
	//If the item that is picked is at 0, then it's allowed. If not, then don't pick that item.
	//This prevents, let's say, a pendant being collected in a treasure right after getting another one.
	global.ItemData[_ItemClass][$ "LimitMin"] = _LimitMin; //the min amount of limitcount. Some items need more than others
	global.ItemData[_ItemClass][$ "LimitStart"] = _LimitStart; //the min amount of limitcount. Some items need more than others
	global.ItemData[_ItemClass][$ "LimitCount"] = TreasureLimiter_NewLimitCount(_LimitStart);

}

function Items_InitData(){

									//  Type				Can	Can	Can	Lmt	Lmt
									//						Eqp	Use	Drp	Min	St
	ItemDataInit(ItemClass.ArrowQuiver,	ItemType.Inv_Bool,	0,	0,	0,	0,	7);
	ItemDataInit(ItemClass.BombBag,		ItemType.Inv_Bool,	0,	0,	0,	0,	7);
	ItemDataInit(ItemClass.FoodBag,		ItemType.Inv_Bool,	0,	0,	0,	0,	7);
	ItemDataInit(ItemClass.PendantBag,	ItemType.Inv_Bool,	0,	0,	0,	0,	7);
	ItemDataInit(ItemClass.GemBag,		ItemType.Inv_Bool,	0,	0,	0,	0,	7);


	ItemDataInit(ItemClass.Arrows,		ItemType.Inv_Stk,	0,	0,	1,	5,	0);
	ItemDataInit(ItemClass.BagSlot,		ItemType.Pickup,	0,	0,	0,	6,	3);
	ItemDataInit(ItemClass.Bombs,		ItemType.Inv_Stk,	1,	1,	1,	5,	0);
	ItemDataInit(ItemClass.Boomerang,	ItemType.Inv_Bool,	1,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Bow,			ItemType.Inv_Upg,	1,	0,	1,	8,	5);
	ItemDataInit(ItemClass.Cane,		ItemType.Inv_Chrg,	1,	0,	1,	8,	6); //not used anymore, but keeping it there and all code relating to cane in case it gets added in the future
	ItemDataInit(ItemClass.Cape,		ItemType.Inv_Bool,	1,	1,	1,	0,	8);
	ItemDataInit(ItemClass.Compass,		ItemType.Inv_Bool,	0,	0,	1,	4,	0);
	ItemDataInit(ItemClass.Coupon,		ItemType.Inv_Stk,	1,	0,	1,	6,	2);
	ItemDataInit(ItemClass.Crystal,		ItemType.Inv_Bool,	0,	0,	0,	0,	0);
	ItemDataInit(ItemClass.Fairy,		ItemType.Pickup,	0,	0,	0,	0,	0);
	ItemDataInit(ItemClass.Food,		ItemType.Inv_Stk,	1,	1,	1,	4,	0);
	ItemDataInit(ItemClass.Gem,			ItemType.Inv_Stk,	1,	1,	1,	4,	0);
	ItemDataInit(ItemClass.Gloves,		ItemType.Inv_Upg,	0,	0,	0,	7,	5);
	ItemDataInit(ItemClass.Heart,		ItemType.Pickup,	0,	0,	0,	0,	0);
	ItemDataInit(ItemClass.HeartPiece,	ItemType.Pickup,	0,	0,	0,	6,	3);
	ItemDataInit(ItemClass.Hookshot,	ItemType.Inv_Bool,	1,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Key,			ItemType.Pickup,	0,	0,	0,	0,	0);
	ItemDataInit(ItemClass.MasterKey,	ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Kinstone,	ItemType.Inv_Stk,	0,	0,	1,	4,	0);
	ItemDataInit(ItemClass.Lamp,		ItemType.Inv_Upg,	0,	0,	1,	8,	8);
	ItemDataInit(ItemClass.Magic,		ItemType.Pickup,	0,	0,	0,	0,	0);
	ItemDataInit(ItemClass.MagicLarge,	ItemType.Inv_Stk,	1,	1,	1,	6,	0);
	ItemDataInit(ItemClass.Map,			ItemType.Inv_Bool,	0,	0,	1,	4,	0);
	ItemDataInit(ItemClass.MoonPearl,	ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Orb,			ItemType.Inv_Stk,	1,	1,	1,	5,	0);
	ItemDataInit(ItemClass.Pendant,		ItemType.Inv_Bool,	0,	0,  1,	7,  6);
	ItemDataInit(ItemClass.Potion,		ItemType.Inv_NoStk,	1,	1,	1,	6,	2);
	ItemDataInit(ItemClass.Pop,			ItemType.Inv_Stk,	1,	1,	1,	6,	0);
	ItemDataInit(ItemClass.Ring,		ItemType.Inv_Bool,	1,	1,	1,	7,	6);
	ItemDataInit(ItemClass.Rod,			ItemType.Inv_Chrg,	1,	0,	1,	7,	6);
	ItemDataInit(ItemClass.Rupee,		ItemType.Pickup,	0,	0,	0,	1,	0);
	ItemDataInit(ItemClass.Shield,		ItemType.Inv_Upg,	0,	0,	0,	7,	4);
	ItemDataInit(ItemClass.Stopwatch,	ItemType.Pickup,	0,	0,	0,	0,	0);
	ItemDataInit(ItemClass.Star,		ItemType.Pickup,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Sword,		ItemType.Inv_Upg,	0,	0,	0,	7,	4);
	ItemDataInit(ItemClass.Treasure,	ItemType.Inv_NoStk,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Tunic,		ItemType.Inv_Upg,	0,	0,	0,	7,	4);


	//Village items
	ItemDataInit(ItemClass.Book,		ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.SpecialKey,	ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Letter,		ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Medallion,	ItemType.Inv_Bool,	1,	1,	1,	0,	0);
	ItemDataInit(ItemClass.Mirror,		ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Mushroom,	ItemType.Inv_Bool,	0,	0,	1,	0,	0);
	ItemDataInit(ItemClass.Powder,		ItemType.Inv_Bool,	1,	0,	1,	0,	0);
	ItemDataInit(ItemClass.WishStone,	ItemType.Inv_Stk,	1,	1,	1,	0,	0);


	global.PossibleItemLists = [];

	#region ItemFrom.Pot

		global.PossibleItemLists[ItemFrom.Pot] = ds_list_create();

		repeat(49){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Rupee)};
		repeat(29){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Heart)};
		repeat(26){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Magic)};
		repeat(5){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Bombs)};
		repeat(5){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Arrows)};
		repeat(4){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Gem)};
		repeat(4){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Stopwatch)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Food)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Fairy)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Orb)};
		repeat(2){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Kinstone)};
		repeat(2){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Pop)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.Coupon)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Pot], ItemClass.MagicLarge)};

	#endregion

	#region ItemFrom.PotSimple:

		global.PossibleItemLists[ItemFrom.PotSimple] = ds_list_create();

		repeat(10){ds_list_add(global.PossibleItemLists[ItemFrom.PotSimple] , ItemClass.Rupee)};
		repeat(5){ds_list_add(global.PossibleItemLists[ItemFrom.PotSimple] , ItemClass.Heart)};
		repeat(4){ds_list_add(global.PossibleItemLists[ItemFrom.PotSimple] , ItemClass.Magic)};
		repeat(2){ds_list_add(global.PossibleItemLists[ItemFrom.PotSimple] , ItemClass.Bombs)};
		repeat(2){ds_list_add(global.PossibleItemLists[ItemFrom.PotSimple] , ItemClass.Arrows)};


	#endregion

	#region ItemFrom.Treasure:

		global.PossibleItemLists[ItemFrom.Treasure] = ds_list_create();

		repeat(39){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure],	ItemClass.Rupee)};
		repeat(4){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Map)};
		repeat(4){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Compass)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Gem)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Kinstone)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.MagicLarge)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Food)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Pop)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Orb)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Potion)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Arrows)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Bombs)};
		repeat(3){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Coupon)};
		repeat(2){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.BagSlot)};
		repeat(2){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.HeartPiece)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Bow)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Ring)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Rod)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Shield)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Sword)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Tunic)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Gloves)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.ArrowQuiver)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.BombBag)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.GemBag)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.FoodBag)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.PendantBag)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Lamp)};
		repeat(1){ds_list_add(global.PossibleItemLists[ItemFrom.Treasure], ItemClass.Cape)};

	#endregion

	#region ItemFrom.LargeTreasure:

		global.PossibleItemLists[ItemFrom.LargeTreasure] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.LargeTreasure],
			ItemClass.BagSlot,
			ItemClass.ArrowQuiver,
			ItemClass.BombBag,
			ItemClass.GemBag,
			ItemClass.FoodBag,
			ItemClass.PendantBag,
			ItemClass.Boomerang,
			ItemClass.Bow,ItemClass.Bow,
			ItemClass.Cape,
			ItemClass.Gloves,ItemClass.Gloves,
			ItemClass.Hookshot,
			ItemClass.Lamp,ItemClass.Lamp,
			ItemClass.Pendant,ItemClass.Pendant,
			ItemClass.Ring,ItemClass.Ring,
			ItemClass.Rod,ItemClass.Rod,
			ItemClass.Shield,ItemClass.Shield,
			ItemClass.Sword,ItemClass.Sword,
			ItemClass.Tunic,ItemClass.Tunic
		)

	#endregion

	#region ItemFrom.Shop:

		global.PossibleItemLists[ItemFrom.Shop] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.Shop],
			ItemClass.ArrowQuiver,ItemClass.ArrowQuiver,
			ItemClass.BagSlot,ItemClass.BagSlot,ItemClass.BagSlot,
			ItemClass.BombBag,ItemClass.BombBag,
			ItemClass.FoodBag,ItemClass.FoodBag,
			ItemClass.GemBag,ItemClass.GemBag,
			ItemClass.PendantBag,ItemClass.PendantBag,
			ItemClass.Arrows,ItemClass.Arrows,ItemClass.Arrows,
			ItemClass.Bombs,ItemClass.Bombs,ItemClass.Bombs,
			ItemClass.Bow,ItemClass.Bow,ItemClass.Bow,ItemClass.Bow,
			ItemClass.Cape,ItemClass.Cape,
			ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,
			ItemClass.Gloves,ItemClass.Gloves,ItemClass.Gloves,ItemClass.Gloves,
			ItemClass.HeartPiece,ItemClass.HeartPiece,ItemClass.HeartPiece,ItemClass.HeartPiece,
			ItemClass.Key,ItemClass.Key,
			ItemClass.Lamp,ItemClass.Lamp,
			ItemClass.MagicLarge,ItemClass.MagicLarge,ItemClass.MagicLarge,
			ItemClass.Orb,ItemClass.Orb,ItemClass.Orb,ItemClass.Orb,
			ItemClass.Pendant,ItemClass.Pendant,ItemClass.Pendant,ItemClass.Pendant,
			ItemClass.Potion,ItemClass.Potion,ItemClass.Potion,ItemClass.Potion,
			ItemClass.Pop,ItemClass.Pop,ItemClass.Pop,ItemClass.Pop,
			ItemClass.Ring,ItemClass.Ring,ItemClass.Ring,ItemClass.Ring,
			ItemClass.Rod,ItemClass.Rod,ItemClass.Rod,ItemClass.Rod,
			ItemClass.Shield,ItemClass.Shield,ItemClass.Shield,ItemClass.Shield,
			ItemClass.Sword,ItemClass.Sword,ItemClass.Sword,ItemClass.Sword,
			ItemClass.Treasure,ItemClass.Treasure,ItemClass.Treasure,ItemClass.Treasure,
			ItemClass.Tunic,ItemClass.Tunic,ItemClass.Tunic,ItemClass.Tunic
		)

		//if(DEBUG){
		//	repeat(500){ds_list_add(global.PossibleItemLists[ItemFrom.Shop], ItemClass.Lamp)};
		//}

	#endregion

	#region ItemFrom.KinstoneGreen:

		global.PossibleItemLists[ItemFrom.KinstoneGreen] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.KinstoneGreen],
			ItemClass.Arrows,
			ItemClass.Bombs,
			ItemClass.Food,
			ItemClass.Gem,
			ItemClass.MagicLarge,
			ItemClass.Orb,
			ItemClass.Pop,
			ItemClass.Rupee,ItemClass.Rupee
		)

	#endregion

	#region ItemFrom.KinstoneBlue:

		global.PossibleItemLists[ItemFrom.KinstoneBlue] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.KinstoneBlue],
			ItemClass.ArrowQuiver,
			ItemClass.BagSlot,
			ItemClass.BombBag,
			ItemClass.Food,
			ItemClass.HeartPiece,
			ItemClass.Potion,
			ItemClass.Rupee,ItemClass.Rupee
		)

	#endregion

	#region ItemFrom.KinstoneRed:

		global.PossibleItemLists[ItemFrom.KinstoneRed] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.KinstoneRed],

			ItemClass.FoodBag,
			ItemClass.PendantBag,
			ItemClass.Bow,
			ItemClass.Lamp,
			ItemClass.Ring,
			ItemClass.Rod,
			ItemClass.Rupee,ItemClass.Rupee
		)

	#endregion

	#region ItemFrom.KinstoneGold:

		global.PossibleItemLists[ItemFrom.KinstoneGold] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.KinstoneGold],
			ItemClass.Cape,
			ItemClass.GemBag,
			ItemClass.Gloves,
			ItemClass.Pendant,
			ItemClass.Rupee,ItemClass.Rupee,
			ItemClass.Shield,
			ItemClass.Sword,
			ItemClass.Tunic
		)

	#endregion

	#region ItemFrom.WeaponStore:

		global.PossibleItemLists[ItemFrom.WeaponStore] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.WeaponStore],
			ItemClass.Arrows,
			ItemClass.ArrowQuiver,
			ItemClass.BombBag,
			ItemClass.Bombs,
			ItemClass.Boomerang,
			ItemClass.Bow,ItemClass.Bow,ItemClass.Bow,ItemClass.Bow,
			ItemClass.Gloves,ItemClass.Gloves,ItemClass.Gloves,
			ItemClass.Hookshot,
			ItemClass.Shield,ItemClass.Shield,ItemClass.Shield,
			ItemClass.Sword,ItemClass.Sword, ItemClass.Sword, ItemClass.Sword,
			ItemClass.Tunic, ItemClass.Tunic, ItemClass.Tunic
		)

	#endregion

	#region ItemFrom.TreasureStore:

		global.PossibleItemLists[ItemFrom.TreasureStore] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.TreasureStore],
			ItemClass.BagSlot, ItemClass.BagSlot, ItemClass.BagSlot, ItemClass.BagSlot, ItemClass.BagSlot,
			ItemClass.GemBag,ItemClass.GemBag,ItemClass.GemBag,
			ItemClass.HeartPiece, ItemClass.HeartPiece,
			ItemClass.MasterKey, ItemClass.MasterKey, ItemClass.MasterKey,
			ItemClass.MoonPearl, ItemClass.MoonPearl, ItemClass.MoonPearl,
			ItemClass.Lamp,ItemClass.Lamp,ItemClass.Lamp,ItemClass.Lamp,
			ItemClass.Orb,
			ItemClass.Kinstone,ItemClass.Kinstone,
			ItemClass.Treasure, ItemClass.Treasure, ItemClass.Treasure, ItemClass.Treasure
		)

	#endregion

	#region ItemFrom.MagicStore:

		global.PossibleItemLists[ItemFrom.MagicStore] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.MagicStore],
			ItemClass.Cape,ItemClass.Cape,
			ItemClass.PendantBag,ItemClass.PendantBag,ItemClass.PendantBag,
			ItemClass.Orb,
			ItemClass.Pendant,ItemClass.Pendant,ItemClass.Pendant,ItemClass.Pendant,
			ItemClass.Ring,ItemClass.Ring,ItemClass.Ring,
			ItemClass.Rod,ItemClass.Rod,ItemClass.Rod,ItemClass.Rod
		)

	#endregion

	#region ItemFrom.FoodStore:

		global.PossibleItemLists[ItemFrom.FoodStore] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.FoodStore],
			ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,ItemClass.Food,
			ItemClass.FoodBag,ItemClass.FoodBag,ItemClass.FoodBag,
			ItemClass.Potion
		)

	#endregion

	#region ItemFrom.WishPond:

		global.PossibleItemLists[ItemFrom.WishPond] = ds_list_create();

		ds_list_add(global.PossibleItemLists[ItemFrom.WishPond],
			ItemClass.ArrowQuiver,
			ItemClass.BagSlot,
			ItemClass.BombBag,
			ItemClass.GemBag,
			ItemClass.FoodBag,
			ItemClass.PendantBag,
			ItemClass.Bow,
			ItemClass.Boomerang,
			ItemClass.Cape,
			ItemClass.Gloves,
			ItemClass.Hookshot,
			ItemClass.Lamp,
			ItemClass.Pendant,
			ItemClass.Ring,
			ItemClass.Rod,
			ItemClass.Shield,
			ItemClass.Sword,
			ItemClass.Tunic
		)

	#endregion


}

function Item_Name(_ItemClass, _ItemIndex, _Amount = 1){

	var _Count = max(1, _Amount);

	switch(_ItemClass){

		case ItemClass.ArrowQuiver: return Say("items.arrow_quiver");
		case ItemClass.Arrows: return Say("items.arrows");
		case ItemClass.BagSlot: return Say("items.bag_slot");
		case ItemClass.BombBag: return Say("items.bomb_bag");
		case ItemClass.GemBag: return Say("items.gem_bag");
		case ItemClass.FoodBag: return Say("items.food_bag");
		case ItemClass.PendantBag: return Say("items.pendant_bag");
		case ItemClass.Bombs: return Say("items.bombs");
		case ItemClass.Boomerang: return Say("items.boomerang");
		case ItemClass.Cape: return Say("items.cape");
		case ItemClass.Compass: return Say("items.compass");
		case ItemClass.Coupon: return Say("items.coupon");
		case ItemClass.HeartPiece: return Say("items.heart_container");
		case ItemClass.Hookshot: return Say("items.hookshot");
		case ItemClass.Key: return Say("items.key");
		case ItemClass.MasterKey: return Say("items.master_key");
		case ItemClass.Magic: return Say("items.magic.small");
		case ItemClass.MagicLarge: return Say("items.magic.large");
		case ItemClass.Map: return Say("items.map");
		case ItemClass.MoonPearl: return Say("items.moon_pearl");
		case ItemClass.Treasure: return Say("items.treasure");
		case ItemClass.Book: return Say("items.book");
		case ItemClass.Mirror: return Say("items.mirror");
		case ItemClass.Mushroom: return Say("items.mushroom");
		case ItemClass.Powder: return Say("items.powder");
		case ItemClass.Medallion: return Say("items.medallion");
		case ItemClass.SpecialKey: return Say("items.treasure_key");
		case ItemClass.Letter: return Say("items.letter");
		case ItemClass.WishStone: return Say("items.wish_stone");

	}

	if(_ItemIndex == -1) return Say("items.unknown");

	switch(_ItemClass){

		case ItemClass.Bow: return Say(["items.bow.normal", "items.bow.spread"][_ItemIndex]);
		case ItemClass.Gloves: return Say(["items.gloves.leather", "items.gloves.power", "items.gloves.super"][_ItemIndex]);
		case ItemClass.Kinstone: return Say(["items.kinstone.green", "items.kinstone.blue", "items.kinstone.red", "items.kinstone.gold"][_ItemIndex]);
		case ItemClass.Lamp: return Say(["items.lamp.candle", "items.lamp.oil"][_ItemIndex]);
		case ItemClass.Food: return Say(["items.food.cherries", "items.food.blueberries", "items.food.strawberry", "items.food.kiwi", "items.food.candy", "items.food.lollypop",
			"items.food.mushroom", "items.food.apple", "items.food.orange", "items.food.pear", "items.food.banana", "items.food.carrot",
			"items.food.potato", "items.food.avocado", "items.food.corn", "items.food.watermelon", "items.food.bananas", "items.food.nuts",
			"items.food.egg", "items.food.cookie", "items.food.milk", "items.food.chocolate_milk", "items.food.muffin", "items.food.croissant",
			"items.food.cheese", "items.food.drumstick", "items.food.donut_pink", "items.food.donut_brown", "items.food.popsicle", "items.food.ice_cream_bar",
			"items.food.energy_bar", "items.food.lemon_tart", "items.food.cake_slice_pink", "items.food.cake_slice_brown", "items.food.bacon_eggs", "items.food.sushi",
			"items.food.fish", "items.food.sandwich", "items.food.broth", "items.food.soup", "items.food.salad", "items.food.ramen",
			"items.food.chili", "items.food.pizza", "items.food.hero_sandwich", "items.food.burger", "items.food.spaghetti", "items.food.ham",
			"items.food.cake_pink", "items.food.cake_brown", "items.food.chicken", "items.food.golden_egg"][_ItemIndex], {count: _Count});
		case ItemClass.Gem: return Say(["items.gem.quartz", "items.gem.topaz", "items.gem.turquoise", "items.gem.citrine", "items.gem.amethyst", "items.gem.jade",
			"items.gem.diamond", "items.gem.ruby", "items.gem.sapphire", "items.gem.opal"][_ItemIndex]);
		case ItemClass.Orb: return Say(["items.orb.fire", "items.orb.ice", "items.orb.fairy"][_ItemIndex], {count: _Count});
		case ItemClass.Pendant: return Say(["items.pendant.health", "items.pendant.magic", "items.pendant.protection", "items.pendant.revival", "items.pendant.direction", "items.pendant.secrets",
			"items.pendant.immunity", "items.pendant.wealth"][_ItemIndex]);
		case ItemClass.Potion: return Say(["items.potion.health", "items.potion.magic", "items.potion.health_magic", "items.potion.antidote", "items.potion.milk"][_ItemIndex]);
		case ItemClass.Ring: return Say(["items.ring.health", "items.ring.rupees", "items.ring.bombs", "items.ring.arrows"][_ItemIndex]);
		case ItemClass.Rod: return Say(["items.rod.stone", "items.rod.ice", "items.rod.fire", "items.rod.bomb", "items.rod.heart", "items.rod.wealth"][_ItemIndex]);
		case ItemClass.Shield: return Say(["items.shield.wooden", "items.shield.triforce", "items.shield.mirror", "items.shield.golden"][_ItemIndex]);
		case ItemClass.Sword: return Say(["items.sword.basic", "items.sword.steel", "items.sword.long", "items.sword.dragon", "items.sword.blood", "items.sword.master"][_ItemIndex]);
		case ItemClass.Pop: return Say("items.pop", {count: _Count, flavor: Pop_Flavor(_ItemIndex)});
		case ItemClass.Tunic: return Say("items.tunic", {number: _ItemIndex + 1});

	}

	return Say("items.unknown");

}

//The same as it stands in "You got an Apple!", for all that Item_GetDialogueClass speaks of
function Item_Got(_ItemClass, _ItemIndex, _Amount = 1){

	var _Count = max(1, _Amount);

	switch(_ItemClass){

		case ItemClass.ArrowQuiver: return Say("items.arrow_quiver.got");
		case ItemClass.BagSlot: return Say("items.bag_slot.got");
		case ItemClass.BombBag: return Say("items.bomb_bag.got");
		case ItemClass.GemBag: return Say("items.gem_bag.got");
		case ItemClass.FoodBag: return Say("items.food_bag.got");
		case ItemClass.PendantBag: return Say("items.pendant_bag.got");
		case ItemClass.Boomerang: return Say("items.boomerang.got");
		case ItemClass.Cape: return Say("items.cape.got");
		case ItemClass.Compass: return Say("items.compass.got");
		case ItemClass.Coupon: return Say("items.coupon.got");
		case ItemClass.Hookshot: return Say("items.hookshot.got");
		case ItemClass.MasterKey: return Say("items.master_key.got");
		case ItemClass.MagicLarge: return Say("items.magic.large.got");
		case ItemClass.Map: return Say("items.map.got");
		case ItemClass.MoonPearl: return Say("items.moon_pearl.got");
		case ItemClass.Book: return Say("items.book.got");

	}

	if(_ItemIndex == -1) return Say("items.unknown");

	switch(_ItemClass){

		case ItemClass.Bow: return Say(["items.bow.normal.got", "items.bow.spread.got"][_ItemIndex]);
		case ItemClass.Gloves: return Say(["items.gloves.leather.got", "items.gloves.power.got", "items.gloves.super.got"][_ItemIndex]);
		case ItemClass.Kinstone: return Say(["items.kinstone.green.got", "items.kinstone.blue.got", "items.kinstone.red.got", "items.kinstone.gold.got"][_ItemIndex]);
		case ItemClass.Lamp: return Say(["items.lamp.candle.got", "items.lamp.oil.got"][_ItemIndex]);
		case ItemClass.Food: return Say(["items.food.cherries.got", "items.food.blueberries.got", "items.food.strawberry.got", "items.food.kiwi.got", "items.food.candy.got", "items.food.lollypop.got",
			"items.food.mushroom.got", "items.food.apple.got", "items.food.orange.got", "items.food.pear.got", "items.food.banana.got", "items.food.carrot.got",
			"items.food.potato.got", "items.food.avocado.got", "items.food.corn.got", "items.food.watermelon.got", "items.food.bananas.got", "items.food.nuts.got",
			"items.food.egg.got", "items.food.cookie.got", "items.food.milk.got", "items.food.chocolate_milk.got", "items.food.muffin.got", "items.food.croissant.got",
			"items.food.cheese.got", "items.food.drumstick.got", "items.food.donut_pink.got", "items.food.donut_brown.got", "items.food.popsicle.got", "items.food.ice_cream_bar.got",
			"items.food.energy_bar.got", "items.food.lemon_tart.got", "items.food.cake_slice_pink.got", "items.food.cake_slice_brown.got", "items.food.bacon_eggs.got", "items.food.sushi.got",
			"items.food.fish.got", "items.food.sandwich.got", "items.food.broth.got", "items.food.soup.got", "items.food.salad.got", "items.food.ramen.got",
			"items.food.chili.got", "items.food.pizza.got", "items.food.hero_sandwich.got", "items.food.burger.got", "items.food.spaghetti.got", "items.food.ham.got",
			"items.food.cake_pink.got", "items.food.cake_brown.got", "items.food.chicken.got", "items.food.golden_egg.got"][_ItemIndex], {count: _Count});
		case ItemClass.Gem: return Say(["items.gem.quartz.got", "items.gem.topaz.got", "items.gem.turquoise.got", "items.gem.citrine.got", "items.gem.amethyst.got", "items.gem.jade.got",
			"items.gem.diamond.got", "items.gem.ruby.got", "items.gem.sapphire.got", "items.gem.opal.got"][_ItemIndex]);
		case ItemClass.Orb: return Say(["items.orb.fire.got", "items.orb.ice.got", "items.orb.fairy.got"][_ItemIndex], {count: _Count});
		case ItemClass.Pendant: return Say(["items.pendant.health.got", "items.pendant.magic.got", "items.pendant.protection.got", "items.pendant.revival.got", "items.pendant.direction.got", "items.pendant.secrets.got",
			"items.pendant.immunity.got", "items.pendant.wealth.got"][_ItemIndex]);
		case ItemClass.Potion: return Say(["items.potion.health.got", "items.potion.magic.got", "items.potion.health_magic.got", "items.potion.antidote.got", "items.potion.milk.got"][_ItemIndex]);
		case ItemClass.Ring: return Say(["items.ring.health.got", "items.ring.rupees.got", "items.ring.bombs.got", "items.ring.arrows.got"][_ItemIndex]);
		case ItemClass.Rod: return Say(["items.rod.stone.got", "items.rod.ice.got", "items.rod.fire.got", "items.rod.bomb.got", "items.rod.heart.got", "items.rod.wealth.got"][_ItemIndex]);
		case ItemClass.Shield: return Say(["items.shield.wooden.got", "items.shield.triforce.got", "items.shield.mirror.got", "items.shield.golden.got"][_ItemIndex]);
		case ItemClass.Sword: return Say(["items.sword.basic.got", "items.sword.steel.got", "items.sword.long.got", "items.sword.dragon.got", "items.sword.blood.got", "items.sword.master.got"][_ItemIndex]);
		case ItemClass.Pop: return Say("items.pop.got", {count: _Count, flavor: Pop_Flavor(_ItemIndex)});
		case ItemClass.Tunic: return Say("items.tunic.got", {number: _ItemIndex + 1});

	}

	return Item_Name(_ItemClass, _ItemIndex, _Amount);

}

function Pop_Flavor(_ItemIndex){
	return Say(["items.pop.popsi", "items.pop.kitty_cola", "items.pop.gator_gush", "items.pop.grape_rush", "items.pop.alien_nrg", "items.pop.mangoba",
			"items.pop.pinky_drinky", "items.pop.blue_goo", "items.pop.power_thirst", "items.pop.crantastic", "items.pop.omega_juice", "items.pop.berry_blast",
			"items.pop.brute_beer", "items.pop.orange_burst", "items.pop.tropic_sip", "items.pop.creamy_crush", "items.pop.dr_drank", "items.pop.island_fizz",
			"items.pop.melon_slurp", "items.pop.bug_chug", "items.pop.kwench", "items.pop.burple", "items.pop.brite", "items.pop.quick_buzz",
			"items.pop.buzz_ale", "items.pop.korok_delight", "items.pop.minish_mix"][_ItemIndex]);
}

function Item_Info(_ItemClass, _ItemIndex){

	switch(_ItemClass){

		case ItemClass.Arrows: return Say("items.arrows.info");

		case ItemClass.ArrowQuiver: return Say("items.arrow_quiver.info", {number: MaxArrowsQuiver});

		case ItemClass.BombBag: return Say("items.bomb_bag.info", {number: MaxBombsBag});

		case ItemClass.GemBag: return Say("items.gem_bag.info");

		case ItemClass.FoodBag: return Say("items.food_bag.info");

		case ItemClass.PendantBag: return Say("items.pendant_bag.info");

		case ItemClass.BagSlot: return Say("items.bag_slot.info");

		case ItemClass.Boomerang: return Say("items.boomerang.info");

		case ItemClass.Bombs: return Say("items.bombs.info");

		case ItemClass.Bow:
			switch(_ItemIndex){
				case Bow.Normal:	return Say("items.bow.normal.info");
				case Bow.Spread:	return Say("items.bow.spread.info");
			}
			break;

		case ItemClass.Hookshot: return Say("items.hookshot.info");

		case ItemClass.Map: return Say("items.map.info");

		case ItemClass.Compass: return Say("items.compass.info");

		case ItemClass.Coupon:
			switch(_ItemIndex){
				case Coupon.Blue:	return Say("items.coupon.blue.info");
				case Coupon.Silver:	return Say("items.coupon.silver.info");
				case Coupon.Gold:	return Say("items.coupon.gold.info");
				case Coupon.Green:	return Say("items.coupon.green.info");
				case Coupon.Red:	return Say("items.coupon.red.info");
				case Coupon.Pink:	return Say("items.coupon.pink.info");
			}
			break;

		case ItemClass.Ring:
			switch(_ItemIndex){
				case Ring.Health: return Say("items.ring.health.info");
				case Ring.Rupees: return Say("items.ring.rupees.info");
				case Ring.Bombs:  return Say("items.ring.bombs.info");
				case Ring.Arrows:  return Say("items.ring.arrows.info");
			}
			break;

		case ItemClass.Rod:
			switch(_ItemIndex){
				case Rod.Stone: return Say("items.rod.stone.info");
				case Rod.Ice: return Say("items.rod.ice.info");
				case Rod.Fire:  return Say("items.rod.fire.info");
				case Rod.Bomb:  return Say("items.rod.bomb.info");
				case Rod.Heart:  return Say("items.rod.heart.info");
				case Rod.Wealth:  return Say("items.rod.wealth.info");
			}
			break;

		case ItemClass.Cape: return Say("items.cape.info");

		case ItemClass.Gem: return Say("items.gem.info")

		case ItemClass.Food:
			switch(_ItemIndex){
				default:
					return Say("items.food.info", {count: FoodHearts(_ItemIndex)});
				case Food.GoldenEgg:
					return Say("items.food.golden_egg.info", {count: GoldenEggRupees});
			}

		case ItemClass.Pop: return Say("items.food.info", {count: PopHearts});

		case ItemClass.MagicLarge: return Say("items.magic.large.info");

		case ItemClass.HeartPiece: return Say("items.heart_container.info");

		case ItemClass.Treasure: return Say("items.treasure.info");

		case ItemClass.Key: return Say("items.key.info");
		case ItemClass.MasterKey: return Say("items.master_key.info");

		case ItemClass.MoonPearl: return Say("items.moon_pearl.info");

		case ItemClass.Sword:
			return _ItemIndex < 0 ? Say("items.unknown.info") : Say(["items.sword.basic.info", "items.sword.steel.info", "items.sword.long.info", "items.sword.dragon.info", "items.sword.blood.info", "items.sword.master.info"][_ItemIndex]);

		case ItemClass.Tunic: return Say("items.tunic.info", {number: _ItemIndex});
		case ItemClass.Shield:
			return _ItemIndex < 0 ? Say("items.unknown.info") : Say(["items.shield.wooden.info", "items.shield.triforce.info", "items.shield.mirror.info", "items.shield.golden.info"][_ItemIndex]);

		case ItemClass.Gloves:
			switch(_ItemIndex){
				case 0:	return Say("items.gloves.leather.info");
				case 1:	return Say("items.gloves.power.info");
				case 2:	return Say("items.gloves.super.info");
			}
			break;

		case ItemClass.Kinstone: return Say("items.kinstone.info")
		case ItemClass.Letter: return Say("items.letter.info")
		case ItemClass.WishStone: return Say("items.wish_stone.info")

		case ItemClass.Lamp:
			switch(_ItemIndex){
				case 0: return Say("items.lamp.candle.info")
				case 1:	return Say("items.lamp.oil.info");
			}
			break;


		case ItemClass.Orb:
			switch(_ItemIndex){
				case Orb.Fire:		return Say("items.orb.fire.info");
				case Orb.Ice:		return Say("items.orb.ice.info");
				case Orb.Fairy:		return Say("items.orb.fairy.info");
			}
			break;

		case ItemClass.Pendant:
			switch(_ItemIndex){
				case Pendant.Health:	 return Say("items.pendant.health.info");
				case Pendant.Magic:		 return Say("items.pendant.magic.info");
				case Pendant.Protection: return Say("items.pendant.protection.info");
				case Pendant.Secrets:	 return Say("items.pendant.secrets.info");
				case Pendant.Direction:	 return Say("items.pendant.direction.info");
				case Pendant.Immunity:	 return Say("items.pendant.immunity.info");
				case Pendant.Wealth:	 return Say("items.pendant.wealth.info", {number: round((WEALTHMULTIPLIER - 1) * 100)});
				case Pendant.Revival:	 return Say("items.pendant.revival.info");

			}
			break;

		case ItemClass.Potion:
			switch(_ItemIndex){
				case Potion.Health:			return Say("items.potion.health.info");
				case Potion.Magic:			return Say("items.potion.magic.info");
				case Potion.HealthMagic:	return Say("items.potion.health_magic.info");
				case Potion.Antidote:		return Say("items.potion.antidote.info");
				case Potion.Milk:			return Say("items.potion.milk.info", {count: MILKHEARTS});
			}
			break;

		//village items
		case ItemClass.Book: return Say("items.book.info");
		case ItemClass.Mirror: return Say("items.mirror.info");
		case ItemClass.Mushroom: return Say("items.mushroom.info");
		case ItemClass.Powder: return Say("items.powder.info");
		case ItemClass.Medallion: return Say("items.medallion.info");
		case ItemClass.SpecialKey: return Say("items.treasure_key.info");


	}

	return Say("items.unknown.info");

}

function Item_Price(_ItemClass, _ItemIndex, _Amount){

	var Price = 20;

	switch(_ItemClass){

		case ItemClass.Arrows:
			Price = _Amount / 2;
			break;

		case ItemClass.Bombs:
			Price = _Amount * 3;
			break;

		case ItemClass.Pop:
			Price = _Amount * 8;
			break;

		case ItemClass.Orb:
			switch(_ItemIndex){
				case Orb.Fire:
				case Orb.Ice:
					Price = _Amount * 6;
					break;

				case Orb.Fairy:
					Price = 35;
					break;
			}

			break;

		case ItemClass.Compass:
		case ItemClass.Map:
		case ItemClass.Key:
			Price = irandom_range(10, 20);
			break;

		case ItemClass.Food:
			var _FoodHearts = FoodHearts(_ItemIndex);
			Price = 5 + ((_FoodHearts - 1) * 5);
			break;

		case ItemClass.Gem:
			Price = 10 + (_ItemIndex * 3);
			break;

		case ItemClass.MagicLarge:
			Price = 25;
			break;

		case ItemClass.Treasure:
			Price = 30;
			break;


		case ItemClass.Kinstone:
			Price = 10 + (_ItemIndex * 10);
			break;


		case ItemClass.Potion:
			switch(_ItemIndex){
				case Potion.Milk:
				case Potion.Antidote:
					Price = 40;
					break;
				case Potion.Magic:
				case Potion.Health:
					Price = 50;
					break;
				case Potion.HealthMagic:
					Price = 60;
					break;
			}
			break;

		case ItemClass.Rod:
			switch(_ItemIndex){
				case Rod.Stone:
					Price = irandom_range(40, 60);
					break;

				case Rod.Bomb:
				case Rod.Ice:
				case Rod.Fire:
					Price = irandom_range(60, 80);
					break;

				case Rod.Heart:
				case Rod.Wealth:
					Price = irandom_range(80, 100);
					break;
			}
			break;

		case ItemClass.Sword:
		case ItemClass.Tunic:
			Price = irandom_range(30, 50) + (_ItemIndex * 20);
			break;

		case ItemClass.Shield:
			Price = irandom_range(40, 60) + (_ItemIndex * 20);
			break;


		case ItemClass.Gloves:
		case ItemClass.Cane:
			Price = 50 + (_ItemIndex * 25);
			break;

		case ItemClass.BagSlot:
		case ItemClass.HeartPiece:
			Price = 50;
			break;

		case ItemClass.Lamp:
			Price = irandom_range(50, 75);
			break;

		case ItemClass.Ring:
			switch(_ItemIndex){
				case Ring.Bombs:
				case Ring.Arrows:
					Price = irandom_range(50, 75);
					break;
				case Ring.Health:
					Price = irandom_range(70, 90);
					break;
				case Ring.Rupees:
					Price = irandom_range(90, 120);
					break;
			}
			break;

		case ItemClass.Pendant:
			switch(_ItemIndex){

				case Pendant.Magic:
				case Pendant.Direction:
				case Pendant.Health:
				case Pendant.Protection:
					Price = irandom_range(80, 100);
					break;

				case Pendant.Wealth:
				case Pendant.Revival:
				case Pendant.Secrets:
				case Pendant.Immunity:
					Price = irandom_range(100, 125);
					break;

			}
			break;

		case ItemClass.ArrowQuiver:
		case ItemClass.BombBag:
			Price = irandom_range(60, 85);
			break;

		case ItemClass.FoodBag:
		case ItemClass.PendantBag:
			Price = irandom_range(75, 100);
			break;

		case ItemClass.Bow:
			switch(_ItemIndex){
				default:
					Price = irandom_range(60, 85);
					break;
				case Bow.Spread:
					Price = irandom_range(100, 150);
					break;
			}
			break;


		case ItemClass.Cape:
		case ItemClass.GemBag:
			Price = irandom_range(90, 125);
			break;

		case ItemClass.Boomerang:
		case ItemClass.Hookshot:
			Price = irandom_range(100, 150);
			break;


		case ItemClass.MoonPearl:
		case ItemClass.MasterKey:
			Price = irandom_range(160, 225);
			break;

	}

	return floor(Price * ChallengeMax_ShopPrices);

}

function Item_Price_RoundToNearest(_Price, _Amount){
	return min(round(_Price / _Amount) * _Amount, 999);
}

function Item_Allowed(_ItemClass, _ItemIndex = -1, _From = ItemFrom.Anywhere){

	//returns false if that item should not be allowed to be spawned
	//If itemIndex != -1, then it only checks that specific index


	//Limit items from small treasures if their limit count is above 0.
	//Should be from small treasures since if you start the game, all the good items have a high limit count, so most if not all would be not allowed for large treasure chests and gold kinstone.
	if(!NovaRandom_OpenItemsOn() && FromAnySmallTreasure(_From) && global.ItemData[_ItemClass].LimitCount > 0 && !FromAnyKinstone(_From)) return false


	switch(global.ItemData[_ItemClass].Type){

		default:

			switch(_ItemClass){

				case ItemClass.BagSlot:
					if(Inventory_FindLockedSlot() == -1) return false;
					if(FromAnyStore(_From) && global.Level.ShopBagSlotsCreated > 0) return false
					break;

				case ItemClass.HeartPiece:
					if(global.Inventory.ItemData[ItemClass.HeartPiece].Amount >= ChallengeMax_Hearts) return false;
					if(FromAnyStore(_From) && global.Level.ShopHeartPiecesCreated > 0) return false
					break;
				case ItemClass.Key:
					if(global.Inventory.ItemData[ItemClass.Key].Amount >= MaxKeys) return false;
					if(_From == ItemFrom.Shop && global.Level.ShopKeysCreated > 0) return false
					break;
				case ItemClass.MagicLarge:
					if(_From == ItemFrom.Shop && global.Level.ShopLargeMagicCreated > 0) return false
					break;
				case ItemClass.Arrows:
					if(_From == ItemFrom.Shop && global.Level.ShopArrowsCreated > 0) return false
					break;
				case ItemClass.Bombs:
					if(_From == ItemFrom.Shop && global.Level.ShopBombsCreated > 0) return false
					break;
				case ItemClass.Orb:
					if(_From == ItemFrom.Shop && global.Level.ShopOrbsCreated > 0) return false
					break;
				case ItemClass.Pop:
					if(_From == ItemFrom.Shop && global.Level.ShopPopsCreated > 0) return false
					break;

			}

			break;



		case ItemType.Inv_Bool:
		case ItemType.Inv_Chrg:

			switch(_ItemClass){

				case ItemClass.FoodBag:
					if(global.Challenges[Challenges.NoFood]) return false
					break;

				case ItemClass.Map:
				case ItemClass.Compass:
					if(global.Level.RoomsVistedPercent > 0.6 || global.Inventory.ItemData[ItemClass.Pendant].Owns[Pendant.Direction] || global.Challenges[Challenges.NoMap] || global.Level.Index == DungeonLevel.Village || global.Level.Index == DungeonLevel.Mines) return false;
					break;
			}


			//make a list of indexes to check. If the index is specified, the list will only have that value. If it's -1, then the list will have all indexes
			if(_ItemIndex == -1){
				var _IndexesToCheckList = ds_list_create_sequence(0, array_length(global.Inventory.ItemData[_ItemClass].Owns) - 1);
			}else{
				var _IndexesToCheckList = ds_list_create();
				ds_list_add(_IndexesToCheckList, _ItemIndex);
			}

			var ItemIsAvailable = false;
			var Indexes = ds_list_size(_IndexesToCheckList);

			for(var _ListIndex = 0; _ListIndex < Indexes; _ListIndex++){

				var _Index = _IndexesToCheckList[| _ListIndex];

				//special cases for specific indexes
				switch(_ItemClass){
					case ItemClass.Pendant:

						switch(_Index){
							case Pendant.Direction:
								if(global.Challenges[Challenges.NoMap]) continue;
								break;
							case Pendant.Secrets:
								if(!NovaRandom_OpenItemsOn() && (!FromAnyStore(_From) || global.Level.Index < DungeonLevel.Village)) continue; //only allow pendent of secrets in shops and in later levels, too overpowering otherwise
								break;
							case Pendant.Immunity:
								if(global.ChallengeOptions[ChallengeOption.Curses] > 0) continue; //no pendant of immunity for any curse challenge
								break;
						}
						break;
				}

				//Check if item doesn't exist and isn't owned

				if(global.Inventory.ItemData[_ItemClass].Owns[_Index]) continue;

				if(Item_NonDuplicatableList_Find(_ItemClass, _Index) != -1) continue;

				ItemIsAvailable = true;
				break;

			}
			ds_list_destroy(_IndexesToCheckList);

			return ItemIsAvailable;

			break;

		case ItemType.Inv_Upg:

			if(global.Inventory.ItemData[_ItemClass].Index == global.Inventory.ItemData[_ItemClass].Index_Max) return false;

			//if the upgradeable already exists(on-screen/active) and it's a level higher than what you own, then don't allow.
			var _ItemClassExists = Item_NonDuplicatableList_Find(_ItemClass);
			if(_ItemClassExists != -1 && global.Inventory.ItemData[_ItemClass].Index <= global.NonDuplicatableItemsThatExist[# 1, _ItemClassExists]) return false

			switch(_ItemClass){

				case ItemClass.Sword:

					if(global.Swordless) return false

					if(AttackOrDefenseTooHigh(MaxAttackPointsThatExist())) return false;

					break;

				case ItemClass.Shield:
				case ItemClass.Tunic:

					var _MaxDefensePointsThatExist = MaxDefensePointsThatExist();

					if(_MaxDefensePointsThatExist >= ChallengeMax_Defense) return false;

					if(AttackOrDefenseTooHigh(_MaxDefensePointsThatExist)) return false;

					break;

				case ItemClass.Gloves:

					var _MaxDefensePointsThatExist = MaxDefensePointsThatExist();

					if(global.Inventory.ItemData[ItemClass.Gloves].Index == -1){

						if(_MaxDefensePointsThatExist >= ChallengeMax_Defense) return false;

						var _AttkOrDef = _MaxDefensePointsThatExist;

					}else{

						var _AttkOrDef = MaxAttackPointsThatExist();

					}

					if(AttackOrDefenseTooHigh(_AttkOrDef)) return false;

					break;

				case ItemClass.Bow:
					if(global.Inventory.ItemData[ItemClass.Bow].Index >= 0){
						if(!NovaRandom_OpenItemsOn() && (FromAnySmallTreasure(_From) || FromAnyLargeTreasure(_From))) return false
					}
					break;

				case ItemClass.Lamp:
					//"No lights, no lamps". Only who has lost his candle can find another one, or he would not see anything any more
					if(global.ChallengeOptions[ChallengeOption.Darkness] == ChallengeOption_Darkness.NoLights && global.Inventory.ItemData[ItemClass.Lamp].Index > -1) return false;
					break;

			}

			break;

		case ItemType.Inv_Stk:
			switch(_ItemClass){

				case ItemClass.Food:
				case ItemClass.Pop:
					if(global.Challenges[Challenges.NoFood]) return false;
					break;

			}
			break;


	}


	return true

}

function Item_Get(_ItemClass, _ItemIndex = 0, _Amount = 1){

	// In public play the floor ring already holds the key when its chest or shop animation ends.
	if(_ItemClass == ItemClass.Key && global.NovaOpenGame != undefined) return true;

	var _GotItem = global.ItemData[_ItemClass].Type == ItemType.Pickup ? Item_Consume(_ItemClass, _ItemIndex, _Amount) : Inventory_Add(_ItemClass, _ItemIndex, _Amount);

	return _GotItem;

}

function Item_GetDialogue(_ItemClass, _ItemIndex = 0, _Amount = 1){

	if(!Item_GetDialogueClass(_ItemClass) || !global.Users[global.UserIndex].Prefs[Pref.ItemMsg]) exit;

	var _Title = Say("items.got", {item: Item_Got(_ItemClass, _ItemIndex, _Amount)});
	var _Str = Say("system.form.titled", {title: _Title, text: Item_Info(_ItemClass, _ItemIndex)});

	NovaFind_Note(_Str, _ItemClass, _ItemIndex); //which picture the message shows

	MsgBox(_Str)

}

function Item_GetDialogueClass(_ItemClass){

	switch(_ItemClass){
		case ItemClass.Arrows:
		case ItemClass.Bombs:
		case ItemClass.Crystal:
		case ItemClass.Fairy:
		case ItemClass.Heart:
		case ItemClass.HeartPiece:
		case ItemClass.Key:
		case ItemClass.Letter:
		case ItemClass.Magic:
		case ItemClass.Mirror:
		case ItemClass.Mushroom:
		case ItemClass.Powder:
		case ItemClass.Rupee:
		case ItemClass.Medallion:
		case ItemClass.SpecialKey:
		case ItemClass.Star:
		case ItemClass.Stopwatch:
		case ItemClass.Treasure:
		case ItemClass.WishStone:
			return false
	}
	return true
}

function Item_Consume(_ItemClass, _ItemIndex = 0, _Amount = 1){

	var ItemConsumed = true;

	switch(_ItemClass){

		case ItemClass.Rupee:

			var RupeeMultiplier = Pendant_Check(Pendant.Wealth) ? WEALTHMULTIPLIER : 1;

			var RupeeAmount = ceil(_Amount * RupeeMultiplier);

			Curse_CheckTask(CurseTasks.Collect, ItemClass.Rupee, RupeeAmount);

			if(Curse_Check(CurseEffects.RupeesNoValue) && !global.CurseTreasure_Rupees) RupeeAmount = 0;
			global.CurseTreasure_Rupees = false;

			oHUD.AddRupees += RupeeAmount;

			global.StatsToAdd[Stat.Rupees] += RupeeAmount;

			break;


		case ItemClass.Heart:

			Curse_CheckTask(CurseTasks.Collect, ItemClass.Heart);

			var _CurseHeartsHurt = Curse_Check(CurseEffects.HeartsReduceHealth);

			if(_CurseHeartsHurt && (oLink.Invincible || oLink.State == LinkState.Star)) break;

			if(_CurseHeartsHurt){
				NovaTell_Hurt("curse");
				HealthAdd(-0.5);
				if(oLink.State == LinkState.Dead) break;
				UpdateState(LinkState.Hit);
				LinkBounceBack(0, 0, 10, false);
			}else{
				HealthAdd(1);
			}
			break;

		case ItemClass.BagSlot:
			AddInventorySlot();
			break;

		case ItemClass.HeartPiece:
			Curse_CheckTask(CurseTasks.Collect, ItemClass.HeartPiece);
			HeartPieceAdd();
			break;

		case ItemClass.Fairy:
			if(!NovaPartyLight_RaiseWith(8)) HealthAdd(8); //a friend who has fallen needs her more
			audio_play_sound_stopall(Sound_FairyGet);
			break;

		case ItemClass.Arrows:
			var _Arrows = global.Inventory.ItemData[_ItemClass];
			var _MaxAmount = Inventory_MaxAmount(_ItemClass);
			if(_Amount > 0 && _Arrows.Amount[0] == _MaxAmount) return false
			_Arrows.Amount[0] = min(_Arrows.Amount[0] + _Amount, _MaxAmount);
			break;

		//case ItemClass.Bombs:
		//	var _Bombs = global.Inventory.ItemData[_ItemClass];
		//	var _MaxAmount = Inventory_MaxAmount(_ItemClass);
		//	if(_Amount > 0 && _Bombs.Amount[0] == _MaxAmount) return false
		//	_Bombs.Amount[0] = min(_Bombs.Amount[0] + _Amount, _MaxAmount);
		//	break;

		case ItemClass.Key:
			var _Keys = global.Inventory.ItemData[ItemClass.Key];
			_Keys.Amount += _Amount;
			if(_Keys.Amount > MaxKeys) _Keys.Amount = MaxKeys;
			if(_Keys.Amount <= 0) _Keys.Amount = 0;
			break;

		case ItemClass.SpecialKey:
			Inventory_DeleteItemClass(ItemClass.SpecialKey);
			break;

		case ItemClass.Magic:
			MagicAdd(MAGICAMOUNT_BASEUNIT);
			break;

		case ItemClass.MagicLarge:
			MagicAdd(MAGICAMOUNT_HALF);
			break;

		case ItemClass.Food:
			HealthAdd(FoodHearts(_ItemIndex));
			if(_ItemIndex == Food.GoldenEgg) Item_Consume(ItemClass.Rupee, 0, GoldenEggRupees);
			break;

		case ItemClass.Pop:
			HealthAdd(PopHearts);
			break;

		case ItemClass.Potion:
			switch(_ItemIndex){
				case Potion.Health:
					HealthAdd(ChallengeMax_Hearts);
					break;
				case Potion.Magic:
					MagicAdd(MAGICAMOUNT_MAX);
					break;
				case Potion.HealthMagic:
					HealthAdd(ChallengeMax_Hearts);
					MagicAdd(MAGICAMOUNT_MAX);
					break;
				case Potion.Milk:
					HealthAdd(MILKHEARTS);
					break;
				case Potion.Antidote:
					MsgBox(Say("play.curse.antidote"),,Sound_Antidote, Curse_Done);
					break;

			}
			break;

		case ItemClass.Stopwatch:
			with(oEnemy){

				switch(object_index){
					case oEnemy_Wallmaster:
						continue;
				}

				if(State == EnemyState.Frozen || State == EnemyState.OnFire) continue;

				Enemy_UpdateState(EnemyState.Frozen);
			}
			with(oEnemy_Guru_Bar){
				Enemy_UpdateState(EnemyState.Frozen);
			}
			with(oEnemy_Beamos){
				Beamos_DestroyLaserLights();
			}
			break;

		case ItemClass.Star:
			with(oLink) UpdateState(LinkState.Star);
			break;

		default:
			ItemConsumed = false;
			break;

	}

	return ItemConsumed

}

function Item_CanConsume(_ItemClass, _ItemIndex){

	//returns true if item can be consumed (instead of adding to inventory)

	if(_ItemClass == -1) return false;

	var CanConsume = false;
	var _HealthItem = false;
	var _MagicItem = false;

	switch(_ItemClass){

		case ItemClass.Food:
			if(_ItemIndex == Food.GoldenEgg && Item_CanAddRupees()) return true;
		case ItemClass.Pop:
			_HealthItem = true;
			break;

		case ItemClass.MagicLarge:
			_MagicItem = true;
			break;

		case ItemClass.Potion:
			switch(_ItemIndex){
				case Potion.Health:
				case Potion.Milk:
					_HealthItem = true;
					break;
				case Potion.Magic:
					_MagicItem = true;
					break;
				case Potion.HealthMagic:
					_HealthItem = true;
					_MagicItem = true;
					break;
				case Potion.Antidote:
					CanConsume = global.Cursed;
					break;

			}
			break;

	}

	var _InvHealth = global.Inventory.ItemData[ItemClass.Heart];
	var _InvHealthMax = global.Inventory.ItemData[ItemClass.HeartPiece];
	var _InvMagic = global.Inventory.ItemData[ItemClass.Magic];

	if(_HealthItem){
		if(_InvHealth.Amount < _InvHealthMax.Amount && !Curse_Check(CurseEffects.HealthNoValue)) CanConsume = true;
	}

	if(_MagicItem){
		if(_InvMagic.Amount < MAGICAMOUNT_MAX && !Curse_Check(CurseEffects.MagicNoValue)) CanConsume = true;
	}

	return CanConsume;

}

function Item_CanAddRupees(){

	//false if he is cursed and rupees are worth nothing, or if his purse is as full as the challenge allows and no curse asks him to collect some

	if(Curse_Check(CurseEffects.RupeesNoValue)) return false;

	if(ChallengeMax_Rupees == -1 || global.Inventory.ItemData[ItemClass.Rupee].Amount + oHUD.AddRupees < ChallengeMax_Rupees) return true;

	return global.Cursed && global.CurseTask == CurseTasks.Collect && global.CurseTaskItem == ItemClass.Rupee;

}

function Item_CanUse(_ItemClass, _ItemIndex){

	var _InvHealth = global.Inventory.ItemData[ItemClass.Heart];
	var _InvHealthMax = global.Inventory.ItemData[ItemClass.HeartPiece];
	var _InvMagic = global.Inventory.ItemData[ItemClass.Magic];

	var _CantAddHealth = (_InvHealth.Amount == _InvHealthMax.Amount || Curse_Check(CurseEffects.HealthNoValue));
	var _CantAddMagic = (_InvMagic.Amount == MAGICAMOUNT_MAX || Curse_Check(CurseEffects.MagicNoValue));

	switch(_ItemClass){

		case ItemClass.Coupon:
			return false;

		case ItemClass.Food:
		case ItemClass.Pop:

			if(_CantAddHealth && !(_ItemClass == ItemClass.Food && _ItemIndex == Food.GoldenEgg && Item_CanAddRupees())){
				return false;
			}
			break;

		case ItemClass.MagicLarge:
			if(_CantAddMagic) return false;
			break;

		case ItemClass.Potion:
			switch(_ItemIndex){
				case Potion.Health:
				case Potion.Milk:
					if(_CantAddHealth) return false;
					break;

				case Potion.Magic:
					if(_CantAddMagic) return false;
					break;

				case Potion.HealthMagic:
					if(_CantAddHealth && _CantAddMagic) return false;
					break;
				case Potion.Antidote:
					if(!global.Cursed) return false;
					break;
			}
			break;

		case ItemClass.Ring:
			switch(_ItemIndex){
				case Ring.Health:
					if(_CantAddHealth) return false;
					break;
				case Ring.Rupees:
					if(!Item_CanAddRupees()) return false;
					break;
				case Ring.Bombs:
					if(global.Inventory.ItemData[ItemClass.Bombs].Amount[0] >= Inventory_MaxAmount(ItemClass.Bombs)) return false
					break;
				case Ring.Arrows:
					if(global.Inventory.ItemData[ItemClass.Arrows].Amount[0] >= Inventory_MaxAmount(ItemClass.Arrows)) return false
					break;
			}
			break;

		case ItemClass.BombBag:
			if(global.Inventory.ItemData[ItemClass.Bombs].Amount[0] == 0) return false
		case ItemClass.Bombs:
		case ItemClass.Orb:
		case ItemClass.Gem:
		case ItemClass.WishStone:

			if(oLink.InDoor_Facing || oLink.InDoor_BlockItem || oLink.InDoor_House || !oLink.InDoor_Aligned) return false;

			//prevents using a pick-up obj from the inventory while carrying one
			if(oLink.ItemHolding != noone){
				return false;
			}
			break;


	}

	return true;

}

function ItemSpawn(_ItemClass, _x, _y, _From, _SpawnType, _FloorLevel, _ValidCheck = true){

	var _FloorLevelStr = GetFloorLevelString(_FloorLevel);

	switch(_SpawnType){

		default:
			var Layer = "ObjsHigher_" + _FloorLevelStr;
			break;

		case ItemSpawnType.DropSky:
		case ItemSpawnType.Float:
			var Layer = "ObjsHighest"; break;
			break;

		case ItemSpawnType.DropInventory:
		case ItemSpawnType.DropScatter:
		case ItemSpawnType.Appear:
			var Layer = "Objs_" + _FloorLevelStr;
			break;

	}

	var _ObjIndex = ObjIndexFromItemClass(_ItemClass);
	var Inst = instance_create_layer(_x, _y, Layer, _ObjIndex, {From : _From, FloorLevel : _FloorLevel});

	if(_ValidCheck){
		if(!Item_Valid(Inst.Class, Inst.Index)){
			instance_destroy(Inst);
			return noone;
		}
	}

	Inst.SpawnType = _SpawnType;
	if(_SpawnType != ItemSpawnType.None){
		Inst.Spawning = true;
		Inst.SpawnAnimationInit = true;
	}


	switch(_SpawnType){

		case ItemSpawnType.Float:
			//These are on highest layer which don't get drawn oDepthDrawObjs, so set inst.visible to true
			Inst.visible = true;
			NovaPartyScene_Begin(Inst); //it comes out for whoever has opened the chest
			break;

		case ItemSpawnType.Appear:
			Inst.Alpha = 0; //1 frame too late if set in the step init routine, flashes for 1 frame with full alpha
			Inst.Lighting = false;
			break;

	}


	if(FromAnyTreasure(_From)){
		if(Item_IsNonDuplicatableClassType(_ItemClass)) Item_NonDuplicatableList_Add(_ItemClass, Inst.Index);
	}

	return Inst;

}

function ItemExplosion(_x, _y, _FloorLevel, _ItemFrom, Rupees = 0, Hearts = 0, Magics = 0, ExtraItemClass = -1, ExtraItemSpawnType = ItemSpawnType.DropShort){

	if(ExtraItemClass != -1){
		var _ItemInst = ItemSpawn(ExtraItemClass, _x, _y, _ItemFrom, ExtraItemSpawnType, _FloorLevel);
		ItemExplosionInst_CheckWalls(_ItemInst);
	}



	var _RupeeCount = 0; //keep track to only play sound if there's more than 1 rupee item

	if(ExtraItemClass == ItemClass.Rupee) _RupeeCount++;

	if(Rupees > 0){

		while(Rupees > 0){

			var _ItemInst = ItemSpawn(ItemClass.Rupee, _x, _y, _ItemFrom, ItemSpawnType.DropScatter, _FloorLevel);
			ItemExplosionInst_CheckWalls(_ItemInst);
			if(Rupees >= 20 && Prob(0.4)){
				_ItemInst.Amount = 20;
			}else if(Rupees >= 10 && Prob(0.4)){
				_ItemInst.Amount = 10;
			}else if(Rupees >= 5 && Prob(0.4)){
				_ItemInst.Amount = 5;
			}else{
				_ItemInst.Amount = 1;
			}
			with(_ItemInst){
				Setup = false;
				Rupee_Init(Amount);
			}
			Rupees-=_ItemInst.Amount;
			_RupeeCount++;
		}

	}

	if(_RupeeCount > 1) audio_play_sound(Sound_RupeeGetRegister, 1, false);

	if(Hearts > 0){
		while(Hearts > 0){
			var _ItemInst = ItemSpawn(ItemClass.Heart, _x, _y, _ItemFrom, ItemSpawnType.DropScatter, _FloorLevel);
			ItemExplosionInst_CheckWalls(_ItemInst);
			Hearts--;
		}
	}

	if(Magics > 0){
		while(Magics > 0){
			var _ItemInst = ItemSpawn(ItemClass.Magic, _x, _y, _ItemFrom, ItemSpawnType.DropScatter, _FloorLevel);
			ItemExplosionInst_CheckWalls(_ItemInst);
			Magics--;
		}
	}

}

function ItemExplosionInst_CheckWalls(_Inst){

	//sometimes items from item explosions get stuck in walls if item is larger than enemy, so check for walls and adjust position
	with(_Inst){

		var _Buffer = 5;

		var _WallInst = instance_place(x - _Buffer, y_base, oWall)
		if(_WallInst != noone){
			if(_WallInst.BlockItems) x += _Buffer;
		}
		_WallInst = instance_place(x + _Buffer, y_base, oWall)
		if(_WallInst != noone){
			if(_WallInst.BlockItems) x -= _Buffer;
		}
		_WallInst = instance_place(x, y_base - _Buffer, oWall)
		if(_WallInst != noone){
			if(_WallInst.BlockItems) ObjSetY(y_base + _Buffer);
		}
		_WallInst = instance_place(x, y_base + _Buffer, oWall)
		if(_WallInst != noone){
			if(_WallInst.BlockItems) ObjSetY(y_base - _Buffer);
		}
	}
}

function ItemDrop(_x, _y, _ItemClass, _ItemIndex, _Amount, _SpawnFrom){


	var DroppedInst = ItemSpawn(_ItemClass, _x, _y, _SpawnFrom, ItemSpawnType.DropShort, oLink.FloorLevel, false);

	switch(_ItemClass){

		case ItemClass.Shield:
			//fix shadows here. since upgradeable items have their index increased in the create event, and here it resets it back to the original index after drop, some shadows are the wrong ones.
			//A solution would be to have a function that sets the shadow for any object with any index
			DroppedInst.ShadowSpr = (DroppedInst.Index == 0 ? sShadow_Medium : sShadow_Large);
			break;

	}

	with(DroppedInst){

		Item_SetIndex(_ItemIndex)
		layer = layer_get_id("Objs_" + GetFloorLevelString(oLink.FloorLevel));
		Amount = _Amount;
		Setup = false;

	}


	if(Item_IsNonDuplicatableClassType(_ItemClass)) Item_NonDuplicatableList_Add(_ItemClass, _ItemIndex);

	return DroppedInst;

}

function Item_DropPos(){


	for(var i = 0; i < array_length(global.ItemDropPosTable); i++){

		var _x = oLink.x + global.ItemDropPosTable[i][0];
		var _y = oLink.y + global.ItemDropPosTable[i][1];

		var _Hole = false;
		if(oLink.FloorLevel == UPPER){
			_Hole = (tilemap_get_at_pixel(global.TMID_Floor_Upper, _x, _y) == 0);
		}else{
			_Hole = (tilemap_get_at_pixel(global.TMID_Floor_Lower, _x, _y) == 0);
		}
		if(_Hole) continue;

		if(instance_position(_x, _y - 6, oWall) == noone && instance_position(_x, _y - 6, oItem) == noone) return [_x, _y]
	}

	return [oLink.x, oLink.y]

}

function Item_OverHole(){

	return (tilemap_get_at_pixel(global.TMID_Floor_Lower, ObjCenterX(), ObjCenterY()) == 0);
}

function Item_FallInHole(){

	instance_create_layer(ObjCenterX(), ObjCenterY(), "ObjsHigher_Upper", oSparkle);
	audio_play_sound_stopall(Sound_Fall);
	instance_destroy(id);

}

function Item_CheckPondWater(){

	if(z >= 1) return false

	var PondInst = noone;
	with(oGemPondWater){
		if(point_in_rectangle(other.x, other.y, x, y, X2, Y2)){
			PondInst = instance_position(x, y, id);
			break;
		}
	}

	if(PondInst != noone){

		instance_create_layer(x, y, "Objs_" + FloorLevelStr, oWaterSplash, {PalIndex : (PondInst.GID == TemplateObjGID.WishPond ? 1 : 0)});

		switch(object_index){
			case oGem:
				PondInst.GemsInWater[Index]++;
				if(PondInst.GID == TemplateObjGID.GemPond && GemsInPond(PondInst) >= 2){
					instance_create_layer(PondInst.x + (PondInst.W / 2), PondInst.y + (PondInst.H / 2), "Objs_" + FloorLevelStr, oZora, {GemCombo : GetGemCombo(PondInst)});
				}
				break;
			case oWishStone:
				if(PondInst.GID == TemplateObjGID.WishPond){// && !PondInst.WishStone){
					var _Queen = instance_create_layer(PondInst.x + (PondInst.W / 2), PondInst.y + (PondInst.H / 2), "System", oFairy_Queen, {RoomIndex});
					NovaPartyScene_Begin(_Queen);
					with(oLink) UpdateState(LinkState.Idle);
					global.Paused = true;
					//PondInst.WishStone = true;
				}
				break;
		}
		instance_destroy(id);
		return true;
	}

	return false;

}

function Item_CheckWater(){

	if(z > 2){
		InWater = false;
		exit;
	}

	var _InWater = OnWaterTile(FloorLevel == UPPER ? global.TMID_Water_Upper : global.TMID_Water_Lower, x, y_base);

	if(InWater && !_InWater){
		InWater = false;
	}else if(!InWater && _InWater){
		InWater = true;
		if(oCamera.InView(x, y_base) && !instance_exists(oInventory)){
			audio_play_sound_stopall(Sound_Water_Walk);
		}
	}

}

function Item_CheckFloorLevelSwitch(){

	if(z <= 13 && FloorLevel == UPPER){

		var _FloorLevelBase = GetFloorLevelID(x, y_base);
		var _FloorLevelCentre = GetFloorLevelID(ObjCenterX(), ObjCenterY());

		if(_FloorLevelBase == _FloorLevelCentre){ //item base could be on lower floor while centre is on Upper causing item to go under upper floor partially, so only switch if both points are on the same floor level
			FloorLevel = GetFloorLevelID(x, y_base);
			FloorLevelStr = GetFloorLevelString(FloorLevel)
			layer = layer_get_id("Objs_" + FloorLevelStr);
		}
	}

}

function HealthAdd(Amount, Checks = true){

	if(Amount < 0 && NovaAssist_On(NovaAssist.Hearts)) Amount = 0;

	if(Checks && Amount > 0 && !global.CurseTreasure_HeartPiece){
		if(Curse_Check(CurseEffects.HealthNoValue)) return 0;
		if(Pendant_Check(Pendant.Health)) Amount *= 1.25;
		if(Curse_Check(CurseEffects.HealthDrain)) oLink.alarm[3] = global.CurseHealthDrainDelay;
	}
	global.CurseTreasure_HeartPiece = false;

	var OriginalAmount = Amount; //Before modifying it, remember the original amount since will add to oHUD only if the original amount is higher than 1

	var _Health = global.Inventory.ItemData[ItemClass.Heart];
	var _HealthMax = global.Inventory.ItemData[ItemClass.HeartPiece];

	if(_Health.Amount + Amount > _HealthMax.Amount) Amount = _HealthMax.Amount - _Health.Amount; //make Amount the exact amount that will be added to HUD

	_Health.Amount = max(0, _Health.Amount + Amount);

	if(OriginalAmount > 1) oHUD.AddHealth = Amount;

	if(LinkHealth <= 0){
		with(oLink){
			if(!NovaPartyLight_Falls()) UpdateState(LinkState.Dead);
		}
	}

	return Amount;
}

function HealthCheckSound(){

	if(global.FadeIn) exit; //so when continuing game from save, the sound doesn't start immediately, it waits for the fade to end

	if(instance_exists(oMenu_Game)) exit;

	if(global.Paused) exit;

	if(global.GameBeaten) exit;

	if(LinkHealth < min(4 - global.ChallengeOptions[ChallengeOption.StartingHearts], 2)){
		if(oLink.State != LinkState.Dead && LinkHealth > 0 && oLink.State != LinkState.Idle){
			if(!audio_is_playing(oLink.LowHealthSound)){
				oLink.LowHealthSound = audio_play_sound(Sound_LowHealth, 1, false);
				oHUD.HealthLowPulseDir = 1;
			}
		}
	}

}

function MagicAdd(Amount){

	if(Curse_Check(CurseEffects.MagicNoValue)) exit;

	var _Magic = global.Inventory.ItemData[ItemClass.Magic];
	if(_Magic.Amount + Amount > MAGICAMOUNT_MAX) Amount = MAGICAMOUNT_MAX - _Magic.Amount; //make Amount the exact amount that will be added to HUD

	_Magic.Amount += Amount;

	oHUD.AddMagic += Amount;

}

function MagicUse(Amount, _CheckOnly = false){

	if(Pendant_Check(Pendant.Magic)) Amount *= 0.75;
	if(Curse_Check(CurseEffects.MagicUsesDouble)) Amount *= 2;

	var _Magic = global.Inventory.ItemData[ItemClass.Magic];
	if(Amount > _Magic.Amount) return 0;

	if(!_CheckOnly) _Magic.Amount -= Amount;
	return Amount;

}

function HeartPieceAdd(){

	var _HealthMax = global.Inventory.ItemData[ItemClass.HeartPiece];

	_HealthMax.Amount++;
	if(_HealthMax.Amount >= ChallengeMax_Hearts){
		_HealthMax.Amount = ChallengeMax_Hearts;
	}

	HealthAdd(_HealthMax.Amount);

}

function AddInventorySlot(){

	var _SlotIndex = Inventory_FindLockedSlot();

	if(_SlotIndex != -1) global.Inventory.Bags[InventoryBag.Main].Slots[_SlotIndex].Locked = false;

}

function Item_PickAvailableIndex(_ItemClass, _From = ItemFrom.Anywhere){

	//for objects that have different indexes and can have only 1 of each(pendants, rods, etc),
	//this figures out the available items left from the owns array, then returns a random one from that list

	var AvailableItems = ds_list_create();
	var ItemCount = array_length(global.Inventory.ItemData[_ItemClass].Owns);
	var _Index = -1;

	for(var _ItemIndex = 0; _ItemIndex < ItemCount; _ItemIndex++){

		if(!Item_Allowed(_ItemClass, _ItemIndex, _From)) continue;

		ds_list_add(AvailableItems, _ItemIndex);

	}

	if(ds_list_size(AvailableItems) > 0){
		ds_list_shuffle(AvailableItems);
		var _Index = AvailableItems[| 0];
	}

	ds_list_destroy(AvailableItems);

	return _Index

}

function Probs_RandomItemClass(_From){

	var _ChosenItem = ItemClass.Food; //fail-safe

	var _ItemList = ds_list_create();
	ds_list_copy(_ItemList, NovaRandom_OpenItemsOn() ? NovaRandom_ItemPool(_From) : global.PossibleItemLists[_From]);

	ds_list_shuffle(_ItemList);

	while(ds_list_size(_ItemList) > 0){

		var _ListItem = _ItemList[| 0];

		if(Item_Allowed(_ListItem, -1, _From)){
			_ChosenItem = _ListItem;
			break;
		}else{
			ds_list_finddelete_all(_ItemList, _ListItem)
		}

	}

	ds_list_destroy(_ItemList);

	return _ChosenItem;

}

function Probs_RandomItemClass_Pot(Force, SimpleItems = true){

	var _Dice = NovaOpenFloor_Aside();
	var _ItemClass = -1;
	if(Force || Prob(Chance_PotHasItem)){
		_ItemClass = Probs_RandomItemClass((SimpleItems || global.Level.Index == DungeonLevel.Village) ? ItemFrom.PotSimple : ItemFrom.Pot);
	}

	if(global.Cursed){
		if(global.CurseTask == CurseTasks.Collect && global.CurseTaskItem == ItemClass.Heart){
			if(_ItemClass != ItemClass.Heart){
				if(Prob(Chance_CurseExtraChance_Heart)){
					_ItemClass = ItemClass.Heart;
				}
			}
		}
	}

	NovaOpenFloor_Back(_Dice);

	return _ItemClass
}

function Item_IsNonDuplicatableClassType(_ItemClass){
	return global.ItemData[_ItemClass].Type == ItemType.Inv_Bool || global.ItemData[_ItemClass].Type == ItemType.Inv_Upg || global.ItemData[_ItemClass].Type == ItemType.Inv_Chrg;
}

function Item_NonDuplicatableList_Add(_ItemClass, _ItemIndex){

	var GridH = ds_grid_height(global.NonDuplicatableItemsThatExist);

	ds_grid_resize(global.NonDuplicatableItemsThatExist, 2, GridH + 1);
	ds_grid_add(global.NonDuplicatableItemsThatExist, 0, GridH, _ItemClass);
	ds_grid_add(global.NonDuplicatableItemsThatExist, 1, GridH, _ItemIndex);


}

function Item_NonDuplicatableList_Remove(_ItemClass, _ItemIndex){

	//find if item is in list, if so remove it
	var ItemRow = Item_NonDuplicatableList_Find(_ItemClass, _ItemIndex);
	if(ItemRow != -1) ds_grid_delete_row(global.NonDuplicatableItemsThatExist, ItemRow);

}

function Item_NonDuplicatableList_Find(_ItemClass, _ItemIndex = -1){

	//return row # if Obj/Index is in NonDuplicatableList

	var GridH = ds_grid_height(global.NonDuplicatableItemsThatExist);

	for(var i = 0; i < GridH; i++){
		if(_ItemIndex == -1){
			//if itemindex not specified, just look for objindex
			if(_ItemClass == global.NonDuplicatableItemsThatExist[# 0, i]) return i;
		}else{
			if(_ItemClass == global.NonDuplicatableItemsThatExist[# 0, i] && _ItemIndex == global.NonDuplicatableItemsThatExist[# 1, i]) return i;
		}
	}

	return -1;

}

function Item_SetIndex(_NewIndex){
	Index = _NewIndex;
	image_index = Index;
}

function TreasureLimiter_Reset(){

	for(var _ItemClass = 0; _ItemClass < ItemClasses; _ItemClass++){
		global.ItemData[_ItemClass].LimitCount = TreasureLimiter_NewLimitCount(global.ItemData[_ItemClass].LimitStart);
	}

}

function TreasureLimiter_Update(_ItemClass, _DecreaseAll = true){

	//decrease any limit counts
	if(_DecreaseAll){
		for(var i = 0; i < ItemClasses; i++){
			global.ItemData[i].LimitCount = max(--global.ItemData[i].LimitCount, 0);
		}
	}

	//Pick a new limit count for chosen object index
	if(global.ItemData[_ItemClass].LimitMin > 0) global.ItemData[_ItemClass].LimitCount = TreasureLimiter_NewLimitCount(global.ItemData[_ItemClass].LimitMin);

}

function TreasureLimiter_NewLimitCount(_Min){
	return floor(_Min * random_range(1, 2.5));
}

function FromAnyTreasure(_From){
	return FromAnyTreasureChest(_From) || _From == ItemFrom.WishPond || _From == ItemFrom.Zora
}

function FromAnySmallTreasure(_From){
	return _From == ItemFrom.Treasure || _From == ItemFrom.KinstoneGreen || _From == ItemFrom.KinstoneBlue || _From == ItemFrom.KinstoneRed
}

function FromAnyLargeTreasure(_From){
	return _From == ItemFrom.LargeTreasure || _From == ItemFrom.KinstoneGold
}

function FromAnyTreasureChest(_From){
	return FromAnySmallTreasure(_From) || FromAnyLargeTreasure(_From)
}

function FromAnyStore(_From){
	return (_From == ItemFrom.Shop || _From == ItemFrom.TreasureStore || _From == ItemFrom.WeaponStore || _From == ItemFrom.MagicStore || _From == ItemFrom.FoodStore)
}

function FromAnyKinstone(_From){
	return (_From == ItemFrom.KinstoneGreen || _From == ItemFrom.KinstoneBlue || _From == ItemFrom.KinstoneRed || _From == ItemFrom.KinstoneGold)
}



function ItemClassFromObjIndex(_ObjIndex){
	//returns the item ID based on the object index

	switch(_ObjIndex){
		case oItem_ArrowQuiver: return ItemClass.ArrowQuiver;
		case oItem_Arrows: return ItemClass.Arrows;
		case oItem_BagSlot: return ItemClass.BagSlot;
		case oItem_BombBag: return ItemClass.BombBag;
		case oItem_GemBag: return ItemClass.GemBag;
		case oItem_FoodBag: return ItemClass.FoodBag;
		case oItem_PendantBag: return ItemClass.PendantBag;
		case oItem_Bombs: return ItemClass.Bombs;
		case oItem_Boomerang: return ItemClass.Boomerang;
		case oItem_Bow: return ItemClass.Bow;
		case oItem_Cane: return ItemClass.Cane;
		case oItem_Cape: return ItemClass.Cape;
		case oItem_Compass: return ItemClass.Compass;
		case oItem_Coupon: return ItemClass.Coupon;
		case oItem_Crystal: return ItemClass.Crystal;
		case oItem_Fairy: return ItemClass.Fairy;
		case oItem_Food: return ItemClass.Food;
		case oItem_Gem: return ItemClass.Gem;
		case oItem_Gloves: return ItemClass.Gloves;
		case oItem_Heart: return ItemClass.Heart;
		case oItem_HeartPiece: return ItemClass.HeartPiece;
		case oItem_Hookshot: return ItemClass.Hookshot;
		case oItem_Key: return ItemClass.Key;
		case oItem_Key_Master: return ItemClass.MasterKey;
		case oItem_Kinstone: return ItemClass.Kinstone;
		case oItem_Lamp: return ItemClass.Lamp;
		case oItem_Magic: return ItemClass.Magic;
		case oItem_Magic_Large: return ItemClass.MagicLarge;
		case oItem_Map: return ItemClass.Map;
		case oItem_MoonPearl: return ItemClass.MoonPearl;
		case oItem_Orb: return ItemClass.Orb;
		case oItem_Pendant: return ItemClass.Pendant;
		case oItem_Pop: return ItemClass.Pop;
		case oItem_Potion: return ItemClass.Potion;
		case oItem_Ring: return ItemClass.Ring;
		case oItem_Rod: return ItemClass.Rod;
		case oItem_Rupee: return ItemClass.Rupee;
		case oItem_Shield: return ItemClass.Shield;
		case oItem_Star: return ItemClass.Star;
		case oItem_Stopwatch: return ItemClass.Stopwatch;
		case oItem_Sword: return ItemClass.Sword;
		case oItem_Treasure: return ItemClass.Treasure;
		case oItem_Tunic: return ItemClass.Tunic;

		//village items
		case oItem_Book: return ItemClass.Book;
		case oItem_Mirror: return ItemClass.Mirror;
		case oItem_Mushroom: return ItemClass.Mushroom;
		case oItem_Powder: return ItemClass.Powder;
		case oItem_Medallion: return ItemClass.Medallion;
		case oItem_Key_Special: return ItemClass.SpecialKey;
		case oItem_Letter: return ItemClass.Letter;
		case oItem_WishStone: return ItemClass.WishStone;
	}

	return -1;

}

function ObjIndexFromItemClass(_ItemClass){
	//returns the item ID based on the object index

	switch(_ItemClass){
		case ItemClass.ArrowQuiver: return oItem_ArrowQuiver;
		case ItemClass.Arrows: return oItem_Arrows;
		case ItemClass.BagSlot: return oItem_BagSlot;
		case ItemClass.BombBag: return oItem_BombBag;
		case ItemClass.GemBag: return oItem_GemBag;
		case ItemClass.FoodBag: return oItem_FoodBag;
		case ItemClass.PendantBag: return oItem_PendantBag;
		case ItemClass.Bombs: return oItem_Bombs;
		case ItemClass.Boomerang: return oItem_Boomerang;
		case ItemClass.Bow: return oItem_Bow;
		case ItemClass.Cane: return oItem_Cane;
		case ItemClass.Cape: return oItem_Cape;
		case ItemClass.Compass: return oItem_Compass;
		case ItemClass.Coupon: return oItem_Coupon;
		case ItemClass.Crystal: return oItem_Crystal;
		case ItemClass.Fairy: return oItem_Fairy;
		case ItemClass.Food: return oItem_Food;
		case ItemClass.Gem: return oItem_Gem;
		case ItemClass.Gloves: return oItem_Gloves;
		case ItemClass.Heart: return oItem_Heart;
		case ItemClass.HeartPiece: return oItem_HeartPiece;
		case ItemClass.Hookshot: return oItem_Hookshot;
		case ItemClass.Key: return oItem_Key;
		case ItemClass.MasterKey: return oItem_Key_Master;
		case ItemClass.Kinstone: return oItem_Kinstone;
		case ItemClass.Lamp: return oItem_Lamp;
		case ItemClass.Magic: return oItem_Magic;
		case ItemClass.MagicLarge: return oItem_Magic_Large;
		case ItemClass.Map: return oItem_Map;
		case ItemClass.MoonPearl: return oItem_MoonPearl;
		case ItemClass.Orb: return oItem_Orb;
		case ItemClass.Pendant: return oItem_Pendant;
		case ItemClass.Pop: return oItem_Pop;
		case ItemClass.Potion: return oItem_Potion;
		case ItemClass.Ring: return oItem_Ring;
		case ItemClass.Rod: return oItem_Rod;
		case ItemClass.Rupee: return oItem_Rupee;
		case ItemClass.Shield: return oItem_Shield;
		case ItemClass.Star: return oItem_Star;
		case ItemClass.Stopwatch: return oItem_Stopwatch;
		case ItemClass.Sword: return oItem_Sword;
		case ItemClass.Treasure: return oItem_Treasure;
		case ItemClass.Tunic: return oItem_Tunic;

		//village items
		case ItemClass.Book: return oItem_Book;
		case ItemClass.Mirror: return oItem_Mirror;
		case ItemClass.Mushroom: return oItem_Mushroom;
		case ItemClass.Powder: return oItem_Powder;
		case ItemClass.Medallion: return oItem_Medallion;
		case ItemClass.SpecialKey: return oItem_Key_Special;
		case ItemClass.Letter: return oItem_Letter;
		case ItemClass.WishStone: return oItem_WishStone;
	}

	return -1;

}

function ObjFromItem(_ObjIndex){
	switch(_ObjIndex){
		case oItem_Orb: return oOrb
		case oItem_Gem: return oGem
		case oItem_Bombs: return oBomb
		case oItem_WishStone: return oWishStone
	}
	return noone
}

function ItemFromObj(_ObjIndex){
	switch(_ObjIndex){
		case oOrb: return oItem_Orb
		case oGem: return oItem_Gem
		case oBomb: return oItem_Bombs
		case oWishStone: return oItem_WishStone
	}
	return noone
}

function ItemClassToInventoryBag(_ItemClass){

	switch(_ItemClass){
		case ItemClass.FoodBag: return InventoryBag.Food;
		case ItemClass.BombBag: return InventoryBag.Bombs;
		case ItemClass.PendantBag: return InventoryBag.Pendants;
		case ItemClass.GemBag: return InventoryBag.Gems;

	}

	return -1

}

function Item_AmountOffsetX(_ItemClass){

	switch(_ItemClass){

		case ItemClass.Rupee:
			return 0;

		case ItemClass.Arrows:
		case ItemClass.Pop:
		case ItemClass.MagicLarge:
		case ItemClass.Orb:
			return 1;

		default:
			return 2;

	}
}

function Item_Valid(_ItemClass, _ItemIndex){


	switch(_ItemClass){
		case ItemClass.Food:
		case ItemClass.Gem:
		case ItemClass.Gloves:
		case ItemClass.Kinstone:
		case ItemClass.Orb:
		case ItemClass.Pendant:
		case ItemClass.Pop:
		case ItemClass.Potion:
		case ItemClass.Ring:
		case ItemClass.Rod:
		case ItemClass.Shield:
		case ItemClass.Sword:
		case ItemClass.Tunic:
			if(_ItemIndex == -1) return false

	}

	return true

}
