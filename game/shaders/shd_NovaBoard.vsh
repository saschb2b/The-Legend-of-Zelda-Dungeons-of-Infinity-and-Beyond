attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;

varying vec2 v_At;
varying vec2 v_Tex;
varying float v_Alpha;

uniform vec3 u_Place;  // of the picture's corner on the page, and how large one of its pixels is

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_At = (in_Position.xy - u_Place.xy) / u_Place.z;
    v_Tex = in_TextureCoord;
    v_Alpha = in_Colour.a;
}
