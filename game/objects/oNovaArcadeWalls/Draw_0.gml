// The light on the walls of the hall: everything that hangs there comes later. The floor has its own, or it would lie over the threads of the carpet
var far = NovaArcadeWide - 40;
NovaArcade_BeginStillLight();
NovaArcade_DrawStillLight(0, 0, NovaArcadeWide, 40);
NovaArcade_DrawStillLight(0, 40, 40, far - 40);
NovaArcade_DrawStillLight(far, 40, 40, far - 40);
NovaArcade_DrawStillLight(0, far, 248, 40);
NovaArcade_DrawStillLight(264, far, 248, 40);
NovaArcade_EndStillLight();
