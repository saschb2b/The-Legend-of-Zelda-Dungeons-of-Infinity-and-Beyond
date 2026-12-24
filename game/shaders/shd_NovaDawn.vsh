attribute vec3 in_Position;

varying vec2 v_At;  // in units: to the right from the middle, and down from the upper edge

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_At = in_Position.xy;
}
