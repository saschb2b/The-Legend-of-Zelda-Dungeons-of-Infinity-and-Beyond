attribute vec3 in_Position;
attribute vec4 in_Colour;

varying vec4 v_Beyond;  // how far outside the box, for each edge, 1 at its reach
varying vec4 v_Colour;

uniform vec4 u_Box;     // left, top, right, bottom
uniform float u_Reach;  // one part of it

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_Beyond = vec4(u_Box.xy - in_Position.xy, in_Position.xy - u_Box.zw) * u_Reach;
    v_Colour = in_Colour;
}
