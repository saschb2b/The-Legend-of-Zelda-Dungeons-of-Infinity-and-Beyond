// The letters of our logo. They appear as if light fell on engraved gold: first the edges that face it, then the faces, and the shade
// below them at last. The result is multiplied with its opacity, so light can be added where nothing covers. With HDR
// that is brighter than white.
varying vec2 v_Texel;
varying vec2 v_Place;
varying vec4 v_Letter;

uniform vec4 u_Shine;  // where the gleam is in widths of the logo, its strength, how much everything glows
uniform vec2 u_Alone;  // as long as the letters above and below the keys are missing, so is their shade

void main() {
    vec4 gold = texture2D(gm_BaseTexture, v_Texel);
    float less = 0.42 * mix(u_Alone.x, u_Alone.y, smoothstep(470.0, 526.0, v_Place.y));
    gold.a = max(gold.a - less, 0.0) / (1.0 - less);
    float bright = dot(gold.rgb, vec3(0.30, 0.55, 0.15));
    float metal = smoothstep(0.12, 0.45, bright) * gold.a;
    float along = (v_Place.x / 1600.0 - v_Letter.g) / max(v_Letter.b, 0.004);
    float there = v_Letter.r * 2.1 - 0.55 * along - 0.55 * (1.0 - bright);
    float cover = gold.a * smoothstep(0.0, 0.42, there);
    float heat = metal * exp(-7.0 * abs(there - 0.24)) * step(0.001, v_Letter.r) * step(v_Letter.r, 0.999);

    float sweep = v_Place.x / 1600.0 + (v_Place.y / 728.0 - 0.5) * 0.16 - u_Shine.x;
    float gleam = exp(-sweep * sweep * 420.0) * smoothstep(0.30, 0.65, bright) * gold.a * u_Shine.y;
    vec3 light = vec3(1.0, 0.80, 0.45) * heat * 0.85 + vec3(1.0, 0.94, 0.78) * (gleam * 0.55 + metal * u_Shine.z * 0.45);
    gl_FragColor = vec4(gold.rgb * cover + light, cover) * v_Letter.a;
}
