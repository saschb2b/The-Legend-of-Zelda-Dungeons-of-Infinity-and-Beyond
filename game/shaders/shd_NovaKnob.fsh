// What somebody holds and presses at an arcade machine (shd_NovaCabinet): sticks with a ball of glass, buttons of glass in a collar of
// brass, levers. The lamps of the sign above and the screen mirror themselves in it. gm_BaseTexture is the picture of the game.
varying vec2 v_At;

uniform vec4 u_Knob;    // which part: 0 shade, 1 plate of rubber, 2 shaft, 3 ball, 4 button. Its radius, the size of a pixel, opacity
uniform vec4 u_Colour;  // and how much light is in it
uniform vec3 u_To;      // where a shaft ends, and how far a button is down
uniform vec3 u_Sign;    // the light of the sign above

float square(float x) { return x * x; }  // pow(x, 2.0) is undefined where x is below 0
float there(float far) { return clamp(0.5 - far / u_Knob.z, 0.0, 1.0); }

vec3 picture(vec2 place) { return texture2D(gm_BaseTexture, clamp(place, 0.02, 0.98)).rgb; }

// What a round thing of glass mirrors: `up` is the way that it faces there
vec3 mirrored(vec3 up) {
    vec2 sign_at = abs(vec2(up.x, up.y + 0.80)) - vec2(0.34, 0.035);
    vec2 screen_at = abs(vec2(up.x, up.y + 0.52)) - vec2(0.36 - 0.10 * abs(up.y), 0.17);
    float sign_in = 1.0 - smoothstep(-0.02, 0.05, max(sign_at.x, sign_at.y));
    float screen_in = 1.0 - smoothstep(-0.04, 0.05, max(screen_at.x, screen_at.y));
    return u_Sign * 1.1 * sign_in + (picture(vec2(0.5 + up.x * 1.3, 0.5 - (up.y + 0.52) * 2.6)) * 0.75 + 0.05) * screen_in;
}

void main() {
    float radius = u_Knob.y;
    vec2 at = v_At;
    vec3 light = 0.25 * (picture(vec2(0.3, 0.8)) + picture(vec2(0.7, 0.8)) + picture(vec2(0.3, 0.4)) + picture(vec2(0.7, 0.4)));
    vec3 around = vec3(0.33, 0.30, 0.37) + 0.75 * light;
    vec4 seen = vec4(0.0);

    if (u_Knob.x < 0.5) {
        float far = length(at * vec2(1.0, 1.45)) / radius;
        seen = vec4(0.0, 0.0, 0.0, 0.62 * (1.0 - smoothstep(0.35, 1.0, far)));
    } else if (u_Knob.x < 1.5) {
        at.y *= 1.35;
        float far = length(at), ring = exp(-square((far - radius * 0.80) / (radius * 0.09)));
        float facing = clamp(-at.y / max(far, 0.01), -1.0, 1.0);
        vec3 rubber = vec3(0.055, 0.050, 0.065) * (0.7 + around) + around * ring * (0.10 + 0.16 * max(facing, 0.0));
        rubber *= 0.35 + 0.65 * smoothstep(radius * 0.20, radius * 0.55, far);
        seen = vec4(rubber, there(far - radius));
    } else if (u_Knob.x < 2.5) {
        vec2 to = u_To.xy;
        float along = clamp(dot(at, to) / dot(to, to), 0.0, 1.0);
        vec2 off = at - to * along;
        float side = (off.x * to.y - off.y * to.x) / length(to) / radius;
        float round_by = sqrt(max(1.0 - side * side, 0.0));
        vec3 steel = vec3(0.60, 0.60, 0.68) * (0.16 + 0.55 * round_by * around) + 0.75 * around * exp(-square((side + 0.30) / 0.17)) + 0.18 * exp(-square((side - 0.55) / 0.12));
        seen = vec4(steel * (0.35 + 0.65 * smoothstep(0.0, 0.5, along)), there(length(off) - radius));
    } else if (u_Knob.x < 3.5) {
        vec2 on = at / radius;
        float far = length(on);
        vec3 up = vec3(on, sqrt(max(1.0 - far * far, 0.0)));
        // Light goes through the glass and gathers on the side away from the sign
        vec3 glass = u_Colour.rgb * (0.16 + 0.42 * up.z * around + 0.85 * smoothstep(-0.25, 1.0, up.y) * up.z * (around + 0.15) + u_Colour.a);
        glass += mirrored(up) + 0.35 * around * pow(1.0 - up.z, 3.0);
        glass += 0.8 * exp(-dot(on - vec2(-0.34, -0.66), on - vec2(-0.34, -0.66)) / 0.012);
        seen = vec4(glass, there(length(at) - radius));
    } else {
        float down = u_To.z;
        vec2 flat_at = at * vec2(1.0, 1.30);
        float far = length(flat_at) / radius;
        // The collar
        float over = (far - 0.86) / 0.14, facing = -flat_at.y / max(length(flat_at), 0.01);
        vec3 brass = vec3(0.86, 0.62, 0.28) * (0.22 + around * (0.50 + 0.45 * facing * over)) + vec3(1.0, 0.88, 0.62) * around * 0.55 * exp(-square((over - 0.35 * facing) / 0.28));
        brass *= 0.35 + 0.65 * smoothstep(-1.0, -0.45, over);
        seen = vec4(brass, there(length(flat_at) - radius));
        // The glass in it, which stands out as long as nobody presses it
        float high = 0.20 * (1.0 - 0.75 * down);
        vec2 on = (at + vec2(0.0, high * radius)) * vec2(1.0, 1.24) / (radius * 0.76);
        float edge = length(on);
        float below = length(at * vec2(1.0, 1.24)) - radius * 0.76;  // its side, under the dome
        float side_in = max(there(below), there(max(abs(at.x) - radius * 0.76, max(at.y, -at.y - high * radius))));
        vec3 side = u_Colour.rgb * (0.10 + 0.30 * around + 0.55 * u_Colour.a);
        seen.rgb = mix(seen.rgb, side, side_in);
        vec3 up = normalize(vec3(on * 0.62, 1.15 - 0.7 * edge * edge * 0.62));
        vec3 glass = u_Colour.rgb * (0.16 + 0.50 * around + 0.28 * smoothstep(-0.3, 1.0, on.y) + u_Colour.a * (0.55 + 0.75 * exp(-edge * edge * 2.2)));
        glass += vec3(1.0, 0.96, 0.88) * u_Colour.a * 0.30 * exp(-edge * edge * 5.0);
        glass += mirrored(vec3(up.x * 1.5, up.y * 1.75, up.z)) * 0.55 * (1.0 - 0.5 * down) + 0.30 * around * smoothstep(0.80, 1.0, edge);
        seen.rgb = mix(seen.rgb, glass, there((edge - 1.0) * radius * 0.76));
        seen.a = max(seen.a, there((edge - 1.0) * radius * 0.76));
    }
    gl_FragColor = vec4(seen.rgb, seen.a * u_Knob.w);
}
