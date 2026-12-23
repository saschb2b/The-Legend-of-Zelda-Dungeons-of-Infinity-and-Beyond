attribute vec3 in_Position;

varying vec2 v_At;  // 0 to 1 across the area

uniform vec4 u_Area;  // left, top, width, height

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_At = (in_Position.xy - u_Area.xy) / u_Area.zw;
}
