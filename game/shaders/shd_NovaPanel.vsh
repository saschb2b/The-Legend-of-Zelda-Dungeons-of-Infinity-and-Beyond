attribute vec3 in_Position;

varying vec4 v_Edge;   // how far the edges are away, in pixels of the screen: left, top, right, bottom
varying vec2 v_Weave;  // place in the pattern

uniform vec4 u_Box;    // left, top, right, bottom
uniform vec2 u_Scale;  // pixels of the screen for a unit, width of a diamond in units

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_Edge = vec4(in_Position.xy - u_Box.xy, u_Box.zw - in_Position.xy) * u_Scale.x;
    v_Weave = (in_Position.xy - (u_Box.xy + u_Box.zw) * 0.5) / u_Scale.y;
}
