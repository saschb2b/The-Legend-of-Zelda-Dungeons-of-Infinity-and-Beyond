attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;

varying vec2 v_Texel;
varying vec2 v_Place;   // in pixels of the largest picture
varying vec4 v_Letter;  // how far it has come, its left edge and its width in widths of the logo, opacity

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_Texel = in_TextureCoord;
    v_Place = in_TextureCoord * vec2(1600.0, 728.0);
    v_Letter = in_Colour;
}
