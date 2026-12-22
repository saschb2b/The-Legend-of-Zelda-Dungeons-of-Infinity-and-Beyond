// Shaders of the HD-2D view, in the GLSL ES 1.00 that every platform's graphics accept.
#pragma once

#define PRECISION "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"

// Drapes the drawn playfield over the room's height map.
static const char RELIEF_VERTEX[] =
    "attribute vec3 in_Position;\n"
    "attribute vec4 in_Colour;\n"
    "attribute vec2 in_TextureCoord;\n"
    "uniform mat4 gm_Matrices[5];\n"
    "uniform vec2 Corner;\n"  // of the camera's view in the room
    "varying vec2 v_vLocal;\n"
    "varying vec4 v_vColour;\n"
    "void main() {\n"
    "    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);\n"
    "    v_vLocal = in_Position.xy - Corner + in_TextureCoord * 0.0;\n"
    "    v_vColour = in_Colour;\n"
    "}\n";
static const char RELIEF_FRAGMENT[] =
    PRECISION
    "varying vec2 v_vLocal;\n"
    "varying vec4 v_vColour;\n"
    "uniform sampler2D gm_BaseTexture;\n"
    "uniform float Sky;\n"  // 1 under the open sky, where nothing continues past the top edge
    "void main() {\n"
    // The playfield fills (288, 0) to (1312, 896) of the game's 1600x900 picture. Past its edges it is
    // mirrored. Raised parts at the bottom edge show up to 13 rows from below it.
    "    vec2 size = vec2(256.0, 224.0);\n"
    "    vec2 local = size - abs(abs(v_vLocal) - size);\n"
    "    local = clamp(local, vec2(0.125), size - 0.125);\n"
    "    vec4 pixel = texture2D(gm_BaseTexture, (vec2(72.0, 0.0) + local) * vec2(4.0 / 1600.0, 4.0 / 900.0));\n"
    "    float light = 1.0 - 0.45 * smoothstep(-2.0, 13.0, v_vLocal.y - size.y);\n"
    "    light *= 1.0 - Sky * (1.0 - smoothstep(-2.0, 0.0, v_vLocal.y));\n"
    "    gl_FragColor = vec4(pixel.rgb * v_vColour.rgb * light, pixel.a);\n"
    "}\n";

// Scenery made of tiles, with sharp pixels at every size. See props.h for what the corners carry.
static const char PROPS_VERTEX[] =
    "attribute vec3 in_Position;\n"
    "attribute vec4 in_Colour;\n"
    "attribute vec2 in_TextureCoord;\n"
    "uniform mat4 gm_Matrices[5];\n"
    "uniform vec2 Corner;\n"  // of the picture of all tiles in the room
    "uniform vec3 Lean;\n"
    "varying vec2 v_vPixel;\n"
    "varying vec2 v_vLight;\n"  // and which half of the picture
    "void main() {\n"
    "    vec3 at = in_Position + Lean * floor(in_Colour.b * 255.0 + 0.5);\n"
    "    gl_Position = gm_Matrices[4] * vec4(at, 1.0);\n"
    "    v_vPixel = in_TextureCoord - Corner;\n"
    "    v_vLight = in_Colour.rg;\n"
    "}\n";
static const char PROPS_FRAGMENT[] =
    PRECISION
    "varying vec2 v_vPixel;\n"
    "varying vec2 v_vLight;\n"
    "uniform sampler2D gm_BaseTexture;\n"
    "void main() {\n"
    "    vec2 size = vec2(336.0, 304.0);\n"
    "    vec2 seam = floor(v_vPixel + 0.5);\n"
    "    vec2 at = seam + clamp((v_vPixel - seam) * 4.0, -0.5, 0.5);\n"
    "    vec2 inside = step(vec2(0.5), at) * step(at, size - 0.5);\n"
    "    at.x += size.x * floor(v_vLight.y + 0.5);\n"
    "    vec4 pixel = texture2D(gm_BaseTexture, at / (size * vec2(2.0, 1.0)));\n"
    "    gl_FragColor = vec4(pixel.rgb * v_vLight.x, pixel.a) * inside.x * inside.y;\n"
    "}\n";

static const char FLAT_VERTEX[] =
    "attribute vec3 in_Position;\n"
    "attribute vec4 in_Colour;\n"
    "attribute vec2 in_TextureCoord;\n"
    "uniform mat4 gm_Matrices[5];\n"
    "varying vec2 v_vTexcoord;\n"
    "void main() {\n"
    "    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);\n"
    "    v_vTexcoord = in_TextureCoord;\n"
    "}\n";

// One direction of a nine-tap Gaussian blur in five linear samples.
static const char BLUR_FRAGMENT[] =
    PRECISION
    "varying vec2 v_vTexcoord;\n"
    "uniform sampler2D gm_BaseTexture;\n"
    "uniform vec2 Step;\n"
    "vec3 at(vec2 offset) { return texture2D(gm_BaseTexture, v_vTexcoord + offset).rgb; }\n"
    "void main() {\n"
    "    vec3 sum = at(vec2(0.0)) * 0.2270270;\n"
    "    sum += (at(Step * 1.3846154) + at(Step * -1.3846154)) * 0.3162162;\n"
    "    sum += (at(Step * 3.2307692) + at(Step * -3.2307692)) * 0.0702703;\n"
    "    gl_FragColor = vec4(sum, 1.0);\n"
    "}\n";

// Tilt-shift focus, bloom, vignette and grading.
static const char LENS_FRAGMENT[] =
    PRECISION
    "varying vec2 v_vTexcoord;\n"
    "uniform sampler2D gm_BaseTexture;\n"
    "uniform sampler2D Soft;\n"
    "uniform sampler2D Wide;\n"
    "uniform vec4 Focus;\n"  // row in focus, half height of the sharp band, falloff, strength
    "uniform vec4 Look;\n"   // bloom, vignette, saturation
    "void main() {\n"
    "    vec3 sharp = texture2D(gm_BaseTexture, v_vTexcoord).rgb;\n"
    "    vec3 soft = texture2D(Soft, v_vTexcoord).rgb;\n"
    "    vec3 wide = texture2D(Wide, v_vTexcoord).rgb;\n"
    "    float blur = clamp((abs(v_vTexcoord.y - Focus.x) - Focus.y) / Focus.z, 0.0, 1.0) * Focus.w;\n"
    "    vec3 color = mix(mix(sharp, soft, min(blur * 2.0, 1.0)), wide, max(blur * 2.0 - 1.0, 0.0));\n"
    "    vec3 glow = max(wide - 0.45, 0.0) * Look.x;\n"
    "    color = 1.0 - (1.0 - color) * (1.0 - glow);\n"
    "    float grey = dot(color, vec3(0.299, 0.587, 0.114));\n"
    "    color = mix(vec3(grey), color, Look.z);\n"
    // Warm light and cool shadow keep the drawn palette but add depth.
    "    color *= mix(vec3(0.95, 0.98, 1.06), vec3(1.05, 1.01, 0.95), smoothstep(0.1, 0.75, grey));\n"
    "    vec2 edge = v_vTexcoord - 0.5;\n"
    "    color *= 1.0 - Look.y * smoothstep(0.12, 0.52, dot(edge, edge) * 1.15);\n"
    "    gl_FragColor = vec4(color, 1.0);\n"
    "}\n";
