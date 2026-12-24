// The rooms of a floor drawn by hand: walls in ink where one has been, with the ground washed in the colour of the area, and thin lines
// where one only knows of a room. Around all of them the parchment is a little darker, so that one sees what is a room and what is not. The
// picture is the plan that shd_NovaPlan has sorted.
varying vec2 v_At;

uniform vec4 u_Plan;     // size of the plan in its pixels, pixels of the screen for one of them, 1 for a large map and 0 for a small one, which
                         // sheet it is on. A small one has no room for walls: all of a room is washed, and lines are lighter
uniform vec4 u_Ground;   // paint of the ground, how thick
uniform vec4 u_Wall;     // paint of the walls, how thick
uniform vec3 u_Line;     // the ink

const vec3 AROUND = vec3(0.36, 0.23, 0.12);

float Chance(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

float Noise(vec2 p) {
    vec2 cell = floor(p), in_cell = fract(p);
    in_cell *= in_cell * (3.0 - 2.0 * in_cell);
    return mix(mix(Chance(cell), Chance(cell + vec2(1.0, 0.0)), in_cell.x), mix(Chance(cell + vec2(0.0, 1.0)), Chance(cell + 1.0), in_cell.x), in_cell.y);
}

// Beyond its edges there is nothing
vec4 Plan(vec2 at) {
    vec2 there = clamp(at + 0.5, 0.0, 1.0) * clamp(u_Plan.x + 0.5 - at, 0.0, 1.0);
    return texture2D(gm_BaseTexture, at / u_Plan.x) * there.x * there.y;
}

// The pixels of the plan as soft shapes, a cubic spline from four filtered reads
vec4 Smooth(vec2 at) {
    vec2 from = at - 0.5, cell = floor(from), t = from - cell, s = 1.0 - t;
    vec2 first = s * s * s / 6.0, last = t * t * t / 6.0;
    vec2 second = (4.0 - 6.0 * t * t + 3.0 * t * t * t) / 6.0;
    vec2 left = first + second, right = 1.0 - left;
    vec2 near = cell - 0.5 + second / left, far = cell + 1.5 + last / right;
    return (Plan(near) * left.x + Plan(vec2(far.x, near.y)) * right.x) * left.y + (Plan(vec2(near.x, far.y)) * left.x + Plan(far) * right.x) * right.y;
}

// How many pixels of the plan the edge of such a shape is away, up to one: more than 0 inside
float Away(float part) {
    float u = clamp(part, 0.0, 1.0) * 2.0 - 1.0;
    return u * (0.76 + 0.3 * u * u);
}

// One layer more over what is there already. Colours are multiplied by their opacity here
vec4 Over(vec4 below, vec3 colour, float cover) { return below * (1.0 - cover) + vec4(colour, 1.0) * cover; }

float Any(vec4 plan) { return plan.r + plan.g + plan.b + plan.a; }

float Line(float from, float width, float pixel) { return clamp((width * 0.5 - abs(from)) / pixel + 0.5, 0.0, 1.0); }

void main() {
    float pixel = 1.0 / u_Plan.y;
    vec2 seed = vec2(u_Plan.w * 17.0, u_Plan.w * 29.0);
    // No hand draws a straight line
    vec2 hand = vec2(Noise(v_At * 0.10 + seed), Noise(v_At * 0.10 - seed)) - 0.5;
    hand = hand * 1.1 + (vec2(Noise(v_At * 0.37 + seed), Noise(v_At * 0.37 - seed)) - 0.5) * 0.45;
    vec2 at = v_At + hand * u_Plan.z;
    vec4 here = Smooth(at);
    float inside = Any(here), ground = here.r + here.b;
    float been = clamp((here.r + here.g) / max(inside, 0.01) * 6.0 - 2.5, 0.0, 1.0);
    float outer = Away(inside), inner = mix(outer, Away(ground), u_Plan.z);

    // How much of a room is around: 0 far from all of them, 8 in the middle of one
    float near = 0.0;
    for (int i = 0; i < 8; i++) {
        float turn = float(i) * 0.7854 + 0.4;
        near += Any(Plan(at + vec2(cos(turn), sin(turn)) * (2.4 + 2.2 * mod(float(i), 2.0))));
    }

    // The pen is pressed more here and less there, and lines away from the light are thicker
    float press = 0.75 + 0.5 * Noise(v_At * 0.17 + seed.yx);
    float turned = clamp((inside - Any(Smooth(at + vec2(0.6, 0.8)))) * 1.6, 0.0, 1.0);
    float strong = max(0.62, mix(0.9, 1.25, u_Plan.z) * pixel) * press * (1.0 + 0.8 * turned), thin = max(0.5, mix(0.9, 1.15, u_Plan.z) * pixel) * press * (1.0 + 0.5 * turned);
    float wall = clamp(outer / pixel + 0.5, 0.0, 1.0) * clamp(0.5 - inner / pixel, 0.0, 1.0);
    // Of a room that one only knows the walls inside are drawn too, but only what stands in its middle is as clear as its outline
    float within = mix(0.30, 0.75, smoothstep(0.84, 0.99, near / 8.0)) * u_Plan.z;
    // Away does not reach further than a pixel. Where the pen is as wide as that, the outline would cover the room
    float edge = 1.0 - smoothstep(0.86, 0.99, inside) * mix(1.0, smoothstep(0.42, 0.62, pixel), u_Plan.z);
    float line = mix(max(Line(outer - thin * 0.5, thin, pixel) * mix(0.55, 0.86, u_Plan.z) * edge, Line(inner, thin * 0.85, pixel) * within),
        max(Line(outer - strong * 0.5, strong, pixel) * mix(0.75, 1.0, u_Plan.z) * edge, Line(inner, thin, pixel) * 0.9 * u_Plan.z), been);
    line = clamp(line * (0.80 + 0.28 * Noise(v_At * 0.5 + seed)), 0.0, 1.0);

    // Paint gathers at its edge, lies unevenly and does not reach every corner
    float lack = 0.9 * max(0.0, Noise(v_At * 0.16 - seed) - 0.55) * u_Plan.z;
    float paint = clamp((inner - lack) / max(pixel, 0.12) + 0.5, 0.0, 1.0) * been;
    paint *= u_Ground.a * (0.78 + 0.34 * Noise(v_At * 0.075 + seed) + 0.14 * Noise(v_At * 0.42) + 0.22 * (1.0 - smoothstep(0.15, 1.0, inner)));
    float rock = wall * been * u_Wall.a * (0.80 + 0.30 * Noise(v_At * 0.23 + seed));

    float outside = clamp(0.5 - outer / pixel, 0.0, 1.0);
    vec4 drawn = Over(vec4(0.0), AROUND, near / 8.0 * outside * 0.42);
    drawn = Over(drawn, u_Ground.rgb * (0.90 + 0.22 * Noise(v_At * 0.21 - seed)), clamp(paint, 0.0, 0.94));
    drawn = Over(drawn, u_Wall.rgb, clamp(rock, 0.0, 1.0));
    drawn = Over(drawn, u_Line, line);
    gl_FragColor = vec4(drawn.rgb / max(drawn.a, 0.001), drawn.a);
}
