attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;

varying vec2 v_Place;  // from -1 to 1
varying vec4 v_Colour;

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_Place = in_TextureCoord * 2.0 - 1.0;
    v_Colour = in_Colour;
}
