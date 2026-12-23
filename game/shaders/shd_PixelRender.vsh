attribute vec3 in_Position;
attribute vec2 in_TextureCoord;

varying vec2 v_vTexcoord;
varying vec2 v_vPosition;  // in the room

void main()
{
	vec4 position = vec4(in_Position, 1.0);
	gl_Position = gm_Matrices[MATRIX_WORLD_VIEW_PROJECTION] * position;
	v_vTexcoord = in_TextureCoord;
	v_vPosition = (gm_Matrices[MATRIX_WORLD] * position).xy;
}
