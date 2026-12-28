TakeItems_ShowBag = true;
image_index = 1;
TakeItems_BagPosX = oLink.x;
TakeItems_BagPosY = oLink.y - 16;
NovaPartyScene_ForEach(function(){
	with(oLink){
		if(NovaPartyFriends_Carries()) NovaPartyFriends_LetGo();
		if(instance_exists(ItemHolding)){
			instance_destroy(ItemHolding);
			ItemHolding = noone;
			image_index = 0;
		}
	}
});
