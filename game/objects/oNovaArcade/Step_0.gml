Timer++;
if (Kind.pace > 0) Step = (Timer div Kind.pace) mod Kind.steps;
if (Kind.body == sNovaArcade_Stage && instance_exists(oNovaDance)) {
    Step = global.NovaFlashes >= 5 && oNovaDance.Streak >= 8 ? (Timer div 6) mod Kind.steps : 0;
}
