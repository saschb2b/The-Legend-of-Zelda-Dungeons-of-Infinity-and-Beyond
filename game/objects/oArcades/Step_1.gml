if(!surface_exists(GameSurface) && RoomW != 0 && RoomH != 0) GameSurface = surface_create(RoomW, RoomH);

NovaRest = State == ArcadeState.GameOver ? NovaRest + 1 : 0;
