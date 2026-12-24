// Gives flat figures a round body, one tone for each of their pixels: the nearer the outline, the more a surface leans away, and what
// leans towards the upper left is lit. Outlines stay dark and only take a warm hint of the light.
varying vec2 v_vTexcoord;

uniform vec2 u_Texel;

float Solid(float x, float y) { return texture2D(gm_BaseTexture, v_vTexcoord + vec2(x, y) * u_Texel).a; }

void main() {
    vec4 picture = texture2D(gm_BaseTexture, v_vTexcoord);
    if (picture.a < 0.5) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec2 lean = vec2(0.0);
    for (int y = -3; y <= 3; y++) {
        for (int x = -3; x <= 3; x++) {
            vec2 way = vec2(float(x), float(y));
            lean -= way * Solid(way.x, way.y) / (1.0 + dot(way, way));
        }
    }
    vec3 surface = normalize(vec3(lean * 0.34, 1.0));
    float light = dot(surface, normalize(vec3(-0.45, -0.75, 0.75)));
    vec3 lit = picture.rgb * mix(vec3(0.60, 0.57, 0.80), vec3(1.16, 1.09, 0.98), clamp(light * 1.05, 0.0, 1.0));
    float bright = max(picture.r, max(picture.g, picture.b));
    float outline = 1.0 - smoothstep(0.18, 0.32, bright);
    vec3 dark = picture.rgb * vec3(0.72, 0.60, 0.78) + vec3(0.26, 0.17, 0.08) * clamp((light - 0.86) * 4.0, 0.0, 1.0);
    gl_FragColor = vec4(mix(lit, dark, outline), picture.a);
}
