#include "view/shader_set.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

#include "core/stopwatch.h"
#include "view/windows.h"
#include "view/air_shaders.h"
#include "view/first_uses.h"
#include "view/around_shaders.h"
#include "view/atlas.h"
#include "view/bark_picture.h"
#include "view/cloud_volume.h"
#include "view/night_stars.h"
#include "view/blade_shaders.h"
#include "view/body_shaders.h"
#include "view/brighter.h"
#include "view/cellar_water.h"
#include "view/cells.h"
#include "view/close_shaders.h"
#include "view/corner_light.h"
#include "view/distant_shaders.h"
#include "view/drain_shaders.h"
#include "view/ember_shaders.h"
#include "view/fairy_pool_shaders.h"
#include "view/fall_shaders.h"
#include "view/figure_page_shaders.h"
#include "view/figure_shaders.h"
#include "view/fire_shadow_shaders.h"
#include "view/fire_shaders.h"
#include "view/floor_light_shaders.h"
#include "view/floor_shaders.h"
#include "view/fog_shaders.h"
#include "view/ground_fog_shaders.h"
#include "view/fringe_shaders.h"
#include "view/ground_form.h"
#include "view/hour_shaders.h"
#include "view/jewel_shaders.h"
#include "view/lake_shaders.h"
#include "view/lava_shaders.h"
#include "view/leaning.h"
#include "view/lens_shaders.h"
#include "view/made_pictures.h"
#include "view/matter.h"
#include "view/night_shaders.h"
#include "view/painted_shaders.h"
#include "view/particle_shaders.h"
#include "view/pot_form.h"
#include "view/meadow_shaders.h"
#include "view/mud_shaders.h"
#include "view/planed_wood.h"
#include "view/plant_page_shaders.h"
#include "view/plant_shaders.h"
#include "view/polish_shaders.h"
#include "view/pool_shaders.h"
#include "view/ice_shaders.h"
#include "view/rain_shaders.h"
#include "view/relief_shaders.h"
#include "view/roaming_shade_shaders.h"
#include "view/screen_shaders.h"
#include "view/spot_shaders.h"
#include "view/shade_shaders.h"
#include "view/shaft_shaders.h"
#include "view/shaders.h"
#include "view/sign_shaders.h"
#include "view/skin_shaders.h"
#include "view/soot_shaders.h"
#include "view/stage_shaders.h"
#include "view/stairwell_shaders.h"
#include "view/stone_shaders.h"
#include "view/storey_glow.h"
#include "view/storey_shaders.h"
#include "view/thread_shaders.h"
#include "view/tile_light_shaders.h"
#include "view/tone_shaders.h"
#include "view/torch_shaders.h"
#include "view/water_shaders.h"
#include "view/way_shaders.h"
#include "view/weathercock.h"
#include "view/wet_glass.h"
#include "view/tall_window_shaders.h"
#include "view/window_shaders.h"
#include "view/wood_shaders.h"

namespace beyond {

namespace {

std::string join(std::initializer_list<const char*> pieces) {
    std::string text;
    for (const char* piece : pieces) text += piece;
    return text;
}

constexpr const char* kFromAround = "#define AROUND\n";

// For an eye that goes around the player the scene is told apart by its depths (Graphics::set_depth). There a pixel is one of a thing or none, and what
// stands before him goes.
constexpr const char* kCutOut = R"(
uniform float CutAt; // what is less of a pixel than this is none
uniform float Soft;  // 1: without what lies before a body like a shade or a light, 2: only that (Standing::draw_shades), 0: everything
uniform float Thin;  // so much of it is gone (Standing::draw_thin). -1: an edge is there or not, too (Standing::draw_bodies)
uniform vec2 Opens;  // Before this depth nothing is there that is higher than the floor on which he stands, which is the second: the eye is in a cliff.
uniform vec3 Beyond; // What lies further on along that way than this stays, walls too: he has come out of that cliff into a room.
uniform vec3 Within; // Only as far as this from there to both sides, what stands out of its face goes with it. The walls of the room are further. And how high the
                     // eye is, or 0
uniform vec2 FarAt;  // how far away a depth is: x / (depth + y)
uniform vec3 Hole;   // How wide, deep and high the way through a wall that seems to be there is by now (DoorDrawing::Hole). 0: there is none
uniform vec4 HoleX, HoleY, HoleZ;  // for a pixel, once it is known how far away it is, the place in there
uniform float Flames;  // 1: it is one of those. It shines through, so that it can get thinner where it would be all that one sees
)";

// The floor stays, also the sides of its stones (ground_bodies.h). Before him one opens that is higher than his own, and nobody sees one from below, nor what of a wall is lost in the dark (kDarkOverWalls).
constexpr const char* kFloorStays = R"(
#define CAN_GO !((face.z > 0.8 || IS_GROUND) && world.z < Screen.w + 2.0)
#define CAN_OPEN (world.z > Opens.y + (face.z > 0.8 || IS_GROUND ? 4.0 : 0.5) && dot(world.xy, Beyond.xy) < Beyond.z + (abs(dot(world.xy, abs(Beyond.yx)) - Within.x) < Within.y ? 12.0 : 0.0))
#define FROM_BELOW ((Within.z != 0.0 && face.z > 0.8 && world.z > Within.z && drawn.w < 1.5) || (Vault.a > 0.0 && world.z > ends_at(world.xy)))
)";

constexpr const char* kCutting = R"(
void main() {
    if (FROM_BELOW || (Soft > 0.5 && IS_SOFT != (Soft > 1.5))) discard;
    of_the_scene();
    if ((gl_FragColor.a < (IS_SOFT ? min(CutAt, 0.004) : CutAt) && Soft < 1.5) || (gl_FragCoord.z < Opens.x && CAN_OPEN)) discard;
    float far = FarAt.x / (gl_FragCoord.z + FarAt.y);
    if (Hole.x > 0.0 && CAN_GO) {
        vec4 on = vec4(1.0, vec3(1.0, gl_FragCoord.xy) * far);
        vec3 within = vec3(dot(HoleX, on), dot(HoleY, on), dot(HoleZ, on));
        if (all(greaterThan(within, vec3(0.0))) && all(lessThan(within, Hole))) discard;
    }
    if (Flames > 0.0) gl_FragColor *= smoothstep(26.0, 64.0, far);
    gl_FragColor *= Thin < 0.0 ? 1.0 / max(gl_FragColor.a, 0.1) : 1.0 - Thin;
}
)";

std::string cut_out(std::string text) {
    constexpr std::string_view kMain = "void main()";
    if (const size_t at = text.rfind(kMain); at != text.npos) text.replace(at, kMain.size(), "void of_the_scene()");
    const bool has_floor = text.find("uniform vec4 Vault;") != text.npos, is_body = text.find("float soft_shade()") != text.npos, has_wood = text.find("void show_wood()") != text.npos, says_so = text.find("#define CAN_OPEN") != text.npos;
    // Damp ground (WoodKind::kSoil) lies on the floor as a shade does.
    const bool has_ground = text.find("uniform vec4 CloseBy;") != text.npos;
    return text + (has_ground ? "\n#define IS_GROUND (CloseBy.w > 0.5)" : "\n#define IS_GROUND false") + (is_body ? "\n#define IS_SOFT (form.z > 5.5)" : has_wood ? "\n#define IS_SOFT (on.z > 1.15 && on.z < 1.25)" : "\n#define IS_SOFT false") + kCutOut + (has_floor ? kFloorStays : says_so ? "#define CAN_GO true\n#define FROM_BELOW false\n" : "#define CAN_GO true\n#define FROM_BELOW false\n#define CAN_OPEN true\n") + kCutting;
}

// What stands on a wall of a closed room leans back with that. A flame does so as a whole.
std::string lean_back(std::string text) {
    constexpr std::string_view kPlaced = "gl_Position = gm_Matrices[4] * vec4(", kEnds = ", 1.0);", kFlame = "Middle +";
    const size_t main = text.rfind("void main()"), from = text.rfind(kPlaced);
    if (main == text.npos || from == text.npos) return text;
    const size_t begins = from + kPlaced.size(), ends = text.find(kEnds, begins);
    const std::string place = text.substr(begins, ends - begins);
    if (place.find(", 0.0") != place.npos) return text;  // a card
    const bool is_flame = place.compare(0, kFlame.size(), kFlame) == 0;
    // Into the recess of a window one looks as steeply as its wall leans.
    constexpr std::string_view kRecess = "way = vec3(dot(ray, Along), dot(ray, Down), -dot(ray, Out));";
    if (const size_t recess = text.find(kRecess, ends); recess != text.npos) {
        text.insert(recess + kRecess.size(), "\n    way.z += way.y * dot(world - leaned(world), Out) / max(world.z - LeanZ.x, 1.0);");
        text.insert(recess, "ray += leaned(world) - world;\n    ");
    }
    text.replace(begins, place.size(), is_flame ? "leaned(Middle) +" + place.substr(kFlame.size()) : "leaned(" + place + ")");
    return text.insert(main, kLeaningWalls);
}

constexpr const char* kReturns = "#define RETURNS\n";  // before kLight: it knows what comes back from walls and floors (returned_light.h)
constexpr const char* kRidges = "#define RIDGES\n";    // before kShining: it has rock with ridges and chipped edges, which shine in a way of their own

std::string written(const Vector& way) { return " vec3(" + std::to_string(way.x) + ", " + std::to_string(way.y) + ", " + std::to_string(way.z) + ")"; }

std::string replaced(std::string text, std::string_view what, std::string_view with) {
    for (size_t at = 0; (at = text.find(what, at)) != text.npos; at += with.size()) text.replace(at, what.size(), with);
    return text;
}
// Whoever only wants to know where a corner is on the screen takes one matrix instead of all five that the game's shaders have. Those are 20 rows of
// numbers, and OpenGL ES 2 promises no more than 128 for the corners of a shader.
std::string with_one_matrix(const std::string& text) {
    const std::string one = replaced(replaced(text, "uniform mat4 gm_Matrices[5];", "uniform mat4 ToScreen;"), "gm_Matrices[4]", "ToScreen");
    return one.find("gm_Matrices") == one.npos ? one : text;
}

// What a text asks for comes before it: the quality, how high the blades in a floor are and the quads that show them, and how many matters there are,
// because some shaders have numbers for each of them. One past the end of such a list would get whatever lies there.
std::string complete(Quality quality, bool is_bright, const std::string& text) {
    std::string defines;
    const auto define = [&](const char* name, bool is_so, const std::string& value = {}) {
        if (is_so && text.find(name) != text.npos) defines.append("#define ").append(name).append(value).append("\n");
    };
    define("SMALL", quality == Quality::kSmallest);
    define("FULL", is_full(quality));
    define("BEST", quality == Quality::kBest);
    define("HDR", is_bright);
    define("MATTERS", true, " " + std::to_string(Matter::kKinds));
    define("TIMBER", true, " " + std::to_string(Matter::kWood) + ".0");
    define("PLASTERED", true, " " + std::to_string(Matter::kPlaster) + ".0");
    define("BLADE_HIGH", true, " " + std::to_string(GroundForm::kBladeHigh));
    define("BLADE_QUAD", true, " " + std::to_string(GroundForm::kBladeQuad));
    define("PAINTS", true, " " + std::to_string(Atlas::kPaints) + ".0");
    define("WHEEL_AT", true, written(Weathercock::hub() + Vector{0, 0, kLowerFloor + Weathercock::kPole.z}));
    define("AXLE", true, written(Weathercock::axle()));
    define("RINGS", true, " " + std::to_string(PlanedWood::kRings));
    define("PAINT_BOX", true, " " + std::to_string(static_cast<double>(Atlas::kPaints)));
    define("HAZES", true, " " + std::to_string(static_cast<double>(first_haze())));
    define("ROOTS", true, " " + std::to_string(static_cast<double>(Matter::kRoots)));
    define("FROM_STORM", true, written(CellarWater::kStorm));
    define("CLEFT_STYLE", true, " " + std::to_string(static_cast<float>(RoomWindow::kCleft)));
    constexpr struct {
        const char* name;
        double way;
    } kOfPots[] = {{"TEETH_END", PotLine::kTeeth}, {"GAPS_END", PotLine::kGaps}, {"BELT_ENDS", PotLine::kBelt}, {"NECK_AT", PotLine::kNeck}, {"LIP_BEGINS", PotLine::kLip},
                   {"LIP_ENDS", PotLine::kMouth}, {"HOLE_BEGINS", PotLine::kBlack}, {"GLEAM_AT", PotLine::kGleam}};
    for (const auto& [name, way] : kOfPots) define(name, true, " " + std::to_string(way));
    define("BEAT_ACROSS", true, " " + std::to_string(StoreyGlow::Beat::kAcross));
    define("BEAT_UP", true, " " + std::to_string(StoreyGlow::Beat::kUp));
    define("BEAT_DOWN", true, " " + std::to_string(StoreyGlow::Beat::kDown));
    return defines + with_one_matrix(text);
}

}  // namespace

bool ShaderSet::is_in_depth(Kind kind) {
    constexpr Kind kSolid[] = {kRelief, kReliefFloorDry, kReliefWallDry, kReliefWall, kBody, kStorey, kPlant, kMeadow, kAroundPlant, kAroundMeadow, kCard, kFigure, kGameFigure, kPaintedThing, kWindow, kTallWindow, kSoot, kWay, kLava, kFall, kDrain, kRill, kFlame, kTorch, kEmber};
    return std::find(std::begin(kSolid), std::end(kSolid), kind) != std::end(kSolid);
}

// The water of a basin stands in it, and goes where that goes.
bool ShaderSet::leans(Kind kind) { return is_in_depth(kind) || kind == kFairyPool; }

// These know of that eye, but nothing of them is cut out before it.
bool is_seen_through(ShaderSet::Kind kind) { return kind == ShaderSet::kShaft || kind == ShaderSet::kGroundFog || kind == ShaderSet::kFairyPool; }

// Another quality may have the same one already.
int ShaderSet::add_shader(Kind kind, int original, const char* name, std::string vertex, std::string fragment) {
    const auto is_same = [&](bool is_there, int other) { return is_there && other >= 0 && graphics_.vertex_text(other) == vertex && graphics_.fragment_text(other) == fragment; };
    for (int set = 0; set < kSets; set++) {
        if (is_same(added_[set], numbers_[set][kind])) return numbers_[set][kind];
        if (is_same(goes_around_[set], around_[set][kind])) return around_[set][kind];
    }
    const std::string_view first = texts_.emplace_back(std::move(vertex)), second = texts_.emplace_back(std::move(fragment));
    return original < 0 ? graphics_.add_shader(name, first, second) : graphics_.add_variant(original, name, first, second);
}

// Both halves of a shader share some uniforms, which must have the same precision in them.
void ShaderSet::add(Quality quality, bool around, Kind kind, const char* name, Pieces vertex, Pieces fragment) {
    std::string corners = join(vertex), pixels = join(fragment);
    if (around && is_seen_through(kind)) {
        corners = kFromAround + corners;
        if (leans(kind)) corners = lean_back(corners);
        pixels = kFromAround + pixels;
    } else if (around && is_in_depth(kind)) {
        // Of plants only the lighter qualities have others for that eye.
        const char* const says = kind == kPlant ? "#define AMONG\n" : kind == kMeadow ? "" : kFromAround;
        corners = lean_back(says + corners);
        pixels = cut_out(says + pixels);
    }
    const char* const steps = pixels.find("smoothstep") == pixels.npos ? "" : kStraight;
    int(&numbers)[kKinds] = (around ? around_ : numbers_)[set_of(quality)];
    std::string vertex_text = complete(quality, wants_bright_, kPrecision + corners);
    std::string fragment_text = kDerivatives + complete(quality, wants_bright_, std::string(kPrecision) + steps + pixels);
    if (is_full(quality) && (kind == kRelief || kind == kBody)) {
        // Look::put_sunlight. Without openings no ray passes through a pane, even from a passing lantern or a window below.
        // Leave the other components alone: these three constants suffice to remove all the loops over windows.
        const Kind open = kind == kRelief ? kOpenRelief : kOpenBody;
        std::string outside = replaced(fragment_text, "uniform vec4 Pane;", "const vec4 Pane = vec4(0.0);");
        outside = replaced(std::move(outside), "Passing.w", "0.0");
        outside = replaced(std::move(outside), "BelowFall.z", "0.0");
        numbers[open] = add_shader(open, -1, name, vertex_text, std::move(outside));
        name = kind == kRelief ? "relief inside" : "body inside";
    }
    numbers[kind] = add_shader(kind, -1, name, std::move(vertex_text), std::move(fragment_text));
}

// All that the game's own view needs, or `around` what an eye behind the player has instead.
void ShaderSet::add_all(Quality quality, bool around) {
    const bool is_lit = quality > Quality::kSmallest, has_all = is_full(quality);
    const int set = set_of(quality);
    int(&numbers)[kKinds] = (around ? around_ : numbers_)[set];
    if (around) std::copy(std::begin(numbers_[set]), std::end(numbers_[set]), numbers);
    else std::fill(numbers, numbers + kKinds, -1);
    const auto add = [&](Kind kind, const char* name, Pieces vertex, Pieces fragment) {
        const bool is_net = kind == kPlant && !has_all;  // For that eye they have their leaves (kAroundPlant).
        if (!around || is_seen_through(kind) || (is_in_depth(kind) && !is_net)) this->add(quality, around, kind, name, vertex, fragment);
    };
    const auto add_flat = [&](Kind kind, const char* name, Pieces fragment) { add(kind, name, {kPlainVertex}, fragment); };

    // --- The scene ---------------------------------------------------------------------------------------------------
    const char* const reads = graphics_.corners_read() ? "#define CORNERS_READ\n" : "";
    if (has_all) {
        add(kRelief, "relief", {kReliefCorner, kFamily, kReliefVertex}, {kToned, kSharp, kSkin, kPatternReads, kClose, kGusts, kNight, kWetness, kShoulder, kReturns, kLight, kStill, kGameLight, kLightLines, kRidges, kShining, kJewelLight, kPanes, kWetGlass, kPastWalls, kOnBlueStone, kInPicture, kSunlight, kOnWarm, kDrawn, kLedgeOnTop, kTop, kWater, kStrokes, kBrighter, kNetBelow, kPour, kRings, kMud, kWays, "uniform sampler2D Shadow;\n", kKeptThere, kBetweenWalls, kReturned, kWorkedStone, kFromAbove, kOnStone, kShadeOfCliffs, kStoneOfWall, kPolished, kBladeInFloor, kMarkOnTop, kGlints, kSkyInWater, kSkyOnWater, kPoolAt, kRained, kOnWater, around ? kDarkOverWalls : "", around ? kDarkAround : "", kStreak, kThrownBack, kPolishedFloor, kReliefFull});
        add(kBody, "body", {kLight, kGameLight, kGusts, kSoaked, kLitWindows, kBodyCorner, kFamily, kBeating, kBodyVertex}, {"#define POLISHED\n", kToned, kSharp, kSkin, kPatternReads, kWorkedStone, kFromAbove, kNight, kLeastLight, kWetness, kShoulder, kReturns, kLight, kStill, kGameLight, kShining, kJewelLight, kPanes, kWetGlass, kPastWalls, kOnBlueStone, kInPicture, kSunlight, kOnWarm, kSoftShade, kRows, kPolished, kSteelOfBody, kBrighter, kGlints, kOnItsFloor, kFilm, kKeptThere, kKeptFromBody, kReturned, kMarkAbove, kOvercast, kBodyFull});
        add(kPlant, "plant", {reads, kLight, kStill, kKeptThere, kKeptFromPlant, kNight, kPastWalls, kSunlightAtCorners, kGusts, kGrowing, kToned, kWoodCorner, kPlantCorner, kMarkAbove, kPlantVertex}, {reads, kNight, kLeastLight, kShoulder, kLight, kStill, kShining, kPlantShape, kPlantFull, kWood, kWoodFull, kPlantFullMain});
        add(kMeadow, "meadow", {reads, kLight, kStill, kKeptThere, kKeptFromPlant, kPastWalls, kSunlightAtCorners, kGusts, kGrowing, kMeadowCorner, kMeadowVertex}, {reads, kToned, kNight, kShoulder, kLight, kStill, kMeadowShape, kMeadowFragment, kWays, kMeadowMain});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {"#define LIT\n", kSharp, kPatternReads, kNight, kWetness, kShoulder, kReturns, kLight, kStill, kShining, kKeptThere, kKeptFromFigure, kGate, kWading, kJewelLight, kCardReads, kIce, kCardFull});
    } else {
        if (quality == Quality::kSmallest && !std::getenv("BEYOND_FULL_RELIEF")) {
            const char* const dark_over = around ? kDarkOverWalls : "";
            const char* const close_piece = around ? kClose : "";
            add(kReliefFloorDry, "relief (floor, dry)", {"#define RELIEF_FLOOR\n#define RELIEF_DRY\n#define RELIEF_FLOOR_DRY\n", kReliefCorner, kFamily, kReliefVertex},
                {"#define RELIEF_FLOOR\n#define RELIEF_DRY\n#define RELIEF_FLOOR_DRY\n", kToned, kSharp, kSkinPlain, kPatternReads, close_piece, "uniform vec4 Night;\n", kShoulder, "uniform sampler2D Shadow;\n", kOnBlueStone, kSunlightOnCanvas, kOnWarm, kDrawn, kMarkOnTop, kSmoothStone, kPolishedPlain, dark_over, kReliefPlain});
            add(kRelief, "relief (floor)", {"#define RELIEF_FLOOR\n", reads, kLight, kGameLight, kDull, kKeptThere, kKeptAtCorners, kNight, kBehindWindows, kReliefCorner, kFamily, kLedgeOnTop, kTop, kShadeOfCliffs, kReliefVertex},
                {"#define RELIEF_FLOOR\n#define RELIEF_WET_FLOOR\n", kToned, kSharp, kSkinPlain, kPatternReads, close_piece, "uniform vec4 Night;\nuniform vec4 Soaked;\nuniform vec4 Burst;\n", kShoulder, "uniform sampler2D Shadow;\n", kOnBlueStone, kSunlightOnCanvas, kOnWarm, kDrawn, kWater, kPour, kPuddles, kPolished, kBladeInFloor, kMarkOnTop, kSkyInWater, kSkyOnWater, kPoolAt, kRainedPlain, kSmoothStone, kPolishedPlain, dark_over, kReliefPlain});
            add(kReliefWallDry, "relief (wall, dry)", {"#define RELIEF_WALL\n#define RELIEF_DRY\n", reads, kLight, kGameLight, kDull, kKeptThere, kKeptAtCorners, kNight, kBehindWindows, kReliefCorner, kFamily, kLedgeOnTop, kTop, kShadeOfCliffs, kReliefVertex},
                {"#define RELIEF_WALL\n#define RELIEF_DRY\n", kToned, kSharp, kSkinPlain, around ? kPatternReads : "", close_piece, "uniform vec4 Night;\n", kShoulder, "uniform sampler2D Shadow;\n", kOnBlueStone, kSunlightOnCanvas, kSunPast, kOnWarm, kDrawn, kLedgeOnTop, kTop, kFromAbove, kOnStone, kStoneOfWallPlain, kMarkOnTop, dark_over, kReliefPlain});
            add(kReliefWall, "relief (wall)", {"#define RELIEF_WALL\n", reads, kLight, kGameLight, kDull, kKeptThere, kKeptAtCorners, kNight, kBehindWindows, kReliefCorner, kFamily, kLedgeOnTop, kTop, kShadeOfCliffs, kReliefVertex},
                {"#define RELIEF_WALL\n", kToned, kSharp, kSkinPlain, kPatternReads, close_piece, "uniform vec4 Night;\n", kShoulder, "uniform sampler2D Shadow;\n", kOnBlueStone, kSunlightOnCanvas, kSunPast, kOnWarm, kDrawn, kWater, kPour, kLedgeOnTop, kTop, kFromAbove, kOnStone, kStoneOfWallPlain, kMarkOnTop, kSkyInWater, kSkyOnWater, dark_over, kReliefPlain});
        } else {
            add(kRelief, "relief", {reads, kLight, kGameLight, kDull, kKeptThere, kKeptAtCorners, kNight, kBehindWindows, kReliefCorner, kFamily, kLedgeOnTop, kTop, kShadeOfCliffs, kReliefVertex}, {"#define RELIEF_BOTH\n#define RELIEF_WET_FLOOR\n", kToned, kSharp, kSkinPlain, kPatternReads, kClose, kGusts, kNight, kShoulder, "uniform sampler2D Shadow;\n", kOnBlueStone, kSunlightOnCanvas, kSunPast, kOnWarm, kDrawn, kWater, kBrighter, kNetBelow, kPour, kRings, kPuddles, kLedgeOnTop, kTop, kFromAbove, kOnStone, kStoneOfWallPlain, kPolished, kBladeInFloor, kMarkOnTop, kSkyInWater, kSkyOnWater, kPoolAt, kRainedPlain, kSmoothStone, kPolishedPlain, around ? kDarkOverWalls : "", kReliefPlain});
            if (quality == Quality::kSmallest) numbers[kReliefFloorDry] = numbers[kReliefWallDry] = numbers[kReliefWall] = numbers[kRelief];
        }
        add(kBody, "body", {quality == Quality::kSmallest ? "#define BODY_GLINT\n" : "", kLight, kGameLight, kDull, kNight, kLeastLight, kLitWindows, kGusts, kBodyCorner, kFamily, kBodyVertex}, {kToned, kSharp, kSkinPlain, kFromAbove, kShoulder, kOnBlueStone, kSunlightOnCanvas, kOnWarm, kSoftShade, kRows, kPolished, kSteelOfBody, kBrighter, kOnItsFloor, kSunPast, kFilm, kMarkAbove, kBodyPlain});
        add(kStorey, "storey", {kLight, kGameLight, kDull, kNight, kLeastLight, kFamily, kToned, kShoulder, kBeating, kStoreyVertex}, {"uniform float Time;\n", kFilm, kStoreyFragment});
        add(kSingleLeaves, "leaves", {kGrowing, kWoodCorner, kPlantPageVertex}, {"#undef smoothstep\n", kToned, kShoulder, kPlantPageLight, kPlantShape, kPlantPlain, kWood, kWoodPlain, kPlantPlainMain});
        add(kSingleBlades, "blades", {"#define BLADE_PAGE\n", kGrowing, kMeadowCorner, kMeadowPictureVertex}, {"#undef smoothstep\n#define BLADE_PAGE\n", kToned, kShoulder, kMeadowShape, kMeadowPictureFragment});
        add(kPlant, "plant", {kLight, kDull, kNight, kLeastLight, kPastWalls, kSunlightAtCorners, kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantNet, kMeadowCorner, kMarkAbove, kPlantNetVertex}, {kShoulder, kPlantNetFragment});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {kSharp, kShoulder, kGate, kWading, kJewelLight, kCardReads, kIcePlain, kCardPlain});
    }
    add(kFigure, "figure", {kFigureVertex, kFigureVertexMain}, {kFigureFragment, kShoulder, kGate, kBrighter, kFigurePlain, kFigureMain});
    numbers[kGameFigure] = add_game_figure(kGameFigure, "game figure", quality, around, kFigureVertexMain, {kOwnColours, kShoulder, kGate, kBrighter, kFigurePlain, kGameFigureMain});
    if (!around) numbers[kPagedFigure] = add_game_figure(kPagedFigure, "figure on its page", quality, false, "void main() { drawn_by_the_game(); }\n", {kOwnColours, kPagedFigureMain});
    add(kPaintedThing, "painted things", {kLight, kGameLight, kNight, kLeastLight, "uniform vec3 FromGround;\n", kPaintedVertex}, {kShoulder, kPaintedFragment});
    add(kPoolFlat, "pool table", {kLight, kGameLight, kPoolLight, kPoolFlatVertex}, {kShoulder, kPatternReads, kPoolShine, kPoolFlatFragment});
    add(kPoolRound, "balls and cues", {kLight, kGameLight, kPoolLight, kPoolRoundVertex}, {kShoulder, kPoolShine, kPoolRoundFragment});
    add(kIceTable, "table of ice", {kIceVertex}, {kIceFragment});
    if (const int original = graphics_.find_shader("shd_PixelRender"); original >= 0 && !has_all && !around) {
        numbers[kTiles] = add_shader(kTiles, original, "tiles", join({kPrecision, kGameLamps, kTileCorner}), join({kPrecision, kGameLamps, kTileFragment}));
    }
    add(kFall, "fall", {kLight, kDull, kGameLight, kFalling, kFallVertex}, {kShoulder, kFalling, kFallFragment});
    add(kDrain, "drain", {kLight, kDull, kGameLight, kFalling, kDrainVertex}, {kShoulder, kPatternReads, kNetBelow, kDrainFragment});
    add(kLake, "lake", {kLight, kDull, kLakeVertex}, {kShoulder, kPatternReads, kNetBelow, kLakeGlass, kLakeLook});
    add(kSilt, "silt", {kLight, kDull, kLakeVertex}, {kShoulder, kLakeGlass, kLakeSilt});
    add(kBack, "back", {kBehind, kBackVertex}, {kBackFragment});
    add(kDistant, "what lies around", {kBehind, kFarFire, kDistantVertex}, {kDistantFragment});
    if (is_lit) add(kRooms, "rows of the rooms", {kRoomsVertex}, {kRoomsFragment});
    add(kRill, "threads of water", {kLight, kDull, kNight, kRillVertex}, {kShoulder, kRillFragment});
    if (has_all) {
        add(kFairyPool, "pool of the fairies", {kLight, kGameLight, kFairyPoolVertex},
            {kPatternReads, kNight, kShoulder, kReturns, kLight, kStill, kShining, kJewelLight, kPanes, kWetGlass, kPastWalls, kOnBlueStone, kInPicture, kSunlight, "uniform sampler2D Shadow;\n", kKeptThere, kBetweenWalls, kReturned, kFairyPoolReads, kFairyNet, kFairyPoolFragment});
    } else {
        add(kFairyPool, "pool of the fairies", {kLight, kGameLight, kFairyPoolVertex}, {kPatternReads, kShoulder, kFairyPoolReads, kFairyNet, kFairyPoolFragment});
    }
    if (has_all) add(kWindow, "window", {kLight, kGameLight, kWindowVertex}, {kToned, kNight, kShoulder, kLight, kShining, kJewelLight, kPanes, kJewels, kBrighter, kWindowFragment});
    else add(kWindow, "window", {kLight, kGameLight, kDull, kNight, kWindowVertex}, {"#define WALL_WINDOW\n#define ONE_WINDOW\n", kToned, kShoulder, kJewelLight, kPanes, kJewels, kBrighter, kWindowFragment});
    if (has_all) add(kTallWindow, "tall window", {kLight, kGameLight, kTallWindowVertex}, {kToned, kNight, kShoulder, kLight, kShining, kJewelLight, kPanes, kWetGlass, kBrighter, kTallWindowFragment});
    else add(kTallWindow, "tall window", {kLight, kGameLight, kDull, kNight, kTallWindowVertex}, {"#define TALL_WINDOW\n#define ONE_WINDOW\n", kToned, kShoulder, kPanes, kWetGlass, kBrighter, kTallWindowFragment});
    add_flat(kSunbeam, "light below a window", {kJewelLight, kPanes, kSunbeamFragment});
    add(kShaft, "shaft of light", {kShaftVertex}, {kJewelLight, kPanes, kWetGlass, kShaftFragment});
    add_flat(kLava, "lava", {kPatternReads, kSharp, kShoulder, kBrighter, kLavaFragment});
    add(kWay, "way", {kLight, around ? kGameLight : "", kDull, kWayVertex}, {kToned, kSharp, has_all ? kSkin : is_lit ? kSkinPlain : "", kShoulder, around ? kPatternReads : "", around ? kWorkedStone : "", kWayFragment});
    add_flat(kFlame, "flame", {kBrighter, kBurning, kRisingFlame, kCoals, kFlameFragment});
    add_flat(kTorch, "torch", {kBrighter, kBurning, kRisingFlame, kTorchFragment});
    add(kEmber, "ember", {kEmberVertex}, {kBrighter, kBurning, kRisingFlame, kCoals, kEmberFragment});
    add_flat(kGlow, "glow of a moment", {kBrighter, kGlowFragment});
    add_flat(kScreenLight, "light of a screen", {kScreenLightFragment});
    add(kSpot, "light that turns", {kSpotVertex}, {kSpotFragment});
    add(kBodyOfLight, "body of light", {kGusts, kBodyCorner, kBodyOfLightVertex}, {kShoulder, kBrighter, kBodyOfLightFragment});
    if (is_lit) add_flat(kFringe, "mist at the edges", {kFringeMist, kFringeFragment});
    else add(kFringe, "mist at the edges", {kFringeMist, kFringeNetVertex}, {kFringeNetFragment});
    add(kFringeThing, "what drifts in it", {kFringeThingVertex}, {kFringeThingFragment});
    add(kStairwell, "stairwell", {kStairwellVertex}, {kShoulder, kNightStars, kStairwellFragment});
    add(kSoot, "soot on walls", {kSootVertex}, {kSootFragment});
    add(kParticle, "particles", {kParticleVertex}, {kBrighter, kBurning, kRisingFlame, kParticleFragment});
    add(kSign, "signs", {kSignVertex}, {kBrighter, kSignFragment});
    add(kThread, "threads of sand", {kThreadVertex}, {kThreadFragment});
    add(kRain, "rain", {kRainVertex}, {kRainFragment});
    if (is_lit) add(kFog, "fog", {kLight, kNight, kFogVertex}, {kPatternReads, kShoulder, kFogFragment});
    add(kGroundFog, "fog on the ground", {kLight, kNight, kShoulder, kFogDense, kGroundFogVertex}, {kPatternReads, kShoulder, kFogForm, kFogDense, kGroundFogFragment});

    // --- What they are drawn with --------------------------------------------------------------------------------------
    add_flat(kShoreWide, "wide shore", {kShoreWideFragment});
    add_flat(kShoreAcross, "shore across", {"#define FIRST\n", kShoreSoftFragment});
    add_flat(kShoreDown, "shore down", {kShoreSoftFragment});
    add_flat(kShore, "shore", {kShoreFragment});
    add(kTouch, "touch", {kTouchVertex}, {kTouchFragment});
    if (!has_all) add_flat(kLakePatch, "light of the lake", {kJewelLight, kPanes, kLakePatchFragment});
    if (!has_all) add_flat(kJewelPatch, "light through coloured glass", {kJewelLight, kPanes, kPastWalls, kOnGround, kJewelFragment});
    if (!has_all) add(kSunPatch, "light from windows", {kSunlightVertex}, {kJewelLight, kPanes, kWetGlass, kPastWalls, kOnGround, kPastThings, kSunlightFragment});
    add(kMovingShade, "shade of who moves", {kMovingShadeVertex}, {kShadeOfSolid, kMovingShadeFragment});
    add(kShadeInWindow, "shade of who moves in the light of a window", {kMovingShadeVertex}, {kShadeOfSolid, kShadeInWindowFragment});
    add(kFireShadowBox, "shadow of a lamp (box)", {kFireShadowVertex}, {has_all ? kKeptUntil : "", "#define SHADOW_SOLID\n#define SHADOW_BOX\n", kFireShadowFragment});
    add(kFireShadowRound, "shadow of a lamp (round)", {kFireShadowVertex}, {has_all ? kKeptUntil : "", "#define SHADOW_SOLID\n", kFireShadowFragment});
    add(kFireShadowFigure, "shadow of a lamp (figure)", {kFireShadowVertex}, {has_all ? kKeptUntil : "", kFireShadowFragment});
    if (!has_all) {
        add(kFireShadowBoxWindow, "shadow of a lamp (box, window)", {kFireShadowVertex}, {kInPicture, kPictures, "#define SHADOW_SOLID\n#define SHADOW_BOX\n#define WINDOWS\n", kFireShadowFragment});
        add(kFireShadowRoundWindow, "shadow of a lamp (round, window)", {kFireShadowVertex}, {kInPicture, kPictures, "#define SHADOW_SOLID\n#define WINDOWS\n", kFireShadowFragment});
        add(kFireShadowFigureWindow, "shadow of a lamp (figure, window)", {kFireShadowVertex}, {kInPicture, kPictures, "#define WINDOWS\n", kFireShadowFragment});
    }
    if (has_all) {
        add_flat(kOutline, "outlines of figures", {kOutlineFragment});
        add(kRoamingShade, "shade of lamps that go about", {kRoamingVertex}, {kKeptUntil, kRoamingFragment});
        add(kSwayingShade, "shade of lamps that stand still", {kRoamingVertex}, {kSwayingFragment});
    }
    add(kMark, "marks on the floor", {kMarkVertex}, {kMarkFragment});
    add_flat(kPassing, "shade of what swims above", {kPassingFragment});
    if (!has_all) add_flat(kStillOnFloor, "shade on the floors", {kStillOnFloorFragment});
    if (!has_all) add_flat(kStillInLight, "what the light of windows ends on", {kStillInLightFragment});
    add_flat(kShape, "shape", {kShapeFragment});
    add_flat(kShapeBelow, "shape below what flies", {"#define BELOW\n", kShapeFragment});
    add(kBough, "shade of boughs", {kTouchVertex}, {kBoughFragment});
    if (has_all) add_flat(kThrown, "light from the floors", {kLight, kStill, kNight, kToned, kJewelLight, kPanes, kWetGlass, kPastWalls, kOnBlueStone, kInPicture, kSunlight, kOnWarm, kFromWindows, kKeptThere, kThrownFragment});
    else add_flat(kThrown, "light from the floors", {kLight, kStill, kNight, kToned, kOnBlueStone, kSunlightOnCanvas, kOnWarm, kFromWindows, kKeptThere, kThrownFragment});
    add_flat(kSpread, "spread light", {kReadPlain, kWideBlur, kBlurMain});
    if (is_lit) {
        add(kMist, "mist", {kLight, kDull, kGusts, kShoulder, kMistVertex}, {kMistFragment});
        add_flat(kFigureHeight, "heights of figures", {kPageReads, kHeightFragment});
        add_flat(kFigureSlope, "slopes of figures", {kPageReads, kSlopeFragment});
    }
    add_flat(kFigurePaint, "colours of figures", {kPageReads, kPaintFragment});
    add_flat(kWithoutLines, "things without lines", {kWithoutLinesFragment});
    if (is_lit) {
        add(kWallShade, "shade of walls", {kWallShadeVertex}, {kWallShadeFragment});
        add(kBodyShade, "shade of bodies", {kGusts, kBodyCorner, kBodyShadeVertex}, {kBodyShadeFragment});
        if (has_all) add(kPlantShade, "shade of plants", {kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantShadeVertex}, {kPlantShape, kPlantShadeFragment});
        else add(kPlantShade, "shade of plants", {kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantNet, kPlantNetShadeVertex}, {kPlantNetShadeFragment});
    }
    add_flat(kStars, "stars", {kNightStars, kCloudVolume, kStarsFragment});
    if (has_all) {
        add(kPrint, "prints of feet", {kPrintVertex}, {kPrintFragment});
        add_flat(kFineSkin, "skin of finer drawings", {kFineSkinFragment});
        add(kBodyMirrored, "mirrored bodies", {kLight, kGameLight, kGusts, kBodyCorner, kBodyMirroredVertex}, {kBodyMirroredFragment});
        add(kPlantMirrored, "mirrored plants", {kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantMirroredVertex}, {kPlantShape, kPlantMirroredFragment});
        add(kWallMirrored, "mirrored walls", {kWallMirroredVertex}, {kWallMirroredFragment});
        add(kMeadowMirrored, "mirrored meadow", {kGusts, kGrowing, kMeadowCorner, kMeadowMirroredVertex}, {kMeadowShape, kMeadowMirroredFragment});
    } else if (is_lit) {
        add(kReliefLight, "light of the relief", {kReliefCorner, kReliefLightVertex},
            {kSharp, kPatternReads, kNight, kWetness, kShoulder, kLight, kLightLines, kShining, kInPicture, kPictures, kOnBlueStone, kSunlightOnCanvas, kOnWarm, kKeptThere, kBetweenWalls, kStreak, kThrownBack, kPolishOnCanvas, kSmoothStone, kDrawn, kLampsOnWater, kReliefLightHead, kWays, kReliefLightMain});
    } else {
        add(kFloorLight, "light of a floor", {kFloorLightVertex}, {kKeptThere, kFloorLightFragment});
        add_flat(kStillOnSkin, "shade on the skins", {kStillOnSkinFragment});
    }

    // --- The lens ------------------------------------------------------------------------------------------------------
    if (has_all) {
        add_flat(kReduced, "reduced", {kReadScene, kReduce, kBlurMain});
        add_flat(kFarReduced, "far reduced", {"#define FAR\n", kFarAway, kReadScene, kReduce, kBlurMain});
    }
    if (wants_bright_) add_flat(kBrightLight, "bright light", {kReadLight, kReduce, kBlurMain});
    add_flat(kSoftAcross, "soft across", {kReadScene, kBlur, kBlurMain});
    add_flat(kSoftDown, "soft down", {kReadPlain, kBlur, kBlurMain});
    add_flat(kWideAcross, "glow", {kReadGlow, kWideBlur, kBlurMain});
    add_flat(kWideDown, "air", {kReadPlain, kWideBlur, kAirMain});
    add(kLens, "lens", {kFocus, kLensVertex}, {kFocus, kGrading, kLensMain});
    add(kStagedLens, "staged lens", {kFocus, kLensVertex}, {"#define STAGED\n", kFocus, kGrading, kStaged, kLensMain});
    if (is_lit) {
        add(kFarLens, "far lens", {kFocus, kLensVertex}, {"#define FAR\n", kFarAway, kFocus, kGrading, kLensMain});
        add_flat(kFarSoftAcross, "far soft across", {"#define FAR\n", kFarAway, kReadScene, kBlur, kBlurMain});
    } else {
        add_flat(kEnlarged, "enlarged", {kSharp, kEnlargedFragment});
    }
}

// The game draws many things with a shader of its own, for its palettes and dark rooms. Our light comes on top of what that gives.
int ShaderSet::add_game_figure(Kind kind, const char* name, Quality quality, bool around, const char* vertex, Pieces fragment) {
    const int original = graphics_.find_shader("shd_PixelRender");
    if (original < 0) return -1;
    std::string texts[2] = {std::string(graphics_.vertex_text(original)), std::string(graphics_.fragment_text(original))};
    for (std::string& text : texts) {
        const size_t main = text.find("void main");
        if (main == std::string::npos) return -1;
        text.replace(main, 9, "void drawn_by_the_game");
    }
    return add_shader(kind, original, name, complete(quality, wants_bright_, texts[0] + vertex),
                      kDerivatives + complete(quality, wants_bright_, texts[1] + (around ? cut_out(kFromAround + join(fragment)) : join(fragment))));
}

void ShaderSet::want_bright(bool is_bright) {
    if (is_bright != wants_bright_) asked_since_ = Stopwatch::now();
    wants_bright_ = is_bright;
}

std::vector<int> ShaderSet::of_other_light() const {
    std::vector<int> all;
    const int first = wants_bright_ ? 0 : kQualities;
    for (int set = first; set < first + kQualities; set++) all.insert(all.end(), all_[set].begin(), all_[set].end());
    return all;
}

void ShaderSet::add_around(Quality quality) {
    add_all(quality, true);
    const auto add = [&](Kind kind, const char* name, Pieces vertex, Pieces fragment) { this->add(quality, true, kind, name, vertex, fragment); };
    add(kAroundAir, "air around him", {kPlainVertex}, {kFromAround, kReadPlain, kWideBlur, kAirMain});
    if (is_full(quality)) {
        add(kDarkness, "dark around a room", {kPlainVertex}, {kDarkOverWalls, kDarkAround, kDarkFragment});
        add(kAroundLens, "lens behind him", {kFocus, kLensVertex}, {kFromAround, kFocus, kGrading, kLensMain});
        add(kAroundStaged, "staged lens behind him", {kFocus, kLensVertex}, {"#define STAGED\n", kFromAround, kFocus, kGrading, kStaged, kLensMain});
        return;
    }
    // Every leaf and every blade, and their shadows as the full qualities have them
    add(kAroundPlant, "plant from all sides", {kLight, kDull, kNight, kLeastLight, kPastWalls, kSunlightAtCorners, kGusts, kGrowing, kWoodCorner, kPlantCorner, kMarkAbove, kPlantVertex},
        {kNight, kShoulder, kLight, kShining, kPlantShape, kPlantAround, kWood, kPlantAroundMain});
    add(kAroundMeadow, "meadow from all sides", {kLight, kDull, kNight, kPastWalls, kSunlightAtCorners, kGusts, kGrowing, kMeadowCorner, kMeadowAroundVertex}, {kToned, kShoulder, kMeadowShape, kMeadowAroundMain});
    add(kReduced, "reduced", {kPlainVertex}, {kReadScene, kReduce, kBlurMain});
    if (quality > Quality::kSmallest) add(kAroundPlantShade, "shade of plants from all sides", {kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantShadeVertex}, {kPlantShape, kPlantShadeFragment});
}

std::vector<int> ShaderSet::for_first_picture() {
    if (!is_added(requested())) add(requested());
    std::vector<int> missing;
    for (const int shader : all_asked_for()) {
        if (!graphics_.is_prepared(shader) && std::find(missing.begin(), missing.end(), shader) == missing.end()) missing.push_back(shader);
    }
    return missing;
}

std::vector<int> ShaderSet::for_rooms() const {
    std::vector<int> missing;
    if (!is_asked()) return missing;
    const auto quality = static_cast<Quality>(asked_);
    if (!is_added(quality)) return missing;
    const int set = set_of(quality);
    const auto add_missing = [&](const auto& kinds) {
        const auto add_one = [&](int shader) {
            if (shader >= 0 && !graphics_.is_prepared(shader) && std::find(missing.begin(), missing.end(), shader) == missing.end()) missing.push_back(shader);
        };
        for (const Kind kind : kinds) {
            add_one(numbers_[set][kind]);
            if (goes_around_[set]) add_one(around_[set][kind]);
        }
    };
    if (is_full(quality)) add_missing(kInRooms);
    else if (quality == Quality::kSmallest && numbers_[set][kReliefFloorDry] != numbers_[set][kRelief]) add_missing(kInSmallRooms);
    return missing;
}

void ShaderSet::add(Quality quality) {
    const int set = set_of(quality);
    if (!added_[set]) add_all(quality, false);
    added_[set] = true;
    if (sees_around_ && !goes_around_[set]) add_around(quality), goes_around_[set] = true;
    std::vector<int>& all = all_[set];
    // Before the title can be seen it has no need of a pool in the dungeon or a window, nor in Low of the three room-only relief variants.
    // HeadStart goes on with these when it has time. On Mesa the title goes on with these in a second context.
    const bool split_small = quality == Quality::kSmallest && numbers_[set][kReliefFloorDry] != numbers_[set][kRelief];
    std::vector<int>& outside = outside_[set];
    outside.clear();
    for (int kind = 0; kind < kKinds; kind++) {
        if (is_full(quality) && std::find(std::begin(kInRooms), std::end(kInRooms), kind) != std::end(kInRooms)) continue;
        if (split_small && std::find(std::begin(kInSmallRooms), std::end(kInSmallRooms), kind) != std::end(kInSmallRooms)) continue;
        outside.push_back(numbers_[set][kind]);
    }
    all = outside;
    if (is_full(quality)) {
        for (const Kind kind : kInRooms) all.push_back(numbers_[set][kind]);
    } else if (split_small) {
        for (const Kind kind : kInSmallRooms) all.push_back(numbers_[set][kind]);
    }
    auto& forest = forest_[set];
    forest = outside;
    for (int kind = 0; goes_around_[set] && kind < kKinds; kind++) {
        if (around_[set][kind] == numbers_[set][kind]) continue;
        all.push_back(around_[set][kind]);
        if (is_full(quality) && std::find(std::begin(kInRooms), std::end(kInRooms), kind) != std::end(kInRooms)) continue;
        if (split_small && std::find(std::begin(kInSmallRooms), std::end(kInSmallRooms), kind) != std::end(kInSmallRooms)) continue;
        forest.push_back(around_[set][kind]);
    }
}

void ShaderSet::see_around(const std::vector<int>& more) {
    more_around_ = more;
    if (std::exchange(sees_around_, true)) return;
    asked_since_ = Stopwatch::now();
    if (is_chosen_ && are_bright() == wants_bright_) add(quality());
}

void ShaderSet::go_around(bool does) {
    if (does && !sees_around_) see_around();
    is_around_ = does;
}

void ShaderSet::choose(Quality quality) {
    add(quality);
    chosen_ = set_of(quality);
    is_chosen_ = true;
    // What another quality has left in one that both have is not meant for this one.
    for (const int shader : all_[chosen_]) graphics_.clear_uniforms(shader);
    for (const Pattern pattern : {kNoise, kGrain, kLeaves, kBark}) {
        while (needs(quality, pattern) && !patterns_[pattern]) make_part(pattern);
    }
}

// --- Before they are needed ------------------------------------------------------------------------------------------

namespace {

// What the scripts ask of every page of ours when the first one comes (NovaUI_Init), and the shader of the game's own things. Other pages and
// the game have more of them.
constexpr std::string_view kOfEveryPage[] = {"shd_NovaLetters", "shd_NovaSprite", "shd_NovaSerif", "shd_NovaHeart", "shd_NovaGlyph",
                                             "shd_NovaBlur", "shd_NovaPanel", "shd_NovaShade", "shd_NovaLight", "shd_PixelRender"};

}  // namespace

void ShaderSet::ask_for(Quality quality, const std::vector<int>& more, bool title) {
    title_ = title;
    in_forest_ = forest_around_ = false;
    if (asked_ != static_cast<int>(quality)) asked_since_ = Stopwatch::now();
    asked_ = static_cast<int>(quality);
    more_ = more;
}

void ShaderSet::ask_for_forest(Quality quality, bool around) {
    ask_for(quality, {}, true);
    in_forest_ = true;
    forest_around_ = around;
}

void ShaderSet::leave_forest(bool later) {
    first_.clear();
    first_set_ = later ? set_of(requested()) : -1;
    if (!later) return;
    const auto title = FirstUses::names(true);
    for (const int shader : outside_[first_set_]) {
        if (shader >= 0 && std::find(title.begin(), title.end(), graphics_.shader_name(shader)) != title.end()) first_.push_back(shader);
    }
}

double ShaderSet::asked_for() const { return Stopwatch::now() - asked_since_; }

std::vector<int> ShaderSet::all_asked_for(bool rooms) const {
    std::vector<int> all = first_pages_;
    if (!is_asked()) return all;
    for (const std::vector<int>* const some : {&pages_, &more_}) all.insert(all.end(), some->begin(), some->end());
    for (const int shader : rooms ? all_[set_of(requested())] : wanted(requested())) if (shader >= 0) all.push_back(shader);
    if (!title_ || forest_around_) all.insert(all.end(), more_around_.begin(), more_around_.end());
    return all;
}

bool ShaderSet::are_there(const std::vector<int>& shaders) const {
    return std::all_of(shaders.begin(), shaders.end(), [&](int shader) { return graphics_.is_prepared(shader); });
}

bool ShaderSet::are_there() const { return asked_ < 0 ? are_there(first_pages_) : ready(static_cast<Quality>(asked_)); }

bool ShaderSet::ready(Quality quality) const {
    if (!is_added(quality) || count_missing(quality) > 0) return false;
    for (int pattern = 0; pattern < kPatterns; pattern++) {
        if (needs(quality, static_cast<Pattern>(pattern)) && !patterns_[pattern]) return false;
    }
    return are_there(first_pages_) && are_there(pages_) && are_there(more_) && ((title_ && !forest_around_) || are_there(more_around_));
}

int ShaderSet::count_missing(Quality quality) const {
    if (!is_added(quality)) return kKinds;
    const std::vector<int>& all = wanted(quality);
    return static_cast<int>(std::count_if(all.begin(), all.end(), [&](int shader) { return !graphics_.is_prepared(shader); }));
}

void ShaderSet::know(const Translated& before) {
    translated_ += before.count;
    translating_ += before.seconds;
}

double ShaderSet::time_left() const {
    constexpr int kSome = 5;         // so many tell how long one takes
    constexpr double kLonger = 1.5;  // Those of the scene come last, and they are longer than the others.
    if (asked_ < 0 || translated_ < kSome) return 0;
    return count_missing(static_cast<Quality>(asked_)) * kLonger * translating_ / translated_;
}

double ShaderSet::share() const {
    double all = 0, there = 0;
    const auto count = [&](int shader) {
        if (shader < 0) return;
        const double length = static_cast<double>(graphics_.vertex_text(shader).size() + graphics_.fragment_text(shader).size());
        all += length;
        there += graphics_.is_prepared(shader) ? length : 0;
    };
    for (const std::vector<int>* const some : {&first_pages_, &pages_, &more_}) std::for_each(some->begin(), some->end(), count);
    if (asked_ >= 0) {
        const Quality quality = requested();
        if (!is_added(quality)) return 0;
        const std::vector<int>& list = wanted(quality);
        std::for_each(list.begin(), list.end(), count);
        if (!title_ || forest_around_) std::for_each(more_around_.begin(), more_around_.end(), count);
    } else {
        if (!added_[0]) return 0;
        std::for_each(std::begin(numbers_[0]), std::end(numbers_[0]), count);
    }
    if (on_side_ > 0) there += (all - there) * on_side_;
    return all > 0 ? there / all : 0;
}

ShaderSet::Progress ShaderSet::progress() const {
    Progress result;
    const auto count = [&](int shader) {
        if (shader < 0) return;
        result.all++;
        result.done += graphics_.is_prepared(shader);
    };
    for (const std::vector<int>* const some : {&first_pages_, &pages_, &more_}) std::for_each(some->begin(), some->end(), count);
    if (asked_ >= 0) {
        const Quality quality = requested();
        if (!is_added(quality)) return {};
        const std::vector<int>& list = wanted(quality);
        std::for_each(list.begin(), list.end(), count);
        if (!title_ || forest_around_) std::for_each(more_around_.begin(), more_around_.end(), count);
    } else {
        if (!added_[0]) return {};
        std::for_each(std::begin(numbers_[0]), std::end(numbers_[0]), count);
    }
    if (on_side_ > 0) result.done = std::min(result.all, result.done + static_cast<int>(std::lround((result.all - result.done) * on_side_)));
    return result;
}

// Does the next part of one that is not there yet. False if there is nothing to do for it now.
bool ShaderSet::prepare(int shader) {
    constexpr int kAtOnce = 6;  // so many the system may have on the side
    if (busy_ == kAtOnce || graphics_.is_prepared(shader)) return false;
    const double begun = Stopwatch::now();
    const bool has_done_something = graphics_.prepare_shader(shader);
    if (const double seconds = Stopwatch::now() - begun; seconds > longest_part_.seconds) longest_part_ = {graphics_.shader_name(shader), seconds};
    const bool is_new = !graphics_.was_kept(shader);
    translated_ += is_new && graphics_.is_prepared(shader);
    is_translating_ = is_translating_ || is_new;
    busy_ += !has_done_something;
    return has_done_something;
}

bool ShaderSet::prepare(const std::vector<int>& shaders) {
    return std::any_of(shaders.begin(), shaders.end(), [&](int shader) { return prepare(shader); });
}

// The next part of what this quality needs.
bool ShaderSet::prepare(Quality quality) {
    if (!is_added(quality)) return add(quality), true;
    if (prepare(wanted(quality)) || prepare(more_) || ((!title_ || forest_around_) && prepare(more_around_))) return true;
    for (int pattern = 0; pattern < kPatterns; pattern++) {
        if (needs(quality, static_cast<Pattern>(pattern)) && make_part(static_cast<Pattern>(pattern))) return true;
    }
    return false;
}

// False if there is nothing to do now.
bool ShaderSet::prepare_part() {
    busy_ = 0;
    if (prepare(first_pages_)) return true;
    return asked_ >= 0 && (prepare(pages_) || prepare(static_cast<Quality>(asked_)));
}

// Between two portions the picture is drawn, and the system goes on with those on the side.
void ShaderSet::count(double until) {
    if (waits_since_ == 0) return;
    waited_ += until - waits_since_;
    if (is_translating_) translating_ += until - waits_since_;
    waits_since_ = 0;
}

void ShaderSet::pause() { count(Stopwatch::now()); }

bool ShaderSet::work(double on_side) {
    on_side_ = on_side;
    constexpr double kPortion = 0.025;  // seconds. Hardly anything moves on a page that waits, so 30 pictures in one are enough for it
    if (first_pages_.empty() && pages_.empty()) find_pages();
    longest_part_ = {};
    if (are_there()) return waits_since_ = 0, false;
    const double begun = Stopwatch::now();
    count(begun);
    waits_since_ = begun;
    is_translating_ = false;
    // While the driver links, make the patterns here. They are textures of the window's context.
    if (on_side >= 0) {
        for (int pattern = 0; pattern < kPatterns; pattern++) {
            const Pattern which = static_cast<Pattern>(pattern);
            if (needs(requested(), which) && make_part(which)) break;
        }
        return true;
    }
    if (is_asked() && graphics_.sends_together()) {
        if (!is_added(requested())) add(requested());
        for (const int shader : all_asked_for()) {
            while (graphics_.send_ahead(shader)) {
                is_translating_ = true;
                if (Stopwatch::now() - begun >= kPortion) return true;
            }
        }
    }
    while (prepare_part() && Stopwatch::now() - begun < kPortion) {}
    if (are_missing()) return true;
    count(Stopwatch::now());
    return false;
}

void ShaderSet::find_pages() {
    for (const int shader : graphics_.find_shaders("shd_")) {
        const bool is_first = std::find(std::begin(kOfEveryPage), std::end(kOfEveryPage), graphics_.shader_name(shader)) != std::end(kOfEveryPage);
        (is_first ? first_pages_ : pages_).push_back(shader);
    }
}

// False if it is there.
bool ShaderSet::make_part(Pattern pattern) {
    if (patterns_[pattern]) return false;
    constexpr struct {
        void (*make)(Pixels& picture, int part);
        int parts;
    } kMade[] = {{make_noise, kNoiseParts}, {make_grain, kGrainParts}, {make_leaves, kLeavesParts}, {make_bark, kBarkParts}};
    kMade[pattern].make(making_[pattern], parts_[pattern]++);
    if (parts_[pattern] < kMade[pattern].parts) return true;
    patterns_[pattern] = graphics_.add_texture(making_[pattern]);
    if (pattern == kBark) {
        graphics_.add_smaller(patterns_[pattern]);
        small_bark_ = make_small_bark(making_[pattern]);
    }
    if (pattern == kNoise) noise_ = std::move(making_[pattern]);
    making_[pattern] = {};
    if (pattern == kBark || pattern == kGrain) lay_bark();
    return true;
}

// Bodies read all of their patterns from one texture, so bark lies there as well, twice beside each other.
void ShaderSet::lay_bark() {
    if (!patterns_[kGrain] || small_bark_.rgba.empty()) return;
    for (const int left : {0, small_bark_.width}) graphics_.fill_texture(patterns_[kGrain], {kGrownBark + left, 0, small_bark_.width, small_bark_.height}, small_bark_.rgba.data());
    small_bark_ = {};
}

float ShaderSet::paint_beds(float time) {
    if (!lacks_beds()) return 0;
    if (!beds_) beds_ = std::make_unique<BedPictures>();
    float took = 0;
    while (took < time) {
        const float step = beds_->step();
        took += step;
        if (step > 0) continue;
        beds_state_ = kPainted;
        break;
    }
    return took;
}

float ShaderSet::paint_close(float time) {
    float took = 0;
    while (took < time && lacks_close()) {
        const ClosePicture::Matter matter = missing_close();
        if (!painting_ || painting_->matter() != matter) painting_ = std::make_unique<ClosePicture>(matter);
        const float step = painting_->step();
        took += step;
        if (step > 0) continue;
        close_[matter] = graphics_.add_texture(painting_->picture());
        graphics_.add_smaller(close_[matter]);
        painting_.reset();
        break;
    }
    return took;
}

void ShaderSet::lay_beds() {
    if (beds_state_ != kPainted) return;
    const Pixels& beds = beds_->picture();
    graphics_.fill_texture(patterns_[kGrain], {kGrainWidth - beds.width, 0, beds.width, beds.height}, beds.rgba.data());
    beds_.reset();
    beds_state_ = kLaid;
}

}  // namespace beyond
