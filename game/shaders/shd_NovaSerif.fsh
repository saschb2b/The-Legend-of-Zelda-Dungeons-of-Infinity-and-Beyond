// Headings. The picture holds the distance to the edge of a letter, 0.5 lies on it, so it is sharp at every size.
// Text in (nearly) black is the soft shade.
varying vec2 v_Place;
varying vec4 v_Colour;

uniform vec2 u_Edge;  // pixels of the screen from the smallest to the largest distance, how much bolder in pixels

void main() {
    float distance = texture2D(gm_BaseTexture, v_Place).r;
    float letter = clamp((distance - 0.5) * u_Edge.x + 0.5 + u_Edge.y, 0.0, 1.0);
    float shade = clamp(distance * 1.7, 0.0, 1.0);
    bool dark = v_Colour.r + v_Colour.g + v_Colour.b < 0.15;
    gl_FragColor = vec4(v_Colour.rgb, v_Colour.a * (dark ? shade * shade : letter));
}
