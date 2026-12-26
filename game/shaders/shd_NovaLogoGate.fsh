// How the castle of our logo comes. We are deep inside of it and go backwards, away from the light at its end: one gate after the other joins the
// row, the front one last. Then light falls over its stones, and the wall runs out to both sides, battlement after battlement. The gates are
// counted and not painted, so they are sharp from however close, and there is no last one.
varying vec2 v_Texel;
varying vec2 v_Place;

uniform vec4 u_Come;   // how much closer we are than at the end, how far the stones and the wall have come, how much of the gates is painted already
uniform vec4 u_Light;  // of the light: how far it reaches in half widths of the front gate at the end, its strength, its glow, and half a pixel in this measure
uniform vec2 u_Alone;  // as long as the letters above and below are missing, so is their shade

const vec3 kDark = vec3(0.10, 0.06, 0.07);

// Half the width of the gate that a place belongs to. All of them have one shape, and the middle of the light is the middle of all.
float gate(vec2 at) {
    float arch = 0.2975 * at.y + 0.5409 * sqrt(0.3025 * at.y * at.y + 3.6975 * dot(at, at));
    return at.y < -0.275 * abs(at.x) ? arch : max(abs(at.x), at.y / 0.775);
}

// What gold looks like so many times 2 away from the light
vec3 gold(float far) {
    vec3 colour = mix(vec3(1.0, 0.975, 0.87), vec3(0.95, 0.68, 0.30), smoothstep(-2.1, -1.2, far));
    colour = mix(colour, vec3(0.72, 0.455, 0.22), smoothstep(-1.25, -0.65, far));
    return mix(colour, vec3(0.05, 0.03, 0.045), smoothstep(-0.65, 1.3, far));
}

// The way through all of the gates
vec3 inside(float wide) {
    float number = max(floor(log2(max(wide, 0.0001)) / -0.51457), 0.0);
    float own = exp2(-0.51457 * number);          // half the width of the next one that is larger
    vec2 at = v_Place / own, seen = v_Place * u_Come.x;
    float edge = u_Light.w / (own * u_Come.x);    // half a pixel
    float far = log2(max(wide * u_Come.x, 0.0001)), away = length(seen);

    vec3 colour = mix(vec3(0.95, 0.62, 0.28), vec3(0.27, 0.14, 0.20), smoothstep(0.12, 0.60, away));
    colour = mix(colour, vec3(0.075, 0.06, 0.13), smoothstep(0.5, 1.1, away));
    vec3 beyond = colour;
    // Three steps from each gate to the next one
    float step_at = fract((0.775 - at.y) / 0.0775), soft = edge / 0.0775 + 0.001;
    float tread = clamp((0.62 - step_at) / soft + 0.5, 0.0, 1.0) * clamp(step_at / soft + 0.5, 0.0, 1.0) + clamp((step_at - 1.0) / soft + 0.5, 0.0, 1.0);
    float down = log2(max(seen.y, 0.0001));
    vec3 stairs = mix(gold(down + 0.75) * 0.8, gold(down + 0.2) * 0.96, tread);
    colour = mix(colour, stairs, smoothstep(-edge, edge, 0.9677 * at.y - abs(at.x)));
    // From the opening of the gate outwards: a dark line, its bright edge, its face
    float open = at.y < -0.275 ? length(at + vec2(0.0, 0.275)) : abs(at.x);
    colour = mix(colour, kDark, smoothstep(-edge, edge, open - 0.7125));
    colour = mix(colour, gold(far - 0.72), smoothstep(-edge, edge, open - 0.766));
    colour = mix(colour, gold(far), smoothstep(-edge, edge, open - 0.824));
    colour = mix(colour, beyond, smoothstep(1.0 - 2.0 * edge, 1.0, wide / own) * step(0.5, number));
    // The light drowns what is behind the last one
    colour = mix(vec3(1.0, 0.985, 0.93), colour, smoothstep(0.17, 0.29, wide * u_Come.x));
    float reached = wide * u_Come.x / u_Light.x;
    return colour * exp(-0.9 * reached * reached) * u_Light.y;
}

void main() {
    float wide = gate(v_Place), beside = abs(v_Place.x) - 1.44;
    // A piece of the wall for each battlement. It comes out of the ground
    float risen = 1.0, fresh = 0.0, wall = 1.0;
    if (beside > 0.0) {
        float begin = max(floor((beside - 0.17) / 0.7) * 0.7 + 0.51, 0.0) / 7.9, late = 1.0 - clamp((u_Come.z * 1.45 - begin) / 0.45, 0.0, 1.0);
        risen = 1.0 - late * late * late;
        fresh = late;
        // Neither the letters above it nor what is still below the ground
        wall = smoothstep(0.0, 0.15, risen) * smoothstep(-0.44, -0.40, v_Place.y - (1.0 - risen) * 1.12) * (1.0 - smoothstep(0.80, 0.84, v_Place.y) * step(0.001, late));
    }
    vec4 stone = texture2D(gm_BaseTexture, v_Texel - vec2(0.0, (1.0 - risen) * 56.0 / 728.0));
    float less = 0.42 * mix(u_Alone.x, u_Alone.y, smoothstep(-1.2, 0.8, v_Place.y));
    stone.a = max(stone.a - less, 0.0) / (1.0 - less) * wall;
    float bright = dot(stone.rgb, vec3(0.30, 0.55, 0.15)), metal = smoothstep(0.12, 0.45, bright) * stone.a;
    float there = beside > 0.0 ? 1.0 : u_Come.y * 2.4 - 0.75 * max(wide - 1.0, 0.0) - 0.5 * (1.0 - bright) - 0.12;
    // What light falls on the gatehouse first is as warm as a torch
    vec3 warm = beside > 0.0 ? vec3(1.0) : mix(vec3(1.0, 0.76, 0.55), vec3(1.0), smoothstep(0.1, 0.8, there));
    stone.rgb *= warm;
    float cover = stone.a * smoothstep(0.0, 0.42, there);
    float heat = metal * (beside > 0.0 ? 0.8 * fresh : 0.6 * exp(-7.0 * abs(there - 0.24)) * step(0.001, u_Come.y) * step(u_Come.y, 0.999));
    vec4 colour = vec4(stone.rgb * cover + vec3(1.0, 0.80, 0.50) * warm * heat * (1.0 - stone.rgb * cover), cover);

    float edge = 1.5 * u_Light.w / u_Come.x, within = 1.0 - smoothstep(1.0 - edge, 1.0 + edge, wide);
    if (within > 0.0) {
        float open = v_Place.y < -0.275 ? length(v_Place + vec2(0.0, 0.275)) : abs(v_Place.x);
        float front = smoothstep(-edge, edge, open - 0.7875) * clamp(u_Come.y * 3.3, 0.0, 1.0);
        colour = mix(colour, vec4(mix(inside(min(wide, 1.0)), stone.rgb, max(front, u_Come.w)), max(front, u_Light.y)), within);
    }
    float spread = length(v_Place * u_Come.x) / 0.72;
    vec3 glow = vec3(1.0, 0.80, 0.48) * (exp(-5.0 * spread * spread) + 0.35 * max(1.0 - spread, 0.0)) * u_Light.z;
    gl_FragColor = vec4(colour.rgb + glow * (1.0 - colour.rgb), colour.a);
}
