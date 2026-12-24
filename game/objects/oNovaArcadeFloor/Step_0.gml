Timer++;
if (InHall) {
    NovaArcade_LookAround();
    NovaArcade_FeelPlates();
    NovaArcade_PlayTune(Timer, x + 256, y + 380);
    NovaArcade_Murmur(Timer);
}
