// A round stage of dark polished stone with a rim of gold, seen from a little above, under a warm light.
varying vec2 v_At;
varying float v_Alpha;

uniform vec4 u_Size;   // half its width and depth, height of its side, pixels of the screen for a unit
uniform vec4 u_Light;  // where the light falls, how far it reaches, how strong it is

// Distance from an ellipse, below 0 inside
float Round(vec2 p, vec2 radius) {
    float a = length(p / radius);
    return a * (a - 1.0) / max(length(p / (radius * radius)), 0.0001);
}

void main() {
    vec2 radius = u_Size.xy;
    vec2 below = v_At - vec2(0.0, clamp(v_At.y, 0.0, u_Size.z));
    float top = Round(v_At, radius);
    float whole = Round(below, radius);
    float on = clamp(0.5 - whole * u_Size.w, 0.0, 1.0);
    float on_top = clamp(0.5 - top * u_Size.w, 0.0, 1.0);

    vec2 way = (v_At - u_Light.xy) / vec2(u_Light.z, u_Light.z * radius.y / radius.x * 1.25);
    float light = max(1.0 - dot(way, way), 0.0);
    light *= light * u_Light.w;

    // Two rings of thin gold let into the stone
    float unit = 1.0 / u_Size.w;
    float ring = abs(Round(v_At, radius * 0.93)) - 0.25;
    float inlay = clamp(0.5 - ring * u_Size.w, 0.0, 1.0);
    vec3 stone = mix(vec3(0.105, 0.082, 0.140), vec3(0.150, 0.118, 0.180), clamp(0.5 - v_At.y / radius.y * 0.5, 0.0, 1.0));
    stone = stone * (1.0 - 0.5 * light) + vec3(0.44, 0.305, 0.155) * light;
    stone = mix(stone, vec3(0.973, 0.816, 0.376) * (0.32 + 0.6 * light), inlay * 0.45);

    // Its side catches light in the middle, and a line of gold runs along the edge
    float front = 1.0 - abs(v_At.x) / radius.x;
    vec3 side = mix(vec3(0.045, 0.032, 0.065), vec3(0.200, 0.140, 0.130), front * front);
    float edge = clamp(0.5 + (0.75 - abs(top)) * u_Size.w * 0.7, 0.0, 1.0) * step(0.0, v_At.y);
    vec3 colour = mix(side, stone, on_top);
    colour = mix(colour, vec3(0.973, 0.816, 0.376) * (0.35 + 0.55 * front), edge * 0.8);

    // The shade that it throws on what lies below it
    float shade = clamp(1.0 - max(Round(below - vec2(0.0, 1.5), radius), 0.0) / 9.0, 0.0, 1.0);
    shade *= shade * 0.6;
    float all = on + (1.0 - on) * shade;
    gl_FragColor = vec4(mix(vec3(0.03, 0.02, 0.05), colour, on / max(all, 0.001)), all * v_Alpha);
}
