enum Pendant{Health, Magic, Protection, Revival, Direction, Secrets, Immunity, Wealth}
// Red, green, blue, white, purple, cyan, pink, gold
#macro PendantCount 8

#macro WEALTHMULTIPLIER 1.2

function Pendant_Check(_Index){

	if(Curse_Check(CurseEffects.PendantsNoWork)) return false;

	return global.Inventory.ItemData[ItemClass.Pendant].Owns[_Index];

}
