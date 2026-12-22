#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec2 v_vLocal;
varying vec4 v_vColour;
uniform sampler2D gm_BaseTexture;
uniform vec4 Window;
uniform float Sky; // 1 under the open sky, where nothing continues past the top edge
void main()
{
    // The playfield fills (288, 0) to (1312, 896). Past its edges it is mirrored, and below it falls into shadow.
    vec2 size = vec2(256.0, 224.0);
    vec2 local = size - abs(abs(v_vLocal) - size);
    local = clamp(local, vec2(0.125), size - 0.125);
    vec4 pixel = texture2D(gm_BaseTexture, (vec2(72.0, 0.0) + local) * Window.zw);
    float light = 1.0 - smoothstep(-2.0, 11.0, v_vLocal.y - size.y);
    light *= 1.0 - Sky * (1.0 - smoothstep(-2.0, 0.0, v_vLocal.y));
    gl_FragColor = vec4(pixel.rgb * v_vColour.rgb * light, pixel.a);
}
