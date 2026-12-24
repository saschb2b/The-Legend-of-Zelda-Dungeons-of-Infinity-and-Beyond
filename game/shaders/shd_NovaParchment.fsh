// A sheet of parchment that somebody has carried around for long: mottled, with fibres, folds and a worn edge, lit from the upper left,
// and the soft shade below it. It is made of noise, so it is as sharp as the screen, and it is drawn once into a surface, not in every
// picture (NovaParchment.gml).
varying vec2 v_At;

uniform vec4 u_Sheet;  // width, height, pixels of the screen for a unit, which one of all sheets it is
uniform vec4 u_Look;   // how worn its edge is, folds from left to right and from top to bottom, reach of its shade
uniform vec4 u_Light;  // colour of the light that falls on it, opacity
uniform vec4 u_Paint;  // a colour that it is washed with, how much of it

const vec3 LIGHT = vec3(0.918, 0.847, 0.686);
const vec3 DARK = vec3(0.808, 0.702, 0.512);
const vec3 EDGE = vec3(0.553, 0.376, 0.192);

float Chance(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

float Noise(vec2 p) {
    vec2 cell = floor(p), in_cell = fract(p);
    in_cell *= in_cell * (3.0 - 2.0 * in_cell);
    return mix(mix(Chance(cell), Chance(cell + vec2(1.0, 0.0)), in_cell.x), mix(Chance(cell + vec2(0.0, 1.0)), Chance(cell + 1.0), in_cell.x), in_cell.y);
}

// Turned, so that nobody sees the squares in which noise is made
vec2 Turned(vec2 p) { return vec2(p.x * 0.819 - p.y * 0.574, p.x * 0.574 + p.y * 0.819); }

// How far a place is inside of the sheet before anything was worn off
float Inside(vec2 at) {
    vec2 middle = u_Sheet.xy * 0.5;
    float corner = min(5.0, min(middle.x, middle.y) * 0.5);
    vec2 from = abs(at - middle) - middle + corner;
    return corner - length(max(from, 0.0)) - min(max(from.x, from.y), 0.0);
}

// Rubbed off along the edge, with a small tear here and there
float Worn(vec2 at, vec2 place, float inside) {
    vec2 to = min(at, u_Sheet.xy - at);
    bool upright = to.x < to.y;
    float along = upright ? at.y : at.x + 700.0;
    if (upright ? at.x > to.x : at.y > to.y) along += 1900.0;
    float cell = floor(along / 29.0);
    float deep = 5.5 * Chance(vec2(cell, u_Sheet.w + 2.0)) * step(0.55, Chance(vec2(cell, u_Sheet.w)));
    float middle = (cell + 0.3 + 0.4 * Chance(vec2(cell, u_Sheet.w + 5.0))) * 29.0;
    float tear = deep - abs(along - middle + 1.5 * Noise(place * 0.5)) * 2.4;
    float rubbed = 2.6 * Noise(place * 0.04) + 1.3 * Noise(place * 0.17) + 0.6 * Noise(place * 0.7);
    return inside - u_Look.x * max(rubbed, tear + rubbed * 0.4);
}

// It is not even: this is how high it lies
float Height(vec2 place) {
    vec2 turned = Turned(place);
    return Noise(turned * 0.024) + 0.42 * Noise(Turned(turned) * 0.07) + 0.10 * Noise(turned * 0.21);
}

// What folds do to the light. They go up and down in turn
float Folds(float at, float across, float width, float count) {
    float light = 0.0;
    for (int i = 1; i <= 3; i++) {
        if (float(i) > count) break;
        float from = at - width * float(i) / (count + 1.0) - 1.4 * (Noise(vec2(across * 0.03, float(i) * 7.0 + u_Sheet.w)) - 0.5);
        float up = mod(float(i), 2.0) * 2.0 - 1.0;
        light += up * sign(from) * 0.055 * exp(-abs(from) * 0.14);
        light -= (0.05 + 0.10 * Noise(vec2(across * 0.35, float(i)))) * (1.0 - smoothstep(0.0, 0.7, abs(from)));
    }
    return light;
}

void main() {
    vec2 place = v_At + u_Sheet.w * vec2(37.0, 53.0);
    float unit = u_Sheet.z;
    float inside = Worn(v_At, place, Inside(v_At));
    float sheet = clamp(inside * unit + 0.5, 0.0, 1.0);

    float mottled = 0.45 * Noise(place * 0.018) + 0.33 * Noise(place * 0.05 + 9.0) + 0.22 * Noise(place * 0.13);
    vec3 colour = mix(DARK, LIGHT, smoothstep(0.18, 0.78, mottled));
    vec2 along = Turned(place);
    colour *= 0.98 + 0.032 * Noise(vec2(along.x * 0.09 + Noise(place * 0.06), along.y * 1.1)) + 0.02 * (Noise(place * 0.9) - 0.5);

    // Hands and air have made it brown from the edge on, the more it is worn the further
    float brown = exp(-max(inside, 0.0) * 0.17 / max(u_Look.x, 0.3)) * (0.55 + 0.6 * Noise(place * 0.09 + 5.0));
    colour = mix(colour, EDGE, clamp(brown, 0.0, 0.9) * 0.8);

    // Paint gathers at its own edge and lies unevenly
    float painted = smoothstep(1.0, 2.0, inside + Noise(place * 0.3)) * u_Paint.a;
    painted *= 0.70 + 0.28 * Noise(place * 0.11 + 3.0) + 0.16 * (1.0 - smoothstep(1.4, 4.0, inside));
    colour = mix(colour, u_Paint.rgb * (0.90 + 0.22 * Noise(place * 0.2)), clamp(painted, 0.0, 0.94));

    vec2 part = v_At / u_Sheet.xy;
    float light = 1.07 - 0.20 * (part.x * 0.4 + part.y * 0.6);
    light += (Height(place) - Height(place + vec2(2.2, 2.8))) * 0.42;
    light += Folds(v_At.x, v_At.y, u_Sheet.x, u_Look.y) + Folds(v_At.y, v_At.x, u_Sheet.y, u_Look.z);
    // Its rim has a thickness: it catches the light above and at the left and turns away from it below
    float rim = 1.0 - smoothstep(0.0, max(0.9, 1.2 / unit), inside);
    vec2 to = min(v_At, u_Sheet.xy - v_At);
    float facing = to.x < to.y ? sign(u_Sheet.x * 0.5 - v_At.x) * 0.7 : sign(u_Sheet.y * 0.5 - v_At.y);
    light += rim * facing * 0.24;
    colour *= light * mix(vec3(1.0), u_Light.rgb, clamp(1.25 - 0.8 * (part.x * 0.4 + part.y * 0.6), 0.0, 1.0));

    float reach = max(u_Look.w, 0.01);
    float under = smoothstep(-reach, reach * 0.55, Inside(v_At - vec2(0.18, 0.34) * reach) - u_Look.x * 1.6);
    float shade = 0.62 * under * under * (1.0 - sheet) * step(0.02, u_Look.w);
    float all = sheet + shade;
    gl_FragColor = vec4(colour * sheet / max(all, 0.001), all * u_Light.a);
}
