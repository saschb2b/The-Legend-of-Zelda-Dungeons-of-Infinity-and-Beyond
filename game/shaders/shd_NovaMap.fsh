// The map as a small model. Its picture has 256x256 pixels in the colours that the game gives to ground, walls and doors of rooms, see
// NovaMap_DrawRooms. Each of them is a post of one height here, seen from the south at 45 degrees and lit from the upper left.
// It is drawn once when the map opens.

varying vec2 v_vTexcoord;

uniform vec3 FloorColor;
uniform vec3 WallColor;
uniform vec2 Hero;  // in pixels of the map
uniform vec3 Look;  // from 0 to 1: height of the posts, strength of the shade, strength of the light

const float SIZE = 256.0;
const float STEP = 0.25;

// Height, wall or not, known or not
vec3 Post(vec2 p)
{
	if (p.x < 0.0 || p.y < 0.0 || p.x >= SIZE || p.y >= SIZE) return vec3(0.0);
	vec4 c = texture2D(gm_BaseTexture, (floor(p) + 0.5) / SIZE);
	if (c.a < 0.5) return vec3(0.0);
	if (c.r > 0.35) return vec3(1.5, 0.0, 1.0);                // a door of a room that is known
	if (c.b < 0.1 && c.g > 0.35) return vec3(1.0, 0.0, 0.0);   // any other door
	if (c.b - c.r > 0.08)
	{
		if (c.b > 0.43) return vec3(4.0, 1.0, 1.0);
		if (c.b > 0.29) return vec3(1.5, 0.0, 1.0);
		return vec3(0.0);
	}
	if (c.r > 0.2) return vec3(2.75, 1.0, 0.0);
	if (c.r < 0.07) return vec3(1.0, 0.0, 0.0);
	return vec3(0.0);
}

void main()
{
	vec2 at = v_vTexcoord * SIZE;

	// Down along the line of sight to the first post
	float z = 4.0;
	vec3 post = Post(at + vec2(0.0, z * Look.x));
	for (int i = 0; i < 16; i++)
	{
		if (post.x >= z) break;
		z -= STEP;
		post = Post(at + vec2(0.0, z * Look.x));
	}
	vec2 place = at + vec2(0.0, z * Look.x);
	bool side = post.x - z >= STEP && Look.x > 0.05;

	// Higher posts towards the light take it away
	float shade = 0.0;
	for (int i = 1; i <= 6; i++)
	{
		float away = float(i) * 0.7;
		shade = max(shade, clamp((Post(place - vec2(away, away * 0.8)).x - z - away * 0.7) * 1.2, 0.0, 1.0));
	}
	shade *= Look.y * Look.x;
	if (post.x < 0.1)
	{
		gl_FragColor = vec4(0.02, 0.01, 0.04, shade * 0.6);
		return;
	}

	// Corners under walls are darker
	float near = 0.0;
	near += clamp(Post(place + vec2(1.6, 0.0)).x - z, 0.0, 2.0);
	near += clamp(Post(place - vec2(1.6, 0.0)).x - z, 0.0, 2.0);
	near += clamp(Post(place + vec2(0.0, 1.6)).x - z, 0.0, 2.0);
	near += clamp(Post(place - vec2(0.0, 1.6)).x - z, 0.0, 2.0);
	near *= Look.x * Look.y;

	vec3 stone = mix(FloorColor, WallColor, post.y);
	float tile = mod(floor(place.x / 2.0) + floor(place.y / 2.0), 2.0);
	stone *= 1.0 + (tile - 0.5) * 0.09 * (1.0 - post.y);
	if (side) stone *= mix(0.32, 0.55, z / post.x);
	else
	{
		float rim = step(Post(place - vec2(0.55, 0.55)).x + 0.3, z);
		stone *= 1.0 + 0.3 * rim * post.y * Look.x;
		stone *= (1.0 - 0.42 * shade) * (1.0 - 0.07 * near);
	}
	vec3 dim = mix(vec3(dot(stone, vec3(0.3, 0.5, 0.2))), stone, 0.3) * vec3(0.58, 0.54, 0.74);
	vec3 warm = stone * vec3(1.08, 1.0, 0.9);
	vec2 way = place - Hero;
	warm *= 1.0 + 0.55 * Look.z * exp(-dot(way, way) / 420.0) * vec3(1.0, 0.86, 0.6);
	gl_FragColor = vec4(mix(dim, warm, post.z), 1.0);
}
