// Light and shade without an edge: a ramp that begins at the left, a pool on the ground, a cone that falls from above.
varying vec2 v_At;

uniform vec4 u_Tone;  // colour and opacity
uniform float u_Kind;  // as in NovaSoft

void main() {
    float part;
    if (u_Kind < 0.5) {
        part = clamp(1.0 - v_At.x, 0.0, 1.0);
        part = part * part * (3.0 - 2.0 * part);
    } else if (u_Kind < 1.5) {
        vec2 from = v_At * 2.0 - 1.0;
        part = max(1.0 - dot(from, from), 0.0);
        part *= part;
    } else {
        float beside = (v_At.x * 2.0 - 1.0) / mix(0.16, 1.0, v_At.y);
        part = max(1.0 - beside * beside, 0.0);
        part *= part * smoothstep(0.0, 0.3, v_At.y) * (1.0 - 0.7 * v_At.y);
    }
    // Noise of one step of the screen's colours in what comes out, so that dark colours show no bands
    float alpha = part * u_Tone.a;
    float noise = fract(dot(mod(gl_FragCoord.xy, 8.0), vec2(0.7548, 0.5698))) - 0.5;
    gl_FragColor = vec4(u_Tone.rgb + noise / (255.0 * max(alpha, 0.01)), alpha);
}
