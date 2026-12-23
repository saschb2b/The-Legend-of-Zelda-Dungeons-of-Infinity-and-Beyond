ds_grid_destroy(DBScript_Info);
ds_grid_destroy(MenuItemGrid);
global.InventoryInst = noone;
global.Paused = false;

global.Inventory.Bags[InventoryBag.Main].Status = InventoryBagStatus.Closed;
global.Inventory.Bags[InventoryBag.Main].Position = 0;


with(oLink){
	if(State != LinkState.PickUp) UpdateState(LinkState.Standing);
}

input_clear_momentary(true); //the press that closed it must not do something in the game as well
