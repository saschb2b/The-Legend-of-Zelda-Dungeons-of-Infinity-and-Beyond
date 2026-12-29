#include "view/pots.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "view/paint_box.h"
#include "view/model_files.h"
#include "view/props.h"
#include "view/thing_shapes.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

}  // namespace

// Both meshes follow the same closed section. Reject a torn wall or a
// misplaced band before any of the old pot is replaced.
bool check_pot(const ModelFiles::Model& model, std::string& reason) {
    const auto& profile = *model.profile;
    const auto& knots = profile.knots;
    const auto& ball = profile.ball;
    const auto& ring = profile.ring;
    reason = "Keep a round pot 10 to 15 pixels across and 8.4 to 12.6 high, with its foot on the floor.";
    if (knots.front().way != 0 || knots.front().high != 0 || knots.front().wide < 2 ||
        knots.back().way != PotLine::kAll || knots.back().wide != 0 || knots.back().high < .4 ||
        ball.wide != 0 || ball.across < 5 || ball.across > 7.5 || ball.up < 3 || ball.up > 6 ||
        ball.high < 2 || ball.high > 5 || profile.middle < 4 || profile.middle > 6.5 ||
        ring.wide < 2 || ring.wide > 5 || ring.high < 7 || ring.high > 12 ||
        ring.across < .7 || ring.across > 2 || ring.up < .6 || ring.up > 1.5 ||
        ring.high + ring.up < 8.4 || ring.high + ring.up > 12.6) return false;
    const auto close = [](double a, double b) { return std::abs(a - b) < .001; };
    if (!close(knots[4].wide, ball.across) || !close(knots[4].high, ball.high) ||
        !close(knots[13].wide, ring.wide + ring.across) || !close(knots[13].high, ring.high)) return false;
    reason = "The pot needs a closed wall. Keep its rings, paint and simpler mesh together.";
    for (size_t i = 1; i < knots.size(); i++) {
        if ((i <= 16) != (knots[i].high > knots[i - 1].high) || (i + 1 < knots.size() && knots[i].wide < .5)) return false;
    }
    for (int i = 12; i <= 100; i++) {
        const double way = i * .1;
        const auto outer = PotLine::at(profile, way), inner = PotLine::at(profile, PotLine::inside_of(way));
        if (inner.wide >= outer.wide || std::hypot(outer.wide - inner.wide, outer.high - inner.high) < .25) return false;
    }
    for (bool fine : {true, false}) {
        const auto* body = model.part("body", fine);
        const auto* paint = model.part("paint", fine);
        if (!body || !paint || body->faces.empty() || paint->faces.empty() || length(body->pivot) > .001 ||
            length(paint->pivot + Vector{kPotX, kPotY, 0}) > .001) return false;
        using EdgePoint = std::array<int, 3>;
        std::map<std::pair<EdgePoint, EdgePoint>, int> edges;
        for (const auto& face : body->faces) {
            if (face.surface[2] < 0 || face.surface[2] > 4 || face.surface[2] != std::floor(face.surface[2])) return false;
            EdgePoint corners[4];
            for (int i = 0; i < 4; i++) {
                const auto& p = face.points[i];
                if (p.u < 0 || p.u > 1 || p.v < 0 || p.v > PotLine::kAll) return false;
                const double angle = 2 * kPi * p.u;
                const auto at = PotLine::at(profile, p.v);
                if (length(p.place() - Vector{at.wide * std::sin(angle), at.wide * std::cos(angle), at.high}) > .001) return false;
                const auto snap = [](float v) { return static_cast<int>(std::lround(10000 * v)); };
                corners[i] = {snap(p.x), snap(p.y), snap(p.z)};
            }
            constexpr int order[] = {0, 1, 3, 2, 0};
            for (int j = 0; j < 4; j++) if (++edges[{corners[order[j]], corners[order[j + 1]]}] != 1) return false;
        }
        for (const auto& edge : edges) if (!edges.count({edge.first.second, edge.first.first})) return false;
        for (const auto& face : paint->faces) {
            if (face.surface[1] > 3 || face.surface[3] < 3 || face.surface[3] > 64) return false;
            for (const auto& p : face.points) {
                if (p.u < 0 || p.u > 8 || p.v < 0 || p.v > PotLine::kAll ||
                    std::hypot(p.x - kPotX, p.y - kPotY) > 7.51 || p.z < 0 || p.z > 12.6) return false;
                for (float channel : {p.wear, p.worn, p.along, p.across}) if (channel < 0 || channel > 1) return false;
                if (face.surface[1] == 1) continue;
                const auto at = PotLine::at(profile, p.v);
                const double angle = kPi * p.u / 4;
                if (length(p.place() - Vector{kPotX + at.wide * std::sin(angle), kPotY + at.wide * std::cos(angle), at.high}) > .001) return false;
            }
        }
    }
    return true;
}

ShapeMaker::Spot in_colour(const ShapeMaker& make, PaintBox::Colour colour) {
    const Modeller::Paint paint = painted(colour, Matter::kClay);
    return make.on_canvas(paint.column, paint.row + Modeller::kPlain);
}

void add_pot(ShapeMaker& make, const PotForm& form, bool fine) {
    const auto& pot = ModelFiles::get(ModelFiles::kPot);
    fine = pot.workshop_detail.value_or(fine);
    const auto* body = pot.part("body", fine);
    if (!body) return;
    for (const auto& face : body->faces) {
        ShapeMaker::Pin pins[4];
        ShapeMaker::Vector normals[4];
        const auto colour = in_colour(make, static_cast<PaintBox::Colour>(PaintBox::kPotGold + static_cast<int>(face.surface[2])));
        // The UVs bind the vertices of the closed mesh to its profile.
        // Keep the turn in double precision until the depth sort is done.
        constexpr int order[] = {0, 1, 3, 2};
        for (int i = 0; i < 4; i++) {
            const auto& p = face.points[order[i]];
            const auto spot = form.at(std::round(static_cast<double>(p.u) * PotForm::kSides) / PotForm::kSides, std::round(static_cast<double>(p.v) * 100) / 100);
            pins[i] = {{kPotX + spot.at.x, kPotY + spot.at.y, spot.at.z}, colour, p.wear == 0 ? 0 : spot.light};
            normals[i] = std::abs(p.nz) == 1 ? ShapeMaker::Vector{0, 0, p.nz} : ShapeMaker::Vector{spot.faces.x, spot.faces.y, spot.faces.z};
        }
        make.panel(pins, normals, Matter::kClay, face.surface[1] != 0);
    }
    const auto& ball = pot.profile->ball;
    make.add_foot(kPotX, kPotY, ball.across + .15, ball.across - .85, true);
}

void add_pot(const SolidPlace& place, const PotForm& form, bool fine, ShapeFaces& to) {
    ShapeMaker make(place, fine ? kFineShapes : kCoarseShapes, to);
    add_pot(make, form, fine);
    make.finish();
}

std::vector<Corner> paint_pot(const Vector& to_eye, double strays, bool fine) {
    const auto& pot = ModelFiles::get(ModelFiles::kPot);
    fine = pot.workshop_detail.value_or(fine);
    const auto* mesh = pot.part("paint", fine);
    if (!mesh) return {};
    const bool around = length(to_eye) == 0;
    const Vector eye = around ? Vector{0, 0, 1} : unit(to_eye);
    struct Face {
        const ModelFiles::Face* face;
        int layer;
        double near;
    };
    std::vector<Face> visible;
    visible.reserve(mesh->faces.size());
    for (const auto& face : mesh->faces) {
        // The lip hides the inside. When it turns upside down the ball comes last.
        int layer = static_cast<int>(face.surface[1]);
        const auto& p = face.points;
        double near = 0;
        if (layer == 3) {
            if (!around && eye.z >= 0) continue;
        } else if (layer == 1 && p[0].v > static_cast<float>(PotLine::kBlack)) {
            if (eye.z <= -strays) continue;
            near = -100;
        } else if (!around) {
            const double sides = face.surface[3];
            const auto eighths = [sides](double u) { return std::round(u * sides / 8) * 8 / sides; };
            const double middle = (eighths(p[0].u) + eighths(p[1].u)) / 2 * kPi / 4;
            const auto point = [layer](const ModelFiles::Point& v) {
                if (layer != 1) return PotLine::at(std::round(static_cast<double>(v.v) * 100) / 100);
                // Around the straight hole, opposite faces tie. Ignore the
                // rounding of the individual X and Y coordinates in the GLB.
                const auto radius = std::hypot(v.x - kPotX, v.y - kPotY);
                return PotLine::Spot{std::round(radius * 1e5) / 1e5, std::round(static_cast<double>(v.z) * 1e5) / 1e5};
            };
            const auto high = point(p[0]), low = point(p[2]);
            const double up = high.high - low.high, wide = (low.wide + high.wide) / 2;
            const double x = std::sin(middle), y = std::cos(middle);
            if (dot(unit(Vector{x * up, y * up, low.wide - high.wide}), eye) <= -strays) continue;
            near = dot(Vector{x * wide, y * wide, (low.high + high.high) / 2}, eye);
        }
        if (eye.z < 0 && layer != 3) layer = layer == 0 ? 2 : layer - 1;
        visible.push_back({&face, layer, near});
    }
    std::stable_sort(visible.begin(), visible.end(), [](const Face& a, const Face& b) {
        return a.layer == b.layer ? a.near < b.near : a.layer < b.layer;
    });
    std::vector<Corner> all;
    all.reserve(visible.size() * 4);
    for (const auto& f : visible) for (const auto& p : f.face->points) {
        const auto byte = [](float v) { return static_cast<uint32_t>(std::lround(255 * v)); };
        const uint32_t colour = byte(p.wear) | byte(p.worn) << 8 | byte(p.along) << 16 | byte(p.across) << 24;
        all.push_back({p.x, p.y, p.z, colour, p.u, p.v});
    }
    return all;
}

}  // namespace beyond
