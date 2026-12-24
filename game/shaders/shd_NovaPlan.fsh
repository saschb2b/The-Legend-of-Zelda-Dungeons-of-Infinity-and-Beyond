// Sorts the colours that the game gives to its map (NovaMap_DrawRooms): red is the ground of a room where one has been, green its walls,
// blue and opacity are the same of a room that one only knows from the map. Smoothed and put together again they don't mix.
varying vec2 v_vTexcoord;

void main() {
    vec4 c = texture2D(gm_BaseTexture, v_vTexcoord);
    vec4 kind = vec4(0.0);
    if (c.a > 0.5) {
        if (c.r > 0.35) kind.r = 1.0;                       // a door of a room where one has been
        else if (c.b < 0.1 && c.g > 0.35) kind.b = 1.0;     // any other door
        else if (c.b - c.r > 0.08) {
            if (c.b > 0.43) kind.g = 1.0;
            else if (c.b > 0.29) kind.r = 1.0;
        } else if (c.r > 0.2) kind.a = 1.0;
        else if (c.r < 0.07) kind.b = 1.0;
    }
    gl_FragColor = kind;
}
