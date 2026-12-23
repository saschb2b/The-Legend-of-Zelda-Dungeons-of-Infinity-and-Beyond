depth = -1000;

global.Inventory.Bags[InventoryBag.Main].Status = InventoryBagStatus.Opening;
global.Inventory.Bags[InventoryBag.Main].Position = 0;

OpenSpeed = 0.18;

BagCount = array_create(Inventory_Bags); //counted by Inventory_Update


MenuEnable = false;

MenuItems = 4;
MenuItemGrid = ds_grid_create(2, MenuItems); //x0 = menu caption, x1 = enable status
var i = 0;
MenuItemGrid[# 0,   i] = "EQUIP";   MenuItemGrid[# 1, i] = true;
MenuItemGrid[# 0, ++i] = "USE";		MenuItemGrid[# 1, i] = true;
MenuItemGrid[# 0, ++i] = "DROP";	MenuItemGrid[# 1, i] = true;
MenuItemGrid[# 0, ++i] = "INFO";	MenuItemGrid[# 1, i] = true;

MenuSeperator = string_repeat(" ", 3);
MenuStr = "";
MenuItemPos[0] = 0;
draw_set_font(global.Font_Small);
for(var i = 0; i < MenuItems; i++){
	MenuItemW[i] = string_width(MenuItemGrid[# 0, i]);
	MenuStr += (MenuItemGrid[# 0, i] + (i < MenuItems - 1 ? MenuSeperator : ""));
	MenuItemPos[i+1] = string_width(MenuStr);
}
MenuStrW = string_width(MenuStr);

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

		return Item_Name(_ItemClass, _ItemIndex, _ItemAmount) + ":^" + Item_Info(_ItemClass, _ItemIndex);
	}


	DBScript_Info = ds_grid_create(3, 2); var i = 0;

var	Addr=0;	DBScript_Info[# 0, Addr] = DBScriptCode.Dialogue	DBScript_Info[# ++i, Addr] = method(self, DBScriptFunction_Inventory_ItemInfo);	DBScript_Info[# ++i, Addr] = 1; i = 0;
	Addr=1;	DBScript_Info[# 0, Addr] = DBScriptCode.End;		DBScript_Info[# ++i, Addr] = 0; i = 0;


NovaInventory_Init();

global.Paused = true;
