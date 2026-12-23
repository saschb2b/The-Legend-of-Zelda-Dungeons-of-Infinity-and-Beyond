event_inherited();

Size = EnemySize.Medium;

Speed = 0.5;
WallCollide_Bounce = true;

CheckForWater = true;
InWaterSprW = sprite_width - 4;

Enemy_UpdateState(EnemyState.Walking);
