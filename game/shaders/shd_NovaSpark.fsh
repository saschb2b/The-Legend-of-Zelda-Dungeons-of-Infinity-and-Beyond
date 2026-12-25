// A point of light with four fine rays, added to what is there. It needs a whole picture for its corners, whatever picture that is.
// With HDR its middle is brighter than white.
varying vec2 v_Place;
varying vec4 v_Colour;

void main() {
    float far = length(v_Place);
    vec2 beside = abs(v_Place);
    float ray = exp(-beside.y * 34.0 - beside.x * 4.5) + exp(-beside.x * 34.0 - beside.y * 4.5);
    float light = exp(-far * 15.0) * 1.5 + exp(-far * 5.0) * 0.30 + ray * 0.55;
    light *= clamp(1.0 - far * far, 0.0, 1.0) * v_Colour.a;
    // White where it is hottest
    gl_FragColor = vec4(mix(v_Colour.rgb, vec3(1.0), clamp(light - 0.5, 0.0, 0.8)) * light, 0.0);
}
