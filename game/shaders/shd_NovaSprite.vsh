attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;

varying vec2 v_Place;  // in pixels of the picture
varying vec4 v_Colour;

uniform vec2 u_Size;  // of the texture in pixels

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_Place = in_TextureCoord * u_Size;
    v_Colour = in_Colour;
}
