// Dark glass with cut corners, a faint weave of diamonds, a thin line inside its edge and a soft shade below it.
varying vec4 v_Edge;
varying vec2 v_Weave;

uniform vec4 u_Look;   // pixels of the screen for a unit, opacity of everything, width of a diamond, light from above
uniform vec4 u_Glass;  // colour and opacity
uniform vec4 u_Line;
uniform vec4 u_Shape;  // in units: cut of the corners, distance of the line, its width, reach of the shade
uniform vec4 u_Shade;  // its opacity, how far down it falls, opacity of the weave, light along the line

void main() {
    float unit = u_Look.x;
    vec2 near = min(v_Edge.xy, v_Edge.zw);
    float inside = min(min(near.x, near.y), (near.x + near.y - u_Shape.x * unit) * 0.7071);
    float glass = clamp(inside + 0.5, 0.0, 1.0) * u_Glass.a;

    // The light falls from above, and the edge of the glass catches some of it
    float down = clamp(v_Edge.y / max(v_Edge.y + v_Edge.w, 1.0), 0.0, 1.0);
    vec3 colour = u_Glass.rgb + u_Look.w * (1.0 - down) * (1.0 - down);
    float weave = min(abs(fract(v_Weave.x + v_Weave.y) - 0.5), abs(fract(v_Weave.x - v_Weave.y) - 0.5)) * u_Look.z * unit * 0.7071;
    colour += u_Shade.z * clamp(1.0 - weave / max(0.18 * unit, 0.7), 0.0, 1.0);

    float half_width = max(u_Shape.z * unit, 1.0) * 0.5;
    float from_line = abs(inside - u_Shape.y * unit);
    float line = clamp(half_width + 0.5 - from_line, 0.0, 1.0) * u_Line.a * (1.0 - 0.45 * down);
    float gleam = u_Shade.w * clamp(1.0 - from_line / (3.0 * unit), 0.0, 1.0);
    colour += u_Line.rgb * gleam * gleam * (1.0 - down);
    colour = mix(colour, u_Line.rgb, line);
    glass = max(glass, line * clamp(inside + 0.5, 0.0, 1.0));

    float reach = max(u_Shape.w * unit, 1.0), fall = u_Shade.y * unit;
    vec2 under = min(v_Edge.xy - vec2(0.0, fall), v_Edge.zw + vec2(0.0, fall));
    vec2 soft = smoothstep(-reach, reach * 0.6, under);
    float shade = soft.x * soft.y * u_Shade.x * (1.0 - glass);

    float all = glass + shade;
    gl_FragColor = vec4(colour * glass / max(all, 0.001), all * u_Look.y);
}
