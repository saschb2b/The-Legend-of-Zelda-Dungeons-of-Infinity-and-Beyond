enum ChallengeOption{
	StartingHearts,
	HeartsMax,
	Defense,
	Darkness,
	Inventory,
	MaxRupees,
	ShopPrices,
	Enemies,
	Curses
}
#macro ChallengeOptionCount 9

enum ChallengeOption_Defense{
	Normal,
	_4Max,
	_3Max,
	_2Max
}

enum ChallengeOption_Darkness{
	Normal,
	MoreDark,
	AllDark,
	NoLights
}

enum Challenges{
	NoMap,
	NoFood,
	WallMaster
}
#macro ChallengeCount 3


global.ChallengeMaxArray_Hearts = [16, 8, 6, 5];
#macro ChallengeMax_Hearts global.ChallengeMaxArray_Hearts[global.ChallengeOptions[ChallengeOption.HeartsMax]]

global.ChallengeMaxArray_Defense = [8, 4, 3, 2];
#macro ChallengeMax_Defense global.ChallengeMaxArray_Defense[global.ChallengeOptions[ChallengeOption.Defense]]

global.ChallengeMaxArray_Rupees = [-1, 400, 300, 200];
#macro ChallengeMax_Rupees global.ChallengeMaxArray_Rupees[global.ChallengeOptions[ChallengeOption.MaxRupees]]

global.ChallengeMaxArray_ShopPrices = [1, 1.5, 2, 2.5];
#macro ChallengeMax_ShopPrices global.ChallengeMaxArray_ShopPrices[global.ChallengeOptions[ChallengeOption.ShopPrices]]

global.ChallengeMaxArray_Curses = [1, 2, 4, 6];
#macro ChallengeMax_Curses global.ChallengeMaxArray_Curses[global.ChallengeOptions[ChallengeOption.Curses]]

#macro ChallengeMax_StartingHearts 4 - global.ChallengeOptions[ChallengeOption.StartingHearts]
#macro ChallengeMax_Inventory 5 - global.ChallengeOptions[ChallengeOption.Inventory]
