// A spark draws the ring of our logo in one line, from the middle round the right side and the left one, back to the middle. Then the
// keys grow out of both sides. The line is hot where it is fresh, with HDR brighter than white, and cools down behind the spark.
varying vec2 v_Texel;
varying vec2 v_Place;
varying vec4 v_Letter;

uniform vec4 u_Go;     // how far the ring and the keys are, 0 to 1, how much the whole ring glows, opacity
uniform vec2 u_Alone;  // as long as the letters above and below the keys are missing, so is their shade

const float kRound = 6.2831853;

// The line in the middle of the ring, and where it goes
vec2 ring(float turn) {
    float s = sin(turn);
    return vec2(118.0, 128.0 * s) * cos(turn) / (1.0 + s * s);
}
vec2 way(float turn) {
    float s = sin(turn), d = 1.0 + s * s;
    return vec2(-118.0 * s * (3.0 - s * s), 128.0 - 384.0 * s * s) / (d * d);
}
float when(float turn) { return fract(0.25 - turn / kRound); }

// From a place on the line to the one that is nearest
float nearer(vec2 at, float turn) {
    for (int i = 0; i < 3; i++) {
        vec2 to = way(turn);
        turn += clamp(dot(at - ring(turn), to) / dot(to, to), -0.4, 0.4);
    }
    return turn;
}

void main() {
    vec2 at = v_Place - vec2(800.0, 498.0);
    vec4 gold = texture2D(gm_BaseTexture, v_Texel);
    float first = length(at), last = length(at - ring((0.25 - u_Go.x) * kRound));
    float turn, far;
    if (abs(at.x) < 40.0) {
        // Where the line crosses itself, the part from the upper left to the lower right lies above the other
        float start = acos(clamp(at.x / 62.0, -1.0, 1.0));
        float upper = nearer(at, start), lower = nearer(at, -start);
        float from_upper = length(at - ring(upper)), from_lower = length(at - ring(lower));
        bool above = from_upper < 13.5 && (when(upper) < u_Go.x || first < 12.1 || (last < 12.6 && abs(u_Go.x - 0.5) > 0.35));
        turn = above ? upper : lower;
        far = min(from_upper, from_lower);
        // Its later end is not there yet, and the picture does not have what lies below it. Both parts are alike, one the other's mirror
        if (!above && when(upper) > u_Go.x) {
            vec4 below = texture2D(gm_BaseTexture, v_Texel - vec2(at.x / 800.0, 0.0));
            gold = mix(below, gold, smoothstep(21.0, 30.0, from_upper)) * (1.0 - smoothstep(12.0, 13.5, from_lower));
        }
    } else {
        turn = asin(clamp(at.y / (1.085 * at.x), -1.0, 1.0));
        turn = nearer(at, at.x < 0.0 ? 0.5 * kRound - turn : turn);
        far = length(at - ring(turn));
    }
    float behind = u_Go.x - when(turn);
    gold *= step(-64.0, at.y) * step(at.y, 78.0);
    float less = 0.42 * mix(u_Alone.x, u_Alone.y, smoothstep(-28.0, 28.0, at.y));
    gold.a = max(gold.a - less, 0.0) / (1.0 - less);
    float bright = dot(gold.rgb, vec3(0.30, 0.55, 0.15));
    float metal = smoothstep(0.12, 0.45, bright) * gold.a;

    // Both ends of the line are round
    float moving = step(0.0001, u_Go.x) * step(u_Go.x, 0.9999);
    float drawn = step(0.0001, u_Go.x) * max(smoothstep(0.0, 0.006, behind), 1.0 - smoothstep(12.0, 13.5, min(first, last)));
    float fresh = moving * max(drawn * exp(-max(behind, 0.0) * 20.0) * step(0.0, behind), 1.0 - smoothstep(11.0, 15.0, last));

    float along = (abs(at.x) - 122.0) / 324.0;
    float grown = u_Go.y * 1.25 - along;
    float rod = smoothstep(0.0, 0.03, grown) * step(0.0001, u_Go.y) * step(along, 1.02);
    float tip = rod * exp(-max(grown, 0.0) * 9.0) * step(u_Go.y, 0.9999);

    bool in_ring = along < 0.0 || far < 13.0;
    float there = in_ring ? drawn : rod;
    float heat = in_ring ? fresh + u_Go.z : max(tip, 0.7 * u_Go.z * rod * exp(-max(along, 0.0) * 7.0));
    // The shade below it follows when it is whole
    float cover = gold.a * there * mix(in_ring ? smoothstep(0.9, 1.0, u_Go.x) : smoothstep(0.8, 1.0, u_Go.y), 1.0, metal);
    vec3 warm = mix(vec3(1.0, 0.42, 0.12), vec3(1.0, 0.84, 0.55), clamp(heat * 1.4, 0.0, 1.0));
    float around = exp(-max(far - 11.0, 0.0) / 13.0) * u_Go.z * 0.34 * step(0.999, u_Go.x);
    around += step(0.0, along) * exp(-max(abs(at.y) - 4.0, 0.0) / 10.0) * tip * 0.4;
    vec3 colour = gold.rgb * mix(0.3, 1.0, metal) * cover * (0.70 + 0.30 * smoothstep(0.92, 1.0, u_Go.x)) + warm * (heat * metal * there * 0.62 + around);
    gl_FragColor = vec4(colour, cover) * u_Go.w;
}
