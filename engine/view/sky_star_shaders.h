// The two discs in sky_stars.cpp. The input direction is east, south, up, in the axes of the village.
#pragma once

namespace beyond {

constexpr const char* kSkyStars = R"(
uniform sampler2D Stars;
uniform vec4 Vault;  // cosine and sine of the hour, size of a pixel, how much is ready
uniform vec4 Fall;   // east and south of the streak, its height and how far it has gone
uniform float Pulse;

vec3 sky_point(vec3 vault, float up, float night, out float first_rank) {
    first_rank = 0.0;
    vec2 disc = vault.xy * inversesqrt(1.0 + abs(vault.z));
    vec2 at = disc * 124.0 + vec2(vault.z < 0.0 ? 384.0 : 128.0, 128.0);
    vec2 cell = floor(at) + 0.5;
    vec4 point = texture2D(Stars, cell / vec2(512.0, 256.0));
    if (point.b == 0.0) return vec3(0.0);
    // Undo the local stretch of an equal-area projection. The points have a soft core only a pixel wide.
    vec2 delta = at - cell - (point.rg * 255.0 - 128.0) / 80.0;
    float radial = dot(delta, disc);
    float scale = 1.0 + abs(vault.z);
    float distance2 = scale * dot(delta, delta) + (1.0 + 2.0 / scale) * radial * radial;
    float bright = point.b;
    float size = max(0.00125, Vault.z) * 124.0;
    float middle = step(0.24, bright);
    first_rank = step(0.87, bright);
    float radius = size * (1.12 + 0.56 * middle + 0.76 * first_rank);
    float d = distance2 / (radius * radius);
    if (d >= 12.0) return vec3(0.0);
    float core = exp2(-3.2 * d);
    float glow = (0.057 * middle + 0.16 * first_rank) * exp2(-0.41 * d);
    float pale = smoothstep(0.08, 0.82, bright);
    float first = mix(0.56, 0.18, pale);
    float visible = bright > 0.988 ? smoothstep(0.005, 0.16, night) : smoothstep(first, first + 0.39, night);
    visible *= smoothstep(0.035, 0.245 - 0.12 * pale, up);
    float flicker = sin(6.2831853 * (Pulse * 3.0 + point.a * 11.0 + point.b * 17.0));
    visible *= 1.0 + 0.065 * flicker * pale * (1.0 - smoothstep(0.09, 0.34, up));
    vec3 hue = mix(vec3(0.32, 0.67, 1.0), vec3(0.89, 0.93, 1.0), min(1.0, point.a * 2.0));
    hue = mix(hue, vec3(1.0, 0.53, 0.22), max(0.0, point.a * 2.0 - 1.0));
    return hue * ((core + glow) * bright * visible * (1.0 + 0.16 * middle));
}

float falling_star(vec3 ray) {
    if (Fall.w == 0.0 || dot(ray.xy, Fall.xy) < 0.8) return 0.0;
    float across = dot(ray.xy, vec2(-Fall.y, Fall.x));
    float behind = 0.19 * (Fall.w - 0.5) - across;
    float gap = abs(ray.z - Fall.z + 0.60 * across);
    float trail = smoothstep(-0.002, 0.0, behind) * (1.0 - smoothstep(0.0, 0.083, behind));
    float shine = smoothstep(0.0, 0.21, Fall.w) * (1.0 - smoothstep(0.56, 1.0, Fall.w));
    return 0.67 * shine * trail * (1.0 - smoothstep(0.0, 0.0012 + Vault.z * 0.47, gap));
}

vec3 sky_stars(sampler2D noise, vec3 ray, float night, float moon, float moonlight, vec3 blue, out float first_rank) {
    first_rank = 0.0;
    if (night == 0.0 || Vault.w == 0.0) return vec3(0.0);
    // A fixed axis 37 degrees above the north horizon. Turn the sight line back to midnight.
    float south = dot(ray.yz, vec2(0.6, 0.8));
    vec3 vault = vec3(dot(vec2(ray.x, south), Vault.xy), south * Vault.x - ray.x * Vault.y, dot(ray.yz, vec2(-0.8, 0.6)));
    vec3 points = sky_point(vault, ray.z, night, first_rank);
    first_rank *= smoothstep(0.86, 1.03, max(max(points.r, points.g), points.b));
    float dark = smoothstep(0.49, 0.98, night) * smoothstep(0.065, 0.175, ray.z);
    float band = dot(vault, vec3(0.29, -0.42, 0.86));
    if (dark > 0.0 && abs(band) < 0.30) {
        // A broad lane down the middle, another that opens and closes beside it. Both break
        // the light of the sky far behind the stars and turn with them.
        float along = dot(vault, vec3(0.50, 0.86, 0.25));
        vec2 dust = texture2D(noise, vec2(along * 2.2, band * 2.8)).rg;
        float middle = band + 0.078 * (dust.r - 0.5);
        float lane = 1.0 - smoothstep(0.003, 0.052, abs(middle - 0.024 * (dust.g - 0.5)));
        float other = 1.0 - smoothstep(0.0, 0.040, abs(band + 0.085 + 0.046 * (dust.g - 0.5)));
        float rift = (1.0 - 0.65 * lane) * (1.0 - 0.58 * other * dust.r);
        float cloud = (1.0 - smoothstep(0.042, 0.235, abs(middle))) * (0.68 + 0.32 * dust.g);
        points += blue * (0.53 * dark * cloud * rift);
    }
    float glare = smoothstep(0.927, 0.998, moon) * moonlight;
    first_rank *= (1.0 - glare) * Vault.w;
    points += vec3(0.81, 0.89, 1.0) * (dark * falling_star(ray));
    return points * (1.0 - glare * (1.0 - 0.18 * points.b)) * Vault.w;
}
)";

}  // namespace beyond
