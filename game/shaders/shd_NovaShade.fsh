// A soft place without an edge, dark or light.
varying vec4 v_Beyond;
varying vec4 v_Colour;

void main() {
    float far = clamp(1.0 - length(max(max(v_Beyond.xy, v_Beyond.zw), 0.0)), 0.0, 1.0);
    // A little noise against steps of colour
    float grain = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
    gl_FragColor = vec4(v_Colour.rgb, v_Colour.a * far * far * (3.0 - 2.0 * far) + grain * 0.008);
}
