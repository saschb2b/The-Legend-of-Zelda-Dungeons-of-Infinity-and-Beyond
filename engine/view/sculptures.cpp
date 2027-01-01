#include "view/sculptures.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"
#include "view/all_around.h"
#include "view/model_files.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr Vector kViewer{0, 0.559, 0.829};

Sculpture all[Sculpture::kNames];
std::function<bool(const std::string& path, std::vector<uint8_t>& to)> reader;
bool tried[Sculpture::kNames]{};

void ensure(Sculpture::Name name) {
    if (tried[name] || !reader) return;
    tried[name] = true;
    const std::string path = Sculpture::file_of(name);
    std::vector<uint8_t> file;
    std::string error = "it cannot be read";
    if (reader(path, file) && Sculpture::set(name, {file.data(), file.size()}, error)) return;
    all[name] = {};
    log_line("%s is left out: %s", path.c_str(), error.c_str());
}

struct Kind {
    const char* file;
    double middle;                       // of the drawing
    std::vector<Sculpture::Tint> tints;  // in the order of the paints in its script
    double before = 1;                   // For an eye with depths so much of what stands out from a wall is left: the player walks below it, and is not drawn over it.
                                         // It goes down by what it has lost to where the drawing has it, so no snout is before the eyes above it.
    double height = 1;                   // For the same eye: so much of the height of what stands. From above one row of a front has to be 1.65 high to be seen as one, from behind the player 1.1.
    double back = 0;                     // How far the carving leans into the light, in radians. Its foot stays level.
    Stance stance{};
    double on = 0;                       // How high the plinth is that it stands on. For the same eye it is in the middle of that.
    // For the same eye, if there are any: it looks into folds that one hardly sees from above. There a pixel of another colour is a stripe with hard edges, and only the light may change.
    std::vector<Sculpture::Tint> around = {};
};

// From above a closed figure is the relief again after which it was carved: each of its rows goes back to where the drawing has it, straight away from the viewer. So nothing changes its place in the
// picture, and its outline, its size and all light on it are those of the drawing.
void lie_back(const std::array<double, 9>& lean, Vector& at, Vector& faces) {
    constexpr double kFirst = 5.47, kSouth = 0.829, kUp = -0.559;  // the row of a place, and how that changes
    const double knots = std::clamp((kFirst + kSouth * at.y + kUp * at.z) / 4, 0.0, 7.999);
    const auto here = static_cast<size_t>(knots);
    const double part = knots - static_cast<double>(here), from = lean[here], to = lean[here + 1];
    const double leaves = here > 0 ? (to - lean[here - 1]) / 2 : to - from, arrives = here < 7 ? (lean[here + 2] - from) / 2 : to - from;
    const double square = 3 * (to - from) - 2 * leaves - arrives, cube = 2 * (from - to) + leaves + arrives;
    const double out = dot(faces, kViewer), down = kSouth * faces.y + kUp * faces.z + (leaves + part * (2 * square + part * 3 * cube)) / 4 * out;
    at = at - kViewer * (from + part * (leaves + part * (square + part * cube)));
    faces = unit({faces.x, kSouth * down + kViewer.y * out, kUp * down + kViewer.z * out});
}

// From above one sees as height how far back something lies, and a crown goes back from the brow. For an eye behind the player that height would be missing. So there all is higher the further
// back it is, and the crown stands above the brow: a figure looks from the front as it is drawn (raised in engine/tools/models/skin.py). Its foot stays where it is.
void stand_up(double foot, Vector& at, Vector& faces) {
    constexpr double kFront = 28, kBrow = 22, kSoft = 11, kBack = 0.455;
    const double beyond = 4.94 - foot / 1.483, far = std::max(at.y + beyond, 1.0), much = (kFront + beyond) / far, high = at.z - foot;
    at.z = foot + high * much;
    const double over = std::max(at.z - kBrow, 0.0), turns = kBack * std::min(over / kSoft, 1.0);
    at.y += kBack * (over < kSoft ? over * over / (2 * kSoft) : over - kSoft / 2);
    const double south = faces.y + high / far * faces.z;
    faces = unit({faces.x, south, faces.z / much - turns * south});
}

const Kind& kind_of(Sculpture::Name name) {
    using Box = PaintBox;
    constexpr Matter::Kind kStone = Matter::kStone, kCrystal = Matter::kCrystal, kBone = Matter::kBone, kJade = Matter::kMarble, kSmooth = Matter::kWet;
    constexpr Matter::Kind kArmour = Matter::kArmour, kSteel = Matter::kSteel, kGold = Matter::kGold, kGlaze = Matter::kGlaze, kCloth = Matter::kCloth, kClay = Matter::kClay;
    const auto calm = [](const Modeller::Paint& light, const Modeller::Paint& dark) { return Sculpture::Tint{light, dark, false, true}; };
    const auto row = [](double number, double from, double to, Matter::Kind matter, double light = 1) {
        return Sculpture::Tint{{from, number, matter, light}, {to, number, matter, light}};
    };
    const Sculpture::Tint black{painted(Box::kBlack, Matter::kRough, 0.7), painted(Box::kBlack, Matter::kRough, 0.7)};
    const auto surface = [](double x, double y, Matter::Kind matter, double high, double low, bool level = false) {
        return Sculpture::Tint{{x, y, matter, high}, {x, y, matter, low}, level};
    };
    const auto rock = surface(14, 7, kStone, 1.25, 0.80), smooth = surface(14, 7, kSmooth, 1.36, 0.86);
    const auto grey = surface(28, 15, kStone, 1.25, 0.80), rubbed = surface(28, 15, kSmooth, 1.36, 0.86);
    // Even in the self-lit warning, the recesses keep the shadow tone from the drawing.
    const Sculpture::Tint jade{{8, 25, kJade, 1.25}, {8, 26, kJade, 0.9}}, polished{{8, 25, Matter::kGlaze, 1.32}, {8, 27, Matter::kGlaze, 0.85}};
    const Sculpture::Tint moss{{4, 10, kStone, 1.15, 1, kMossy}, {2, 10, kStone, 1.15, 1, kMossy}};
    const auto shelled = [&](Matter::Kind plates) {
        return std::vector<Sculpture::Tint>{row(14, 2, 1, kStone, 0.9), row(10, 7, 7, plates), row(22, 8, 7, kStone), row(19, 6, 5, kStone, 1.2),
                                            row(20, 9, 8, kBone, 2.0), black, Sculpture::Tint{{8, 1, kSmooth, 1.15}, {8, 2, kSmooth, 1.15}}, row(30, 3, 4, kStone, 1.05)};
    };
    constexpr double kBelow = 0.55, kUpright = 1.1 / kPropRise;
    static const Kind kKinds[Sculpture::kNames] = {
        // stone, tusks, red, eyes, the plinth, nostrils, its robe, stone that hands and rain have polished, the sign, its horns
        {"fortress/demon", 16, {row(3, 10, 12, kStone), row(3, 10, 10, kBone, 1.4), row(9, 4, 6, kStone, 1.25), row(9, 4, 6, kCrystal, 1.4), row(27, 1, 3, kStone, 0.86), row(9, 6, 6, kStone, 0.8), row(9, 4, 6, kStone), row(3, 10, 12, kSmooth), row(9, 4, 6, kStone, 1.5), row(3, 10, 12, kSmooth, 1.3)}, 1, kUpright},
        // stone, its snout, the frame, eyes, sockets and nostrils, tusks, the round edges of the lip and of its brow
        {"fortress/tusked", 16, {row(5, 4, 8, kStone), row(5, 4, 8, kSmooth), row(5, 4, 8, kStone), row(13, 12, 11, kCrystal, 1.3), black, row(5, 4, 4, kBone, 1.6), row(5, 4, 8, kSmooth, 1.25)}, kBelow},
        // its slab, the plates of its shell, the way from their light to its skin, its skin, its eyes and teeth, the dark around these, the plates' round edges, the slab's worn ones
        {"lanmola/tortoise", 16, shelled(kSmooth), 1, kUpright},
        {"lanmola/tortoise", 16, shelled(kStone), 1, kUpright},  // The grey one. In its dark room the one plate that mirrors the lamp would look like gold.
        // A single colour from the drawing. The edge catches more light than the hollow beside it.
        // The mask has a polished snout, red eyes and drops below them.
        {"fortress/horned", 16, {rock, smooth, rock, row(10, 11, 10, kCrystal), black, row(21, 5, 7, kCrystal, 1.1)}, kBelow},
        // Its snout, brow, mane, eyes, nostrils, tusks, gate and the white of its eyes
        {"fortress/boar", 32, {grey, rubbed, row(15, 13, 13, kStone), row(15, 12, 12, kCrystal), black, row(15, 27, 27, kBone, 1.1), grey, rubbed}, kBelow},
        // Its pale brows, claws and edges, the green stone, violet glass, and what is black
        {"ruins/owl", 16, {calm({15, 16, kStone}, {13, 16, kStone}), calm({7, 17, kStone}, {6, 16, kStone}), calm({10, 10, kCrystal}, {10, 11, kCrystal}), calm({8, 0, kStone, 0.8}, {8, 0, kStone, 0.8})}, 1, 0.55, 0, {0, {16.1, 18.9, 19.4, 18.5, 14.8, 10.3, 5.8, 1.3, -3.3}}, 2.4},
        // White hair, his amber face, red hands and shoes, the cords along his hems, his robe, and what lies in its shade
        {"fortress/wizard", 16, {calm({14, 1, kStone, 0.94}, {12, 1, kStone}), calm({14, 9, kStone}, {15, 9, kStone}), calm({9, 26, kStone}, {8, 26, kStone}), calm({7, 8, kStone}, {7, 8, kStone, 0.7}), calm({8, 10, kCloth}, {9, 10, kCloth}),
                        calm({4, 0, kCloth}, {4, 0, kCloth, 0.8})}, 1, 0.52, 0, {3, {13.2, 16.4, 16.8, 15.8, 12.2, 7.5, 2.8, -1.7, -6.3}}, 3},
        // One jade. The ball and egg are polished. The dark gap shows through the openwork stand.
        {"everywhere/watcher", 8, {jade, polished, black, polished, surface(8, 25, kJade, 1.1, 0.96, true), surface(8, 28, kStone, 0.57, 0.42, true)}, 1, 0.78, 0.28},
        // Pale steel, his dark visor and belts, the white lights, his blade, bronze, his eyes, and his cloak
        {"fortress/knight", 16, {Sculpture::Tint{{9, 4, kArmour}, {10, 4, kArmour}}, Sculpture::Tint{{5, 0, kArmour, 0.95}, {5, 0, kArmour, 0.75}}, Sculpture::Tint{{14, 4, kArmour}, {13, 4, kArmour}}, Sculpture::Tint{{4, 5, kSteel, 0.96}, {4, 5, kSteel, 0.6}},
                        Sculpture::Tint{{20, 14, kGold}, {21, 14, kGold}}, Sculpture::Tint{{12, 10, kCrystal}, {12, 10, kCrystal}}, Sculpture::Tint{{10, 4, kArmour, 0.9}, {11, 4, kArmour, 0.9}}}, 1, 0.565, 0, {3, {12.5, 15.7, 16.3, 14.9, 10.8, 5.1, -0.6, -6.2, -11.9}}, 3},
        // Blue glaze from its pale edges to its beard, the same in the dark, violet glass, the gleams in it, the tongue, which is of the plate's stone, the wet spot on its tip, its face, and the white lights on its beard
        {"temple/idol", 16, {calm({14, 2, kGlaze}, {10, 2, kGlaze}), calm({11, 1, kGlaze, 0.9}, {11, 0, kGlaze, 0.75}), calm({15, 7, kCrystal}, {15, 6, kCrystal}), calm({15, 8, kCrystal}, {15, 8, kCrystal}), calm({14, 24, kStone, 1.45}, {15, 23, kStone, 0.8}),
                      calm({15, 25, kSmooth, 1.15}, {14, 24, kSmooth, 1.1}), Sculpture::Tint{{14, 2, kGlaze}, {10, 2, kGlaze}}, calm({14, 2, kGlaze, 1.6}, {14, 2, kGlaze, 1.6})}, 1, 0.6, 0, {3, {17, 19.2, 19.8, 18.5, 15.2, 10.3, 5.1, 0, -5.2}}, 3},
        // Her one stone from what hands and rain have worn to what lies deep, her closed eyes, moss at the water, and the fold at her waist
        {"everywhere/fairy", 16, {row(5, 7.5, 2.4, kClay, 1.3), row(5, 2, 2, kClay, 0.7), moss, row(5, 3, 2, kClay, 0.85)}, 1, kUpright, 0, {}, 0,
                      {Sculpture::Tint{{6.4, 5, kClay, 1.4}, {3.4, 5, kClay, 0.6}}, row(5, 2, 2, kClay, 0.7), moss, row(5, 3, 3, kClay, 0.7)}},
    };
    return kKinds[name];
}

}  // namespace

std::string Sculpture::file_of(Name name) { return std::string("models/") + kind_of(name).file + ".glb"; }

bool Sculpture::set(Name name, Bytes file, std::string& error) {
    tried[name] = true;
    return all[name].read(file, error);
}

void Sculpture::clear_cache() {
    for (int i = 0; i < kNames; i++) {
        all[i] = {};
        tried[i] = false;
    }
}

void Sculpture::stop() {
    reader = {};
    clear_cache();
}

void Sculpture::load(const std::function<bool(const std::string& path, std::vector<uint8_t>& to)>& read) {
    clear_cache();
#if defined(__3DS__)
    // Load each carving on demand so unused areas do not hold several megabytes of meshes in RAM.
    reader = read;
#else
    reader = {};
    for (int i = 0; i < kNames; i++) {
        const auto name = static_cast<Name>(i);
        const std::string path = file_of(name);
        std::vector<uint8_t> file;
        std::string error = "it cannot be read";
        if (read(path, file) && set(name, {file.data(), file.size()}, error)) continue;
        all[name] = {};  // Nor is there still the one of a game that was played before.
        log_line("%s is left out: %s", path.c_str(), error.c_str());
    }
#endif
}

bool Sculpture::has(Name name) {
    ensure(name);
    return !all[name].is_empty();
}

bool Sculpture::show(Name name, const Modeller& to, Sides sides, bool shines) {
    if (!has(name)) return false;
    const Kind& kind = kind_of(name);
    constexpr double kLower = 0.636;  // From the south one sees what stands out by one so much further down.
    const double before = AllAround::is_on() ? kind.before : 1, height = AllAround::is_on() ? kind.height : 1;
    const bool stands = AllAround::is_on() && kind.on > 0;
    const Modeller upright = to.laid({kind.middle, stands ? -2.0 : 0.0, stands ? kind.on - kind.stance.foot * height : 0.0}, {0, 1, 0}, {0, kLower * (1 - before), before * height});
    // The watcher keeps the light of its former pose. Its plinth stays level.
    const double back = kind.back;
    const Modeller here = back == 0 ? upright : upright.lit_as(upright.laid({}, {0, std::cos(back), std::sin(back)}, {0, -std::sin(back), std::cos(back)}));
    if (AllAround::is_on()) sides = kAllSides;
    const std::vector<Tint>& stuff = AllAround::is_on() && !kind.around.empty() ? kind.around : kind.tints;
    if (!shines) {
        all[name].add(here, stuff, sides, kind.stance);
        return true;
    }
    std::vector<Tint> tints = stuff;
    for (Tint& tint : tints) {
        // What has a colour of the paint box is a dark gap between its parts and stays one.
        if (tint.light.column >= static_cast<double>(Props::kOnCanvas)) continue;
        for (Modeller::Paint* const paint : {&tint.light, &tint.dark}) paint->matter = Matter::kFire, paint->light = 0, paint->flags = 0;
    }
    all[name].add(here, tints, sides, kind.stance);
    return true;
}

bool Sculpture::read(Bytes file, std::string& error) {
    grades_.clear();
    views_.clear();
    error = "Save a complete carving with its body and palette materials.";
    static const auto paints = [] {
        std::vector<ModelFiles::Paint> result;
        for (int i = 0; i < 10; i++) {
            ModelFiles::Paint p;
            p.name = "carving-" + std::to_string(i);
            p.swatch = i;
            result.push_back(p);
        }
        return result;
    }();
    ModelFiles::Model model;
    if (!ModelFiles::read_model(file, true, paints, model, error)) return false;
    // A view marker points along the original line of sight. Ranks of
    // faces in that view are in the next columns of their surface data.
    std::vector<Vector> views;
    for (int i = 0; i < 7; i++) {
        const auto* mark = model.part("view-" + std::to_string(i), true);
        if (!mark) break;
        if (!mark->faces.empty() || std::abs(length(mark->pivot) - 1) > .02) return false;
        views.push_back({mark->pivot.x, -mark->pivot.z, mark->pivot.y});
    }
    if (model.ordinary) views.push_back(kViewer);
    if (views.empty()) return false;
    std::vector<Grade> grades;
    for (const bool fine : {true, false}) {
        const auto* part = model.part("body", fine);
        if (!part || part->faces.empty()) return false;
        if (!fine && part == model.part("body", true)) break;
        Grade grade;
        grade.faces.resize(part->faces.size());
        constexpr uint16_t kMissing = 65535;
        grade.orders.resize(views.size(), std::vector<uint16_t>(grade.faces.size(), kMissing));
        for (size_t i = 0; i < part->faces.size(); i++) {
            const auto& from = part->faces[i];
            Face& face = grade.faces[i];
            face.paint = static_cast<uint8_t>(from.paint);
            for (size_t j = 0; j < 4; j++) {
                const auto& v = from.points[j];
                const Vector p = part->pivot + v.place();
                if (std::abs(p.x) > 128 || std::abs(p.y) > 128 || std::abs(p.z) > 128) return false;
                const auto byte = [](float t) { return static_cast<uint8_t>(std::lround(255 * std::clamp(t, 0.f, 1.f))); };
                face.points[j] = {static_cast<float>(p.x), static_cast<float>(-p.z), static_cast<float>(p.y),
                                  v.nx, -v.nz, v.ny, byte(v.wear), byte(model.ordinary ? .5f : v.worn)};
            }
            for (size_t j = 0; j < views.size(); j++) {
                auto& order = grade.orders[j];
                const double rank = model.ordinary ? static_cast<double>(i) : from.surface[1 + j];
                if (rank == -1) continue;  // hidden, kept for the shadow and the camera behind the player
                if (rank < 0 || rank >= static_cast<double>(order.size()) || rank != std::floor(rank)) return false;
                auto& slot = order[static_cast<size_t>(rank)];
                if (slot != kMissing) return false;
                slot = static_cast<uint16_t>(i);
            }
        }
        for (auto& order : grade.orders) {
            while (!order.empty() && order.back() == kMissing) order.pop_back();
            if (order.empty() || std::find(order.begin(), order.end(), kMissing) != order.end()) return false;
        }
        grades.push_back(std::move(grade));
    }
    grades_ = std::move(grades);
    views_ = std::move(views);
    error.clear();
    return true;
}

void Sculpture::add(const Modeller& to, const std::vector<Tint>& tints, Sides sides, const Stance& stance) const {
    const ModelSpace& space = to.space();
    std::vector<Corner>& corners = to.corners();
    const Grade& grade = to.is_fine() ? grades_.front() : grades_.back();
    // Use the nearest of the directions for which the artist sorted the faces.
    const Vector view = unit({dot(kViewer, space.right), dot(kViewer, space.down), dot(kViewer, space.out)});
    size_t best = 0;
    for (size_t i = 1; i < views_.size(); i++) if (dot(views_[i], view) > dot(views_[best], view)) best = i;
    const auto& order = grade.orders[best];
    const size_t count = sides == kAllSides ? grade.faces.size() : order.size();
    corners.reserve(corners.size() + count * 4);
    const bool on_floor = space.light_down == 0, carved = stance.foot >= 0;
    for (size_t each = 0; each < count; each++) {
        const Face& face = grade.faces[sides == kSeen ? order[each] : each];
        const Tint& tint = tints[std::min<size_t>(face.paint, tints.size() - 1)];
        const bool relit = space.relit && !tint.level;
        // The broad facets of the far figure need less tilt between neighbouring corners.
        const double slope = relit && !to.is_fine() ? 0.91 : 1;
        const bool boxed = tint.light.column >= static_cast<double>(Props::kOnCanvas);
        for (const Point& point : face.points) {
            const double tone = point.tone / 255.0;
            Vector at{point.x, point.y, point.z};
            Vector faces{point.right, point.down, point.out};
            if (carved && AllAround::is_on()) stand_up(stance.foot, at, faces);
            else if (carved) lie_back(stance.lean, at, faces);
            const Vector place = space.place(at);
            Vector way = space.way(faces);
            if (relit) {
                const Vector lit = space.lit_way(way);
                if (lit.x * way.x + lit.y * way.y > 0) way = lit;
            }
            const auto between = [&](double Modeller::Paint::*part, double middle) { return tint.light.*part + middle + (tint.dark.*part - tint.light.*part) * tone; };
            const double above = on_floor ? 1 : std::clamp(space.light + space.light_down * static_cast<double>(point.y) + space.light_out * static_cast<double>(point.z), space.least, 1.0);
            double light = point.open / 255.0 * above * (tint.light.light + (tint.dark.light - tint.light.light) * tone);
            // A corner cannot say that it faces down.
            if (way.z < 0) {
                light *= 1 + 0.55 * way.z;
                way = unit({way.x, way.y, 0});
            }
            const double column = between(&Modeller::Paint::column, boxed ? 0 : 0.5), row = between(&Modeller::Paint::row, boxed ? 0 : 0.5);
            const double u = boxed ? column : space.u + space.right_u * column + space.down_u * row, v = boxed ? row : space.v + space.right_v * column + space.down_v * row;
            corners.push_back({static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.z),
                               body_colour(way.x * slope, way.y * slope, 255 * light, tint.light.matter | tint.light.flags), static_cast<float>(u), static_cast<float>(v + Modeller::kPlain + space.moves)});
        }
        if ((relit || carved) && !tint.calm) find_small_light(&corners[corners.size() - 4]);
    }
}

}  // namespace beyond
