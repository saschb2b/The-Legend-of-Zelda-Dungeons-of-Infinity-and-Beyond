// Bodies from game/models. Only the GLB and the shared palette are needed.
// The pack stays alive until stop(). A workshop replacement takes effect only
// after the whole file has passed the same checks as a packed model.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "view/modeller.h"
#include "view/pot_form.h"

namespace beyond::ModelFiles {

enum Name { kChest, kGolden, kLarge, kGreen, kRed, kRibbon, kPot, kTorch, kSpikes, kBlock,
            kPegged, kWaved, kSign, kStool, kSlabTable, kDarkTable, kRoundStool, kCrate, kBlueBed, kOpenBed, kLowBed,
            kWardrobe, kCabinet, kDrawers, kLongDrawers, kShortDrawers, kTill,
            kBookcase, kGlassCase, kJarShelf, kJugShelf,
            kRedBarrel, kOldBarrel, kLightBarrel, kTrunkTable, kLaidTrunkTable, kSquareStool, kNames };
constexpr size_t kMaxBytes = 4 * 1024 * 1024;
struct Paint {
    std::string name;
    Matter::Kind matter = Matter::kNone;
    int patch = -1, swatch = -1;
    uint32_t tones[4]{};
    double grain = 0, streaks = 1;
    std::string drawing;
};
struct Point {
    float x, y, z, nx, ny, nz;
    float u, v, wear, worn, along, across;
    Vector place() const { return {x, y, z}; }
    Vector normal() const { return {nx, ny, nz}; }
};
struct Face {
    Point points[4];  // in strip order
    float surface[8];  // cut order, layer and relief of the original carving
    int paint;
};
struct Part {
    std::string name;
    Vector pivot;
    std::vector<Face> faces;
};
struct Model {
    std::vector<Part> parts;
    std::optional<PotLine::Profile> profile;
    bool ordinary = false;
    std::optional<bool> workshop_detail;  // the mesh the artist has selected, independent of automatic room quality
    const Part* part(const std::string& name, bool fine) const;
    size_t triangles() const;
};

using Read = std::function<bool(const std::string&, std::vector<uint8_t>&)>;
// Meshes that take their colours directly from a sprite. In an ordinary
// export each named part also owns any new geometry parented under it.
struct Drawing {
    const char* sprite;
    const char* upper;  // first part above the base
    std::vector<std::string> parts;
};
const Drawing* drawing_of(Name name);
std::string path(Name name);
void start(Read read);
void stop();
void preview_detail(Name name, bool fine);
const Model& get(Name name);
const Paint& paint(int index);
const std::vector<Paint>& palette_of_game();
const Paint& patch(int number);
uint32_t swatch(int number, uint32_t fallback);
// Decode into an empty model, without installing it. A catalogue can have its own palette.
bool read_model(Bytes bytes, bool village, const std::vector<Paint>& paints, Model& model, std::string& reason);
bool replace(Name name, Bytes bytes, std::string& reason);
// A frame or fixed board belongs to every set.
bool furniture_set(std::string_view part, int choice);
void put_wood(const Modeller& to, Name name, int seed);
// An optional choice per named part, shared by both details. Zero omits
// the part, one keeps its own colour, other values tint the surface.
using Selection = std::function<double(std::string_view)>;
void put(const Modeller& maker, Name name, int frame = 0, const Selection& select = {});

}  // namespace beyond::ModelFiles
