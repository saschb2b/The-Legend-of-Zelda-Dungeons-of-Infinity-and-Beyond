// Restore a lost screen only while playing. Each machine makes its own when it opens.
if(State != ArcadeState.UnUsed && !surface_exists(GameSurface) && RoomW != 0 && RoomH != 0) GameSurface = surface_create(RoomW, RoomH);

NovaRest = State == ArcadeState.GameOver ? NovaRest + 1 : 0;
