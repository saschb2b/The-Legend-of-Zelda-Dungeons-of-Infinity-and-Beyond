#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
// One direction of a nine-tap Gaussian blur in five linear samples.
varying vec2 v_vTexcoord;
uniform sampler2D gm_BaseTexture;
uniform vec2 Step;
void main()
{
    vec3 sum = texture2D(gm_BaseTexture, v_vTexcoord).rgb * 0.2270270;
    sum += (texture2D(gm_BaseTexture, v_vTexcoord + Step * 1.3846154).rgb + texture2D(gm_BaseTexture, v_vTexcoord - Step * 1.3846154).rgb) * 0.3162162;
    sum += (texture2D(gm_BaseTexture, v_vTexcoord + Step * 3.2307692).rgb + texture2D(gm_BaseTexture, v_vTexcoord - Step * 3.2307692).rgb) * 0.0702703;
    gl_FragColor = vec4(sum, 1.0);
}
