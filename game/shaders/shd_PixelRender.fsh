// The game's own shader: palette, colour effects and the light of rooms, lamps and Link, for sprites and tiles.
//
// Changed for slow graphics chips: an empty pixel ends at once, lights that are not there or out are left out,
// and the search in a palette has a fixed limit, which WebGL asks for. The pixels stay the same.

#define BaseLightIntensity 0.0185
#define e 2.71828

#define MaxLights 48
#define MaxPaletteColors 32

#define GreyScaleWeights vec3(0.2125, 0.7154, 0.0721)
#define YUVWeights vec3(0.299, 0.587, 0.114)

varying vec2 v_vTexcoord;
varying vec2 v_vPosition;

uniform float Alpha;

// Light. 0 is the room, 1 the next one while the picture moves over to it.
uniform float Lighting_Lift;
uniform bvec2 Lighting_Status;       // light at all, lamps
uniform bvec2 Lighting_RoomStatus;   // light in room 0, in room 1
uniform vec4 Lighting_RoomBoundary0; // left, top, right, bottom
uniform vec4 Lighting_RoomBoundary1;
uniform vec4 Lighting_RoomRGB0;      // the last one is the number of lamps
uniform vec4 Lighting_RoomRGB1;
uniform vec3 Lighting_LightArray_Pos0[MaxLights]; // x, y, radius
uniform vec3 Lighting_LightArray_Pos1[MaxLights];
uniform vec3 Lighting_LightArray_RGB0[MaxLights];
uniform vec3 Lighting_LightArray_RGB1[MaxLights];
uniform vec3 Lighting_Link_Pos;
uniform vec3 Lighting_Link_RGB;

// Palette
uniform bool PaletteStatus;
uniform sampler2D u_palTexture;
uniform vec4 u_Uvs;
uniform float u_paletteId;
uniform vec2 u_pixelSize;

// Colour
uniform bool Color_Status;
uniform vec4 Color_Tint;             // a negative red picks an effect


vec3 Lamp(vec3 Pos, vec3 RGB)
{
	float Distance = length(Pos.xy - v_vPosition) / Pos.z;
	return max(2.2 / (1.0 + pow(e, (Distance / 9.0) - 2.0)), BaseLightIntensity) * RGB;
}

vec3 LinksLamp()
{
	if (Lighting_Link_Pos.z <= 0.0) return BaseLightIntensity * Lighting_Link_RGB;
	return Lamp(Lighting_Link_Pos, Lighting_Link_RGB);
}

bool Inside(vec4 Boundary)
{
	return v_vPosition.x >= Boundary.x && v_vPosition.x <= Boundary.z + 1.0 && v_vPosition.y >= Boundary.y && v_vPosition.y <= Boundary.w + 1.0;
}

// Brighten the shadows after the room's lights. Preserve black and the shape of the lit area.
vec4 LiftShadows(vec4 pixel)
{
    if (Lighting_Lift > 0.0) {
        float visible = max(pixel.r, max(pixel.g, pixel.b));
        float shade = 1.0 + 8.0 * visible;
        pixel.rgb *= 1.0 + 3.0 * Lighting_Lift * smoothstep(0.008, 0.030, visible) / (shade * shade);
    }
    return pixel;
}

vec4 DoLighting_Room0(vec4 Pixel)
{
	if (!Lighting_Status.x || !Lighting_RoomStatus.x || !Inside(Lighting_RoomBoundary0)) return Pixel;
	vec4 Light = Lighting_RoomRGB0 * Pixel;
	if (!Lighting_Status.y) return Light;
	for (int i = 0; i < MaxLights; i++) {
		if (float(i) >= Lighting_RoomRGB0.w) break;
		if (all(equal(Lighting_LightArray_RGB0[i], vec3(0.0)))) continue;
		Light.rgb += Lamp(Lighting_LightArray_Pos0[i], Lighting_LightArray_RGB0[i]);
	}
	Light.rgb += LinksLamp();
	return LiftShadows(Light * Pixel);
}

vec4 DoLighting_Room1(vec4 Pixel)
{
	if (!Lighting_Status.x || !Lighting_RoomStatus.y || !Inside(Lighting_RoomBoundary1)) return Pixel;
	vec4 Light = Lighting_RoomRGB1 * Pixel;
	if (!Lighting_Status.y) return Light;
	for (int i = 0; i < MaxLights; i++) {
		if (float(i) >= Lighting_RoomRGB1.w) break;
		if (all(equal(Lighting_LightArray_RGB1[i], vec3(0.0)))) continue;
		Light.rgb += Lamp(Lighting_LightArray_Pos1[i], Lighting_LightArray_RGB1[i]);
	}
	Light.rgb += LinksLamp();
	return LiftShadows(Light * Pixel);
}

vec4 DoColor(vec4 Pixel)
{
	if (!Color_Status) return Pixel;
	if (Color_Tint.r == -1.0) return vec4(Pixel.rgb * 2.25, Pixel.a);                      // bright
	if (Color_Tint.r == -2.0) return vec4(vec3(dot(Pixel.rgb, GreyScaleWeights)), Pixel.a); // grey
	if (Color_Tint.r == -3.0) return vec4(vec3(1.0) - Pixel.rgb, Pixel.a);                 // inverted

	// From black over the tint to white, by how bright the pixel is.
	float TintValue = dot(YUVWeights, Color_Tint.rgb);
	float Value = dot(YUVWeights, Pixel.rgb);
	vec3 Tinted = vec3(1.0);
	if (Value < TintValue) Tinted = mix(vec3(0.0), Color_Tint.rgb, Value / TintValue);
	else if (Value < 1.0) Tinted = mix(Color_Tint.rgb, vec3(1.0), (Value - TintValue) / (1.0 - TintValue));
	return vec4(Tinted, Pixel.a);
}

// The first column of a palette holds the sprite's colours, the others what they become.
vec4 DoPalette(vec4 Pixel)
{
	if (!PaletteStatus) return Pixel;
	float y = u_Uvs.y, found = -1.0;
	int limit = int(min(ceil(max(u_Uvs.w - u_Uvs.y, 0.0) / max(u_pixelSize.y, 0.000001)), float(MaxPaletteColors))) + 1;
	for (int i = 0; i < MaxPaletteColors; i++) {
		if (i >= limit || y >= u_Uvs.w) break;
		if (distance(texture2D(u_palTexture, vec2(u_Uvs.x, y)), Pixel) < 0.004) {
			found = y;
			break;
		}
		y += u_pixelSize.y;
	}
	if (found < 0.0) return Pixel;
	float x = u_Uvs.x + u_pixelSize.x * floor(u_paletteId + 1.0);
	return mix(texture2D(u_palTexture, vec2(x - u_pixelSize.x, found)), texture2D(u_palTexture, vec2(x, found)), fract(u_paletteId));
}

void main()
{
	vec4 TexColor = texture2D(gm_BaseTexture, v_vTexcoord);
	if (TexColor.a == 0.0) {
		gl_FragColor = vec4(0.0);
		return;
	}
	gl_FragColor = vec4(DoLighting_Room0(DoLighting_Room1(DoColor(DoPalette(TexColor)))).rgb, TexColor.a * Alpha);
}
