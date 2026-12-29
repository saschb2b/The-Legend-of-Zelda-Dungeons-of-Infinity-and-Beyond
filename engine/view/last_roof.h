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
    using Point = TiltedCamera::Position;
    using Projected = TiltedCamera::Projected;
    // A block shares its eight positions between six faces, but each face has its own light and joints.
    struct Ink {
        uint32_t colour;
        float u, v;
    };
    struct Face {
        unsigned at[4];
        Ink ink[4];
        double layer;
    };
    struct Paint {
        double light, alpha, along, angle;
        int rgb;
        bool round, level;
    };
    struct Visible {
        double depth;
        unsigned index, bin = 0;
    };
    // Build in each tower's own coordinates before the game places the room.
    struct Part {
        size_t first, face;
        double x, y;
        Point low{}, high{};
    };
    struct Batch {
        std::vector<Part> parts;
        std::vector<Face> faces;
        std::vector<Paint> paints;  // only consulted where the near plane cuts a face
        std::vector<Vertex> picture;
        std::vector<unsigned> order;
        size_t end = 0;

        void draw(Graphics& graphics) const {
            const int texture = graphics.plain().texture;
            // Leave room for earlier quads in the same 16-bit index range.
            constexpr size_t kBatch = Graphics::kMostQuads / 8;
            for (size_t i = 0; i < picture.size();) {
                const int quads = static_cast<int>(std::min<size_t>((picture.size()-i)/4, kBatch));
                std::copy_n(picture.data()+i, 4*quads, graphics.quads(quads, texture));
                i += 4*static_cast<size_t>(quads);
            }
        }
    };
    const TiltedCamera& camera;
    double middle = 0, row = 0;
    const bool fight;
    std::vector<Point> points;
    std::vector<Projected> projected;
    Batch towers, floor, rim;
    Batch* building = nullptr;
    size_t spires = 0;
    int piece = -5;  // storage first, then the stones from zero onwards
    static constexpr int kPieces = 11;
    bool placed = false, towers_placed = false;
    enum Detail { kNone, kSides, kWholeRoof };
    Detail last = kNone;
    TiltedCamera previous;
    bool seen = false;
    std::vector<Visible> visible;
    std::vector<unsigned> rank;
    std::vector<Vertex> cut;
    double base_z = 0;
    double turn = 0, scale = 1, layer = 0;
    static constexpr double kCircle = 6.28318530718;
    static constexpr int kStone = 0x48547a, kRim = 0x758cb0, kRoof = 0x253976, kWindow = 0xffb560;
    static constexpr double kNear = 8;

    void begin(Batch& batch) {
        building = &batch;
    }
    void end() { building->end = points.size(); }
    unsigned position(Point p) {
        // Only neighbours share a block or a ring. A short search keeps the indices local.
        Part& part = building->parts.back();
        const size_t first = std::max(part.first, points.size() > 12 ? points.size()-12 : 0);
        for (size_t i = points.size(); i > first; --i) {
            const Point q = points[i-1];
            if (q.x == p.x && q.y == p.y && q.z == p.z) return static_cast<unsigned>(i-1);
        }
        if (points.size() == part.first) part.low = part.high = p;
        else {
            part.low = {std::min(p.x,part.low.x),std::min(p.y,part.low.y),std::min(p.z,part.low.z)};
            part.high = {std::max(p.x,part.high.x),std::max(p.y,part.high.y),std::max(p.z,part.high.z)};
        }
        points.push_back(p);
        return static_cast<unsigned>(points.size()-1);
    }
    void at(double x, double y, double z, double size = 1) {
        building->parts.push_back({points.size(),building->faces.size(),x,y});
        base_z = z;
        turn = 0;
        scale = size;
        layer = 0;
    }
    Point local_point(Point p) const {
        const double x = p.x, z = p.z;
        return {scale*(x*std::cos(turn)-p.y*std::sin(turn)),scale*(p.y*std::cos(turn)+x*std::sin(turn)),base_z+z*scale};
    }
    Ink ink(Point p, const Paint& paint, const Part& part) const {
        const double haze = std::clamp((-p.z-105)*0.0028,0.0,0.64);
        const auto byte = [](double n) { return static_cast<uint32_t>(std::clamp(n,0.0,255.0)); };
        const auto channel = [&](int shift, double air) { return byte(((paint.rgb >> shift)&255)*paint.light*(1-haze)+air*haze); };
        const uint32_t colour = channel(16,fight?68:31) | channel(8,fight?38:56)<<8 | channel(0,100)<<16 | byte(std::min(paint.alpha,(p.z+390)/280)*255)<<24;
        const int rgb = paint.rgb;
        if (rgb != kStone && rgb != kRoof && rgb != kRim) return {colour,0,0};
        const double angle = paint.angle;
        const double along = paint.round ? paint.along + p.y*std::cos(angle) - p.x*std::sin(angle) : p.x+p.y+part.x+part.y;
        const double u = (rgb == kRoof ? 8000 : rgb == kStone ? 4000 : 12000) + along;
        return {colour,static_cast<float>(u),static_cast<float>(p.z + (paint.level ? p.y+part.y : 0))};
    }
    void face(Point a, Point b, Point c, Point d, int rgb, double light, double alpha = 1, double radius = 0, double angle = 0) {
        const Paint paint{light,alpha,angle*radius*scale,angle,rgb,radius > 0,a.z == b.z && a.z == c.z};
        Face stone;
        stone.layer = layer;
        int i = 0;
        for (Point local : {a,b,c,d}) {
            const Point p = local_point(local);
            stone.at[i] = position(p);
            stone.ink[i++] = ink(p,paint,building->parts.back());
        }
        building->faces.push_back(stone);
        building->paints.push_back(paint);
    }

    // Only the pavement uses screen coordinates instead of a course of masonry.
    Vertex vertex(const Projected& v, Ink paint, const Point& p, bool paving) const {
        if (!paving) return {v.x,v.y,paint.colour,paint.u,paint.v};
        const auto view = camera.project(p.x,p.y,p.z);
        return {v.x,v.y,paint.colour,static_cast<float>(view.x/camera.width()),static_cast<float>(view.y/camera.height())};
    }

    template<class P>
    static bool back(const P& a, const P& b, const P& c) {
        return (b.x-a.x)*(c.y-a.y) < (c.x-a.x)*(b.y-a.y);
    }

    // Clipping can leave a pentagon. Its extra triangle follows the quad at the same depth.
    void clip(const Batch& batch, const Part& part, unsigned index, double depth) {
        const Face& f = batch.faces[index];
        unsigned from = f.at[3];
        Vertex v[5];
        int n = 0;
        for (int i=0; i<4; ++i) {
            const unsigned to = f.at[i];
            const double before = projected[from].depth, after = projected[to].depth;
            if ((before < kNear) != (after < kNear)) {
                const Point a = points[from], b = points[to];
                const double t = (kNear-before)/(after-before);
                const Point p{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
                const auto view = camera.project(p.x,p.y,p.z);
                const Paint& paint = batch.paints[index];
                const Point local{p.x-(middle+part.x),p.y-(row+part.y),p.z};
                v[n++] = vertex({kNear,static_cast<float>(view.x),static_cast<float>(view.y),0},ink(local,paint,part),p,&batch==&floor);
            }
            if (after >= kNear) v[n++] = vertex(projected[to],f.ink[i],points[to],&batch==&floor);
            from = to;
        }
        if (n < 3 || back(v[0],v[1],v[2])) return;
        const auto add = [&](int b, int c, int d) {
            visible.push_back({depth,static_cast<unsigned>(batch.faces.size()+cut.size()/4)});
            cut.insert(cut.end(),{v[0],v[b],v[c],v[d]});
        };
        add(1,2,n == 3 ? 2 : 3);
        if (n == 5) add(3,4,4);
    }

    // A turn may move thousands of faces past each other. Scatter them into narrow
    // ranges first, in building order. Only neighbours in one range can still cross.
    // Keep the full depth for that comparison, including the original order at ties.
    void sort_depths(std::vector<unsigned>& order) {
        constexpr unsigned kBins = 4096;
        unsigned ends[kBins]{};
        double near = visible.front().depth, far = near;
        for (const auto& face : visible) {
            near = std::min(near,face.depth);
            far = std::max(far,face.depth);
        }
        const double per = (kBins-1) / std::max(1.0,far-near);
        for (auto& face : visible) {
            face.bin = static_cast<unsigned>((far-face.depth)*per);
            ++ends[face.bin];
        }
        unsigned start = 0;
        for (unsigned& count : ends) {
            const unsigned next = start+count;
            count = start;
            start = next;
        }
        for (unsigned i=0; i<visible.size(); ++i) order[ends[visible[i].bin]++] = i;
        for (unsigned i=1; i<order.size(); ++i) {
            const unsigned index = order[i];
            unsigned j = i;
            while (j && visible[order[j-1]].depth < visible[index].depth) {
                order[j] = order[j-1];
                --j;
            }
            order[j] = index;
        }
    }

    // A tower entirely on the far side of a screen edge needs no vertices.
    // The test is only valid for a straight projection, in front of the near plane.
    bool outside(const Part& part) const {
        if (camera.leaning().most() > 0) return false;
        unsigned edges = 31;
        for (int i=0; i<8 && edges; ++i) {
            const Point p{i&1 ? part.low.x : part.high.x,i&2 ? part.low.y : part.high.y,i&4 ? part.low.z : part.high.z};
            Projected corner;
            camera.project_corners(&p,&corner,1,kNear);
            edges &= corner.outside;
        }
        return edges != 0;
    }

    void collect(Batch& batch, size_t part, size_t limit) {
        const auto& group = batch.parts[part];
        const bool more = part+1 < batch.parts.size();
        const size_t until = more ? batch.parts[part+1].first : batch.end;
        const size_t count = more ? batch.parts[part+1].face : batch.faces.size();
        if (group.face >= limit || outside(group)) return;
        camera.project_corners(points.data()+group.first,projected.data()+group.first,until-group.first,kNear);
        for (unsigned i=static_cast<unsigned>(group.face); i<count; ++i) {
            const Face& f = batch.faces[i];
            const auto& a = projected[f.at[0]];
            const auto& b = projected[f.at[1]];
            const auto& c = projected[f.at[2]];
            const auto& d = projected[f.at[3]];
            if (a.outside & b.outside & c.outside & d.outside) continue;
            const double depth = a.depth+b.depth+c.depth+d.depth-f.layer;
            if ((a.outside | b.outside | c.outside | d.outside) & 16) clip(batch,group,i,depth);
            else if (!back(a,b,c)) visible.push_back({depth,i});
        }
    }

    void show(Batch& batch, size_t limit) {
        visible.clear();
        cut.clear();
        for (size_t i=0; i<batch.parts.size(); ++i) collect(batch,i,limit);
        auto& order = batch.order;
        const auto earlier = [&](unsigned a, unsigned b) {
            return visible[a].depth == visible[b].depth ? a < b : visible[a].depth > visible[b].depth;
        };
        if (order.size() != visible.size()) {
            order.resize(visible.size());
            for (unsigned i=0; i<order.size(); ++i) order[i] = i;
        }
        if (&batch != &floor && !std::is_sorted(order.begin(),order.end(),earlier)) {
            if (order.size() > 512) sort_depths(order);
            else std::sort(order.begin(),order.end(),earlier);
        }
        batch.picture.resize(order.size()*4);
        // Walk the stones in building order so neighbouring faces still find their
        // shared positions in cache. Write each quad into its place in the picture.
        rank.resize(order.size());
        for (unsigned i=0; i<order.size(); ++i) rank[order[i]] = i;
        for (unsigned i=0; i<visible.size(); ++i) {
            Vertex* out = batch.picture.data() + rank[i]*4;
            const unsigned index = visible[i].index;
            if (index >= batch.faces.size()) {
                std::copy_n(cut.data()+(index-batch.faces.size())*4,4,out);
            } else {
                const Face& f = batch.faces[index];
                if (&batch == &floor) {
                    for (int j=0; j<4; ++j) out[j] = vertex(projected[f.at[j]],f.ink[j],points[f.at[j]],true);
                } else {
                    for (int j=0; j<4; ++j) {
                        const auto& v = projected[f.at[j]];
                        const auto& dye = f.ink[j];
                        out[j] = {v.x,v.y,dye.colour,dye.u,dye.v};
                    }
                }
            }
        }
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

    void landing() {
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

    void bridge() {
        at(0,0,0);
        for(int i=0;i<21;i++) {
            double air=std::clamp((21-i)/7.0,0.0,1.0);
            for(int j=fight ? -2 : -5;j<=(fight ? 2 : 5);j++) box(0,j*42,-16*(i+1),fight?191:143,42,16,kStone,0.48+0.1*chance(i,j,7),air);
        }
    }

    void flank(int side) {
        for (int i=fight ? -1 : -2; i<(fight ? 1 : 2); ++i) arch(side, fight ? 95 : 72, i*80+40);
        for(int i=fight ? -1 : -2;i<=(fight ? 1 : 2);i++) {
            at(side*(fight?95:72),i*80,-5);
            for(int j=0;j<5;j++) box(side*(4+j*1.8),0,-10*(j+1),12+2*j,21+j*1.5,9.6,kStone,0.67-0.068*j);
            box(side*11,0,-87,23,27,6,kRim,0.77);
            box(side*11,0,-81,22,25,26,kStone,0.82);
            for(int j=0;j<9;j++) round(side*13,0,-115-j*30,11,11,30,kStone,0.72,1-j*0.095);
        }
    }

    void prepare(Detail detail) {
        if (seen && last == detail && previous.same_projection(camera)) return;
        if (detail != kNone && !towers_placed) {
            while (piece < kPieces) build();
            place(towers);
            towers_placed = true;
        }
        if (detail == kWholeRoof) show(towers,towers.faces.size());
        if (detail == kSides) show(towers,spires);
        if (!fight) {
            show(floor,floor.faces.size());
            show(rim,rim.faces.size());
        }
        previous = camera;
        last = detail;
        seen = true;
    }

public:
    LastRoof(const TiltedCamera& eye, bool boss) : camera(eye), fight(boss) {
        if (!fight) {
            begin(floor);
            at(0,218,0);
            for (int i=0; i<36; i++) {
                const auto edge = [&](int j) { return Point{117*std::cos(kCircle*j/36),117*std::sin(kCircle*j/36),0}; };
                face(edge(i),edge(i+1),{0,0,0},{0,0,0},kStone,1);
            }
            end();
            begin(rim);
            at(0,218,0);
            for (int i=0;i<26;i++) {
                turn = kCircle*i/26;
                if (std::cos(turn)<-0.74) continue;
                box(0,115,0,16,14,2.2,kStone,1.23);
                box(0,115,2.2,14,12,5.2,kStone,1.48);
                box(0,115,7.4,14,12,4.7,kStone,1.31);
                box(0,115,12.1,15,13,1.45,kRim,0.86);
            }
            end();
            projected.resize(points.size());
        }
    }
    // One part per picture on the floor below, then prepare the crown on the way to it.
    // A jump straight to either room finishes what is missing on first use.
    void build() {
        if (piece == kPieces) return;
        switch (piece++) {
            // Spread the allocations as well. A debug allocator can touch every page.
            case -5: points.reserve(50000); return;
            case -4: projected.reserve(50000); return;
            case -3: towers.faces.reserve(34000); return;
            case -2: towers.paints.reserve(34000); return;
            case -1:
                visible.reserve(17000);
                towers.order.reserve(17000);
                towers.picture.reserve(68000);
                return;
            case 0:
                begin(towers);
                spire(fight ? -248 : -197,-76,fight ? -171 : -120,1.22,true);
                break;
            case 1: spire(224,50,-143,1.12,false); spires = towers.faces.size(); break;
            case 2: spire(365,-408,-110,1.85,false); break;
            case 3: spire(-310,-457,-70,1.31,false); break;
            case 4: if (fight) lower_way(); else keep(); break;
            case 5: if (fight) spire(-89,-103,-14,0.84,false); else spire(0,-310,163,2.22,true,true); break;
            case 6: if (fight) spire(89,-103,-14,0.84,false); else spire(-96,-278,59,1.08,false); break;
            case 7: if (!fight) spire(72,-240,83,1.23,false); break;
            case 8: if (!fight) landing(); bridge(); break;
            case 9: flank(-1); break;
            case 10: flank(1); break;
        }
        end();
        projected.resize(points.size());
    }

    bool fits(const Level::Room& room) const {
        return !placed || (middle == (room.x+room.right())*0.5 && row == (room.y+room.bottom())*0.5);
    }

private:
    void place(Batch& batch) {
        for (size_t i=0; i<batch.parts.size(); ++i) {
            auto& part = batch.parts[i];
            const auto move = [&](Point& p) { p.x += middle+part.x; p.y += row+part.y; };
            move(part.low);
            move(part.high);
            const size_t until = i+1 < batch.parts.size() ? batch.parts[i+1].first : batch.end;
            for (size_t j=part.first; j<until; ++j) move(points[j]);
        }
    }

public:
    void place(const Level::Room& room) {
        if (placed) return;
        middle = (room.x+room.right())*0.5;
        row = (room.y+room.bottom())*0.5;
        place(floor);
        place(rim);
        placed = true;
    }

    void draw(Graphics& graphics, const Frame& frame, const Rectangle& all, float amount, Quality quality) {
        const auto rays=frame.camera.places(1,1);
        const auto put_ray=[&](const char* name,int i) {
            put(graphics,name,{static_cast<float>(rays.at[0][i]),static_cast<float>(rays.at[1][i]),static_cast<float>(rays.at[2][i])});
        };
        put_ray("CornerRay",1);
        put_ray("AcrossRay",2);
        put_ray("DownRay",3);
        put(graphics,"Eye",{static_cast<float>(rays.at[0][0]-middle),static_cast<float>(rays.at[1][0]-row),static_cast<float>(rays.at[2][0])});
        const Atlas& atlas = frame.atlas;
        const Area area = atlas.area(Atlas::kUpper);
        put_texture(graphics, "Paving", frame.flat, Graphics::kFiltered);
        put(graphics, "Pave", {static_cast<float>(middle - atlas.x + area.x), static_cast<float>(row - atlas.y + area.y),
                               1.0f / static_cast<float>(atlas.canvas_width()), 1.0f / static_cast<float>(atlas.canvas_height())});
        for (const Stand& stand : frame.stands) {
            if (!stand.type->hero) continue;
            put(graphics, "Walker", {static_cast<float>(stand.middle + stand.spot.aside - middle),
                                     static_cast<float>(stand.spot.y - row), static_cast<float>(stand.spot.z), stand.there});
            break;
        }
        const WallCourse& course = wall_style(11, WallPart::kAbove).courses[0];
        put(graphics, "Course", {static_cast<float>(course.length), static_cast<float>(course.high*58), static_cast<float>(course.cut.round), static_cast<float>(course.cut.mottled)});
        put(graphics, "RoofMoon", {kRoofMoon.from[0], kRoofMoon.from[1], kRoofMoon.from[2]});
        // Only the approach has distant sheet lightning, never the fight. A single
        // quiet swell in a bank every eight seconds, independent of every actor.
        const float phase = std::fmod(frame.time,480.0f)-96.0f;
        const float pulse = fight ? 0.0f : std::exp(-phase*phase/174.0f);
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
        put(graphics,"Roof",{high,fight?1.0f:0.0f,0});
        put_picture(graphics,graphics.plain().texture,all);
        const Detail detail = is_full(quality) || camera.is_around() ? kWholeRoof : quality == Quality::kLight ? kSides : kNone;
        prepare(detail);
        graphics.set_blend_factors(5,6,1,2);
        put(graphics,"Roof",{high,fight?1.0f:0.0f,1});
        if (detail != kNone) towers.draw(graphics);
        if (!fight) {
            put(graphics,"Roof",{high,0,3});
            floor.draw(graphics);
            put(graphics,"Roof",{high,0,1});
            rim.draw(graphics);
        }
        graphics.set_blend_factors(2,2,1,2);
        if (!fight && high > 0) {
            const auto glass = frame.camera.project(middle-33,row-268,100);
            const float x = static_cast<float>(glass.x), y = static_cast<float>(glass.y), size = static_cast<float>(glass.size*91);
            put(graphics,"Roof",{high,0,2});
            put_picture(graphics,graphics.plain().texture,{x-size,y-size,x+size,y+size});
        }
    }
};
}  // namespace beyond
