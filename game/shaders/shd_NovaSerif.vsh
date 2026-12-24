attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;

varying vec2 v_Place;
varying vec4 v_Colour;

uniform vec2 u_Written;  // letters that are coming: how far they go, and one part of the way over which they fade in

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_Place = in_TextureCoord;
    v_Colour = vec4(in_Colour.rgb, in_Colour.a * clamp((u_Written.x - in_Position.x) * u_Written.y, 0.0, 1.0));
}
