depth = -1000;

global.Inventory.Bags[InventoryBag.Main].Status = InventoryBagStatus.Opening;
global.Inventory.Bags[InventoryBag.Main].Position = 0;

OpenSpeed = 0.18;

BagCount = array_create(Inventory_Bags); //counted by Inventory_Update


MenuEnable = false;

MenuItems = 4;
MenuItemGrid = ds_grid_create(2, MenuItems); //x0 = menu caption, x1 = enable status
var i = 0;
MenuItemGrid[# 0,   i] = Say("play.bag.equip");   MenuItemGrid[# 1, i] = true;
MenuItemGrid[# 0, ++i] = Say("play.bag.use");		MenuItemGrid[# 1, i] = true;
MenuItemGrid[# 0, ++i] = Say("play.bag.drop");	MenuItemGrid[# 1, i] = true;
MenuItemGrid[# 0, ++i] = Say("play.bag.info");	MenuItemGrid[# 1, i] = true;

MenuSelectionIndex = 0;

audio_play_sound(Sound_Pickup, 1, false);


DB_Started = false;



	//------INFO------

	function DBScriptFunction_Inventory_ItemInfo(){

		var _BagIndex = global.Inventory.SlotSelected[0];
		var _SlotIndex = global.Inventory.SlotSelected[1];

		var _Bag = global.Inventory.Bags[_BagIndex];
		var _Slot = _Bag.Slots[_SlotIndex];

		var _ItemClass = _Slot.ItemClass;
		var _ItemIndex = _Slot.ItemIndex;
		var _ItemAmount = _Slot.Amount;

		var _Title = Say("items.title", {item: Item_Name(_ItemClass, _ItemIndex, _ItemAmount)});
		return Say("system.form.titled", {title: _Title, text: Item_Info(_ItemClass, _ItemIndex)});
	}


	DBScript_Info = ds_grid_create(3, 2); var i = 0;

var	Addr=0;	DBScript_Info[# 0, Addr] = DBScriptCode.Dialogue	DBScript_Info[# ++i, Addr] = method(self, DBScriptFunction_Inventory_ItemInfo);	DBScript_Info[# ++i, Addr] = 1; i = 0;
	Addr=1;	DBScript_Info[# 0, Addr] = DBScriptCode.End;		DBScript_Info[# ++i, Addr] = 0; i = 0;


NovaInventory_Init();

global.Paused = true;
