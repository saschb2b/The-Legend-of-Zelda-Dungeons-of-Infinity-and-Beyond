Timer++;
if (Act == NovaAct.Stroll) {
    NovaArcade_Stroll();
    exit;
}
if (Act == NovaAct.Dance) {
    NovaArcade_Dance();
    exit;
}
if (Act == NovaAct.Watch) {
    NovaFair_Watch();
    exit;
}
var pose = Timer div Pace;
sprite_index = Poses[pose mod array_length(Poses)];
image_index = pose mod max(1, image_number);
// Now and then somebody has won, and hops twice. And all of them hear the bell of the tower
var since = (Timer + x * 5) mod 620;
Hop = Act == NovaAct.Play && since < 26 ? max(0, 4 * sin(since * 0.24)) : 0;
if (Floor.Cheer > 0) Hop = max(Hop, NovaFair_Hears());
