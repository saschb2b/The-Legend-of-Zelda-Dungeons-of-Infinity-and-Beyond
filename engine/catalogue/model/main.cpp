// Capture the corners the body builders actually submit. Compare the same
// streams after a trip through the game's GLB reader, before lighting them.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "catalogue/judge.h"
#include "catalogue/sources.h"
#include "system/real_files.h"
#include "view/arcade_fair.h"
#include "view/atlas.h"
#include "view/weathercock.h"
#include "view/model_files.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/quality.h"

namespace beyond {
namespace {

using ModelFiles::Paint;
using Palette = std::vector<Paint>;
constexpr const char* kMatter[] = {
    "stone", "rough", "marble", "glaze", "wet", "plaster", "wood", "varnish", "cloth", "earth", "sand", "grass", "leaves", "roof",
    "iron", "steel", "gold", "clay", "glass", "crystal", "bone", "figure", "armour", "slime", "fire", "lamp", "shade", "lacquer",
    "roots", "ground", "blade", "none"};
static_assert(std::size(kMatter) == Matter::kKinds + 1);

// Drawing coordinates still live in TEXCOORD_0. Only the name and a preview
// colour travel with a material, never a copy of the player's drawing.
int material(Palette& paints, const Corner& corner) {
    const auto c = WoodGrain::without(corner);
    const auto matter = static_cast<Matter::Kind>(c.colour >> 24 & 31);
    const int x = static_cast<int>(c.u - Props::kOnCanvas);
    const int y = static_cast<int>(std::fmod(c.v, Modeller::kPlain)) - Atlas::kPaints;
    const int swatch = x >= 0 && x < PaintBox::kPerRow * PaintBox::kField && y >= 0 && y < Atlas::kPaintsHeight
                         ? x / PaintBox::kField + y / PaintBox::kField * PaintBox::kPerRow : PaintBox::kColours;
    for (size_t i = 0; i < paints.size(); i++) if (paints[i].swatch == swatch && paints[i].matter == matter) return static_cast<int>(i);
    Paint p;
    p.swatch = swatch;
    p.matter = matter;
    p.name = std::string(kMatter[matter]) + (swatch >= PaintBox::kColours ? "-drawing" : "-" + std::to_string(swatch));
    p.tones[0] = 0x929292;
    if (swatch < PaintBox::kColours) {
        const auto tone = Paints({}).at(c.u, c.v);
        const auto byte = [](float t) { return static_cast<unsigned>(std::lround(255 * t)); };
        p.tones[0] = (byte(tone.red) << 16) | (byte(tone.green) << 8) | byte(tone.blue);
    }
    paints.push_back(p);
    return static_cast<int>(paints.size()) - 1;
}

// The four motion channels in body_shaders.h. A rocking axle runs north
// to south, so any point on that line gives the same rotation.
struct Joint {
    std::string name;
    Vector pivot;
};
Joint joint(const Body& body, const Corner& corner) {
    const int channel = static_cast<int>(corner.v / Modeller::kPlain) - 1;
    if (channel == Weathercock::kBird) return {"bird", Weathercock::kPole};
    if (channel == Weathercock::kWheel) return {"wheel", Weathercock::kPole + Weathercock::hub()};
    if (channel == Motion::kRocks) {
        const bool bell = body.name == "arcade/tower-bell";
        const auto axis = motion_of(bell ? ThingShape::kTowerBell : ThingShape::kCuccoRide, 0);
        return {bell ? "bell" : "rocker", {axis.x, 0, axis.z}};
    }
    if (channel == Motion::kRises) return {"puck", {}};
    return {"body", {}};
}

struct View {
    Built built;
    std::vector<int> materials;
    std::vector<Joint> joints;
    std::string name;
    std::vector<Joint> marks;
    bool behind = false;

    bool make(const Body& body, bool fine, bool around, Palette& paints) {
        behind = around;
        name = std::string(around ? "body" : "above") + (fine ? "" : ".light");
        if (around) build_whole(body, fine, built);
        else body.build(fine, built);
        built.gather(true);
        if (!built.plants.empty()) return fprintf(stderr, "Export the rigid parts separately. Plant growth belongs to the room.\n"), false;
        if (body.name == "everywhere/torch") marks.push_back({"flame." + name, {8, 16 - 6.9, 8.4}});
        for (const auto& foot : built.feet)
            marks.push_back({"foot." + name + "." + std::to_string(marks.size()), {foot.x, foot.y, foot.z}});
        for (const auto* stream : {&built.seen, &built.behind}) {
            if (stream->size() % 4) return false;
            for (size_t i = 0; i < stream->size(); i += 4) {
                materials.push_back(material(paints, (*stream)[i]));
                auto at = joint(body, (*stream)[i]);
                if (!around) at.name = "above-" + at.name;
                if (!fine) at.name += ".light";
                joints.push_back(at);
            }
        }
        return true;
    }

    void write() const {
        printf("view %s %zu %zu %zu\n", name.c_str(), built.seen.size() / 4, materials.size(), marks.size());
        for (const auto& m : marks) printf("%s %.9g %.9g %.9g\n", m.name.c_str(), m.pivot.x, m.pivot.z, m.pivot.y);
        size_t n = 0;
        for (const auto* stream : {&built.seen, &built.behind}) {
            for (const auto& c : *stream) {
                if (n % 4 == 0) {
                    const auto& j = joints[n / 4];
                    printf("face %d %s %.9g %.9g %.9g\n", materials[n / 4], j.name.c_str(), j.pivot.x, j.pivot.z, j.pivot.y);
                }
                printf("%.9g %.9g %.9g %u %.9g %.9g\n", c.x, c.z, c.y, static_cast<unsigned>(c.colour), c.u, c.v);
                n++;
            }
        }
    }

    Pixels picture(const Body& body, const Paints& paints, Built copy) const {
        const Extent extent = extent_of(built);
        Portrait how;
        how.middle = extent.middle();
        how.scale = std::min(5., how.side * .86 / std::max(6., length(extent.size())));
        how.in_order = !behind;
        Pixels result{how.side, how.side, std::vector<uint8_t>(static_cast<size_t>(how.side * how.side * 4))};
        copy.gather();  // take the extra wood coordinates off before sampling a pixel
        take_portrait(copy, paints, how, sight_of(behind ? kBehindHim : kAround, body, built), result, 0, 0);
        return result;
    }

    bool compare(const Body& body, const Paints& paints, const ModelFiles::Model& model, int quality) const {
        struct Cut {
            const ModelFiles::Face* face = nullptr;
            Vector pivot;
        };
        for (const auto& mark : marks) {
            const auto* part = model.part(mark.name, true);
            if (!part || !part->faces.empty() || length(part->pivot - mark.pivot) > .00001)
                return printf("%s: missing or moved mark\n", mark.name.c_str()), false;
        }
        std::vector<Cut> cuts(materials.size());
        for (const auto& piece : model.parts) {
            if (piece.faces.empty() || (piece.name.find("above-") == 0) == behind ||
                (piece.name.find(".light") != std::string::npos) != (name.find(".light") != std::string::npos)) continue;
            for (const auto& face : piece.faces) {
                const double rank = face.surface[0];
                if (rank < 0 || rank >= static_cast<double>(cuts.size()) || rank != std::floor(rank))
                    return printf("%s: unexpected face number\n", piece.name.c_str()), false;
                const auto i = static_cast<size_t>(rank);
                if (cuts[i].face || joints[i].name != piece.name || length(joints[i].pivot - piece.pivot) > .00001)
                    return printf("%s: changed part, order or pivot at face %zu\n", piece.name.c_str(), i), false;
                cuts[i] = {&face, piece.pivot};
            }
        }
        Built after;
        after.ground = built.ground;
        size_t positions = 0, normals = 0, drawings = 0, colours = 0, order = 0;
        for (size_t i = 0; i < materials.size(); i++) {
            if (!cuts[i].face) return printf("%s: missing face %zu\n", name.c_str(), i), false;
            const auto& face = *cuts[i].face;
            const bool back = i >= built.seen.size() / 4;
            if (face.surface[0] != static_cast<float>(i) || face.surface[1] != (back ? 1 : 0)) order++;
            if (face.paint != materials[i]) colours++;
            auto& out = back ? after.behind : after.seen;
            for (const auto& p : face.points) {
                const Vector v = cuts[i].pivot + p.place();
                const auto byte = [](float t) { return static_cast<uint32_t>(std::lround(std::clamp(t, 0.f, 1.f) * 255)); };
                const auto colour = byte(p.wear) | byte(p.worn) << 8 | byte(p.along) << 16 | byte(p.across) << 24;
                const auto& c = (back ? built.behind : built.seen)[out.size()];
                // The input is untrusted. Never pass a changed material or out-of-range texture address to the portrait renderer.
                const float x = static_cast<float>(v.x), y = static_cast<float>(v.y), z = static_cast<float>(v.z);
                positions += std::abs(x - c.x) > .00001f || std::abs(y - c.y) > .00001f || std::abs(z - c.z) > .00001f;
                const double nx = (static_cast<int>(c.colour & 255) - 128) / 127.;
                const double ny = (static_cast<int>((c.colour >> 8) & 255) - 128) / 127.;
                normals += length(p.normal() - unit({nx, ny, std::sqrt(std::max(0., 1 - nx * nx - ny * ny))})) > .00001;
                drawings += p.u * 2048 != c.u || p.v * 2048 != c.v;
                colours += colour != c.colour;
                out.push_back({x, y, z, c.colour, c.u, c.v});
            }
        }
        printf("Quality %d, %s: %zu positions, %zu normals, %zu drawing coordinates, %zu colour or material and %zu order differences",
               quality, behind ? "behind" : "above", positions, normals, drawings, colours, order);
        if (drawings || colours || order) return puts(". Skipped the picture."), false;
        const auto a = picture(body, paints, built), b = picture(body, paints, after);
        size_t pixels = 0;
        for (size_t i = 0; i < a.rgba.size(); i += 4) if (memcmp(&a.rgba[i], &b.rgba[i], 4)) pixels++;
        printf(", %zu different pixels\n", pixels);
        return !positions && !normals && !pixels;
    }
};

int run(const char* game, const char* pack, const std::string& name, const std::string& state, const char* file) {
    Sources sources;
    std::string error;
    if (!sources.open(game, pack, error)) return fprintf(stderr, "%s\n", error.c_str()), 1;
    const auto bodies = all_bodies();
    const Body* body = nullptr;
    size_t index = 0;
    for (const Body& b : bodies) if (b.name == name) {
        if (state == std::to_string(++index)) body = &b;
        fprintf(stderr, "%zu %s %s\n", index, b.key.c_str(), b.state.c_str());
    }
    if (!body) return fprintf(stderr, "Choose an area/name and a state from the catalogue.\n"), 1;
    if (file && name == "everywhere/pot") {
        std::vector<uint8_t> pot;
        if (!read_file(file, pot) || !ModelFiles::replace(ModelFiles::kPot, {pot.data(), pot.size()}, error))
            return fprintf(stderr, "Check the pot. %s\n", error.c_str()), 1;
        printf("Both meshes follow the pot profile. Its wall is closed.\n");
        return 0;
    }
    Palette palette = ModelFiles::palette_of_game();
    View views[2][2];
    for (const bool fine : {true, false}) for (const bool around : {true, false}) {
        if (!views[fine][around].make(*body, fine, around, palette)) return 1;
    }
    if (!file) {
        for (const auto& p : palette) printf("paint %s %s %06x %d\n", p.name.c_str(), kMatter[p.matter], static_cast<unsigned>(p.tones[0]), p.swatch);
        for (const bool fine : {true, false}) for (const bool around : {true, false}) views[fine][around].write();
        return 0;
    }
    std::vector<uint8_t> bytes;
    ModelFiles::Model model;
    if (!read_file(file, bytes) || !ModelFiles::read_model({bytes.data(), bytes.size()}, true, palette, model, error) || model.ordinary)
        return fprintf(stderr, "Use a complete model out capture. %s\n", error.c_str()), 1;
    const Paints paints(sources.paints(body->drawing));
    bool ok = true;
    for (int q = 0; q < kQualities; q++) for (const bool around : {false, true}) {
        if (!views[is_full(static_cast<Quality>(q))][around].compare(*body, paints, model, q + 1)) ok = false;
    }
    return ok ? 0 : 1;
}

}  // namespace
}  // namespace beyond

int main(int argc, char** argv) {
    if (argc != 5 && argc != 6) return 1;
    return beyond::run(argv[1], argv[2], argv[3], argv[4], argc == 6 ? argv[5] : nullptr);
}
