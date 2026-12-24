// The letters of the game at any size, in clean steps: only the pixel of the screen between two of their pixels is a mixture.
// Red is the letter, green its soft shade, which is drawn by text in (nearly) black.
varying vec2 v_Place;
varying vec4 v_Colour;

uniform vec3 u_Pixel;  // pixels of the screen for each pixel of the picture, width and height of one of them in the texture

void main() {
    if (v_Colour.r + v_Colour.g + v_Colour.b < 0.15) {
        gl_FragColor = vec4(v_Colour.rgb, v_Colour.a * texture2D(gm_BaseTexture, v_Place * u_Pixel.yz).g);
        return;
    }
    vec2 from = v_Place - 0.5, whole = floor(from);
    vec2 clean = whole + 0.5 + clamp((from - whole - 0.5) * u_Pixel.x + 0.5, 0.0, 1.0);
    gl_FragColor = vec4(v_Colour.rgb, v_Colour.a * texture2D(gm_BaseTexture, clean * u_Pixel.yz).r);
}
