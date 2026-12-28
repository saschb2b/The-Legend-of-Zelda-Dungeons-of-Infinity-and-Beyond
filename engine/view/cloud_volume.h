// The horizon uses the village's CloudBanks. For a bank below the eye we march through its volume.
#pragma once

namespace beyond {
constexpr const char* kCloudVolume = R"(
uniform sampler2D Banks, Noise;
uniform float Cover;    // how much of the bank is ready

#ifdef FULL
// A close bank has no projected side. Measure each lobe in world units on all three
// axes so looking along the wind cannot stretch the smaller buds into vertical ribs.
float billow(vec3 d, float r) {
    return 1.0-dot(d,d)/(r*r);
}

float shoulder(float a, float b) {
    float h = max(0.0,0.54-abs(a-b));
    return max(a,b)+h*h*(0.25/0.54);
}

vec4 cloud_section(vec3 p) {
    vec2 lane = mat2(0.28,0.96,0.96,-0.28)*(p.xy-vec2(117.0,-142.0))/vec2(774.0,475.0);
    lane += vec2(0.5+floor(lane.y+0.5)*0.382,0.5);
    vec2 cell = floor(lane);
    vec2 seed = fract(vec2(0.38197,0.61803)*dot(cell,vec2(5.0,7.0))+cell.yx*0.193+vec2(0.72,0.86));
    bool west = cell.x==-1.0 && cell.y==-1.0;
    float size = west ? 1.26 : 0.81+0.35*seed.y;
    vec3 d = vec3((fract(lane)-0.5)*vec2(774.0,475.0),p.z+398.0)/size;
    d.xy -= vec2(west ? 70.0 : (seed.x-0.5)*54.0,(seed.y-0.5)*52.0);
    float side = (seed.x-0.5)*125.0;
    float body = billow(d-vec3(0.0,0.0,49.0),128.0);
    body = shoulder(body,billow(d-vec3(-122.0,-18.0,35.0),94.0));
    body = shoulder(body,billow(d-vec3(127.0,23.0,48.0),99.0));
    body = shoulder(body,billow(d-vec3(side,-13.0,112.0+42.0*seed.y),88.0));
    body = shoulder(body,billow(d-vec3(-77.0,55.0,100.0),64.0));
    body = shoulder(body,billow(d-vec3(74.0,-65.0,91.0),68.0));
    body = shoulder(body,billow(d-vec3(-143.0,36.0,76.0),50.0));
    body = shoulder(body,billow(d-vec3(148.0,-32.0,70.0),53.0));
    float density = (body+0.20)*smoothstep(0.0,23.0,d.z)*smoothstep(0.002,0.08,seed.x);
    vec3 slope = normalize(d-vec3(side*0.45,0.0,58.0)+vec3(0.001));
    return vec4(density,0.5+0.5*slope.x,0.5+0.5*slope.z,slope.y);
}

float keep_shadow(vec3 p, vec3 light);

// Integrate scattered light and the fraction still visible from the back. A short ray towards the light
// tests for another shoulder over the sample. Both rays travel through the same wind-displaced density.
vec3 through_cloud(vec3 back, vec3 eye, vec3 ray, float bottom, vec2 wind, vec3 light, vec3 shade, vec3 bright, float veil) {
    float down = -ray.z;
    if (down < 0.28 || bottom >= -116.0 || Cover*veil < 0.001) return back;
#ifdef BEST
    const int count = 32;
#else
    const int count = 24;
#endif
    float stride = (-116.0-max(bottom,-405.0))/(down*float(count));
    float jitter = fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(0.06711056,0.00583715))));
    float thin = smoothstep(12.0,33.0,stride);
    vec3 at = eye + ray*((eye.z+116.0)/down+stride*(0.50+0.89*(jitter-0.5)));
    at.xy -= wind;
    vec3 sum = vec3(0.0);
    float left = 1.0;
    for (int i=0;i<count;i++) {
        // Bend the lanes gently. The unbroken sides have no finer projected pattern.
        vec2 curve = sin(mat2(0.009,-0.005,0.004,0.013)*at.xy);
        vec3 p = at + vec3(curve*15.0,0.0);
        vec4 face = cloud_section(p);
        float density = smoothstep(0.20-0.10*thin,0.83+0.15*thin,face.r);
        if (density>0.001) {
            float block = smoothstep(0.08,0.92,cloud_section(p+light*51.0).r);
            vec3 normal = vec3(mat2(0.28,0.96,0.96,-0.28)*vec2(face.g*2.0-1.0,face.a),face.b*2.0-1.0);
            float towards = clamp(0.50+dot(normal,light)*0.49,0.0,1.0);
            float crown = smoothstep(-393.0,-283.0,p.z);
            float lit = (0.58+0.42*towards)*(1.0-0.61*block)*crown;
            float rim = (1.0-density)*lit*smoothstep(0.38,0.88,towards);
            vec3 scatter = mix(shade,bright,lit)+vec3(0.16,0.21,0.26)*rim;
            if (light.x>0.0) scatter *= 1.0-vec3(0.32,0.29,0.22)*crown*keep_shadow(at+vec3(wind,0.0),light);
            float taken = 1.0-exp(-density*min(stride,38.0)*0.044);
            sum += left*taken*scatter;
            left *= 1.0-taken;
            if (left<0.015) break;
        }
        at += ray*stride;
    }
    return mix(back,sum+left*back,Cover*veil*smoothstep(0.31,0.55,down));
}
#endif
)";
}  // namespace beyond
