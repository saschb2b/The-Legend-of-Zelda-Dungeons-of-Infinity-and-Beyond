Timer++;
if (Act == NovaAct.Stroll) {
    NovaArcade_Stroll();
    exit;
}
if (Act == NovaAct.Dance) {
    NovaArcade_Dance();
    exit;
}
var pose = Timer div Pace;
sprite_index = Poses[pose mod array_length(Poses)];
image_index = pose mod max(1, image_number);
// Now and then somebody has won, and hops twice
if (Act == NovaAct.Play) Hop = max(0, 4 * sin(((Timer + x * 5) mod 620) * 0.24)) * (((Timer + x * 5) mod 620) < 26);
