#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
// Tilt-shift focus, bloom, vignette and grading for the HD-2D view.
varying vec2 v_vTexcoord;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Soft;
uniform sampler2D Wide;
uniform vec4 Focus; // row in focus, half height of the sharp band, falloff, strength
uniform vec4 Look;  // bloom, vignette, saturation
void main()
{
    vec3 sharp = texture2D(gm_BaseTexture, v_vTexcoord).rgb;
    vec3 soft = texture2D(Soft, v_vTexcoord).rgb;
    vec3 wide = texture2D(Wide, v_vTexcoord).rgb;
    float blur = clamp((abs(v_vTexcoord.y - Focus.x) - Focus.y) / Focus.z, 0.0, 1.0) * Focus.w;
    vec3 color = mix(mix(sharp, soft, min(blur * 2.0, 1.0)), wide, max(blur * 2.0 - 1.0, 0.0));
    vec3 glow = max(wide - 0.45, 0.0) * Look.x;
    color = 1.0 - (1.0 - color) * (1.0 - glow);
    float grey = dot(color, vec3(0.299, 0.587, 0.114));
    color = mix(vec3(grey), color, Look.z);
    // Warm light and cool shadow keep the drawn palette but add depth.
    color *= mix(vec3(0.95, 0.98, 1.06), vec3(1.05, 1.01, 0.95), smoothstep(0.1, 0.75, grey));
    vec2 edge = v_vTexcoord - 0.5;
    color *= 1.0 - Look.y * smoothstep(0.12, 0.52, dot(edge, edge) * 1.15);
    gl_FragColor = vec4(color, 1.0);
}
