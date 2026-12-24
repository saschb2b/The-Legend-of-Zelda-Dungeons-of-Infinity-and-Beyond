// The board of chess as inlaid work: every square is a plate of wood with a grain of its own, let into a rim, and the light comes from
// above. Its colours and its rim are those of the game's picture.
varying vec2 v_At;       // in pixels of that picture: a rim of 4 and squares of 16
varying vec2 v_Tex;
varying float v_Alpha;

uniform float u_Pixels;  // of the screen for one of them

float Chance(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

float Noise(vec2 p) {
    vec2 cell = floor(p), in_cell = fract(p);
    in_cell *= in_cell * (3.0 - 2.0 * in_cell);
    return mix(mix(Chance(cell), Chance(cell + vec2(1.0, 0.0)), in_cell.x), mix(Chance(cell + vec2(0.0, 1.0)), Chance(cell + 1.0), in_cell.x), in_cell.y);
}

// Lines that run along x and wander a little, and fine dark pores between them where the screen can show them
float Grain(vec2 at, float wood) {
    at += vec2(wood * 90.0, wood * 57.0);
    at.y += 2.2 * Noise(vec2(at.x * 0.08, at.y * 0.12));
    float fine = clamp(u_Pixels / 5.0, 0.0, 1.0);
    float lines = Noise(vec2(at.x * 0.05, at.y * 0.8)) * 0.6 + mix(0.5, Noise(vec2(at.x * 0.16, at.y * 2.3)), fine) * 0.4;
    float pores = smoothstep(0.70, 0.95, Noise(vec2(at.x * 0.24, at.y * 3.1)));
    return (lines - 0.5) * 0.26 - pores * 0.09 * fine;
}

void main() {
    vec3 colour = texture2D(gm_BaseTexture, v_Tex).rgb;
    colour = mix(vec3(dot(colour, vec3(0.3, 0.55, 0.15))), colour, 0.80) * 0.95;
    vec2 on = v_At - 4.0;
    float thin = max(0.45, 1.0 / u_Pixels), soft = 0.5 / u_Pixels;
    float light = 1.0;
    vec2 from_middle = v_At - 68.0;
    float to_edge = 68.0 - max(abs(from_middle.x), abs(from_middle.y));
    if (to_edge < 4.0) {
        // Four bars that meet in the corners
        bool is_level = abs(from_middle.y) > abs(from_middle.x);
        float side = is_level ? sign(from_middle.y) : sign(from_middle.x);
        light += Grain(is_level ? v_At : v_At.yx, 0.37 + side * 0.11 + (is_level ? 0.0 : 0.29));
        float outer = 1.0 - smoothstep(thin - soft, thin + soft, to_edge), inner = smoothstep(4.0 - thin - soft, 4.0 - thin + soft, to_edge);
        light *= 1.0 - side * (is_level ? 0.16 : 0.07);
        light += (inner - outer) * side * 0.30;
    } else {
        vec2 square = floor(on / 16.0), at = mod(on, 16.0);
        light += Grain(mod(square.x + square.y, 2.0) < 0.5 ? at : at.yx, Chance(square + 3.0));
        light += (Chance(square + 11.0) - 0.5) * 0.09;
        // Upper and left edges catch the light, the others lie in the shade
        float near = min(at.x, at.y), far = 16.0 - max(at.x, at.y);
        light += 0.17 * (1.0 - smoothstep(thin - soft, thin + soft, near));
        light -= 0.26 * (1.0 - smoothstep(thin - soft, thin + soft, far));
        // The rim stands a little higher
        light *= 1.0 - 0.42 * exp(-on.y * 0.75) - 0.22 * exp(-on.x * 0.9);
    }
    vec2 way = (v_At - vec2(60.0, 46.0)) / vec2(112.0, 108.0);
    float lamp = clamp(1.0 - dot(way, way), 0.0, 1.0);
    light *= 0.66 + 0.42 * lamp;
    // Polished: a breath of the lamp lies on it
    colour = colour * light + vec3(0.050, 0.044, 0.036) * lamp * lamp;
    gl_FragColor = vec4(colour, v_Alpha);
}
