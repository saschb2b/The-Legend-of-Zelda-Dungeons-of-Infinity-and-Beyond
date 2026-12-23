event_inherited();

Size = EnemySize.Large;

WalkSpeed = 0.5;
RunSpeed = 1;

CheckForWater = true;
InWaterSprW = sprite_width - 8;
InWaterSprYOffset = -4;

Enemy_UpdateState(EnemyState.Walking);
