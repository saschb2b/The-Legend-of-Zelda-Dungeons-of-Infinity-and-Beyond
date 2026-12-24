attribute vec3 in_Position;

varying vec2 v_At;      // from the middle of the screen, in units

uniform vec2 u_Middle;

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_At = in_Position.xy - u_Middle;
}
