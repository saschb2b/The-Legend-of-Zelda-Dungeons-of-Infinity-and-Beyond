// The slab, what lies on it, and the lamps in the lacquer. Each part is a quad (ice_drawing.cpp).
#pragma once

namespace beyond {

constexpr const char* kIceVertex = R"(
attribute vec3 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 part;
void main() {
    float kind = floor(in_TextureCoord.x * 0.25 + 0.01), corner = in_TextureCoord.x - 4.0 * kind;
    part = vec4(corner > 0.5 && corner < 2.5 ? 1.0 : -1.0, corner > 1.5 ? 1.0 : -1.0, kind, in_TextureCoord.y);
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
}
)";

constexpr const char* kIceFragment = R"(
uniform sampler2D gm_BaseTexture;
uniform vec4 Sheet;
uniform vec3 Eye;
varying vec4 part;
vec3 side(float id) {
    return id < 0.5 ? vec3(0.10, 0.68, 0.29) : id < 1.5 ? vec3(0.87, 0.19, 0.17) : id < 2.5 ? vec3(0.21, 0.48, 0.98) : vec3(0.72, 0.28, 0.98);
}
vec4 read_ice(vec2 at) {
    return texture2D(gm_BaseTexture, Sheet.xy + clamp(at, 0.001, 0.999) * Sheet.zw);
}
void main() {
    vec2 p = part.xy;
    float kind = part.z, own = part.w, r = length(p), a = 1.0;
    vec3 c;
    if (kind < 0.5) {
        vec2 uv = (p + 1.0) * vec2(0.5, 0.25);
        float shift = (1.0 - Eye.z) * 0.48;
        vec2 q = p * vec2(30.0, 15.5) - vec2(0.0, shift);
        c = read_ice(uv - vec2(0.0, shift / 62.0)).rgb;
        c = mix(c, vec3(0.06, 0.04, 0.09), 1.0 - smoothstep(0.69, 0.87, length(q - Eye.xy)));
        c += vec3(0.95) * (1.0 - smoothstep(0.12, 0.30, length(q - Eye.xy + 0.29)));
        vec4 top = read_ice(uv + vec2(0.0, 0.5));
        c = mix(c, top.rgb, top.a);
        c *= 0.94 + 0.06 * smoothstep(0.0, 2.0, min(30.0 - abs(q.x), 15.5 - abs(q.y)));
        c += 0.055 * exp(-dot((q + vec2(15.0, 6.0)) * vec2(0.15, 0.32), (q + vec2(15.0, 6.0)) * vec2(0.15, 0.32)));
    } else if (kind < 1.5) {
        c = side(step(0.0, own)) * (0.25 + 0.54 * (1.0 - abs(p.y)));
    } else if (kind < 2.5) {
        vec3 tint = side(step(0.0, own));
        float lit = step(1.5, abs(own)), glass = max(0.0, 1.0 - dot(p, p));
        c = mix(vec3(0.12, 0.09, 0.15) + tint * 0.08, tint * (0.62 + 0.63 * glass) + 0.38 * pow(glass, 4.0), lit);
        c += 0.47 * (1.0 - smoothstep(0.04, 0.21, length(p + vec2(0.26, 0.12))));
        a = 1.0 - smoothstep(0.84, 0.99, r);
    } else if (kind < 3.5) {
        c = mix(vec3(0.09, 0.13, 0.32), vec3(0.43, 0.46, 0.64), step(0.5, fract(6.1 * p.x - 0.54 * p.y)));
        if (abs(p.y) > 0.91) c = vec3(0.57, 0.36, 0.15);
    } else if (kind < 4.5) {
        c = vec3(1.0, 0.91, 0.63) * (1.2 - 0.46 * r);
        a = 1.0 - smoothstep(0.80, 1.0, r);
    } else if (kind < 5.5) {
        c = vec3(1.40, 0.92, 0.36) * (0.82 - 0.33 * p.y + 0.32 * exp(-36.0 * (p.y + 0.21) * (p.y + 0.21)) - 0.21 * pow(abs(p.x), 9.0));
    } else if (kind < 6.5) {
        c = vec3(1.60, 1.20, 0.66) * (1.0 - 0.72 * r) + 1.1 * (1.0 - smoothstep(0.0, 0.6, length(p + 0.23)));
        a = 1.0 - smoothstep(0.81, 1.0, r);
    } else if (kind < 7.5) {
        c = vec3(0.91, 1.0, 1.0);
        a = (0.17 * (1.0 - abs(p.y)) + 0.62 * (1.0 - smoothstep(0.05, 0.32, abs(p.y)))) * own * own;
    } else if (kind < 8.5) {
        c = vec3(0.04, 0.10, 0.20);
        a = 0.53 * own * (1.0 - smoothstep(0.58, 1.0, r));
    } else if (kind < 13.5) {
        vec2 q = p * vec2(1.04, 1.30);
        float d = length(q), rim = length(q - vec2(0.0, 0.39));
        vec3 tint = kind < 9.5 ? vec3(0.23, 0.18, 0.29) : side(kind - 10.0);
        c = tint * (0.43 + 0.27 * (1.0 - abs(q.x)));
        if (d < 1.0) {
            c = tint * (0.95 - 0.18 * q.y) + 0.14 * smoothstep(0.82, 0.97, d);
            if (kind < 9.5 && (abs(d - 0.54) < 0.12 || d < 0.20)) c = vec3(0.91, 0.70, 0.32);
            if (kind > 9.5 && d < 0.64) c = vec3(0.77, 0.53, 0.37);
        }
        a = 1.0 - smoothstep(0.93, 1.03, min(d, rim));
    } else if (kind < 17.5) {
        c = p.x > 0.44 && p.x < 0.58 ? side(kind - 14.0) : vec3(0.72, 0.46, 0.34);
        c *= 0.98 - 0.29 * p.y * p.y - 0.25 * p.y;
        a = 1.0 - smoothstep(0.68, 1.0, abs(p.y));
    } else if (kind < 19.5) {
        vec2 uv = vec2(0.5 + p.x * 0.42, 0.25 + p.y * 0.16);
        float mist = read_ice(uv + vec2(0.05 * sin(own), 0.07 * cos(p.x * 12.0 + own))).g;
        c = vec3(0.71, 0.87, 1.0);
        a = smoothstep(0.20, 0.64, mist) * (1.0 - smoothstep(0.0, 1.0, abs(p.y))) * (1.0 - smoothstep(0.63, 1.0, abs(p.x))) * (kind < 18.5 ? 0.68 : 0.28);
    } else if (kind < 20.5) {
        c = vec3(1.45, 0.76, 0.21);
    } else if (kind < 21.5) {
        c = vec3(1.54, 1.10, 0.88) * (1.0 + 0.14 * p.y - 0.17 * pow(abs(p.y), 8.0));
    } else if (kind < 22.5) {
        float edge = max(abs(p.x), abs(p.y));
        c = vec3(1.74, 0.97, 0.28) * (1.1 - 0.26 * p.y - 0.42 * smoothstep(0.78, 1.0, edge));
        c += vec3(0.97, 0.84, 0.55) * exp(-27.0 * (p.y + 0.36) * (p.y + 0.36));
    } else {
        c = vec3(0.045, 0.083, 0.31) + vec3(0.18, 0.21, 0.33) * pow(max(0.0, -p.y), 3.0);
    }
    if (kind > 3.5 && kind < 4.5) c *= 1.55;
    vec3 surface = kind < 0.5 ? c * 0.85 : (1.0 - exp(-1.18 * c)) * (kind > 19.5 ? 0.85 : 0.8);
    gl_FragColor = vec4(surface * a, a);
}
)";

}  // namespace beyond
