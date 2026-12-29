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
if (Dress == NovaDress.Rider || Dress == NovaDress.Traveller) {
    var plays = instance_exists(oNovaDance) && array_length(oNovaDance.Players) > 0;
    if (Dress == NovaDress.Rider) {
        x += clamp(Left + (plays ? 256 : 230) - x, -1, 1);
        y += clamp(Top + (plays ? 429 : 422) - y, -1, 1);
        Body.x = x - 7;
        Body.y = y - 9;
    }
    Claps = plays && Floor.Timer - oNovaDance.Shower < 78 ? (Dress == NovaDress.Rider ? 0 : 2) + (Timer div 6) mod 2 : -1;
}
var pose = Timer div Pace;
sprite_index = Poses[pose mod array_length(Poses)];
image_index = pose mod max(1, image_number);
// Now and then somebody has won, and hops twice. And all of them hear the bell of the tower
var since = (Timer + x * 5) mod 620;
Hop = Act == NovaAct.Play && since < 26 ? max(0, 4 * sin(since * 0.24)) : 0;
if (Floor.Cheer > 0) Hop = max(Hop, NovaFair_Hears());
