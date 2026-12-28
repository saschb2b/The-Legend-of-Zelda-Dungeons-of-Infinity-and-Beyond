if(!SoldOut && ShopInst.ItemsSold == ShopInst.Slots && oLink.State != LinkState.HoldingItem) SoldOut = true;
if(SoldOut) Sign = NovaSign_SoldOut();
