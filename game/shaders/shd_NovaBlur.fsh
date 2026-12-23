// One of the passes that make a soft copy of a picture.
varying vec2 v_Place;
varying vec4 v_Colour;

uniform vec2 u_Step;  // between two of the places that it reads

void main() {
    vec3 sum = texture2D(gm_BaseTexture, v_Place).rgb * 0.227;
    sum += (texture2D(gm_BaseTexture, v_Place + u_Step * 1.385).rgb + texture2D(gm_BaseTexture, v_Place - u_Step * 1.385).rgb) * 0.316;
    sum += (texture2D(gm_BaseTexture, v_Place + u_Step * 3.231).rgb + texture2D(gm_BaseTexture, v_Place - u_Step * 3.231).rgb) * 0.0705;
    gl_FragColor = vec4(sum, 1.0) * v_Colour;
}
