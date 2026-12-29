#include "app/model_workshop.h"

#include <algorithm>
#include <cmath>

#include "library/engine.h"
#include "script/struct.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

// The inspection view needs to work at any angle, including while the
// artist is still moving faces. Rasterise only when it actually changes.
// The last triangle at each pixel also tells us the visible triangle count.
struct Sample {
    double depth = -1e6;
    size_t face = 0;
};

struct Projection {
    Vector right, down, toward;
    Vector operator()(Vector p) const { return {dot(p,right), dot(p,down), dot(p,toward)}; }
};

uint32_t lit(const ModelFiles::Paint& ink, Vector normal, Vector at) {
    const auto light = unit({-.45, -.78, .65});
    const double shine = std::pow(std::max(0., dot(normal, unit(light + Vector{0,0,1}))), 24.);
    const bool metal = ink.matter == Matter::kGold || ink.matter == Matter::kIron || ink.matter == Matter::kSteel;
    const double grain = ink.matter == Matter::kWood ? .045 * std::sin(12 * at.y + std::sin(at.x)) : 0;
    const double diffuse = .65 + .42 * dot(normal,light) + grain;
    const uint32_t base = ink.tones[ink.patch < 0 ? 0 : 1];
    uint32_t result = 0;
    for (int i = 0; i < 3; i++) {
        const double channel = (base >> (16-8*i)) & 255;
        const double value = channel * diffuse + (metal ? 150 : 28) * shine;
        result |= static_cast<uint32_t>(std::clamp(value,0.,255.)) << (8*i);
    }
    return result;
}

struct Preview {
    int width, height;
    Pixels pixels;
    std::vector<Sample> samples;
    std::vector<bool> visible;
    bool measuring = false;
    double coverage = 0;
    Vector centre;
    double scale = 1, ground = 0;

    Preview(int w, int h) : width(w), height(h), pixels{w,h,std::vector<uint8_t>(static_cast<size_t>(w*h*4))},
                            samples(static_cast<size_t>(w*h)) {}

    void colour(size_t index, uint32_t rgb) {
        for (size_t c = 0; c < 3; c++) pixels.rgba[4*index+c] = static_cast<uint8_t>(rgb >> (8*c));
        pixels.rgba[4*index+3] = 255;
    }

    void triangle(const ModelFiles::Face& face, const Vector (&p)[4], const Vector (&n)[4], int a, int b, int c) {
        const auto start = p[a], u = p[b]-start, v = p[c]-start;
        const double area = u.x*v.y - u.y*v.x;
        if (std::abs(area) < 1e-8) return;
        const int x0 = std::max(0,static_cast<int>(std::min({start.x,p[b].x,p[c].x})));
        const int y0 = std::max(0,static_cast<int>(std::min({start.y,p[b].y,p[c].y})));
        const int x1 = std::min(width-1,static_cast<int>(std::max({start.x,p[b].x,p[c].x})));
        const int y1 = std::min(height-1,static_cast<int>(std::max({start.y,p[b].y,p[c].y})));
        visible.push_back(false);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            const double dx = x+.5-start.x, dy = y+.5-start.y;
            const double s = (dx*v.y-dy*v.x)/area, t = (dy*u.x-dx*u.y)/area;
            if (s < 0 || t < 0 || s+t > 1) continue;
            const size_t index = static_cast<size_t>(y*width+x);
            const double z = start.z+s*u.z+t*v.z;
            if (samples[index].depth >= z) continue;
            samples[index] = {z,visible.size()-1};
            if (measuring) continue;
            const Vector normal = unit(n[a]*(1-s-t)+n[b]*s+n[c]*t);
            const auto& points = face.points;
            const Vector at = points[a].place()*(1-s-t)+points[b].place()*s+points[c].place()*t;
            colour(index,lit(ModelFiles::paint(face.paint),normal,at));
        }
    }

    int draw(const ModelFiles::Model& model, ModelFiles::Name name, double angle, bool fine) {
        std::fill(samples.begin(), samples.end(), Sample{});
        visible.clear();
        visible.push_back(false);  // Index zero is the background.
        const auto use = [&](const ModelFiles::Part& part) {
            if (name == ModelFiles::kPot) return model.part("body",fine) == &part;
            if (name == ModelFiles::kSign) return model.part("fruit",fine) == &part;
            const auto base = part.name.substr(0,part.name.find('.'));
            return model.part(base,fine) == &part;
        };
        const double x = std::cos(angle), y = std::sin(angle), up = .38, flat = std::sqrt(1-up*up);
        const Projection project{{x,-y,0},{up*y,up*x,-flat},{flat*y,flat*x,up}};
        Vector low{1024,1024,1024}, high{-1024,-1024,-1024};
        for (const auto& part : model.parts) if (use(part)) for (const auto& face : part.faces) for (const auto& point : face.points) {
            const auto p = project(part.pivot+point.place());
            low = {std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
            high = {std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
        }
        centre = (low+high)*.5;
        scale = std::min({width*.405/std::max(1.,high.x-low.x),width*.021,height*.58/std::max(24.,high.y-low.y)});
        ground = height*.51 + std::max(10.,high.y-low.y)*scale*.46;
        if (!measuring) for (int j = 0; j < height; j++) for (int i = 0; i < width; i++) {
            const double dx = i/static_cast<double>(width)-.34, dy = (j-ground)/height;
            const double shade = std::exp(-11*dx*dx-5*dy*dy) * (1-.95*std::exp(-55*dx*dx-500*dy*dy));
            const auto level = static_cast<uint32_t>(16+37*shade);
            colour(static_cast<size_t>(j*width+i),level*0x010101+0x100904);
        }
        for (const auto& part : model.parts) if (use(part)) for (const auto& face : part.faces) {
            Vector p[4], n[4];
            for (int i=0; i<4; i++) {
                p[i]=(project(part.pivot+face.points[i].place())-centre)*scale+Vector{width*.34,height*.51,0};
                n[i]=project(face.points[i].normal());
            }
            triangle(face,p,n,0,1,2);
            triangle(face,p,n,2,1,3);
        }
        int area = 0;
        for (const auto& sample : samples) if (sample.face) {
            visible[sample.face] = true;
            area++;
        }
        coverage = area / (scale * scale);
        return static_cast<int>(std::count(visible.begin(), visible.end(), true));
    }

    int budget(const ModelFiles::Model& original, ModelFiles::Name name, double angle, bool fine) {
        measuring = true;
        const int seen = draw(original, name, angle, fine);
        measuring = false;
        const int rule = coverage < 300 ? (fine ? 500 : 160) : static_cast<int>(coverage * (fine ? 2.5 : .5));
        const int baseline = std::max(rule, seen);
        return baseline + baseline / 10;
    }
};

}  // namespace

void ModelWorkshop::draw(Engine& engine, int width, int height) {
    if (!active_ || width < 4 || height < 4) return;
    auto& g = engine.drawing.graphics;
    auto& globals = engine.scripts.globals();
    const auto settings = g.settings();
    if (dirty_ || width != width_ || height != height_ || !texture_) {
        width_ = width;
        height_ = height;
        const double ratio = std::min(1.,960. / std::max(width / 2,height));
        Preview image(static_cast<int>(width*.5*ratio),static_cast<int>(height*ratio));
        // Both models get the same eye and detail level. Measure the packed
        // model first so a save cannot move its own limit.
        const int budget = image.budget(original_, name_, angle_, fine_);
        const int seen = image.draw(ModelFiles::get(name_), name_, angle_, fine_);
        const auto count = title_ + "    " + std::to_string(seen) + " of " + std::to_string(budget) + " visible triangles";
        globals.set("NovaWorkshopLine", line_.empty() ? count : line_);
        globals.set("NovaWorkshopWarning", !line_.empty() || seen > budget ? 1 : 0);
        globals.set("NovaWorkshopScale",image.scale / ratio);
        globals.set("NovaWorkshopFloor",image.ground / ratio);
        globals.set("NovaWorkshopWidth",width);
        globals.set("NovaWorkshopHeight",height);
        if (texture_) g.remove_texture(texture_);
        texture_ = g.add_texture(image.pixels);
        dirty_ = false;
    }
    g.set_view(0,0,static_cast<float>(width),static_cast<float>(height),{0,0,width,height});
    g.set_shader(-1);
    g.set_blending(false);
    g.set_filter(true);
    put_picture(g,texture_,{static_cast<float>(width/2),0,static_cast<float>(width),static_cast<float>(height)});
    g.set_settings(settings);
    const int labels = engine.scripts.find_function("NovaWorkshop_Labels");
    if (labels >= 0) engine.passage.cover(Value::reference(Thing::kScript,labels),width,height);
}

}  // namespace beyond
