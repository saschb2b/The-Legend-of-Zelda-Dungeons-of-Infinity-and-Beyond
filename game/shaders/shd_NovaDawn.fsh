// The morning after the last night: a sky behind hills, a castle far away, and the crown of the nearest hill, on which somebody holds up a
// light. Everything is a shape with one colour, and the colours come from the sky.
varying vec2 v_At;

uniform vec4 u_Dawn;   // how much of the morning is there, how strong the light is, how far its rays have turned, pixels for a unit
uniform vec4 u_Place;  // where that light is, how far down the hills begin, and how wide the picture is

// Whether something is there, from how many units it is inside its edge
float There(float inside) { return clamp(0.5 + inside * u_Dawn.w, 0.0, 1.0); }

// Walls with a pointed roof, seen from the foot of their middle. Above 0 inside
float Tower(vec2 at, float middle, float wide, float high, float roof) {
    float aside = wide - abs(at.x - middle);
    float over = at.y - high;
    return max(min(aside, -over), min(aside + 0.9 - over * (wide + 0.9) / roof, over));
}

float Castle(vec2 at) {
    float shape = min(24.0 - abs(at.x), 9.0 - at.y);
    shape = max(shape, min(11.0 - abs(at.x + 1.0), 19.0 - at.y));
    shape = max(shape, Tower(at, -24.0, 3.4, 15.0, 9.0));
    shape = max(shape, Tower(at, 24.5, 3.0, 13.0, 8.0));
    shape = max(shape, Tower(at, -11.5, 2.6, 25.0, 9.0));
    shape = max(shape, Tower(at, 10.0, 3.2, 27.0, 11.0));
    shape = max(shape, Tower(at, -1.5, 4.2, 35.0, 15.0));
    return max(shape, Tower(at, 35.0, 1.8, 8.0, 6.0));
}

void main() {
    float dawn = u_Dawn.x, x = v_At.x, y = v_At.y, horizon = u_Place.z;
    float first = clamp(dawn * 1.7, 0.0, 1.0), then = clamp(dawn * 1.9 - 0.9, 0.0, 1.0);
    vec3 glow = mix(mix(vec3(0.052, 0.064, 0.150), vec3(0.640, 0.330, 0.430), first), vec3(0.985, 0.690, 0.400), then);

    // The night goes up and leaves violet, rose and gold behind
    float up = clamp((horizon - y) / 150.0, 0.0, 1.0);
    vec3 high = mix(vec3(0.020, 0.028, 0.080), vec3(0.105, 0.160, 0.360), dawn);
    vec3 middle = mix(vec3(0.034, 0.044, 0.115), vec3(0.420, 0.320, 0.520), dawn);
    vec3 sky = mix(mix(glow, middle, smoothstep(0.0, 0.44, up)), high, smoothstep(0.30, 1.0, up));
    vec2 sun = (v_At - vec2(84.0, horizon + 4.0)) / vec2(92.0, 58.0);
    sky += vec3(0.60, 0.34, 0.12) * (dawn * dawn / (1.0 + 5.0 * dot(sun, sun)));

    // Its last stars
    vec2 cell = floor(v_At / 13.0), beside = v_At - (cell + 0.5) * 13.0;
    vec3 chance = fract(sin(vec3(dot(cell, vec2(12.7, 7.3)), dot(cell, vec2(5.9, 17.1)), dot(cell, vec2(9.2, 3.7)))) * 43.55);
    beside -= (chance.xy - 0.5) * 9.0;
    float size = 0.45 + 0.55 * chance.x * chance.y;
    float star = clamp(1.4 - dot(beside, beside) / (size * size), 0.0, 1.0) * step(0.40, chance.z) * (0.35 + 0.65 * chance.y);
    sky += vec3(0.75, 0.82, 1.0) * star * up * (1.0 - dawn) * (1.0 - dawn);

    // The far hills with the castle, in the haze
    vec3 haze = mix(vec3(0.036, 0.046, 0.112), mix(vec3(0.400, 0.235, 0.370), vec3(0.690, 0.430, 0.390), then), dawn);
    float ridge = y - horizon + 5.0 - 4.5 * sin(x * 0.019 + 0.3) - 2.0 * sin(x * 0.047 + 2.6);
    vec2 at = vec2(x - 84.0, horizon - 3.0 - y);
    float walls = at.y > -6.0 ? Castle(at) : -9.0;
    vec3 colour = mix(sky, haze, There(ridge));
    vec3 stone = mix(vec3(0.030, 0.036, 0.090), mix(vec3(0.270, 0.170, 0.310), vec3(0.420, 0.255, 0.330), then), dawn);
    colour = mix(colour, mix(stone, haze, clamp(0.6 - at.y * 0.05, 0.0, 0.7)), There(walls));
    // Somebody is at home again
    vec2 pane = vec2(3.4, 5.2), window = floor(at / pane), into = abs(at - (window + 0.5) * pane);
    float lamp = step(0.60, fract(sin(dot(window, vec2(7.7, 3.1))) * 43.55)) * There(min(0.55 - into.x, 0.95 - into.y)) * There(0.6 * walls - 1.3) * step(3.0, at.y);
    colour += vec3(0.95, 0.60, 0.24) * lamp * (0.75 - 0.45 * dawn);

    // A forest before them, and mist at its foot
    float trees = 2.4 * abs(sin(x * 0.21 + 1.7 * sin(x * 0.083))) + 1.3 * abs(sin(x * 0.47 + 0.6));
    float forest = y - horizon - 9.0 - 4.0 * sin(x * 0.016 + 3.9) + trees;
    vec3 wood = mix(vec3(0.022, 0.034, 0.072), vec3(0.170, 0.150, 0.255), dawn);
    colour = mix(colour, mix(wood, haze, clamp(forest * 0.032, 0.0, 0.8)), There(forest));

    // The hill on which he stands. Its grass leans to one side, and some blades are much longer
    float crown = y - horizon - 21.0 - 0.0011 * x * x, bent = x + crown * 0.30;
    vec2 blade = abs(fract(vec2(bent * 0.47 + 0.30 * sin(bent * 0.31), bent * 0.171 + 0.21 * sin(bent * 0.53))) * 2.0 - 1.0);
    float short_ones = (1.0 - blade.x) * (1.7 + 0.9 * sin(x * 0.37)), long_ones = (1.0 - 4.5 * blade.y) * (3.4 + 2.2 * sin(x * 0.83));
    float hill = crown + max(short_ones, max(long_ones, 0.0));
    vec2 way = v_At - u_Place.xy;
    float far = dot(way, way), lit = u_Dawn.y / (1.0 + far / 1900.0), edge = exp(-max(hill, 0.0) * 0.34);
    vec3 gold = vec3(1.000, 0.780, 0.360);
    vec3 grass = mix(vec3(0.010, 0.017, 0.034), vec3(0.030, 0.050, 0.060), dawn) + glow * (0.16 * dawn * edge) + gold * lit * (0.05 + 0.42 * edge);
    float below = There(hill);
    colour = mix(colour, grass, below);

    // What he holds up lights the air
    float away = sqrt(far), angle = atan(way.y, way.x), turn = u_Dawn.z;
    float rays = (0.5 + 0.5 * sin(angle * 7.0 + turn)) * (0.5 + 0.5 * sin(angle * 11.0 - turn * 1.3 + 1.0));
    float shine = 0.42 * exp(-away * 0.045) + (0.10 + 0.50 * rays) * exp(-away * 0.0165) * clamp(away * 0.05, 0.0, 1.0);
    colour += gold * shine * u_Dawn.y * (1.0 - 0.75 * below) * (1.0 - 0.30 * dawn);

    // Darker towards the corners. Noise of one step of the screen's colours, so that the sky shows no bands
    vec2 out_of = vec2(x / u_Place.w * 2.0, (y - 120.0) / 120.0);
    float noise = fract(dot(mod(gl_FragCoord.xy, 8.0), vec2(0.7548, 0.5698))) - 0.5;
    gl_FragColor = vec4(colour * (1.0 - 0.16 * min(dot(out_of, out_of), 2.4)) + noise / 255.0, 1.0);
}
