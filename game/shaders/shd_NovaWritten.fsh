// A board, a stone or parchment with the corners, the line and the shade of the glass (shd_NovaPanel). The upper half of its picture lies
// at the upper edge, the lower half at the lower one, and in between one goes over into the other. So nothing is stretched. The base texture
// is the one pixel that says how the place colours it (shd_NovaWrittenLight).
varying vec4 v_Edge;

uniform sampler2D u_Picture;
uniform vec4 u_Look;   // pixels of the screen for a unit, opacity of everything, where its picture begins in the texture, how high that is
uniform vec4 u_Line;   // colour and opacity
uniform vec4 u_Shape;  // in units: cut of the corners, distance of the line, its width, reach of the shade
uniform vec3 u_Shade;  // its opacity, how far down it falls, height of the picture in units

void main() {
    float unit = u_Look.x;
    vec2 near = min(v_Edge.xy, v_Edge.zw);
    float inside = min(min(near.x, near.y), (near.x + near.y - u_Shape.x * unit) * 0.7071);
    float board = clamp(inside + 0.5, 0.0, 1.0);

    vec2 size = max(v_Edge.xy + v_Edge.zw, vec2(1.0));
    vec2 at = clamp(v_Edge.xy / size, 0.002, 0.998);
    vec2 rows = clamp(vec2(v_Edge.y, u_Shade.z * unit - v_Edge.w) / (u_Shade.z * unit), 0.003, 0.997);
    vec3 upper = texture2D(u_Picture, vec2(at.x, u_Look.z + rows.x * u_Look.w)).rgb;
    vec3 lower = texture2D(u_Picture, vec2(at.x, u_Look.z + rows.y * u_Look.w)).rgb;
    vec3 colour = mix(upper, lower, smoothstep(0.3, 0.7, at.y));

    float half_width = max(u_Shape.z * unit, 1.0) * 0.5;
    float line = clamp(half_width + 0.5 - abs(inside - u_Shape.y * unit), 0.0, 1.0);
    colour = mix(colour, u_Line.rgb, line * u_Line.a) * texture2D(gm_BaseTexture, vec2(0.5)).rgb * 1.4;

    float reach = max(u_Shape.w * unit, 1.0), fall = u_Shade.y * unit;
    vec2 under = min(v_Edge.xy - vec2(0.0, fall), v_Edge.zw + vec2(0.0, fall));
    vec2 soft = smoothstep(-reach, reach * 0.6, under);
    float shade = soft.x * soft.y * u_Shade.x * (1.0 - board);

    float all = board + shade;
    gl_FragColor = vec4(colour * board / max(all, 0.001), all * u_Look.y);
}
