// On the roof the only other ground in sight is at the foot of the castle.
#pragma once

namespace beyond {
constexpr const char* kLastNight = R"(
varying vec2 place;
varying vec4 tint;
uniform vec4 Sky;  // morning, sheet lightning, time, fade
uniform vec3 CornerRay, AcrossRay, DownRay, Eye;
uniform vec3 RoofMoon;
uniform vec3 Roof;  // how far the eye is, the fight, drawing stone

float field(vec2 p) {
    vec2 bend = texture2D(Noise, p * 0.63).rg - 0.5;
    return dot(texture2D(Noise,p + bend * 0.039).rg,vec2(0.61,0.39)) * 0.75
           + texture2D(Noise,p * 3.17 + bend * 0.065).r * 0.25;
}
// Through one opening in the lower bank, the wet road to the first breach.
// The road is 730 pixels below the cloud tops. Its movement against the rim gives it its depth.
vec3 first_path(vec2 world, float t) {
    vec2 p = mat2(0.55,-0.835,0.835,0.55)*(world-vec2(1347.0,663.0));
    float broad = field(p/355.0), fine = field(p/91.0);
    float off = abs(p.x+sin(0.022*p.y)*19.0+0.07*p.y+9.0*(fine-0.5));
    float road = 1.0-smoothstep(13.0,27.0,off);
    vec3 grove = vec3(0.022,0.060,0.089) + vec3(0.023,0.080,0.072)*fine;
    // Two sizes of tree with independent offsets. At this distance only the moonlit
    // shoulders and the gaps between crowns survive the intervening air.
    for (int i=0;i<2;++i) {
        vec2 branch = (p+18.0*(texture2D(Noise,p/140.0).rg-0.5))/(17.5+9.0*float(i));
        vec2 seed = texture2D(Noise,(floor(branch)+0.5)/71.0).rg;
        vec2 leaf = fract(branch)-0.5+0.38*(seed-0.5);
        float crown = 1.0-smoothstep(0.04,0.24+0.23*seed.x,length(leaf));
        grove += vec3(0.045,0.099,0.078)*crown*(1.0+leaf.x-leaf.y)*(0.4+seed.y);
    }
    float stream = p.x-151.0-63.0*sin(p.y*0.011+0.61)-0.08*p.y-20.0*(fine-0.5);
    float water = 1.0-smoothstep(9.0,17.0,abs(stream));
    grove = mix(grove, vec3(0.11,0.22,0.35)+vec3(0.30,0.36,0.49)*fine*fine,water);
    vec3 path = vec3(0.14,0.19,0.24) + vec3(0.18,0.27,0.32)*smoothstep(0.31,0.79,broad+0.43*(fine-0.5));
    vec3 ground = mix(grove,path,road);
    float wall = p.y+74.0;
    float hole = length(vec2(p.x*0.85,wall*0.61))+12.0*(fine-0.5);
    // Past the breach the forest continues on the other side. Only the narrow
    // curtain wall crosses the wood. The river passes beneath it at a dark arch.
    if(wall<0.0 && wall>-90.0) {
        float block = floor(wall/11.0);
        vec2 line = fract(vec2(p.x/27.0+0.5*block,wall/11.0));
        float stones = 0.60+0.26*smoothstep(0.0,0.12,min(line.x,line.y))+0.32*fine;
        float top = smoothstep(56.0,58.0,-wall);
        float merlon = step(0.49,fract(p.x/31.0+0.25))*step(68.0,-wall);
        vec3 face = mix(vec3(0.115,0.142,0.204),vec3(0.32,0.40,0.57),top)*stones;
        float arch = length(vec2(stream*0.86,wall*0.6));
        face *= 0.22+0.78*smoothstep(14.0,21.0,arch);
        float present = smoothstep(19.0,26.0,hole)*step(-73.0-merlon*14.0,wall);
        ground = mix(ground,face,present);
    }
    vec2 near = vec2(abs(p.x)-53.0,wall-15.0);
    float size = length(near);
    float flicker = 0.92+0.08*sin(t*16.0+sign(p.x));
    ground = mix(ground,vec3(0.11,0.20,0.34),0.38);
    ground += vec3(1.0,0.38,0.04)*exp(-size/18.0)*flicker;
    ground += vec3(1.15,0.96,0.54)*(1.0-smoothstep(2.5,8.0,size))*flicker;
    return ground;
}

vec3 moon_at() { return normalize(mix(vec3(RoofMoon.xy,0.037),vec3(-0.04,-1.0,0.064),Roof.y)); }

#ifdef FULL
// Only vapour intercepts this shadow. At each height the keep narrows to a smaller tower,
// then to its roof. The halo around the moon broadens the edge the farther the light travels.
float keep_shadow(vec3 p, vec3 light) {
    vec2 from = p.xy-vec2(0.0,-293.0);
    vec2 axis = normalize(light.xy);
    float away = -dot(from,axis);
    float across = abs(dot(from,vec2(-axis.y,axis.x)));
    float high = p.z + away*light.z/length(light.xy);
    float soft = 12.0+0.078*max(away,0.0);
    float wide = mix(110.0,49.0,smoothstep(41.0,89.0,high));
    wide *= 1.0-smoothstep(185.0,346.0,high);
    return smoothstep(0.0,87.0,away)*(1.0-smoothstep(wide-soft,wide+soft,across))
           *(1.0-smoothstep(303.0,387.0,high));
}

#endif

vec3 passing(vec3 behind, vec3 ray, float bottom, vec3 blue) {
    vec2 wind = vec2(7.1,1.35)*(Sky.z/60.0);
#ifdef FULL
    vec3 light = mix(RoofMoon,normalize(moon_at()+vec3(0.0,0.0,0.49)),Roof.y);
    vec3 bright = blue*0.97+vec3(0.19,0.23,0.28);
    return through_cloud(behind,Eye,ray,bottom,wind,light,blue*0.38,bright,(0.76+0.24*Roof.x)*(1.0-0.69*Sky.x));
#else
    vec2 at = Eye.xy+ray.xy*((Eye.z+310.0)/max(-ray.z,0.05))-wind;
    vec2 cell = at/vec2(520.0,350.0);
    float which = mod(floor(cell.x)*5.0+floor(cell.y)*7.0,16.0);
    vec4 face = texture2D(Banks,(vec2(mod(which,8.0),floor(which/8.0))+fract(cell))/vec2(8.0,2.0));
    float fog = smoothstep(0.09,0.44,fract(cell.y))*smoothstep(0.12,0.64,face.r);
    return mix(behind,blue*(0.28+face.b),Cover*(1.0-0.69*Sky.x)*fog*smoothstep(0.12,0.39,-ray.z)*smoothstep(190.0,330.0,-bottom));
#endif
}

vec3 storm(vec3 ray, vec3 points, vec3 blue) {
    float t = Sky.z / 60.0;
    float distant = Roof.x;
    float below = max(-ray.z,0.035);
    // Air beyond the nearest clouds has no projected noise. A line of distant cumulus
    // rises above a dark, level floor, as it does in the view from the village.
    vec3 cloud = blue*0.38;
    // Like the village sky, measure altitude in the middle of the row and
    // azimuth along it. Only the disc and stars follow the exact sight line.
    vec3 across = normalize(AcrossRay);
    float level = normalize(ray-across*dot(ray,across)).z;
    float angle = atan(ray.y,ray.x)/6.2831853;
    for (int i=0;i<3;i++) {
        float layer = float(i);
        float lane = (angle-t*0.00031)*(24.0-layer*6.0)+0.49+0.43*layer;
        float which = mod(floor(lane)*3.0+4.0*layer,16.0);
        float height = (level+0.112+0.083*layer)/(0.127+0.093*layer);
        vec2 uv = vec2(fract(lane),clamp(0.102+height,0.008,0.992));
        vec4 shape = texture2D(Banks,(vec2(mod(which,8.0),floor(which/8.0))+uv)/vec2(8.0,2.0));
        float sun = max(dot(ray,moon_at()),0.0);
        float lit = smoothstep(0.04,0.70,shape.a)*(0.15+0.58*shape.b+0.21*(1.0-shape.g));
        float rim = (1.0-smoothstep(0.40,0.62,shape.r))*pow(sun,9.0);
        vec3 face = blue*(0.38+lit*0.86)+vec3(0.19,0.29,0.40)*lit*rim;
        float edge = smoothstep(0.29,0.63,shape.r)*smoothstep(-0.01,0.22,height);
        cloud = mix(cloud,face,Cover*edge*(0.57+0.17*layer));
    }
    float view = max(distant*(1.0-Roof.y),Sky.x);
    if (view>0.0 && below>0.28) {
        vec2 radius = vec2(256.0,208.0)*(1.0+2.55*Sky.x);
        // Several ledges around one opening. Each sits at a different height, so the
        // lower forest disappears behind the nearer, brighter banks as the eye moves.
        vec2 at = Eye.xy+ray.xy*((Eye.z+320.0)/below);
        vec2 hole = (at-vec2(170.0,550.0))/radius;
        if (dot(hole,hole)<9.0) {
            vec3 valley = first_path(Eye.xy+ray.xy*((Eye.z+1050.0)/below),t);
            float haze = smoothstep(0.15,1.10,length(hole)+0.4*(field(at/333.0)-0.5));
            valley = mix(valley,blue*0.38,0.87*haze);
            for (int j=0;j<3;j++) {
                float level = float(j)-1.0;
                vec2 shelf = at - 69.0*level*ray.xy/below;
                vec2 offset = (shelf-vec2(170.0,550.0)+level*vec2(108.0,9.0))/radius;
                vec2 drift = (shelf-vec2(t*6.2,t*1.1))/640.0;
                float fold = field(drift+level*0.16)-0.5;
                float wisps = field(drift*2.7+level*0.07)-0.5;
                float r = length(offset)+0.90*fold+0.27*wisps-0.13*level;
                r += 0.085*sin(offset.x*5.2+offset.y*3.3+level)*cos(offset.y*6.4);
                float top = exp(-abs(r-0.92)*3.9);
                float sun = max(0.1,0.46-0.24*offset.x+0.41*fold);
                vec3 bank = blue*(0.39+0.08*level+0.13*fold)+vec3(0.16,0.23,0.32)*sun*top*(1.0+0.38*level+0.71*wisps);
                valley = mix(valley,bank,smoothstep(0.52,1.12,r));
            }
            cloud = mix(cloud,valley,view*(1.0-smoothstep(1.1,2.1,length(hole))));
        }
    }
    cloud = passing(cloud,ray,-405.0,blue);
    vec3 source = moon_at();
    float moon = length(ray-source);
    float glare = exp(-abs(ray.y-source.y)*3.9)*max(dot(source.xy,ray.xy),0.0);
    cloud *= 1.0+distant*(0.25+0.49*glare);
    cloud += vec3(0.16,0.26,0.40)*glare*exp(-below*4.5)*(0.60);
    float sky = smoothstep(-0.015,0.103,-ray.z);
    vec3 air = blue*(0.19+0.93*exp(-16.0*abs(ray.z))) + vec3(0.034,0.047,0.095);
    air += vec3(0.27,0.49,0.64)*(0.65*exp(-8.0*moon)+0.26*glare*exp(-abs(ray.z)*6.0));
    vec3 centre = normalize(CornerRay+0.5*(AcrossRay+DownRay));
    vec3 screen = ray / max(dot(centre,ray),0.01) - source / max(dot(centre,source),0.01);
    float disc = 1.0-smoothstep(0.054,0.058,length(screen));
    air += vec3(0.91,1.0,1.0)*disc*(0.96+0.12*field(ray.yz*2.7));
    vec3 pearl = vec3(0.45,0.58,0.75)+vec3(0.55,0.29,0.12)*exp(-5.0*abs(ray.z));
    air = mix(air,pearl,Sky.x);
    cloud += Sky.x*vec3(0.086,0.106,0.12)*smoothstep(0.15,0.42,below);
    cloud += Sky.x*vec3(0.23,0.23,0.22)*(0.41+exp(-3.1*below));
    return mix(air,cloud,sky)+points*(1.0-Sky.x)*(1.0-sky)*smoothstep(0.051,0.054,moon);
}

// Use the very tiles he walks over. Continue the centre strip to the lip and repeat the ashlar at the sides.
uniform sampler2D Paving;
uniform vec4 Pave, Walker;
vec3 landing(vec3 ray) {
    vec2 foot = Eye.xy - ray.xy*Eye.z/min(ray.z,-0.0001);
    vec2 p = foot-vec2(34.0,232.0);
    float radius = length(p);
    vec2 repeatAt = vec2(abs(foot.x),144.0+mod(foot.y,32.0));
    if (repeatAt.x>45.0) repeatAt.x = 24.0+mod(repeatAt.x-24.0,16.0);
    repeatAt.x *= sign(foot.x);
    if (foot.y>232.0 && abs(foot.x)<24.0) repeatAt.x = 29.0+mod(foot.x,16.0);
    vec2 uv = Pave.xy+repeatAt-0.5;
    uv = floor(uv)+0.5+smoothstep(vec2(0.30),vec2(0.70),fract(uv));
    vec3 tiles = texture2D(Paving,uv*Pave.zw).rgb;
    float grain = texture2D(Noise,foot*0.031).r;
    float fleck = texture2D(Noise,foot*0.083).g;
    vec3 colour = tiles*vec3(0.59,0.62,0.65)*(0.92+0.13*grain+0.07*fleck);
    float spill = exp(-0.085*abs(radius-43.0));
    float warm = 0.94+0.06*sin(Sky.z*0.11);
    colour += vec3(0.105,0.051,0.023)*warm*spill*smoothstep(185.0,223.0,foot.y);
    if (radius < 53.0) {
        // A course of wedge stones surrounds the well, broken on the north where the runner ends.
        float a = atan(p.y,-p.x);
        float spoke = fract(36.0*a/6.2831853);
        float top = smoothstep(0.0,0.075,min(spoke,1.0-spoke));
        vec3 stone = vec3(0.235,0.238,0.26)*(0.49+0.54*top)*(0.71+0.38*grain+0.20*fleck);
        stone += vec3(0.32,0.15,0.061)*warm*spill;
        if (p.y>0.0 || abs(foot.x)>20.0) colour = stone*(0.62+0.38*smoothstep(0.0,1.2,53.0-radius));
    }
    if (radius < 46.0 && (p.y>0.0 || abs(foot.x)>20.0)) {
        // Intersect the inner wall and each of the top treads of the same 36-step spiral.
        vec2 down = ray.xy/max(0.0001,-ray.z);
        float speed = max(dot(down,down),0.0001), along = dot(p,down);
        float deep = (sqrt(max(0.0,along*along+speed*(46.0*46.0-dot(p,p))))-along)/speed;
        vec2 wall = p+deep*down;
        float row = floor(deep/6.0);
        vec2 block = fract(vec2(atan(wall.y,wall.x)*5.72958+0.5*row,deep/6.0));
        float joint = smoothstep(0.0,0.10,min(min(block.x,1.0-block.x),min(block.y,1.0-block.y)));
        colour = vec3(0.40,0.18,0.076)*exp(-deep*0.041)*warm*(0.40+0.63*joint)*(0.62+0.64*grain);
        for (int i=0;i<17;i++) {
            float depth = 2.5*float(i+1);
            if (depth>deep) break;
            vec2 here = p+down*depth;
            float tread = atan(here.y,-here.x)*5.72958;
            if (length(here)<21.0 || tread>float(i+1)) continue;
            if (tread<0.0) {
                // A vertical riser connects the first tread to the carpet.
                if (i==0 && p.x < -21.0 && p.y>0.0) colour = vec3(0.35,0.17,0.082)*warm*(0.6+0.5*grain);
                break;
            }
            float edge = fract(tread);
            float bevel = smoothstep(0.0,0.095,min(edge,1.0-edge));
            float worn = (0.61+0.32*grain+0.21*fleck)*(0.46+0.54*bevel);
            colour = (vec3(0.21,0.20,0.25)+vec3(0.60,0.27,0.059)*warm)*worn*exp(-depth*0.055);
            break;
        }
    }
    // A breath of the cloud glimpsed below, drifting over the last few stones.
    float t = Sky.z/60.0;
    vec2 air = vec2(foot.x-16.0*t,foot.y+2.0*t);
    float curl = field(air/211.0);
    float mist = smoothstep(0.43,0.76,curl)*exp(-abs(p.y-14.0+12.0*sin(air.x*0.065))*0.063);
    colour += vec3(0.19,0.28,0.43)*mist;
    vec2 shoe = foot-(Walker.xy-ray.xy*Walker.z/min(ray.z,-0.0001));
    vec2 away = -normalize(RoofMoon.xy);
    float along = dot(away,shoe);
    float lateral = dot(vec2(-away.y,away.x),shoe);
    float penumbra = smoothstep(-3.0,4.0,along)*(1.0-smoothstep(20.0,33.0,along));
    penumbra *= exp(-lateral*lateral/(19.0+0.81*max(0.0,along)));
    colour *= 1.0-Walker.w*(0.51*exp(-dot(shoe,shoe)*0.024)+0.32*penumbra);
    return colour;
}

uniform vec2 RoofScreen;
uniform vec4 Course;
#ifndef FULL
uniform float CloudsOnly;
#endif

// The joints and the worn edge of a slate follow the courses of the castle, even on a tapering roof.
vec3 masonry(vec3 colour, vec2 uv) {
    if (uv.x<2000.0) return colour;
    float surface = floor(uv.x/4000.0+0.5);
    uv.x -= 4000.0*surface;
    float grit = texture2D(Noise,uv*0.040).r;
    float chips = texture2D(Noise,uv*0.087).g;
    if (surface>2.5) return colour*(0.78+0.26*grit+0.16*chips);
    bool slate = surface>1.5;
    vec2 size = slate ? vec2(10.0,5.0) : Course.xy;
    vec2 q = vec2(uv.x,-uv.y)/size;
    q.x += 0.5*mod(floor(q.y),2.0);
    float own = fract(dot(floor(q),vec2(0.351,0.719)));
    vec2 within = fract(q);
    vec2 edge = min(within,1.0-within)*size;
    float joint = min(edge.x,edge.y)+(chips-0.5)*0.46;
    float width = slate ? 0.67 : Course.z;
    float top = 1.0-smoothstep(0.1,width+0.45,within.y*size.y);
    float lower = 1.0-smoothstep(0.07,width,(1.0-within.y)*size.y);
    float shade = 0.57+0.43*smoothstep(0.0,width,joint);
    shade *= 1.0 + (slate ? lower*0.72-top*0.36 : top*0.57-lower*0.28);
    float variation = 1.0+Course.w*1.6*(own-0.5)+0.26*(grit-0.5)+0.10*(chips-0.5);
    return colour*(shade*variation) + vec3(0.043,0.068,0.094)*top*shade;
}

void main() {
    if (Roof.z > 2.5) {
        gl_FragColor = vec4(0.8*landing(normalize(CornerRay+AcrossRay*place.x+DownRay*place.y)),1.0);
        return;
    }

    if (Roof.z > 1.5) {
        float d = length(place-0.5);
        gl_FragColor = vec4(vec3(0.47,0.11,0.76)*exp(-9.0*d)*Roof.x,0.0);
        return;
    }
    vec2 screen = Roof.z > 0.5 ? gl_FragCoord.xy*RoofScreen : place;
    vec3 ray = normalize(CornerRay+AcrossRay*screen.x+DownRay*screen.y);
    vec2 p = ray.xy/(1.0-ray.z);
    vec3 blue = mix(vec3(0.115,0.217,0.378),vec3(0.212,0.110,0.296),Roof.y);
    blue = mix(blue,vec3(0.38,0.54,0.71),Sky.x);
    if (Sky.y>0.001 && ray.z<0.0) {
        vec2 drift = (Eye.xy+ray.xy*((Eye.z+302.0)/max(-ray.z,0.05))-vec2(-490.0,66.0))/273.0;
        blue += vec3(0.13,0.20,0.24)*Sky.y*exp(-dot(drift,drift));
    }
    if (Roof.z > 0.5) {
        // Stop the ray where it meets the stone. The near side of a cloud can pass in front of the tower.
        float z = (tint.a-1.0)*280.0-110.0;
        gl_FragColor = vec4(passing(masonry(tint.rgb,place)*(1.0+0.64*Sky.x-0.32*Roof.y),ray,z,blue)*0.8,smoothstep(-345.0,-238.0,z));
        return;
    }
#ifndef FULL
    // A downward ray in play misses both the horizon and the opening in the cloud.
    if (CloudsOnly > 0.5 || (ray.z < -0.46 && Roof.x == 0.0 && Sky.x == 0.0)) {
        gl_FragColor = vec4(passing(blue*0.38,ray,-405.0,blue)*(0.8*Sky.w),1.0);
        return;
    }
#endif
    vec3 points = night_stars(p,Sky.z);
    gl_FragColor = vec4(storm(ray,points,blue)*(0.8*Sky.w),1.0);
}
)";
}  // namespace beyond
