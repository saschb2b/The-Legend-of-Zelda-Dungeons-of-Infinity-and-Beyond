// A heart of polished glass. Red of the picture is the distance to its edge, green the light on it, blue how much of it lies below.
// The colour is no colour: red says how full it is, green how much it flashes, blue how much it glows.
varying vec2 v_Place;
varying vec4 v_Colour;

uniform float u_Edge;  // pixels of the screen from the smallest to the largest distance

void main() {
    vec3 heart = texture2D(gm_BaseTexture, v_Place).rgb;
    float inside = (heart.r - 0.5) * u_Edge;
    float shape = clamp(inside + 0.5, 0.0, 1.0), rim = 1.0 - smoothstep(0.6, 0.6 + max(u_Edge * 0.07, 1.0), inside);
    float full = clamp((v_Colour.r * 1.04 - heart.b) * 14.0 + 0.5, 0.0, 1.0) * step(0.02, v_Colour.r);
    vec3 empty = mix(vec3(0.10, 0.07, 0.12), vec3(0.62, 0.56, 0.66), rim * 0.75) + heart.g * 0.25;
    vec3 liquid = mix(vec3(0.80, 0.05, 0.10), vec3(1.0, 0.36, 0.34), heart.g) + max(heart.g - 0.62, 0.0) * vec3(0.4, 1.5, 1.5);
    liquid = mix(liquid, vec3(1.0, 0.72, 0.62), rim * 0.55) + v_Colour.b * vec3(0.25, 0.12, 0.08);
    vec3 colour = mix(mix(empty, liquid, full), vec3(1.0), v_Colour.g);
    float opacity = shape * mix(0.72 + 0.28 * rim, 1.0, max(full, v_Colour.g));
    // Dark around it, so that it stands out from snow
    float shade = clamp((heart.r - 0.12) * 2.6, 0.0, 1.0) * 0.6 * (1.0 - opacity);
    float glow = clamp(heart.r * 2.0, 0.0, 1.0);
    glow = glow * glow * v_Colour.b * 0.6 * (1.0 - opacity);
    float all = opacity + max(shade, glow);
    gl_FragColor = vec4((colour * opacity + vec3(1.0, 0.25, 0.2) * glow) / max(all, 0.001), all * v_Colour.a);
}
