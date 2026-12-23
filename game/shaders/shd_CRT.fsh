// The picture tube of the arcade machines: curved glass with round corners, scan lines, stripes of colour, a little noise.
// Our own, in place of the game's shader of this name, which contains code under the GPL. The scripts set the same values.

varying vec2 v_vTexcoord;

uniform vec4 uni_crt_sizes;                 // width and height of the picture, number of stripes, fineness of the noise
uniform bool uni_use_radial_distortion;
uniform float uni_radial_distortion_amount;
uniform bool uni_use_border;
uniform float uni_border_corner_size;       // radius as a part of the width
uniform float uni_border_corner_smoothness;
uniform bool uni_use_scanlines;
uniform bool uni_use_RGB_separation;
uniform bool uni_use_noise;
uniform float uni_noise_strength;

// Microseconds. Chips without fine numbers cannot hold it, their noise stands still.
#ifdef GL_FRAGMENT_PRECISION_HIGH
uniform highp float uni_timer;
#endif

// The glass bulges: the farther from the middle, the farther out lies what is seen there.
vec2 Glass(vec2 Place)
{
	vec2 Away = Place - 0.5;
	float Bulge = dot(Away, Away) * uni_radial_distortion_amount;
	return Place + Away * Bulge * (1.0 + Bulge);
}

// What a beam leaves at a distance from its line, counted in lines. A bright beam is wider.
vec3 Beam(vec3 Color, float Distance)
{
	vec3 Width = 0.18 + 0.08 * Color;
	return 1.35 * Color * exp(-0.5 * Distance * Distance / (Width * Width));
}

vec3 Lines(vec2 Place)
{
	float Line = Place.y * uni_crt_sizes.y - 0.5;
	float Above = floor(Line);
	vec3 First = texture2D(gm_BaseTexture, vec2(Place.x, (Above + 0.5) / uni_crt_sizes.y)).rgb;
	vec3 Second = texture2D(gm_BaseTexture, vec2(Place.x, (Above + 1.5) / uni_crt_sizes.y)).rgb;
	return Beam(First, Line - Above) + Beam(Second, Above + 1.0 - Line);
}

float Grain(vec2 Cell)
{
	float Time = 0.0;
#ifdef GL_FRAGMENT_PRECISION_HIGH
	Time = floor(mod(uni_timer / 33333.0, 61.0));
#endif
	return fract(sin(dot(Cell, vec2(3.17, 7.31)) + Time * 1.7) * 531.7);
}

void main()
{
	vec2 Place = uni_use_radial_distortion ? Glass(v_vTexcoord) : v_vTexcoord;
	vec3 Color = uni_use_scanlines ? Lines(Place) : texture2D(gm_BaseTexture, Place).rgb;

	if (uni_use_RGB_separation) {
		bool Green = mod(floor(v_vTexcoord.x * uni_crt_sizes.z), 2.0) < 1.0;
		Color *= Green ? vec3(0.8, 1.05, 0.8) : vec3(1.05, 0.8, 1.05);
	}
	if (uni_use_noise) Color = mix(Color, vec3(Grain(floor(Place * uni_crt_sizes.w))), uni_noise_strength);
	if (uni_use_border) {
		vec2 Inside = min(Place, 1.0 - Place) * vec2(1.0, uni_crt_sizes.y / uni_crt_sizes.x);
		float Corner = length(max(uni_border_corner_size - Inside, 0.0));
		Color *= clamp((uni_border_corner_size - Corner) * uni_border_corner_smoothness, 0.0, 1.0);
	}
	gl_FragColor = vec4(Color, 1.0);
}
