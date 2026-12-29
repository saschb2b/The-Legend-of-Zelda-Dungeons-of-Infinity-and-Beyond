// Rain on a window. Sheets of water run down the panes, and in them light gathers in lines that sway. Over that go crooked threads: a drop waits, runs on for a while
// and waits again, and behind it the glass stays wet until the next one comes down another way. Some threads join, and between them small drops hang and grow.
//
// The glass and its light on the floor ask the same function, so every thread runs in both, on the floor towards its window. It is asked with the place along the
// wall, not in the window: one sheet of water lies over all windows of a wall, and so no two of them have the same.
#pragma once

namespace beyond {

constexpr const char* kWetGlass = R"(
uniform vec4 Falling;   // the time, from 0 to 1 until it begins anew, and how much of the light the water breaks (below 0: that of a lake). Then how much softer and how much weaker that light gets for every pixel that it falls
vec4 dice_of(vec2 cell) { return fract(sin(vec4(dot(cell, vec2(12.9, 78.2)), dot(cell, vec2(39.3, 11.1)), dot(cell, vec2(73.1, 52.2)), dot(cell, vec2(27.1, 61.7))) + 1.0) * 437.5); }
// Water gathers light in the middle of a thread and takes it from both sides of that. How much of either, and how wet the glass is, so far `away` from the middle and
// so far `behind` the drop. `stays`: how long and how much of it is there after that.
vec3 in_thread(float away, float behind, float large, vec2 stays, float soft) {
    vec2 drop = vec2(away * 0.80, (behind > 0.0 ? 0.36 : 1.0) * behind * 0.67) / large;
    float much = max(behind > 0.0 ? stays.y * exp(-behind / stays.x) : 0.0, exp(-dot(drop, drop)));
    vec2 wide = vec2(0.46, 1.25) * large, seen = sqrt(wide * wide + 0.2 * soft * soft);
    return much * vec3(exp(-away * away / (seen * seen)) * wide / seen, exp(-away * away / (2.25 * large * large)));
}
// All of one kind. Each lane of the glass has a clock of its own and throws its dice again for every drop. `pairs`: 1 where a second thread may come beside the first
vec3 threads_on(vec2 at, float soft, float wide, float kind, float large, float pairs) {
    vec3 all = vec3(0.0);
    large *= 0.45 + 0.55 * smoothstep(0.15, 0.70, soft);  // on the glass they are finer than their light
    float lane = floor(at.x / wide), beside = fract(at.x / wide) < 0.5 ? -1.0 : 1.0, top = at.y + Pane.z, way = 2.0 * Pane.z + 64.0;
    for (int i = 0; i < 2; i++) {
        float here = lane + beside * float(i), number = mod(here, 61.0) + 61.0 * kind;
        vec4 own = dice_of(vec2(number, 3.0));
        float runs = floor(150.0 + 130.0 * own.y), turn = Falling.x * runs + own.x, gone = fract(turn);
        vec4 dice = dice_of(vec2(number, mod(floor(turn), runs) + 7.0)), angle = 6.2832 * dice;
        float drop = way * (gone + 0.026 * (sin(gone * 37.7 + angle.y) - sin(angle.y))) - 8.0;
        float away = at.x - (here + 0.25 + 0.5 * dice.x) * wide - 1.1 * sin(0.078 * top + angle.y + 1.3 * sin(0.171 * top + angle.z)) - 0.45 * sin(0.43 * top + angle.w);
        float joins = 20.0 + 50.0 * dice.w, apart = pairs * step(0.35, dice.x) * (1.3 + 0.8 * dice.z) * large * (1.0 - smoothstep(joins - 26.0, joins, top));
        float size = large * (0.8 + 0.5 * dice.z);
        vec2 stays = vec2(30.0 + 26.0 * dice.z, 0.66 + 0.14 * sin(1.15 * top + angle.x));
#ifdef FULL
        for (int p = 0; p < 2; p++) {
            if (p == 1 && pairs <= 0.0) break;
            all = max(all, in_thread(p == 0 ? away + apart : away - apart, (p == 0 ? drop : drop - 21.0) - top, size, stays, soft));
        }
#else
        all = max(all, in_thread(away + apart, drop - top, size, stays, soft));
        if (pairs > 0.0) all = max(all, in_thread(away - apart, drop - 21.0 - top, size, stays, soft));
#endif
    }
    return all;
}
// The sheets between them, and the lines in which these gather light. Nothing in it goes round together, so one never sees it begin again.
float sheets_on(vec2 at) {
    float turn = Falling.x * 6.2832, aside = at.x + 1.1 * sin(at.y * 0.067 + 131.0 * turn) + 0.6 * sin(at.y * 0.151 - 317.0 * turn + at.x * 0.21);
    vec2 lines = 1.0 - abs(sin(vec2(0.44 * aside + 1.1 * sin(at.y * 0.045 - 433.0 * turn), 0.71 * aside + 2.0 + 1.4 * sin(at.y * 0.071 - 611.0 * turn))));
    vec2 runs = 0.5 + 0.5 * sin(vec2(at.y * 0.115 - 829.0 * turn + 2.4 * sin(at.x * 0.37 + 53.0 * turn), at.y * 0.173 - 1013.0 * turn + 2.0 * sin(at.x * 0.53 + 2.0 - 71.0 * turn)));
    return 0.60 * dot(lines * lines, vec2(0.25, 0.14) + vec2(0.75, 0.56) * runs) + 0.18 * (runs.x + runs.y) - 0.38;
}
#ifdef FULL
// Drops that hang there, each for a while. Their rows are bent, so that nobody sees any.
float drops_on(vec2 at, float soft) {
    at += 0.8 * sin(at.yx * vec2(0.9, 1.1));
    vec2 cell = floor(at / 4.4);
    vec4 dice = dice_of(vec2(mod(cell.x, 61.0), cell.y + 40.0));
    float age = fract(Falling.x * floor(60.0 + 80.0 * dice.z) + dice.w), large = (0.45 + 0.85 * dice.z) * smoothstep(0.0, 0.3, age) * (1.0 - smoothstep(0.95, 1.0, age));
    vec2 away = at - (cell + 0.30 + 0.40 * dice.xy) * 4.4;
    float seen = large * large + 0.16 * soft * soft + 0.001, far = dot(away, away) / seen;
    return (1.1 * exp(-3.3 * far) - 0.75 * exp(-far)) * large * large / seen;
}
#endif
// What the waves of a lake make of the light that falls through them: bright lines that meet in knots, part again and wander. They are where two slow swells cancel out.
float net_on(vec2 at, float soft) {
    float turn = Falling.x * 6.2832;
    at += 2.2 * sin(at.yx * vec2(0.127, 0.109) + vec2(139.0, -157.0) * turn);
    vec4 swell = vec4(0.27 * at.x + 0.11 * at.y, 0.25 * at.y - 0.09 * at.x, 0.47 * at.x - 0.19 * at.y, 0.41 * at.y + 0.23 * at.x);
    swell += vec4(1.2, 1.4, 1.3, 1.1) * sin(at.yxyx * vec4(0.17, 0.15, 0.21, 0.23) + vec4(113.0, -127.0, -181.0, 163.0) * turn);
    vec2 far = abs(sin(swell.xz) + sin(swell.yw)), wide = vec2(0.42, 0.55) + 0.16 * min(soft, 2.0);
    vec2 lines = exp(-far * far / (wide * wide));
    return 0.50 + 1.05 * lines.x + 0.40 * lines.y;
}
// How much light comes through the water, where 1 is what dry glass lets through: at a place along its wall and down the window from its middle, and as soft as that is there.
float through_water(vec2 at, float soft) {
    if (Pane.x > 17.5) {
        float wind = Falling.x * 628.3185;
        float mist = sin(at.x*0.068+wind*3.0)+0.48*sin(at.x*0.17+at.y*0.053+wind*7.0);
        return 1.0-0.60*smoothstep(0.21,1.44,mist);
    }
    if (Falling.y < 0.0) return mix(1.0, net_on(at, soft), -Falling.y);
    if (Falling.y <= 0.0) return 1.0;
#ifdef FULL
    vec3 thread = vec3(0.0);
    for (int k = 0; k < 2; k++) {
        vec3 t = threads_on(k == 0 ? at : at + vec2(1.7, 0.0), soft, k == 0 ? 7.6 : 4.8, float(k), k == 0 ? 1.6 : 0.9, k == 0 ? 1.0 : 0.0);
        thread = k == 0 ? t : max(thread, 0.85 * t);
    }
    float much = sheets_on(at) + 0.50 * drops_on(at, soft);
#else
    vec3 thread = threads_on(at, soft, 7.6, 0.0, 1.6, 1.0);
    float much = sheets_on(at);
#endif
    return mix(1.0, max(0.62 + much * (1.0 - thread.z) + (1.0 + 0.75 * smoothstep(0.15, 0.70, soft)) * thread.x - 0.97 * thread.y, 0.0), Falling.y);
}
)";

}  // namespace beyond
