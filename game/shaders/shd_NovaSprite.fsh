// Pictures of the game at any size, in clean steps. As a body they catch light at the upper left and lie in shade at the lower right.
// A picture in black is its shade.
varying vec2 v_Place;
varying vec4 v_Colour;

uniform vec3 u_Pixel;  // pixels of the screen for each pixel of the picture, width and height of one of them in the texture
uniform float u_Body;

void main() {
    vec2 from = v_Place - 0.5, whole = floor(from);
    vec2 clean = whole + 0.5 + clamp((from - whole - 0.5) * u_Pixel.x + 0.5, 0.0, 1.0);
    vec4 picture = texture2D(gm_BaseTexture, clean * u_Pixel.yz) * v_Colour;
    float lit = texture2D(gm_BaseTexture, (clean + 0.8) * u_Pixel.yz).a - texture2D(gm_BaseTexture, (clean - 0.8) * u_Pixel.yz).a;
    picture.rgb += picture.rgb * lit * u_Body * 0.7 + max(lit, 0.0) * u_Body * 0.12;
    gl_FragColor = picture;
}
