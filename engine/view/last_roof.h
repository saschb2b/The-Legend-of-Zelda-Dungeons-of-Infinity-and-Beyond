// Floor 13. The sky and the little forms below the roof go down together before any of the room.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/last_moon.h"
#include "view/look.h"
#include "view/quality.h"
#include "view/rooms.h"
#include "view/stage.h"
#include "view/shader_tools.h"
#include "view/wall_styles.h"

namespace beyond {
class LastRoof {
    struct Point { double x, y, z; };
    struct Face {
        double depth;
        Vertex corners[4];
    };
    const TiltedCamera& camera;
    const double middle, row;
    const bool fight;
    std::vector<Face> faces;
    Point origin{};
    double turn = 0, scale = 1, layer = 0;
    bool pavement = false, clip_spires = false;
    static constexpr double kCircle = 6.28318530718;
    static constexpr int kStone = 0x48547a, kRim = 0x758cb0, kRoof = 0x253976, kWindow = 0xffb560;
    LastRoof(const Frame& frame, const Level::Room& room, bool boss)
        : camera(frame.camera), middle((room.x+room.right())*0.5), row((room.y+room.bottom())*0.5), fight(boss) {}

    void at(double x, double y, double z, double size = 1) {
        origin = {middle+x,row+y,z};
        turn = 0;
        scale = size;
        layer = 0;
    }
    Point world(Point p) const {
        const double x = p.x, z = p.z;
        return {origin.x+scale*(x*std::cos(turn)-p.y*std::sin(turn)),origin.y+scale*(p.y*std::cos(turn)+x*std::sin(turn)),origin.z+z*scale};
    }
    void face(Point a, Point b, Point c, Point d, int rgb, double light, double alpha = 1, double radius = 0, double angle = 0) {
        // A stone which crosses the eye still has a visible part. Clipping a convex quad against one
        // plane can leave a pentagon. Emit the extra triangle with the same depth as the rest of the face.
        constexpr double near = 8;
        Point previous = world(d);
        double before = camera.far_of(previous.x, previous.y, previous.z);
        double depth = 0;
        Vertex corners[5]{};
        int count = 0;
        const auto add = [&](Point p) {
            const auto view = camera.project(p.x,p.y,p.z);
            const double haze = std::clamp((-p.z-105)*0.0028,0.0,0.64);
            const auto byte = [](double n) { return static_cast<uint32_t>(std::clamp(n,0.0,255.0)); };
            const auto channel = [&](int shift, double air) { return byte(((rgb >> shift)&255)*light*(1-haze)+air*haze); };
            const uint32_t colour = channel(16,fight?68:31) | channel(8,fight?38:56)<<8 | channel(0,100)<<16 | byte(std::min(alpha,(p.z+390)/280)*255)<<24;
            double u = view.x/camera.width(), v = view.y/camera.height();
            if (!pavement && (rgb == kStone || rgb == kRoof || rgb == kRim)) {
                // Courses wrap continuously around each shaft. On its sloping crown the slates narrow with each row.
                const double along = radius > 0 ? angle*radius*scale + (p.y-origin.y)*std::cos(angle) - (p.x-origin.x)*std::sin(angle) : p.x+p.y-middle-row;
                u = (rgb == kRoof ? 8000 : rgb == kStone ? 4000 : 12000) + along;
                v = p.z + (a.z == b.z && a.z == c.z ? p.y-row : 0);
            }
            corners[count++] = {static_cast<float>(view.x), static_cast<float>(view.y), colour, static_cast<float>(u), static_cast<float>(v)};
        };
        for (Point local : {a, b, c, d}) {
            const Point current = world(local);
            const double distance = camera.far_of(current.x, current.y, current.z);
            depth += distance;
            if ((distance < near) != (before < near)) {
                const double t = (near - before) / (distance - before);
                add({previous.x + (current.x - previous.x) * t, previous.y + (current.y - previous.y) * t, previous.z + (current.z - previous.z) * t});
            }
            if (distance >= near) add(current);
            previous = current;
            before = distance;
        }
        if (count < 3) return;
        const auto& v = corners;
        if ((v[1].x-v[0].x)*(v[2].y-v[0].y) < (v[2].x-v[0].x)*(v[1].y-v[0].y)) return;
        if (clip_spires) {
            unsigned outside = 15;
            for (int i=0; i<count; ++i) {
                outside &= (v[i].x<0 ? 1u : v[i].x>camera.width() ? 2u : 0u)
                         | (v[i].y<0 ? 4u : v[i].y>camera.height() ? 8u : 0u);
            }
            if (outside) return;
        }
        faces.push_back({depth - layer, {v[0], v[1], v[2], v[count == 3 ? 2 : 3]}});
        if (count == 5) faces.push_back({depth - layer, {v[0], v[3], v[4], v[4]}});
    }
    void box(double x, double y, double z, double w, double length, double h, int colour, double light=1, double alpha=1) {
        const double l=x-w/2,r=x+w/2,n=y-length/2,s=y+length/2,t=z+h;
        face({l,n,t},{r,n,t},{r,s,t},{l,s,t},colour,light,alpha);
        face({l,s,t},{r,s,t},{r,s,z},{l,s,z},colour,0.62*light,alpha);
        face({r,n,t},{l,n,t},{l,n,z},{r,n,z},colour,0.55*light,alpha);
        face({l,n,t},{l,s,t},{l,s,z},{l,n,z},colour,0.82*light,alpha);
        face({r,s,t},{r,n,t},{r,n,z},{r,s,z},colour,0.41*light,alpha);
        face({l,s,z},{r,s,z},{r,n,z},{l,n,z},colour,0.33*light,alpha);
    }
    void round(double x, double y, double z, double base, double top, double height, int colour, double light=1, double alpha=1) {
        constexpr int sides = 28;
        for (int i=0; i<sides; ++i) {
            const double a = kCircle*i/sides, b = kCircle*(i+1)/sides;
            const auto ring = [&](double r, double h, double angle) {return Point{x+r*std::cos(angle),y+r*std::sin(angle),z+h};};
            const double angle = (a+b)/2+turn;
            const double light_angle = std::cos(angle-std::atan2(kRoofMoon.from[1],kRoofMoon.from[0]));
            const double shade = 0.72+0.32*light_angle+0.35*std::pow(std::max(0.0,light_angle),8);
            face(ring(base,0,a),ring(base,0,b),ring(top,height,b),ring(top,height,a),colour,light*shade,alpha,base,angle);
            if (top>0 && (z+height==0 || (height<3 && colour==kRim))) face(ring(top,height,a),ring(top,height,b),{x,y,z+height},{x,y,z+height},colour,light,alpha);
        }
    }

    void spire(double x, double y, double z, double size, bool lamp, bool highest = false) {
        at(x,y,z,size);
        // Long shaft, corbelled gallery and steep slate roof, in the proportions of the keep.
        for(int i=0;i<30;i++) {
            double foot=-13*(i+1);
            if(z+size*foot < -364) break;
            double air=std::clamp((z+size*foot+340)/130,0.0,1.0);
            round(0,0,foot,22,22,13,kStone,0.82+0.07*(i%2),air);
            if(i%5==3) round(0,0,foot,23,23,1.9,kRim,0.84,air);
        }
        round(0,0,-14,22,23,1.3,kRim,0.82);
        round(0,0,-12,22,26,8,kStone);
        round(0,0,-5,26.8,26.8,1.4,kRim,1.14);
        round(0,0,-4,26,26,4,kRim);
        for(int i=0;i<16;i++) {
            const double a=kCircle*i/16;
            turn=a;
            box(0,23,0,5,5,6,kStone,0.89);
            box(0,23,5.7,5.5,5.6,0.9,kRim,0.92);
            box(0,22,-13,3,4,6,kStone,0.85);
            box(0,23,-9,4,5,3,kStone,0.93);
            box(0,24,-6,5,5,1.8,kRim,0.81);
        }
        turn=0;
        round(0,0,0,17,17,13,kStone);
        round(0,0,10,17.1,18.3,1.5,kStone);
        round(0,0,11.5,18.4,20.0,1.6,kRim,0.8);
        const auto slate = [](int i) {
            const double part = i/12.0;
            return 20.0*std::pow(1-part,1.25) + 1.15*std::sin(3.14159*part);
        };
        for(int i=0;i<12;i++) round(0,0,13+5*i,slate(i)+0.4,slate(i+1),5,kRoof,1.07+0.018*i);
        constexpr int gold = 0xe7b56b;
        round(0,0,69,2.1,0.8,5,kRim);
        round(0,0,73,1.2,2.0,1.5,gold);
        round(0,0,74.5,2.0,0.8,1.8,gold);
        round(0,0,76,0.75,0.2,10,gold);
        round(0,0,79,1.2,0.9,0.9,kRim);
        for(int i=0;i<8;i++) {
            turn = i*kCircle/8+(highest?0.69:0);
            bool lit = (lamp && !i) || (!highest && i==6 && size>1.18);
            for (int side : {-1,1}) {
                box(side*3.1,22.4,-39,1.3,3.8,18,kRim,0.73);
                box(side*3.2,22.5,-22,1.7,4.0,1.3,kRim);
                box(side*2.35,22.6,-21,1.4,3.5,2,kStone,1.24);
                box(side*1.35,22.6,-19,1.3,3.5,1.6,kRim,0.86);
            }
            box(0,22.7,-17.5,2.2,3.5,1.2,kRim);
            int window = lit ? (highest?0xe45bff:kWindow) : 0x14162d;
            for(int j=0;j<6;j++) {
                box(0,23.4,-39+j*3,5,2,3,window,lit?1.42:1);
                if (j==2 || j==4) box(0,24.5,-39+j*3,5,1,0.8,kStone,0.6);
            }
            box(0,23.4,-21,3.8,2,2,window,lit?1.42:1);
            box(0,23.4,-19,1.9,2,1.6,window,lit?1.42:1);
            box(0,22.4,-40,7,3,1.4,kRim,0.88);
            box(0,24.3,-38,0.6,3,18,kStone,0.7);
        }
    }

    void keep() {
        at(0,-293,0);
        for(int i=0;i<24;i++) {
            double foot=45-(i+1)*16;
            round(0,0,foot,111,111,16,kStone,0.55+0.07*(i%2),std::clamp((foot+336)/132,0.0,1.0));
        }
        for(int i=0;i<7;i++) round(0,0,45+i*6,110-7*i,103-7*i,6,kRoof);
        for(int i=0;i<24;i++) {
            turn=kCircle*i/24;
            box(0,109,38,14,9,16,kStone,1.1);
            box(0,109,53,15,11,2,kRim,0.89);
            box(0,111,30,9,6,9,kStone,0.9);
            box(0,112,36,12,8,2.5,kRim,0.8);
            box(0,111,12,8,2,16,0x15162c);
        }
        // The far gate spans the whole platform, including the two ends that project past the round keep.
        at(0,-231,0);
        for (int i=0;i<20;i++) {
            box(0,0,-16*(i+1),252,42,16,kStone,0.49+0.07*(i%2));
            for (int side : {-1,1}) box(side*115,19,-16*(i+1),21,13,16,kStone,0.69+0.06*(i%2));
        }
        box(0,0,-5,257,49,5,kRim,0.71);
        spire(0,-310,163,2.22,true,true);
        spire(-96,-278,59,1.08,false);
        spire(72,-240,83,1.23,false);
    }

    // A blind arch in each bay. The springing sits on the neighbouring piers. The wall behind
    // remains solid, a little darker where the projecting voussoirs keep out the moonlight.
    void arch(int side, double x, double y) {
        at(side*x,y,0);
        const auto stone = [&](double dx, double r, double angle) {
            return Point{side*dx, r*std::cos(angle), -81+r*std::sin(angle)};
        };
        const auto front = [&](Point a, Point b, Point c, Point d, int colour, double light) {
            if (side > 0) face(a,b,c,d,colour,light);
            else face(d,c,b,a,colour,light);
        };
        const double light = side > 0 ? 1.0 : 0.75;
        for (int i=0; i<15; ++i) {
            const double a = kCircle*i/30+0.006, b = kCircle*(i+1)/30-0.006;
            const double out = i==7 ? 17 : 14, outer = i==7 ? 42 : 38;
            front(stone(out,outer,a),stone(out,outer,b),stone(out,29,b),stone(out,29,a),kRim,light*(0.66+0.25*chance(i,3,7)));
            front(stone(out,29,a),stone(out,29,b),stone(-1,29,b),stone(-1,29,a),kStone,0.42*light);
            front(stone(out,outer,b),stone(out,outer,a),stone(-1,outer,a),stone(-1,outer,b),kStone,0.93*light);
            front(stone(2,29,a),stone(2,29,b),{side*2.0,0,-81},{side*2.0,0,-81},kStone,0.54*light);
        }
        for (int i=0; i<13; ++i) box(0.0,0,-97-i*16,4,58,16,kStone,light*(0.90+0.11*chance(i,3,16)));
    }

    // From the crown, the bridge he crossed lies a storey below the door.
    void lower_way() {
        at(0,0,-68);
        for (int j=0;j<9;j++) {
            double y = 116+j*42;
            for (int i=0;i<16;i++) box(0,y,-16*(i+1),143,42,16,kStone,0.54+0.07*(i%2));
            layer = 108;
            box(0,y,0,143,42,3,kRim,0.65);
            box(0,y,3,44,42,0.7,0x752f32);
            for (int side : {-1,1}) {
                box(side*69,y,3,5,42,3,kStone,0.9);
                if (j%2 == 0) {
                    box(side*45,y,3,34,32,8,kStone,0.82);
                    box(side*45,y,11,35,33,2,kRim);
                    box(side*45,y,13,16,15,4,0x983733);
                }
            }
            layer = 0;
        }
        at(0,510,-68);
        for (int i=0;i<17;i++) round(0,0,-16*(i+1),119,119,16,kStone,0.66+0.08*(i%2));
        round(0,0,-14,120,123,8,kRim,0.8);
        layer = 330;
        round(0,0,0,119,119,2,kRim,0.61);
        layer = 480;
        round(34,14,2,47,47,2,kRim,0.28);
        for (int i=0;i<26;i++) {
            turn=kCircle*i/26;
            if (std::cos(turn)<-0.74) continue;
            box(0,115,2,14,12,11,kStone,1.18);
            box(0,115,13,15,13,1.6,kRim);
        }
    }

    void above_storm(bool spires_only) {
        clip_spires = spires_only;
        spire(fight ? -248 : -197,-76,fight ? -171 : -120,1.22,true);
        spire(224,50,-143,1.12,false);
        clip_spires = false;
        if (spires_only) return;
        spire(365,-408,-110,1.85,false);
        spire(-310,-457,-70,1.31,false);
        if (fight) {
            lower_way();
            spire(-89,-103,-14,0.84,false);
            spire(89,-103,-14,0.84,false);
        } else {
            keep();
            at(0,218,0);
            for (int i=0;i<21;i++) {
                double air=std::clamp((21-i)/7.0,0.0,1.0);
                round(0,0,-16*(i+1),119,119,16,kStone,0.69+0.09*(i%2),air);
            }
            round(0,0,-33,122,122,6,kRim,0.72);
            round(0,0,-13,120,124,10,kStone,0.93);
            round(0,0,-4,115,117,4,kStone,0.53);
            // The ring of merlons stands on the paving, the narrow windows below it.
            layer = 1280;
            for(int i=0;i<26;i++) {
                turn=kCircle*i/26;
                box(0,116,-16,13,11,16,kStone,0.8);
                box(0,119,-29,7,6,11,kStone,0.97);
                box(0,120,-21,9,9,7,kStone,0.83);
                box(0,120,-15,12,11,2.2,kRim,0.92);
            }
            layer = 0;
            for(int i=0;i<26;i++) {
                turn=kCircle*i/26;
                box(0,119,-98,6,3,33,0x15162c);
            }
        }
        at(0,0,0);
        for(int i=0;i<21;i++) {
            double air=std::clamp((21-i)/7.0,0.0,1.0);
            for(int j=fight ? -2 : -5;j<=(fight ? 2 : 5);j++) box(0,j*42,-16*(i+1),fight?191:143,42,16,kStone,0.48+0.1*chance(i,j,7),air);
        }
        for(int side : {-1,1}) {
            for (int i=fight ? -1 : -2; i<(fight ? 1 : 2); ++i) arch(side, fight ? 95 : 72, i*80+40);
            for(int i=fight ? -1 : -2;i<=(fight ? 1 : 2);i++) {
                at(side*(fight?95:72),i*80,-5);
                for(int j=0;j<5;j++) box(side*(4+j*1.8),0,-10*(j+1),12+2*j,21+j*1.5,9.6,kStone,0.67-0.068*j);
                box(side*11,0,-87,23,27,6,kRim,0.77);
                box(side*11,0,-81,22,25,26,kStone,0.82);
                for(int j=0;j<9;j++) round(side*13,0,-115-j*30,11,11,30,kStone,0.72,1-j*0.095);
            }
        }
    }

public:
    static void draw(Graphics& graphics, const Frame& frame, const RoomModels& rooms, const Rectangle& all, float amount, Quality quality) {
        const RoomModel* room=rooms.current();
        if (!room) return;
        const bool boss=room->index==1;
        LastRoof roof(frame,room->place,boss);
        const auto rays=frame.camera.places(1,1);
        const auto put_ray=[&](const char* name,int i) {
            put(graphics,name,{static_cast<float>(rays.at[0][i]),static_cast<float>(rays.at[1][i]),static_cast<float>(rays.at[2][i])});
        };
        put_ray("CornerRay",1);
        put_ray("AcrossRay",2);
        put_ray("DownRay",3);
        put(graphics,"Eye",{static_cast<float>(rays.at[0][0]-roof.middle),static_cast<float>(rays.at[1][0]-roof.row),static_cast<float>(rays.at[2][0])});
        const Atlas& atlas = frame.atlas;
        const Area area = atlas.area(Atlas::kUpper);
        put_texture(graphics, "Paving", frame.flat, Graphics::kFiltered);
        put(graphics, "Pave", {static_cast<float>(roof.middle - atlas.x + area.x), static_cast<float>(roof.row - atlas.y + area.y),
                               1.0f / static_cast<float>(atlas.canvas_width()), 1.0f / static_cast<float>(atlas.canvas_height())});
        for (const Stand& stand : frame.stands) {
            if (!stand.type->hero) continue;
            put(graphics, "Walker", {static_cast<float>(stand.middle + stand.spot.aside - roof.middle),
                                     static_cast<float>(stand.spot.y - roof.row), static_cast<float>(stand.spot.z), stand.there});
            break;
        }
        const WallCourse& course = wall_style(11, WallPart::kAbove).courses[0];
        put(graphics, "Course", {static_cast<float>(course.length), static_cast<float>(course.high*58), static_cast<float>(course.cut.round), static_cast<float>(course.cut.mottled)});
        put(graphics, "RoofMoon", {kRoofMoon.from[0], kRoofMoon.from[1], kRoofMoon.from[2]});
        // Only the approach has distant sheet lightning, never the fight. A single
        // quiet swell in a bank every eight seconds, independent of every actor.
        const float phase = std::fmod(frame.time,480.0f)-96.0f;
        const float pulse = boss ? 0.0f : std::exp(-phase*phase/174.0f);
        put(graphics,"Sky",{frame.stage.morning,pulse,frame.time,amount});
        const float high = static_cast<float>(std::clamp((frame.camera.away()-495)/300.0,0.0,1.0));
        if (!is_full(quality)) {
            // Rays inside the rectangle are convex combinations of the four corner
            // rays. If all four are steep enough, none can reach the horizon.
            bool below = high == 0 && frame.stage.morning == 0;
            for (int i = 0; i < 4 && below; ++i) {
                const auto ray = [&](int axis) { return rays.at[axis][1] + (i & 1)*rays.at[axis][2] + (i >> 1)*rays.at[axis][3]; };
                below = ray(2) < -0.47 * std::hypot(ray(0),ray(1),ray(2));
            }
            put(graphics,"CloudsOnly",below ? 1.0f : 0.0f);
        }
        put(graphics,"Roof",{high,boss?1.0f:0.0f,0});
        put_picture(graphics,graphics.plain().texture,all);
        // From above most of the masonry lies behind the playable floor. Keep the
        // full silhouette for both flights and the view behind the player at every quality.
        if (quality != Quality::kSmallest || frame.camera.is_around()) {
            const bool sides = quality == Quality::kLight && !frame.camera.is_around();
            roof.above_storm(sides);
        }
        std::stable_sort(roof.faces.begin(),roof.faces.end(),[](const Face& a,const Face& b){return a.depth>b.depth;});
        graphics.set_blend_factors(5,6,1,2);
        put(graphics,"Roof",{high,boss?1.0f:0.0f,1});
        for (const Face& face : roof.faces) std::copy_n(face.corners,4,graphics.quads(1,graphics.plain().texture));
        if (!boss) {
            // Looking into the stair mouth. The tread depths and circular wall are found on each eye ray.
            roof.faces.clear();
            roof.at(0,218,0);
            roof.pavement = true;
            for (int i=0; i<36; i++) {
                const auto edge = [&](int j) { return Point{117*std::cos(kCircle*j/36),117*std::sin(kCircle*j/36),0}; };
                roof.face(edge(i),edge(i+1),{0,0,0},{0,0,0},kStone,1);
            }
            put(graphics,"Roof",{high,0,3});
            for (const Face& face : roof.faces) std::copy_n(face.corners,4,graphics.quads(1,graphics.plain().texture));

            // The pavement must not cut off the inner faces. Build the dressed stones
            // above it as a separate course, leaving the full width of the way clear.
            roof.faces.clear();
            roof.pavement = false;
            for (int i=0;i<26;i++) {
                roof.turn = kCircle*i/26;
                if (std::cos(roof.turn)<-0.74) continue;
                roof.box(0,115,0,16,14,2.2,kStone,1.23);
                roof.box(0,115,2.2,14,12,5.2,kStone,1.48);
                roof.box(0,115,7.4,14,12,4.7,kStone,1.31);
                roof.box(0,115,12.1,15,13,1.45,kRim,0.86);
            }
            std::stable_sort(roof.faces.begin(),roof.faces.end(),[](const Face& a,const Face& b){return a.depth>b.depth;});
            put(graphics,"Roof",{high,0,1});
            for (const Face& face : roof.faces) std::copy_n(face.corners,4,graphics.quads(1,graphics.plain().texture));
        }
        graphics.set_blend_factors(2,2,1,2);
        if (!boss && high > 0) {
            const auto glass = frame.camera.project(roof.middle-33,roof.row-268,100);
            const float x = static_cast<float>(glass.x), y = static_cast<float>(glass.y), size = static_cast<float>(glass.size*91);
            put(graphics,"Roof",{high,0,2});
            put_picture(graphics,graphics.plain().texture,{x-size,y-size,x+size,y+size});
        }
    }
};
}  // namespace beyond
