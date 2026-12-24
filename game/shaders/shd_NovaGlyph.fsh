// A large picture drawn small: the mean of all of its pixels that lie in a pixel of the screen.
varying vec2 v_Place;
varying vec4 v_Colour;

uniform vec2 u_Step;  // a quarter of a pixel of the screen, in the texture

void main() {
    vec4 sum = vec4(0.0);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            vec4 one = texture2D(gm_BaseTexture, v_Place + (vec2(float(x), float(y)) - 1.5) * u_Step);
            sum += vec4(one.rgb * one.a, one.a);
        }
    }
    gl_FragColor = vec4(sum.rgb / max(sum.a, 0.001), sum.a / 16.0) * v_Colour;
}
