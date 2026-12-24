// What is made of light: the four corners around what is chosen, a line with a diamond in its middle, and a triangle.
varying vec4 v_Edge;

uniform vec4 u_Look;  // pixels of the screen for a unit, opacity, length of an arm (0: a line with a diamond, less: a triangle), thickness
uniform vec3 u_Colour;
uniform vec4 u_Glow;  // colour and strength of the glow around it

void main() {
    float unit = u_Look.x, thick = max(u_Look.w * unit, 1.0);
    float distance;
    float strength = 1.0;
    if (u_Look.z > 0.0) {
        // Seen from the nearest corner: an arm to the side and one down, both thinner towards their end
        vec2 near = min(v_Edge.xy, v_Edge.zw);
        float arm = u_Look.z * unit;
        vec2 along = clamp(near.yx / arm, 0.0, 1.0);
        vec2 wide = thick * (1.0 - 0.65 * along);
        vec2 beside = max(abs(near - wide * 0.5) - wide * 0.5, max(near.yx - arm, -near.yx));
        distance = min(beside.x, beside.y);
        strength = 1.0 - 0.35 * min(along.x, along.y);
    } else if (u_Look.z < 0.0) {
        // Its base is the side that it points away from: 1 to 4 for down, up, right, left
        vec4 edge = u_Look.w < 1.5 ? v_Edge : (u_Look.w < 2.5 ? v_Edge.xwzy : (u_Look.w < 3.5 ? v_Edge.yxwz : v_Edge.yzwx));
        float half_base = (edge.x + edge.z) * 0.5, tall = edge.y + edge.w;
        float side = (half_base - abs(edge.x - edge.z) * 0.5) * tall - edge.y * half_base;
        distance = max(-edge.y, -side / length(vec2(half_base, tall)));
    } else {
        vec2 middle = (v_Edge.xy - v_Edge.zw) * 0.5;
        float size = (v_Edge.y + v_Edge.w) * 0.5;
        float diamond = (abs(middle.x) + abs(middle.y) - size) * 0.7071;
        float far = abs(middle.x) / max((v_Edge.x + v_Edge.z) * 0.5, 1.0);
        float line = max(abs(middle.y) - thick * 0.5, size * 1.9 - abs(middle.x));
        distance = min(diamond, line);
        strength = diamond < line ? 1.0 : clamp((1.0 - far) * 1.6, 0.0, 1.0);
    }
    float light = clamp(0.5 - distance, 0.0, 1.0) * strength;
    float glow = clamp(1.0 - distance / (4.0 * unit), 0.0, 1.0);
    glow = glow * glow * glow * u_Glow.a * strength * (1.0 - light);
    float all = light + glow;
    gl_FragColor = vec4((u_Colour * light + u_Glow.rgb * glow) / max(all, 0.001), all * u_Look.y);
}
