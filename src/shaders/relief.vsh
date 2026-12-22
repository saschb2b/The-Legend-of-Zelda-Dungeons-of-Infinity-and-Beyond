// Drapes the drawn playfield over the room's height map.
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Window; // camera x, y and the size of one game pixel on the application surface
varying vec2 v_vLocal;
varying vec4 v_vColour;
void main()
{
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    v_vLocal = in_Position.xy - Window.xy + in_TextureCoord * 0.0;
    v_vColour = in_Colour;
}
