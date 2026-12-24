// How the place colours what is read there (NovaWritten.gml), as one pixel from the picture of the room.
varying vec2 v_Place;

uniform vec2 u_Reach;  // from the middle of the thing that is read to its edges
uniform vec4 u_Light;  // how much of its tone, how much of the tone of the room, how bright in the dark, how bright in the sun

const vec3 LIGHT = vec3(0.299, 0.587, 0.114);

vec3 mean(vec2 middle, vec2 reach) {
    vec3 all = vec3(0.0);
    for (int y = 0; y < 12; y++) {
        vec3 row = vec3(0.0);
        for (int x = 0; x < 12; x++) row += texture2D(gm_BaseTexture, middle + (vec2(float(x), float(y)) / 5.5 - 1.0) * reach).rgb;
        all += row / 12.0;
    }
    return all / 12.0;
}

vec3 tone(vec3 colour, float share) { return mix(vec3(1.0), clamp(colour / max(dot(colour, LIGHT), 0.01), 0.7, 1.3), share); }

void main() {
    vec3 thing = mean(v_Place, u_Reach), room = mean(vec2(0.5), vec2(0.5));
    float bright = mix(u_Light.z, u_Light.w, smoothstep(0.12, 0.42, dot(room, LIGHT)));
    // Up to 1.4 has to fit into a pixel
    gl_FragColor = vec4(tone(thing, u_Light.x) * tone(room, u_Light.y) * bright / 1.4, 1.0);
}
