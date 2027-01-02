if(Init){
	Enemy_SetEnergy(global.EnemyData[object_index].EnergyIndex);
	if(NovaRandom_BossShuffleOn()) LowEnergy = max(3, floor(EnergyMax * 0.4));
	Init = false;
}
