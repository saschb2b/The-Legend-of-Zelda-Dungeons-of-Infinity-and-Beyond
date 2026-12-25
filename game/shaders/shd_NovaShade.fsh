// A soft place without an edge, dark or light.
varying vec4 v_Beyond;
varying vec4 v_Colour;

void main() {
    float far = clamp(1.0 - length(max(max(v_Beyond.xy, v_Beyond.zw), 0.0)), 0.0, 1.0);
    // A little noise against steps of colour. With gl_FragCoord many chips count in 16 bits, where 65504 is the most there is
    float grain = fract(dot(mod(gl_FragCoord.xy, 8.0), vec2(0.7548, 0.5698))) - 0.5;
    gl_FragColor = vec4(v_Colour.rgb, max(v_Colour.a * far * far * (3.0 - 2.0 * far) + grain * 0.008, 0.0));
}
