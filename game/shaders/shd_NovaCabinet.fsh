// The front of an arcade machine, as whoever plays it sees it: painted boards with a round edge, a glass with lamps behind it, the dark
// frame in which the screen mirrors itself, and the panel below, which lies in the light of the game. The screen itself stays free,
// but for a gleam. gm_BaseTexture is the picture of the game. A unit is a 240th of the height of the window's picture. Where the window goes on
// above and below that, one sees the top of the machine, and under the panel its lower front with the door for the coins.
varying vec2 v_At;

uniform vec4 u_Screen;  // half of its width and height, the size of a pixel, how much of all this is there
uniform vec4 u_Boards;  // the colour of the boards, and how high the glass above the screen is
uniform vec4 u_Edges;   // that of their edges, and how bright the lamps behind the glass are
uniform vec3 u_Glass;   // that of the glass
uniform vec3 u_Left;    // what light the hall throws on both sides
uniform vec3 u_Right;
uniform float u_Rail;   // how high the roll of leather is that lies along the lower edge of the picture, in the colour of the edges
uniform vec2 u_Ends;    // so far above the middle of the screen the machine ends, and 1 if it takes coins

float square(float x) { return x * x; }  // pow(x, 2.0) is undefined where x is below 0
float grain(vec2 at) {
    vec2 cell = floor(at), part = fract(at);
    part *= part * (3.0 - 2.0 * part);
    vec4 four = fract(sin(vec4(0.0, 1.0, 57.0, 58.0) + dot(cell, vec2(1.0, 57.0))) * 43.7585);
    return mix(mix(four.x, four.y, part.x), mix(four.z, four.w, part.x), part.y);
}

vec3 picture(vec2 at) { return texture2D(gm_BaseTexture, clamp(at / u_Screen.xy * 0.5 + 0.5, 0.01, 0.99)).rgb; }

// The light of all that is around a point of it
vec3 light_of(vec2 at, float wide) {
    return 0.2 * (picture(at) + picture(at + wide * vec2(-1.0, -0.4)) + picture(at + wide * vec2(0.4, -1.0)) +
                  picture(at + wide * vec2(1.0, 0.4)) + picture(at + wide * vec2(-0.4, 1.0)));
}

// How far a point lies outside of a box with round corners
float outside(vec2 at, vec2 half_size, float round_by) {
    vec2 far = abs(at) - half_size + round_by;
    return length(max(far, 0.0)) + min(max(far.x, far.y), 0.0) - round_by;
}

float there(float far) { return clamp(0.5 - far / u_Screen.z, 0.0, 1.0); }  // 1 inside of an edge, softly over one pixel

void main() {
    vec2 at = v_At, half_size = u_Screen.xy;
    float above = -half_size.y - 8.0, below = half_size.y + 8.0;  // here the glass ends and the panel begins

    // The sides come forward above and below the screen. So they stand farther apart there
    float under = at.y - 120.0;  // and here that ends
    float sides = half_size.x + 15.0 + 6.0 * (1.0 - smoothstep(above, above + 24.0, at.y)) + 7.0 * smoothstep(below - 40.0, below + 4.0, at.y) +
                  0.12 * max(min(at.y, 120.0) - below, 0.0) - 5.0 * smoothstep(4.0, 12.0, under);
    float way = abs(at.x), from_edge = way - sides;
    vec3 hall = at.x < 0.0 ? u_Left : u_Right;
    if (at.y < -120.0) {
        vec2 corner = vec2(from_edge, -at.y - u_Ends.x) + 9.0;
        from_edge = length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - 9.0;
        hall = mix(u_Left, u_Right, smoothstep(-60.0, 60.0, at.x));
    }
    if (from_edge > 3.0 + u_Screen.z) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 0.62 * exp(-(from_edge - 3.0) / 10.0) * u_Screen.w);
        return;
    }
    float wood = grain(at * vec2(1.3, 0.16) + 7.0) * 0.6 + grain(at * vec2(4.1, 0.31)) * 0.4;
    vec3 near = light_of(vec2(sign(at.x) * half_size.x * 0.9, at.y), 9.0);  // from the edge of the screen

    // Inside of the boards
    float deep = clamp((sides - 3.0 - way) / 9.0, 0.0, 1.0);
    vec3 colour = u_Boards.rgb * ((0.20 + 0.10 * wood) * (1.0 - 0.75 * deep) + near * (0.10 + 0.55 * deep));
    if (at.y < -120.0) {  // the board above the glass, which lies as far in front as the edges
        float lip = -120.0 - at.y;
        vec3 hood = u_Boards.rgb * (0.34 + 0.22 * wood + 0.30 * hall * smoothstep(0.35, 1.0, way / sides) + 0.55 * exp(-square((lip - 1.2) / 0.7)));
        colour = mix(colour, hood, smoothstep(0.0, 1.2, lip));
    }

    // The glass above, with two lamps behind it
    float high = u_Boards.w * 0.5;
    vec2 on = at - vec2(0.0, above - high);
    float glass = outside(on, vec2(sides - 4.0, high), 2.0);
    vec3 shine = u_Glass.rgb * u_Edges.w;
    if (glass < 0.5) {
        vec2 lamp = (vec2(on.y) + high * vec2(0.42, -0.42)) / (high * 0.40);
        float lit = exp(-lamp.x * lamp.x) + exp(-lamp.y * lamp.y);
        float ray = sin(atan(on.x, high * 2.6 - on.y) * 26.0);
        vec3 pane = shine * (0.42 + 0.44 * lit * (1.0 - 0.55 * pow(way / sides, 4.0))) * (1.0 + 0.13 * clamp(ray * 6.0, -1.0, 1.0));
        pane += 0.10 * exp(-square((on.y + high * 0.72 - on.x * 0.012) / 1.1));  // the hall in it
        pane *= 0.62 + 0.38 * smoothstep(1.6, 4.5, -glass);
        float rim = 1.0 - abs(glass + 0.9) / 0.9;
        vec3 lip = vec3(0.40, 0.39, 0.41) * (0.30 + 0.75 * max(rim, 0.0)) + shine * 0.12;
        colour = mix(colour, mix(lip, pane, there(glass + 1.8)), there(glass));
    }

    // The frame around the screen. Its inner edge follows the bulge of the tube (shd_CRT)
    vec2 away = at / half_size * 0.5;
    float bulge = dot(away, away) * 0.2, corner = 0.05 * half_size.x;
    vec2 seen = away * (1.0 + bulge * (1.0 + bulge)) * 2.0 * half_size;
    float from_glass = outside(seen, half_size, corner);
    float frame = outside(at, half_size + 7.5, 4.0);
    if (frame < 0.5) {
        vec2 to = max(abs(seen) - half_size + corner, 0.0);
        to = sign(at) * (dot(to, to) > 0.0 ? normalize(to) : vec2(0.0));
        vec3 mirrored = light_of(at - to * from_glass * 2.4, 0.5 + from_glass * 0.9);
        vec3 dark = vec3(0.030, 0.026, 0.042) + mirrored * (0.66 * exp(-from_glass / 4.4) + 0.07);
        dark += shine * 0.16 * smoothstep(-half_size.y - 1.0, above, at.y);                       // the lamps above shine down on it
        dark += hall * 0.05 * smoothstep(half_size.x, half_size.x + 7.5, way);
        dark += mirrored * 0.55 * exp(-square((from_glass - 1.1) / 0.45));                        // the edge catches light
        dark *= 0.45 + 0.55 * smoothstep(0.0, 1.0, from_glass);
        dark *= 1.0 + 0.9 * exp(-square((frame + 0.8) / 0.5));
        colour = mix(colour, dark, there(frame));
    }

    // The panel, which comes towards whoever stands there
    float on_panel = at.y - below;
    if (on_panel > -0.5) {
        float along = at.x / (sides - 3.0), from_side = (1.0 - abs(along)) * sides;
        float fibre = grain(at * vec2(0.14, 1.9) + 5.0) * 0.6 + grain(at * vec2(0.33, 5.3)) * 0.4;
        vec3 paint = u_Boards.rgb * (0.80 + 0.34 * fibre);
        float line = max(abs(min(on_panel - 3.4, from_side - 4.4)) - 0.4, max(3.0 - on_panel, 4.0 - from_side));
        paint = mix(paint, u_Edges.rgb, there(line) * 0.7);
        float scratched = smoothstep(0.62, 0.78, grain(at * vec2(0.55, 2.1) + 31.0)) * smoothstep(0.40, 0.95, grain(at * 0.09 + 3.0));
        paint = mix(paint, vec3(0.50, 0.37, 0.25), 0.35 * scratched);
        // Iron on the corners, with a screw in it
        float corner_plate = max(from_side + on_panel - 13.0, 1.2 - min(from_side, on_panel));
        float screw = length(vec2(from_side - 4.6, on_panel - 4.6));
        vec3 iron = vec3(0.42, 0.41, 0.44) * (0.62 + 0.30 * fibre + 0.5 * exp(-square((corner_plate + 0.8) / 0.5)));
        iron = mix(iron, vec3(0.66, 0.65, 0.68) * (0.55 + 0.45 * smoothstep(1.5, -1.5, on_panel - 4.6)), there(screw - 1.5));
        iron *= 1.0 - 0.6 * there(max(abs(from_side - on_panel) - 0.35, screw - 1.2));
        paint = mix(paint, iron, there(corner_plate));

        // The light of the game is as broad as the panel. The fibres of the wood scatter it
        float step_by = half_size.x * 0.36, scatter = (fract(sin(dot(floor(at / u_Screen.z), vec2(12.9898, 78.233))) * 4375.85) - 0.5) * step_by;
        vec3 game = vec3(0.0);
        for (int i = -2; i <= 2; i++) {
            float x = at.x * 0.7 + scatter + float(i) * step_by;
            game += picture(vec2(x, half_size.y * 0.75)) + picture(vec2(x + 0.5 * step_by, half_size.y * 0.30));
        }
        game *= 0.1;
        vec3 lit = vec3(0.30, 0.27, 0.33) + game * 1.05 * exp(-on_panel / 20.0) + hall * 0.50 * smoothstep(0.30, 1.0, abs(along)) +
                   vec3(0.34, 0.26, 0.20) * smoothstep(8.0, 44.0, on_panel);
        paint = paint * lit + light_of(vec2(at.x, half_size.y * 0.96 - on_panel * 1.6), 2.0 + on_panel * 0.35) * 0.11 * exp(-on_panel / 12.0);
        paint *= 0.35 + 0.65 * smoothstep(-1.0, 3.0, on_panel);

        // Leather for the arms. It is sewn into cushions, and every seam draws it in
        if (u_Rail > 0.0) {
            float seam = abs(fract(at.x / 46.0 + 0.5) - 0.5) * 46.0 - 23.0, high = u_Rail * (1.0 - 0.13 * exp(-seam * seam / 5.0));
            float from_top = 120.0 - high - at.y, up = clamp(1.0 + from_top / high, 0.0, 1.0);  // 1 where it begins
            float skin = 0.88 + 0.24 * grain(at * vec2(0.9, 1.7) + 11.0);
            vec3 leather = u_Edges.rgb * skin * (vec3(0.16, 0.14, 0.17) + (0.34 + 0.55 * game) * sqrt(max(1.0 - 0.9 * up * up, 0.0)));
            leather += u_Edges.rgb * (0.10 + 0.55 * game) * exp(-square((up - 0.70) / 0.13));
            leather *= 1.0 - 0.62 * exp(-seam * seam / 0.35);
            paint *= 1.0 - 0.45 * exp(-max(from_top, 0.0) / 1.6);  // its shade
            paint = mix(paint, leather, there(from_top));
        }
        colour = mix(colour, paint, there(-on_panel));
    }

    // Under it, in its shade
    if (under > 0.0) {
        float fibre = grain(at * vec2(1.9, 0.14) + 3.0) * 0.6 + grain(at * vec2(5.3, 0.33)) * 0.4;
        vec3 lit = vec3(0.16, 0.14, 0.18) + hall * 0.55 * smoothstep(0.35, 1.0, way / sides);
        lit *= (0.25 + 0.75 * smoothstep(5.0, 26.0, under)) * exp(-max(under - 20.0, 0.0) / 70.0);
        vec3 front = u_Boards.rgb * (0.70 + 0.40 * fibre) * lit;
        // The door, two slots for coins with a lamp behind each, and where they come back
        vec2 on_door = vec2(at.x, under - 38.0), slot = vec2(abs(on_door.x) - 13.0, on_door.y + 7.0);
        float door = u_Ends.y > 0.0 ? outside(on_door, vec2(30.0, 22.0), 2.0) : 100.0;
        vec3 iron = vec3(0.34, 0.33, 0.37) * (0.75 + 0.35 * grain(at * vec2(0.7, 0.9) + 17.0)) * (lit + 0.05);
        iron += vec3(0.30) * exp(-square((door + 1.6) / 0.5)) * (0.5 + 0.5 * step(on_door.y, 0.0)) * lit.g * 2.0;
        float lamp = outside(slot, vec2(5.0, 7.0), 1.2);
        vec3 glow = vec3(0.74, 0.16, 0.07) * u_Edges.w;
        iron = mix(iron, glow * (0.95 - 0.35 * length(slot / vec2(5.0, 7.0))), there(lamp));
        iron = mix(iron, vec3(0.02), there(outside(slot, vec2(0.9, 4.4), 0.4)));
        iron += glow * 0.20 * exp(-max(lamp, 0.0) / 4.0) * step(0.0, lamp);
        float flap = outside(slot - vec2(0.0, 18.0), vec2(5.5, 4.2), 0.8);
        iron = mix(iron, iron * 0.30, there(flap));
        iron += lit * 0.5 * exp(-square((flap - 0.4) / 0.4));
        front = mix(front * (1.0 - 0.6 * exp(-max(door, 0.0) / 2.0)), iron, there(door));
        // The front edge of the panel, a strip like that around the boards
        float round_by = clamp(under / 2.5 - 1.0, -1.0, 1.0);
        vec3 strip = u_Edges.rgb * (0.16 + 0.42 * sqrt(1.0 - round_by * round_by) * (1.0 - 0.35 * round_by) + 0.5 * hall * smoothstep(0.55, 1.0, way / sides));
        colour = mix(strip, front, smoothstep(4.6, 5.4, under));
    }

    // The bright edge of the boards, round, and worn where hands have been
    float across = clamp(from_edge / 3.0, -1.0, 1.0), up = sqrt(1.0 - across * across);
    float worn = smoothstep(0.70, 0.82, grain(vec2(at.y * 0.55, sign(at.x) * 9.0 + across * 0.8))) * smoothstep(below - 16.0, below + 12.0, at.y) *
                 (1.0 - smoothstep(0.0, 8.0, under));
    vec3 edge = mix(u_Edges.rgb, vec3(0.50, 0.36, 0.24), 0.6 * worn);
    float towards = clamp(-across, 0.0, 1.0);
    edge *= 0.20 + 0.34 * up + near * 0.9 * towards + hall * 1.3 * max(across, 0.0) + shine * 0.5 * exp(-max(at.y - above, 0.0) / 14.0) * towards;
    edge += (0.30 + 0.5 * hall) * exp(-square((across - 0.34) / 0.16)) * (1.0 - 0.7 * worn);
    edge *= 1.0 - 0.6 * smoothstep(0.0, 70.0, under);
    colour = mix(colour, edge, there(abs(from_edge) - 3.0));

    // The screen: a dark rim under the edge of its frame, and a gleam on the glass
    float free = there(from_glass);
    float rim = 0.55 * smoothstep(-3.2, 0.0, from_glass);
    float gleam = 0.055 * smoothstep(0.0, 26.0, -from_glass) * smoothstep(0.10, 0.75, -away.y - away.x * 0.55) * (1.0 - smoothstep(0.75, 0.80, -away.y - away.x * 0.55));
    vec4 glazed = vec4(vec3(0.80, 0.88, 1.0) * gleam / max(rim + gleam, 0.001), rim + gleam);
    gl_FragColor = mix(vec4(colour, there(from_edge - 3.0)), glazed, free);
    gl_FragColor.a *= u_Screen.w;
}
