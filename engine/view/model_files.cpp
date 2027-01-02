#include "view/model_files.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <utility>

#include "core/log.h"
#include "script/array.h"
#include "script/json.h"
#include "script/struct.h"
#include "view/chest.h"
#include "view/paint_box.h"
#include "view/pots.h"
#include "view/all_around.h"
#include "view/solids.h"

namespace beyond::ModelFiles {

namespace {

struct File {
    const char* path;
    TileDrawing tile{};
};
constexpr File kFiles[] = {
#define MODEL(name, ...) {__VA_ARGS__},
#include "view/model_list.h"
#undef MODEL
};
static_assert(std::size(kFiles) == kNames);
static_assert([] {
    for (size_t i = 1; i < std::size(kFiles); i++) {
        if (std::string_view(kFiles[i - 1].path) >= kFiles[i].path) return false;
    }
    return true;
}(), "Keep model_list.h sorted by path, with each model listed once.");
constexpr const char* kSigns[] = {"fruit", "smith", "treasure", "potion", "pub", "arcade", "book", "bombs", "jewels", "crystal"};
constexpr size_t kMostFaces = 24000, kMostJson = 256 * 1024;
struct Files {
    Read read;
    std::vector<Paint> paints;
    Model models[kNames];
    bool tried[kNames]{};
};
Files& files() {
    static Files all;
    return all;
}

Value field(const Value& object, std::string_view key) {
    return object.structure() ? object.structure()->get(key) : Value();
}
bool has(const Value& object, std::string_view key) { return object.structure() && object.structure()->find(key); }
size_t count(const Value& list) { return list.array() ? list.array()->values.size() : 0; }
Value item(const Value& list, size_t i) { return i < count(list) ? list.array()->values[i] : Value(); }
std::string_view word(const Value& v) { return v.text() ? v.text()->view() : std::string_view{}; }
double number(const Value& v, double otherwise) { return v.kind() == Kind::kReal && std::isfinite(v.real()) ? v.real() : otherwise; }
int whole(const Value& object, std::string_view key, int fallback = -1) {
    if (!has(object, key)) return fallback;
    const double n = number(field(object, key), -1);
    return n >= 0 && n <= kMaxBytes && n == std::floor(n) ? static_cast<int>(n) : -1;
}
Value entry(const Value& doc, const char* list, int index) { return item(field(doc, list), static_cast<size_t>(index)); }
bool json(Bytes bytes, Memory& memory, Value& doc, std::string& error) {
    if (!bytes.size || bytes.size > kMostJson) return false;
    const std::string_view text(reinterpret_cast<const char*>(bytes.data), bytes.size);
    return read_json(memory, *make_text(text), doc, error) && doc.structure();
}

bool palette(Bytes bytes, std::vector<Paint>& paints, std::string& error) {
    Memory memory;
    Value doc;
    if (!json(bytes, memory, doc, error) || doc.structure()->size() > 128) return false;
    const std::pair<const char*, Matter::Kind> kinds[] = {
        {"stone", Matter::kStone}, {"clay", Matter::kClay}, {"blade", Matter::kBlade}, {"wood", Matter::kWood}, {"gold", Matter::kGold}, {"iron", Matter::kIron}, {"steel", Matter::kSteel}, {"cloth", Matter::kCloth},
        {"lacquer", Matter::kLacquer}, {"glass", Matter::kGlass}, {"glaze", Matter::kGlaze}, {"bone", Matter::kBone},
        {"figure", Matter::kFigure}, {"rough", Matter::kRough}, {"sand", Matter::kSand}};
    std::array<bool, 9> found{};
    for (size_t i = 0; i < doc.structure()->size(); i++) {
        const Value& value = doc.structure()->values[i];
        Paint p;
        p.name = doc.structure()->name(i);
        for (const auto& kind : kinds) if (kind.first == word(field(value, "matter"))) p.matter = kind.second;
        if (p.matter == Matter::kNone || p.name.empty()) return false;
        p.patch = whole(value, "patch");
        p.swatch = whole(value, "swatch");
        p.drawing = word(field(value, "drawing"));
        if ((p.patch >= 0) + (p.swatch >= 0) + !p.drawing.empty() != 1 || p.swatch >= PaintBox::kTops) return false;
        if (p.patch >= 0) {
            const size_t index = static_cast<size_t>(p.patch);
            if (index >= found.size() || found[index]) return false;
            found[index] = true;
            p.grain = number(field(value, "grain"), -1);
            p.streaks = number(field(value, "streaks"), -1);
            if (p.grain < 0 || p.grain > 1 || p.streaks < 1 || p.streaks > 64) return false;
        }
        const Value tones = field(value, "colours");
        if (count(tones) != (p.patch >= 0 ? 4u : 1u)) return false;
        for (size_t n = 0; n < count(tones); n++) {
            const auto hex = word(item(tones, n));
            if (hex.size() != 6 || std::from_chars(hex.data(), hex.data() + 6, p.tones[n], 16).ptr != hex.data() + 6) return false;
        }
        paints.push_back(std::move(p));
    }
    return std::all_of(found.begin(), found.end(), [](bool yes) { return yes; });
}

// Khronos glTF 2.0, binary container. Only tightly packed accessors, without
// sparse data, transforms other than translation or references to other files.
struct Column {
    Bytes bytes;
    size_t count = 0;
    int stride = 0;
    size_t index_at(size_t i) const {
        return stride == 1 ? bytes.data[i] : stride == 2 ? bytes.u16(i * 2) : bytes.u32(i * 4);
    }
    float at(size_t n) const { return bytes.f32(n * 4); }
    bool open(const Value& doc, Bytes bin, int index, int width, bool indices = false) {
        const Value a = entry(doc, "accessors", index);
        const Value view = entry(doc, "bufferViews", whole(a, "bufferView"));
        const char* types[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
        const int component = whole(a, "componentType");
        stride = !indices ? 4 : component == 5121 ? 1 : component == 5123 ? 2 : component == 5125 ? 4 : 0;
        if (word(field(a, "type")) != types[width] || !stride || (!indices && component != 5126) ||
            has(a, "normalized") || has(a, "sparse") || has(view, "byteStride") || whole(view, "buffer") != 0) return false;
        const int offset = whole(view, "byteOffset", 0), length = whole(view, "byteLength"), first = whole(a, "byteOffset", 0);
        const int rows = whole(a, "count"), size = stride * width;
        if (offset < 0 || first < 0 || length <= 0 || first > length || rows <= 0 || rows > (length - first) / size ||
            (offset + first) % stride || !bin.has(static_cast<size_t>(offset), static_cast<size_t>(length))) return false;
        count = static_cast<size_t>(rows);
        bytes = bin.part(static_cast<size_t>(offset + first), static_cast<size_t>(rows * size));
        return true;
    }
};

// A Blender node can inherit translation, rotation and non-uniform scale.
// Work in glTF coordinates until the last step. Normals use the cofactor.
struct Basis {
    Vector x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, at;
    Vector way(Vector v) const { return x * v.x + y * v.y + z * v.z; }
    double determinant() const { return dot(x, cross(y, z)); }
    Vector normal(Vector n) const {
        const Vector v = cross(y, z) * n.x + cross(z, x) * n.y + cross(x, y) * n.z;
        return unit(determinant() < 0 ? v * -1 : v);
    }
    bool child(const Value& node, Basis& result) const {
        Basis local;
        const auto read = [&](const char* key, double* values, size_t size) {
            if (!has(node, key)) return true;
            const Value a = field(node, key);
            if (count(a) != size) return false;
            for (size_t i = 0; i < size; i++) {
                values[i] = number(item(a, i), 9999);
                if (std::abs(values[i]) > 1024) return false;
            }
            return true;
        };
        if (has(node, "matrix")) {
            double m[16]{};
            if (has(node, "rotation") || has(node, "translation") || has(node, "scale") || !read("matrix", m, 16) ||
                m[3] != 0 || m[7] != 0 || m[11] != 0 || m[15] != 1) return false;
            local = {{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}, {m[12], m[13], m[14]}};
        } else {
            double t[3]{}, s[3]{1, 1, 1}, q[4]{0, 0, 0, 1};
            if (!read("translation", t, 3) || !read("scale", s, 3) || !read("rotation", q, 4)) return false;
            const Vector axis{q[0], q[1], q[2]};
            if (std::abs(dot(axis, axis) + q[3] * q[3] - 1) > 0.001) return false;
            const auto turn = [&](Vector v) { return v + cross(axis, cross(axis, v) + v * q[3]) * 2; };
            local = {turn({s[0], 0, 0}), turn({0, s[1], 0}), turn({0, 0, s[2]}), {t[0], t[1], t[2]}};
        }
        result = {way(local.x), way(local.y), way(local.z), at + way(local.at)};
        return length(result.at) <= 256 && length(result.x) <= 1024 && length(result.y) <= 1024 &&
               length(result.z) <= 1024 && std::abs(result.determinant()) > 1e-10;
    }
};
Vector room(Vector v) { return {v.x, v.z, v.y}; }

bool light_part(const std::string& name) {
    return name.size() > 6 && name.compare(name.size() - 6, 6, ".light") == 0;
}

// Sorting hints for the two camera directions, in the same units as the
// modeller. Use the actual height of the cut and depth of the relief.
void finish(Part& part, bool village, bool drawing, const std::vector<Paint>& paints) {
    const auto name = part.name.substr(0, part.name.find('.'));
    const bool lid = name == "lid", lock = name == "lock", inside = name == "lining";
    Vector low{512,512,512}, high{-512,-512,-512};
    for (const auto& face : part.faces) for (const auto& point : face.points) {
        const Vector p = point.place();
        low = {std::min(low.x,p.x), std::min(low.y,p.y), std::min(low.z,p.z)};
        high = {std::max(high.x,p.x), std::max(high.y,p.y), std::max(high.z,p.z)};
    }
    const Vector extent = high - low;
    for (auto& f : part.faces) {
        const auto& p = f.points;
        const Vector mid = (p[0].place() + p[1].place() + p[2].place()) * (1.0 / 3);
        const Vector n = unit(p[0].normal() + p[1].normal() + p[2].normal());
        const double depth = .559 * mid.y + .829 * mid.z;
        f.surface[0] = static_cast<float>(depth);
        if (village) {
            // Looking down, a long top spans many rows. Its centre may be
            // nearer the eye than a peg resting on its far edge. Draw the
            // layers from the floor up, and equal heights from back to front.
            f.surface[0] = static_cast<float>(part.pivot.z + mid.z + .0001 * (part.pivot.y + mid.y));
            f.surface[1] = static_cast<float>(part.pivot.y + mid.y + .28 * (part.pivot.z + mid.z));
        } else {
            f.surface[1] = inside ? 0 : lock ? 6 : lid ? 5 : name == "body" ? 3 : 1;
            if (inside) f.surface[2] = 1;
            if (lid || lock) f.surface[3] = static_cast<float>(depth);
        }
        // Follow each plank, even when a tall narrow leg and a broad table
        // top belong to the same mesh. Project onto its widest horizontal axis.
        const auto span = [](double a, double b, double c) { return std::max({a,b,c}) - std::min({a,b,c}); };
        const auto dx = span(p[0].x,p[1].x,p[2].x), dy = span(p[0].y,p[1].y,p[2].y);
        const auto dz = span(p[0].z,p[1].z,p[2].z);
        const bool side = std::abs(n.z) < .6, vertical = side && dz > .8 * std::max(dx,dy);
        const bool tile = f.paint >= 0 && static_cast<size_t>(f.paint) < paints.size() && paints[static_cast<size_t>(f.paint)].drawing == "tile";
        for (auto& v : f.points) {
            const Vector at = v.place();
            const auto up = std::clamp((at.z - low.z) / std::max(.1, extent.z), 0.0, 1.0);
            const auto exposure = .65 + .22 * up + .13 * std::max(0.0, v.normal().z);
            if (drawing) {
                v.wear = static_cast<float>(exposure);
            } else if (village) {
                v.wear = v.worn = static_cast<float>(.3 + .7 * exposure);
                v.along = vertical ? v.z : side && dy > dx ? v.y : v.x;
                v.across = vertical ? (dy > dx ? v.y : v.x) : side ? v.z : v.y;
                if (!tile) {
                    v.u = v.along;
                    v.v = v.across;
                }
            } else {
                v.u = v.v = static_cast<float>(std::clamp(.42 + .85 * (.89 - exposure) - .11 * n.z, .08, .9));
            }
        }
    }
}

struct Reader {
    Memory memory;
    Value doc;
    Bytes bin;
    size_t left = kMostFaces;
    bool village = false;
    std::string& reason;
    const std::vector<Paint>& paints;
    const Drawing* drawing = nullptr;
    bool clay = false;

    bool accepts(const Paint& p) const {
        if (clay) return p.drawing == "pot";
        if (drawing) return p.patch >= 0 || p.drawing == drawing->sprite;
        return village ? p.swatch >= 0 || p.drawing == "tile" : p.patch >= 0;
    }

    bool triangles(const Value& p, Part& part, const Basis& basis) {
        const Value material = entry(doc, "materials", whole(p, "material"));
        const auto name = word(field(material, "name"));
        const auto match = std::find_if(paints.begin(), paints.end(), [&](const Paint& a) { return a.name == name; });
        if (match == paints.end() || !accepts(*match))
            return reason = "Choose a palette material for " + part.name + ".", false;
        const Value attrs = field(p, "attributes");
        Column pos, normals, indices, uv;
        const bool tile = match->drawing == "tile";
        const bool mapped = (drawing || tile) && has(attrs, "TEXCOORD_0");
        const bool indexed = has(p, "indices"), smooth = has(attrs, "NORMAL");
        if (whole(p, "mode", 4) != 4 || !pos.open(doc, bin, whole(attrs, "POSITION"), 3) ||
            (mapped && (!uv.open(doc, bin, whole(attrs, "TEXCOORD_0"), 2) || uv.count != pos.count)) ||
            (indexed && !indices.open(doc, bin, whole(p, "indices"), 1, true)) ||
            (smooth && (!normals.open(doc, bin, whole(attrs, "NORMAL"), 3) || normals.count != pos.count))) return false;
        const size_t size = indexed ? indices.count : pos.count;
        if (size % 3 || size / 3 > left) return reason = "Reduce the number of triangles before saving.", false;
        left -= size / 3;
        for (size_t i = 0; i < size; i += 3) {
            Face face{};
            face.paint = static_cast<int>(match - paints.begin());
            for (size_t j = 0; j < 3; j++) {
                const size_t offset = i + (basis.determinant() < 0 || !j ? j : 3 - j);
                const size_t k = indexed ? indices.index_at(offset) : offset;
                if (k >= pos.count) return false;
                const auto point = [k](const Column& c) { return Vector{c.at(3*k), c.at(3*k+1), c.at(3*k+2)}; };
                const auto v = room(basis.at + basis.way(point(pos))) - part.pivot;
                if (!(length(v) <= 256)) return false;
                Vector n;
                if (smooth) {
                    const auto raw = point(normals);
                    if (!(std::abs(length(raw) - 1) < .002)) return false;
                    n = room(basis.normal(raw));
                }
                face.points[j] = {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z),
                                  static_cast<float>(n.x), static_cast<float>(n.y), static_cast<float>(n.z), 0,0,0,0,0,0};
                if (drawing || tile) {
                    const float u = mapped ? uv.at(2*k) : .5f, row = mapped ? uv.at(2*k+1) : .5f;
                    if (!(std::abs(u) <= 4096 && std::abs(row) <= 4096)) return false;
                    face.points[j].u = u;
                    face.points[j].v = row;
                }
            }
            auto& v = face.points;
            const Vector n = cross(v[1].place() - v[0].place(), v[2].place() - v[0].place());
            if (length(n) < 1e-8) continue;
            if (!smooth) for (auto& t : v) {
                const Vector direction = unit(n);
                t.nx = static_cast<float>(direction.x);
                t.ny = static_cast<float>(direction.y);
                t.nz = static_cast<float>(direction.z);
            }
            v[3] = v[2];
            part.faces.push_back(face);
        }
        return true;
    }

    bool ordinary(Model& model, const Value& nodes, const Value& scenes) {
        model.ordinary = true;
        const auto list = [](const Value& a) { return !a.array() || count(a) > 128; };
        std::array<bool,128> seen{};
        std::array<Basis,128> transforms;
        std::array<std::string,128> group;
        // An ordinary unnamed village mesh still serves as the whole body.
        bool separate = false;
        if (village) {
            for (const Value& node : nodes.array()->values) {
                if (word(field(node, "name")) == "body") separate = true;
            }
        }
        size_t used = 0;
        const auto visit = [&](auto&& recurse, const Value& index, const Basis& parent, std::string owner, int depth) -> bool {
            const double id = number(index, -1);
            if (id < 0 || id >= static_cast<double>(count(nodes)) || id != std::floor(id) || depth > 32) return false;
            const auto k = static_cast<size_t>(id);
            if (std::exchange(seen[k], true)) return false;
            used++;
            const auto node = item(nodes, k);
            const std::string title(word(field(node, "name")));
            if (title.size() > 96 || has(node, "skin") || !parent.child(node, transforms[k])) return false;
            const bool light = light_part(title);
            const auto base = light ? title.substr(0, title.size()-6) : title;
            // Workshop furniture is a set of independently editable objects.
            // Children still turn with their parent, as on the three-legged stool.
            bool named = base == "body" || (separate && owner.empty() && has(node, "mesh") && !title.empty());
            if (drawing) named |= base == "flame" || base == "foot" ||
                                  std::find(drawing->parts.begin(), drawing->parts.end(), base) != drawing->parts.end();
            else if (!village) for (const auto* n : {"lid","lining","left","right","left-grip","right-grip","lock","hinge","light"}) named |= base == n;
            if (village) for (const auto* n : kSigns) named |= base == n;
            if (named) {
                if (model.part(title, true)) return false;
                owner = title;
                model.parts.push_back({owner, room(transforms[k].at), {}});
            }
            group[k] = owner.empty() ? (light ? "body.light" : "body") : owner;
            if (has(node, "children")) {
                const Value kids = field(node, "children");
                if (list(kids)) return false;
                for (const auto& child : kids.array()->values) if (!recurse(recurse,child,transforms[k],owner,depth+1)) return false;
            }
            return true;
        };
        for (const auto& scene : scenes.array()->values) {
            if (!has(scene, "nodes")) continue;
            const Value roots = field(scene, "nodes");
            if (list(roots)) return false;
            for (const auto& root : roots.array()->values) if (!visit(visit,root,{}, {},0)) return false;
        }
        if (used != count(nodes)) return false;
        for (size_t k = 0; k < count(nodes); k++) {
            const auto node = item(nodes,k);
            if (!has(node, "mesh")) continue;
            if (!model.part(group[k],true)) model.parts.push_back({group[k], {}, {}});
            auto& part = *std::find_if(model.parts.begin(), model.parts.end(), [&](const Part& a) { return a.name == group[k]; });
            const auto primitives = field(entry(doc, "meshes", whole(node,"mesh")), "primitives");
            if (!count(primitives) || count(primitives) > 128) return false;
            for (const auto& p : primitives.array()->values) if (!triangles(p,part,transforms[k])) return false;
        }
        for (auto& part : model.parts) {
            finish(part, village, drawing != nullptr, paints);
            std::stable_sort(part.faces.begin(),part.faces.end(),[](const Face& a,const Face& b){return a.surface[0]<b.surface[0];});
        }
        return true;
    }

    bool primitive(const Value& p, Part& part) {
        const Value material = entry(doc, "materials", whole(p, "material"));
        const auto name = word(field(material, "name"));
        const auto match = std::find_if(paints.begin(), paints.end(), [&](const Paint& a) { return a.name == name; });
        if (match == paints.end() || !accepts(*match)) return reason = "Choose a paint for this model from the palette.", false;
        const Value attrs = field(p, "attributes");
        Column pos, normal, uv, finish, index, info;
        if (whole(p, "mode", 4) != 4 || !index.open(doc, bin, whole(p, "indices"), 1, true) ||
            !pos.open(doc, bin, whole(attrs, "POSITION"), 3) || !normal.open(doc, bin, whole(attrs, "NORMAL"), 3) ||
            !uv.open(doc, bin, whole(attrs, "TEXCOORD_0"), 2) ||
            !info.open(doc, bin, whole(field(p, "extras"), "surface"), 1) ||
            ((village || drawing || clay) && (!finish.open(doc, bin, whole(attrs, "_FINISH"), 4) || finish.count != pos.count)) ||
            pos.count > 65536 || pos.count != normal.count || uv.count != pos.count || index.count % 6 || info.count != index.count / 6 * 8 ||
            index.count / 6 > left) return reason = "Use Save to the game. The faces or their surface data are incomplete or too large.", false;
        left -= index.count / 6;
        for (size_t f = 0; f < index.count / 6; f++) {
            Face face{};
            face.paint = static_cast<int>(match - paints.begin());
            for (size_t i = 0; i < 8; i++) {
                const float v = info.at(f * 8 + i);
                if (!(std::abs(v) <= 65536)) return false;
                face.surface[i] = v;
            }
            if (!village && !(face.surface[1] >= 0 && face.surface[1] <= 6 && std::floor(face.surface[1]) == face.surface[1])) return false;
            const auto point = [&](size_t i) { return index.index_at(f * 6 + i); };
            if (point(1) != point(3) || point(2) != point(5)) return false;
            constexpr size_t order[] = {0, 2, 1, 4};
            for (size_t i = 0; i < 4; i++) {
                const size_t at = point(order[i]);
                if (at >= pos.count) return false;
                const Point v{pos.at(at * 3), pos.at(at * 3 + 2), pos.at(at * 3 + 1), normal.at(at * 3), normal.at(at * 3 + 2), normal.at(at * 3 + 1),
                              uv.at(at * 2), uv.at(at * 2 + 1), finish.at(at * 4), finish.at(at * 4 + 1), finish.at(at * 4 + 2), finish.at(at * 4 + 3)};
                if (!(length(v.place()) <= 256 && std::abs(length(v.normal()) - 1) < 0.001 && std::abs(v.u) <= 4096 && std::abs(v.v) <= 4096 &&
                      std::abs(v.wear) <= 4 && std::abs(v.worn) <= 4 && std::abs(v.along) <= 4096 && std::abs(v.across) <= 4096)) return false;
                // The original artist's points have a sub-pixel remainder in
                // the last three finish channels. Never let it move a surface.
                if (drawing && (std::abs(v.worn) > .0001 || std::abs(v.along) > .0001 || std::abs(v.across) > .0001)) return false;
                face.points[i] = v;
            }
            part.faces.push_back(face);
        }
        return true;
    }

    bool pot(Model& model) {
        const auto extras = field(doc, "extras");
        const auto line = field(extras, "profile");
        auto& profile = model.profile.emplace();
        reason = "Keep the pot's profile and both meshes. Use Save to the game.";
        if (model.ordinary || count(line) != profile.knots.size() || model.parts.size() != 4) return false;
        const auto row = [](const Value& a, double& x, double& y, double& z, double& w) {
            if (count(a) != 4) return false;
            x = number(item(a, 0), -1);
            y = number(item(a, 1), -1);
            z = number(item(a, 2), -1);
            w = number(item(a, 3), -1);
            return x >= 0 && y >= 0 && z >= 0 && w >= 0;
        };
        auto& ball = profile.ball;
        auto& ring = profile.ring;
        if (!row(field(extras, "ball"), ball.wide, ball.high, ball.across, ball.up) ||
            !row(field(extras, "ring"), ring.wide, ring.high, ring.across, ring.up)) return false;
        profile.middle = number(field(extras, "middle"), -1);
        for (size_t i = 0; i < profile.knots.size(); i++) {
            auto& p = profile.knots[i];
            if (!row(item(line, i), p.way, p.wide, p.high, p.light) || p.wide > 7.5 || p.high > 12.6 || p.light > 1 ||
                (i && p.way - profile.knots[i - 1].way < .1)) return false;
        }
        return check_pot(model, reason);
    }

    bool read(Bytes bytes, Model& model) {
        if (bytes.size > kMaxBytes || bytes.size < 32 || bytes.u32(0) != 0x46546c67 || bytes.u32(4) != 2 || bytes.u32(8) != bytes.size ||
            bytes.u32(16) != 0x4e4f534a) return false;
        const size_t size = bytes.u32(12);
        if (size % 4 || size > bytes.size - 28 || bytes.u32(24 + size) != 0x004e4942 || bytes.u32(20 + size) != bytes.size - 28 - size) return false;
        bin = bytes.part(28 + size, bytes.size);
        std::string error;
        if (!json(bytes.part(20, size), memory, doc, error) || word(field(field(doc, "asset"), "version")) != "2.0") return false;
        if (has(doc, "animations") || has(doc, "skins")) return reason = "Save a static mesh and let the game move its parts.", false;
        if (has(doc, "images") || has(doc, "textures")) return reason = "Please remove pictures. The game supplies its own drawings.", false;
        const Value buffer = entry(doc, "buffers", 0);
        if (count(field(doc, "buffers")) != 1 || has(buffer, "uri") || has(doc, "extensionsRequired") || has(doc, "extensionsUsed") ||
            whole(buffer, "byteLength") != static_cast<int>(bin.size) || bin.size % 4) return false;
        const Value nodes = field(doc, "nodes"), scenes = field(doc, "scenes");
        if (!count(nodes) || count(nodes) > 128 || !count(scenes) || count(scenes) > 128 ||
            static_cast<size_t>(whole(doc, "scene", 0)) >= count(scenes)) return false;
        const Value first = item(field(entry(doc, "meshes", 0), "primitives"), 0);
        if (!has(field(first, "extras"), "surface")) return ordinary(model, nodes, scenes);
        // The script opens every variant. Each part belongs to exactly one.
        std::array<bool, 128> used{};
        size_t parts = 0;
        for (const Value& scene : scenes.array()->values) {
            const Value entries = field(scene, "nodes");
            if (!count(entries) || count(entries) > count(nodes) - parts) return false;
            for (const Value& entry : entries.array()->values) {
                const double i = number(entry, -1);
                if (i < 0 || i >= static_cast<double>(count(nodes)) || i != std::floor(i) ||
                    std::exchange(used[static_cast<size_t>(i)], true)) return false;
                parts++;
            }
        }
        if (parts != count(nodes)) return false;
        for (const Value& node : nodes.array()->values) {
            Part part;
            part.name = word(field(node, "name"));
            if (part.name.empty() || part.name.size() > 64 || model.part(part.name, true) || has(node, "children") ||
                has(node, "matrix") || has(node, "rotation") || has(node, "scale")) return false;
            const Value t = field(node, "translation");
            if (has(node, "translation")) {
                if (count(t) != 3) return false;
                part.pivot = {number(item(t, 0), 999), number(item(t, 2), 999), number(item(t, 1), 999)};
                if (length(part.pivot) > 256) return false;
            }
            if (has(node, "mesh")) {
                const Value primitives = field(entry(doc, "meshes", whole(node, "mesh")), "primitives");
                if (!count(primitives) || count(primitives) > 128) return false;
                for (const Value& p : primitives.array()->values) if (!primitive(p, part)) return false;
                // Some targets build without exceptions, where shrink_to_fit can do nothing.
                if (part.faces.capacity() > part.faces.size()) std::vector<Face>(part.faces).swap(part.faces);
                std::stable_sort(part.faces.begin(), part.faces.end(), [](const Face& a, const Face& b) { return a.surface[0] < b.surface[0]; });
            }
            model.parts.push_back(std::move(part));
        }
        return true;
    }
};

// Boards standing in a row share one tree. Give each its run of grain
// at its place in the room, including the rings on the ends of a beam.
bool lay_wood(const ModelSpace& space, const Face& face, int flags, WoodPlace (&wood)[4], bool cut) {
    if (!(flags & 24)) return cut;
    const auto* a = face.surface + 3;
    const Vector origin{a[0], a[1], a[2]}, extent{a[3], a[4], face.points[0].along};
    WoodPlace old, here;
    if (flags & 16) {
        // A side panel runs from the front to the back of the case.
        // Match the board's own axes when placing its grain in the room.
        ModelSpace axes = (flags & 32) ? space.upright({}) : space;
        switch ((flags >> 14) & 3) {
            case 1: axes = space.set({}, {0, -1, 0}, {0, 0, -1}, {1, 0, 0}); break;
            case 2: axes = space.set({}, {0, 1, 0}, {0, 0, -1}, {-1, 0, 0}); break;
            case 3: axes = space.set({}, {-1, 0, 0}, {0, 0, -1}, {0, -1, 0}); break;
            default: break;
        }
        // A bevel at exactly 45 degrees could be either a side or an
        // end after float rounding. Keep the cut made by the artist and
        // take only the change in grain origin from the timber.
        const auto start = [&](const Vector& where) {
            const Vector basis[] = {axes.right, axes.down, axes.out};
            const Timber board({}, extent, basis, (flags & kGrownUp) != 0, where);
            // Up runs along local Y on the front of a crate.
            const int up = (flags & 32) ? 1 : 2;
            const int axis = board.way() == Timber::kBoards ? up : board.way();
            if (!cut) {
                return begins_there(where, basis[axis]);
            }
            constexpr Vector directions[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
            const auto one = directions[(axis + 1) % 3], two = directions[(axis + 2) % 3];
            WoodPlace p[4];
            board.lay({{}, one, one + two, two}, p);
            return p[0];
        };
        old = start(origin);
        here = start(space.place(origin));
    } else {
        if (cut) return true;
        old = begins_there(origin, extent);
        // A complete ring returns to its first point. Do not let the
        // sign of a rounding remainder reverse its fibres.
        const Vector placed = space.place(origin);
        if (length(placed - origin) < 1e-8) return cut;
        const Vector run = space.right * extent.x + space.down * extent.y + space.out * extent.z;
        here = begins_there(placed, length(run) < 1e-8 ? Vector{1, 0, 0} : run);
    }
    for (auto& place : wood) {
        place.along += here.along - old.along;
        place.across += here.across - old.across;
    }
    return cut;
}

}  // namespace

const Drawing* drawing_of(Name name) {
    static const Drawing torch{"sTorch", "body", {"back left", "back right", "front left", "front right", "base", "body", "rim", "well", "cup"}};
    static const Drawing spikes{"sSpikeBlock", "cap", {"body", "cap", "plate", "west rear", "north left", "northwest", "west front", "north right", "northeast",
                                                     "east rear", "south left", "southwest", "east front", "south right", "southeast"}};
    static const Drawing block{"sItem_TreasureBlock", "", {"body"}};
    return name == kTorch ? &torch : name == kSpikes ? &spikes : name == kBlock ? &block : nullptr;
}

TileDrawing tile_drawing(Name name) { return kFiles[name].tile; }
bool furniture(Name name) { return name != kPot && !drawing_of(name) && !chest_for(name); }
std::string path(Name name) { return std::string("models/") + kFiles[name].path + ".glb"; }

const Part* Model::part(const std::string& name, bool fine) const {
    const std::string wanted = fine ? name : name + ".light";
    for (const Part& p : parts) if (p.name == wanted) return &p;
    return ordinary && !fine ? part(name, true) : nullptr;
}

size_t Model::triangles() const {
    size_t number = 0;
    for (const Part& p : parts) number += p.faces.size() * (ordinary ? 1 : 2);
    return number;
}

void start(Read read) {
    stop();
    Files& all = files();
    all.read = std::move(read);
    std::vector<uint8_t> bytes;
    std::string error;
    if (!all.read("models/palette.json", bytes) || !palette({bytes.data(), bytes.size()}, all.paints, error)) {
        all.paints.clear();
        log_line("Cannot read the model palette. %s", error.c_str());
    }
}

void clear_cache() {
    Files& all = files();
    for (int i = 0; i < kNames; i++) {
        all.models[i] = {};
        all.tried[i] = false;
    }
}

void stop() { files() = {}; }

void preview_detail(Name name, bool fine) { files().models[name].workshop_detail = fine; }

const Paint& paint(int index) { return files().paints[static_cast<size_t>(index)]; }
const std::vector<Paint>& palette_of_game() { return files().paints; }
const Paint& patch(int number) {
    static const Paint empty;
    for (const Paint& p : files().paints) if (p.patch == number) return p;
    return empty;
}

uint32_t swatch(int number, uint32_t fallback) {
    for (const Paint& p : files().paints) if (p.swatch == number) return p.tones[0];
    return fallback;
}

bool read_model(Bytes bytes, bool village, const std::vector<Paint>& paints, Model& model, std::string& reason) {
    Reader reader{{}, {}, {}, kMostFaces, village, reason, paints};
    return reader.read(bytes, model);
}

bool replace(Name name, Bytes bytes, std::string& reason) {
    reason = "Please save this model again as a complete GLB.";
    Model next;
    Reader reader{{}, {}, {}, kMostFaces, furniture(name), reason, files().paints, drawing_of(name), name == kPot};
    if (!reader.read(bytes, next) || (name == kPot && !reader.pot(next))) return false;
    for (const bool fine : {true, false}) {
        const auto need = [&](const char* piece) {
            const Part* p = next.part(piece, fine);
            if (p && !p->faces.empty()) return true;
            reason = std::string("The model needs a part named ") + piece + (fine ? "" : ".light") + ".";
            return false;
        };
        if (name == kSign) {
            for (const char* piece : kSigns) if (!need(piece)) return false;
        } else if (!need("body")) return false;
        if (reader.drawing) {
            const auto marker = [&](const char* mark) {
                const auto* part = next.part(mark, fine);
                if (part && part->faces.empty()) return true;
                reason = std::string("Keep the empty named ") + mark + (fine ? "" : ".light") + ".";
                return false;
            };
            if (!marker("foot") || (name == kTorch && !marker("flame"))) return false;
            continue;
        }
        if (name == kPot || furniture(name)) continue;
        if (!need("lid")) return false;
        const Part* hinge = next.part("hinge", fine);
        const Part* light = next.part("light", fine);
        if (!next.ordinary && (!light || !light->faces.empty())) {
            reason = "Put an empty named light in the opening.";
            return false;
        }
        if ((!hinge && !next.ordinary) || (hinge && (!hinge->faces.empty() || length(hinge->pivot - next.part("lid", fine)->pivot) > 0.001))) {
            reason = "The lid needs its pivot on the hinge.";
            return false;
        }
        if (name != kGreen && name != kRed && (!need("lock") || (!next.ordinary && (!need("left-grip") || !need("right-grip"))))) return false;
    }
    next.workshop_detail = files().models[name].workshop_detail;
    files().models[name] = std::move(next);
    files().tried[name] = true;
    reason.clear();
    return true;
}

const Model& get(Name name) {
    Files& all = files();
    if (!all.tried[name] && all.read) {
        all.tried[name] = true;
        std::vector<uint8_t> file;
        std::string reason = "It is missing.";
        if (!all.read(path(name), file) || !replace(name, {file.data(), file.size()}, reason))
            log_line("%s is left out. %s", path(name).c_str(), reason.c_str());
    }
    return all.models[name];
}

bool furniture_set(std::string_view part, int choice) {
    if (part.size() < 3 || part[part.size() - 2] != ' ') return true;
    const auto kind = part.substr(0, part.size() - 2);
    for (const auto* group : {"quilt", "pillow", "bottom books", "middle books", "top books", "left door", "right door",
                              "cups", "jugs", "bowls", "flasks", "foot", "staves", "neck", "lid", "rivets", "pegs", "body",
                              "upper hoop", "middle hoop", "lower hoop", "roots", "bark", "top", "rings", "sapwood", "split"}) {
        if (kind == group) return part.back() - '0' == choice;
    }
    return true;
}

// A stave, its hoops and the lid must fit the same outline. The
// unnumbered body is the first of the three, also in the workshop.
void put_wood(const Modeller& to, Name name, int seed) {
    const int choice = 1 + static_cast<int>(static_cast<unsigned>(seed) % 3);
    put(to, name, 0, [choice](std::string_view part) {
        return part == "body" ? choice == 1 : furniture_set(part, choice);
    });
}

// A carving stands upright in Blender. The roof mount uses rows down its
// face instead. Its pitch, the eye and the light come from the room.
void put(const Modeller& maker, Name name, int frame, const Selection& select) {
    const bool sign = name == kSign, around = AllAround::is_on();
    const Model& model = get(name);
    const bool fine = model.workshop_detail.value_or(maker.is_fine());
    const Part* body = model.part(sign ? kSigns[std::clamp(frame, 0, 9)] : "body", fine);
    if (!body) return;
    const ModelSpace& space = maker.space();
    auto& out = maker.corners();
    const auto show = [&](const Part& part, const Face& face, double shade) {
        const auto& ink = paint(face.paint);
        const int flags = static_cast<int>(face.surface[2]);
        const bool tile = ink.drawing == "tile";
        auto tint = tile ? Modeller::Paint{} : painted(static_cast<PaintBox::Colour>(ink.swatch), ink.matter);
        // The cloth shader distinguishes the nap of a fleece from linen.
        if (!tile && ink.name == "sheepskin") tint.row -= .25;
        Vector normals[4], lit[4], sum, before;
        for (size_t i = 0; i < 4; i++) {
            const Vector n = face.points[i].normal();
            normals[i] = space.way(sign ? Vector{n.x, -n.z, n.y} : n);
            if (space.relit) {
                lit[i] = space.lit_way(normals[i]);
                sum = sum + lit[i];
                before = before + normals[i];
            }
        }
        const bool relit = space.relit && before.x * sum.x + before.y * sum.y > 0;
        const double slope = space.relit && !fine ? 0.78 : 1;
        WoodPlace wood[4];
        for (size_t i = 0; i < 4; i++) {
            const Point& v = face.points[i];
            const Vector p = part.pivot + v.place();
            const Vector local = sign ? Vector{p.x, 20 - p.z, p.y} : p;
            const Vector at = space.place(local);
            Vector normal = normals[i];
            double light = shade * (around ? v.wear : v.worn) * std::clamp(space.light + space.light_down * local.y + space.light_out * local.z, space.least, 1.0);
            if (around && normal.z < 0) {
                light *= 1 + 0.55 * normal.z;
                if (!space.relit) normal = unit({normal.x, normal.y, 0});
            }
            if (tile) light *= 1 - space.aside * (0.5 - 0.5 * normal.z);
            if (relit) normal = lit[i];
            const uint32_t colour = body_colour(normal.x * slope, normal.y * slope, 255 * light, ink.matter | (flags & (tile ? (kLies | kGrownUp) : kGrownUp)));
            const double column = tile ? v.u * 32.0 : tint.column, row = tile ? v.v * 32.0 : tint.row;
            const double u = tile ? space.u + space.right_u * column + space.down_u * row : column;
            const double view_v = tile ? space.v + space.right_v * column + space.down_v * row : row;
            out.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), colour,
                           static_cast<float>(u), static_cast<float>(view_v + Modeller::kPlain + space.moves)});
            wood[i] = tile ? WoodPlace{v.along, v.across} : (around || !sign ? WoodPlace{v.u, v.v} : WoodPlace{v.along, v.across});
        }
        Corner* corners = &out[out.size() - 4];
        const bool bark = (flags & 256) != 0;
        if (ink.matter != Matter::kBone && !bark) find_small_light(corners, (flags & 2) != 0);
        // A book spine uses the grain channels for the distance to each end of the binding.
        if (fine && around && ink.matter == Matter::kFigure && (flags & 64)) WoodGrain::tell(corners, wood, false);
        if (fine && has_fibres(ink.matter)) {
            bool cut = (flags & (around ? 1 : 4)) != 0;
            if (!sign) cut = lay_wood(space, face, flags, wood, cut);
            WoodGrain::tell(corners, wood, cut, bark);
        }
    };
    // The two views can interleave the same pieces differently. Keep the
    // pivots with the faces until all the visible cuts are in drawing order.
    struct Cut {
        const Part* part;
        const Face* face;
        double shade;
    };
    const int view = around ? 1 : 0;
    const bool light = light_part(body->name);
    std::vector<Cut> order;
    order.reserve(body->faces.size());
    for (const Part& part : model.parts) {
        if (sign ? &part != body : light_part(part.name) != light) continue;
        std::string_view title(part.name);
        if (light) title.remove_suffix(6);
        // A preview of numbered sets shows the first set by default.
        if (!select && !furniture_set(title, 1)) continue;
        const double shade = select ? select(title) : 1;
        if (shade == 0) continue;
        for (const Face& face : part.faces) {
            // Negative ranks hide a cut in a hand-finished model. An
            // ordinary mesh can extend behind or below its own origin.
            if (model.ordinary || face.surface[view] >= 0) order.push_back({&part, &face, shade});
        }
    }
    std::stable_sort(order.begin(), order.end(), [view](Cut a, Cut b) { return a.face->surface[view] < b.face->surface[view]; });
    for (Cut cut : order) show(*cut.part, *cut.face, cut.shade);
}

}  // namespace beyond::ModelFiles
