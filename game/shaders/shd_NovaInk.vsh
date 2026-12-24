attribute vec3 in_Position;
attribute vec2 in_TextureCoord;

varying vec2 v_At;       // on the plan, in its pixels

uniform float u_Size;    // of the plan in its pixels

void main() {
    gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * vec4(in_Position, 1.0);
    v_At = in_TextureCoord * u_Size;
}
