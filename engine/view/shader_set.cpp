#include "view/shader_set.h"

#include <algorithm>
#include <iterator>

#include "core/stopwatch.h"
#include "view/air_shaders.h"
#include "view/atlas.h"
#include "view/bark_picture.h"
#include "view/blade_shaders.h"
#include "view/body_shaders.h"
#include "view/brighter.h"
#include "view/cells.h"
#include "view/distant_shaders.h"
#include "view/ember_shaders.h"
#include "view/fall_shaders.h"
#include "view/figure_page_shaders.h"
#include "view/figure_shaders.h"
#include "view/fire_shadow_shaders.h"
#include "view/fire_shaders.h"
#include "view/floor_light_shaders.h"
#include "view/floor_shaders.h"
#include "view/fog_shaders.h"
#include "view/fringe_shaders.h"
#include "view/ground_form.h"
#include "view/jewel_shaders.h"
#include "view/lava_shaders.h"
#include "view/lens_shaders.h"
#include "view/made_pictures.h"
#include "view/matter.h"
#include "view/night_shaders.h"
#include "view/particle_shaders.h"
#include "view/meadow_shaders.h"
#include "view/mud_shaders.h"
#include "view/planed_wood.h"
#include "view/plant_page_shaders.h"
#include "view/plant_shaders.h"
#include "view/polish_shaders.h"
#include "view/rain_shaders.h"
#include "view/relief_shaders.h"
#include "view/roaming_shade_shaders.h"
#include "view/screen_shaders.h"
#include "view/shade_shaders.h"
#include "view/shaft_shaders.h"
#include "view/shaders.h"
#include "view/sign_shaders.h"
#include "view/skin_shaders.h"
#include "view/stage_shaders.h"
#include "view/stairwell_shaders.h"
#include "view/stone_shaders.h"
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

constexpr const char* kReturns = "#define RETURNS\n";  // before kLight: it knows what comes back from walls and floors (returned_light.h)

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

// What a text asks for comes before it: the quality, how high the blades in a floor are and the quads that show them, the number of one matter, and how
// many there are, because some shaders have numbers for each of them. One past the end of such a list would get whatever lies there.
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
    define("EARTH", true, " " + std::to_string(static_cast<double>(Matter::kEarth)));
    define("BLADE_HIGH", true, " " + std::to_string(GroundForm::kBladeHigh));
    define("BLADE_QUAD", true, " " + std::to_string(GroundForm::kBladeQuad));
    define("WHEEL_AT", true, written(Weathercock::hub() + Vector{0, 0, kLowerFloor + Weathercock::kPole.z}));
    define("AXLE", true, written(Weathercock::axle()));
    define("RINGS", true, " " + std::to_string(PlanedWood::kRings));
    define("PAINT_BOX", true, " " + std::to_string(static_cast<double>(Atlas::kPaints)));
    return defines + with_one_matrix(text);
}

}  // namespace

// Another quality may have the same one already.
int ShaderSet::add_shader(Kind kind, int original, const char* name, std::string vertex, std::string fragment) {
    for (int set = 0; set < kSets; set++) {
        const int other = numbers_[set][kind];
        if (added_[set] && other >= 0 && graphics_.vertex_text(other) == vertex && graphics_.fragment_text(other) == fragment) return other;
    }
    const std::string_view first = texts_.emplace_back(std::move(vertex)), second = texts_.emplace_back(std::move(fragment));
    return original < 0 ? graphics_.add_shader(name, first, second) : graphics_.add_variant(original, name, first, second);
}

void ShaderSet::add_all(Quality quality) {
    const bool is_lit = quality > Quality::kSmallest, has_all = is_full(quality);
    int(&numbers)[kKinds] = numbers_[set_of(quality)];
    std::fill(numbers, numbers + kKinds, -1);
    // Both halves of a shader share some uniforms, which must have the same precision in them.
    const auto add = [&](Kind kind, const char* name, Pieces vertex, Pieces fragment) {
        const std::string pixels = join(fragment), steps = pixels.find("smoothstep") == pixels.npos ? "" : kStraight;
        numbers[kind] = add_shader(kind, -1, name, complete(quality, wants_bright_, kPrecision + join(vertex)),
                                   kDerivatives + complete(quality, wants_bright_, kPrecision + steps + pixels));
    };
    const auto add_flat = [&](Kind kind, const char* name, Pieces fragment) { add(kind, name, {kPlainVertex}, fragment); };

    // --- The scene ---------------------------------------------------------------------------------------------------
    const char* const reads = graphics_.corners_read() ? "#define CORNERS_READ\n" : "";
    if (has_all) {
        add(kRelief, "relief", {kReliefCorner, kFamily, kReliefVertex}, {kToned, kSharp, kSkin, kPatternReads, kGusts, kNight, kWetness, kShoulder, kReturns, kLight, kStill, kGameLight, kLightLines, kShining, kPanes, kWetGlass, kSunlight, kOnWarm, kDrawn, kLedgeOnTop, kTop, kWater, kStrokes, kBrighter, kPour, kRings, kMud, kWays, "uniform sampler2D Shadow;\n", kKeptThere, kBetweenWalls, kReturned, kWorkedStone, kOnStone, kShadeOfCliffs, kStoneOfWall, kPolished, kBladeInFloor, kMarkOnTop, kGlints, kOnWater, kStreak, kThrownBack, kPolishedFloor, kReliefFull});
        add(kBody, "body", {kLight, kGameLight, kGusts, kBodyCorner, kFamily, kBodyVertex}, {kToned, kSharp, kSkin, kPatternReads, kWorkedStone, kNight, kWetness, kShoulder, kReturns, kLight, kStill, kGameLight, kShining, kPanes, kWetGlass, kSunlight, kOnWarm, kSoftShade, kRows, kPolished, kSteelOfBody, kBrighter, kGlints, kOnItsFloor, kKeptThere, kKeptFromBody, kReturned, kMarkAbove, kBodyFull});
        add(kPlant, "plant", {reads, kLight, kStill, kKeptThere, kKeptFromPlant, kNight, kSunlightAtCorners, kGusts, kGrowing, kToned, kWoodCorner, kPlantCorner, kMarkAbove, kPlantVertex}, {reads, kNight, kShoulder, kLight, kStill, kShining, kPlantShape, kPlantFull, kWood, kWoodFull, kPlantFullMain});
        add(kMeadow, "meadow", {reads, kLight, kStill, kKeptThere, kKeptFromPlant, kSunlightAtCorners, kGusts, kGrowing, kMeadowCorner, kMeadowVertex}, {reads, kToned, kNight, kShoulder, kLight, kStill, kMeadowShape, kMeadowFragment, kWays, kMeadowMain});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {"#define LIT\n", kSharp, kPatternReads, kNight, kWetness, kShoulder, kReturns, kLight, kStill, kShining, kKeptThere, kKeptFromFigure, kGate, kWading, kCardReads, kIce, kCardFull});
    } else {
        add(kRelief, "relief", {reads, kLight, kGameLight, kDull, kKeptThere, kKeptAtCorners, kNight, kBehindWindows, kReliefCorner, kFamily, kLedgeOnTop, kTop, kShadeOfCliffs, kReliefVertex}, {kToned, kSharp, kSkinPlain, kPatternReads, kGusts, kNight, kShoulder, kSunlightOnCanvas, kOnWarm, kDrawn, kWater, kBrighter, kPour, kRings, kPuddles, kLedgeOnTop, kOnStone, kStoneOfWallPlain, kPolished, kBladeInFloor, kMarkOnTop, kSmoothStone, kPolishedPlain, kReliefPlain});
        add(kBody, "body", {kLight, kGameLight, kDull, kNight, kGusts, kBodyCorner, kFamily, kBodyVertex}, {kToned, kSharp, kSkinPlain, kShoulder, kSunlightOnCanvas, kOnWarm, kSoftShade, kRows, kPolished, kSteelOfBody, kBrighter, kOnItsFloor, kMarkAbove, kBodyPlain});
        add(kStorey, "storey", {kLight, kGameLight, kDull, kNight, kGusts, kBodyCorner, kFamily, kBodyVertex}, {kToned, kShoulder, "uniform vec4 Canvas;\n", kSoftShade, kStoreyPlain});
        add(kSingleLeaves, "leaves", {kLight, kDull, kNight, kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantVertex}, {"#undef smoothstep\n", kToned, kShoulder, kLight, kShining, kPlantShape, kPlantPlain, kWood, kWoodPlain, kPlantPlainMain});
        add(kSingleBlades, "blades", {kGusts, kGrowing, kMeadowCorner, kMeadowPictureVertex}, {"#undef smoothstep\n", kToned, kShoulder, kMeadowShape, kMeadowPictureFragment});
        add(kPlant, "plant", {kLight, kDull, kNight, kSunlightAtCorners, kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantNet, kMeadowCorner, kMarkAbove, kPlantNetVertex}, {kShoulder, kPlantNetFragment});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {kSharp, kShoulder, kGate, kWading, kCardReads, kIcePlain, kCardPlain});
    }
    add(kFigure, "figure", {kFigureVertex, kFigureVertexMain}, {kFigureFragment, kShoulder, kGate, kBrighter, kFigurePlain, kFigureMain});
    numbers[kGameFigure] = add_game_figure(kGameFigure, "game figure", quality, kFigureVertexMain, {kOwnColours, kShoulder, kGate, kBrighter, kFigurePlain, kGameFigureMain});
    numbers[kPagedFigure] = add_game_figure(kPagedFigure, "figure on its page", quality, "void main() { drawn_by_the_game(); }\n", {kOwnColours, kPagedFigureMain});
    if (const int original = graphics_.find_shader("shd_PixelRender"); original >= 0 && !has_all) {
        numbers[kTiles] = add_shader(kTiles, original, "tiles", join({kPrecision, kGameLamps, kTileCorner}), join({kPrecision, kGameLamps, kTileFragment}));
    }
    add(kFall, "fall", {kLight, kDull, kGameLight, kFalling, kFallVertex}, {kShoulder, kFalling, kFallFragment});
    add(kBack, "back", {kBehind, kBackVertex}, {kBackFragment});
    add(kDistant, "what lies around", {kBehind, kFarFire, kDistantVertex}, {kDistantFragment});
    if (is_lit) add(kRooms, "rows of the rooms", {kRoomsVertex}, {kRoomsFragment});
    add(kRill, "threads of water", {kLight, kDull, kNight, kRillVertex}, {kShoulder, kRillFragment});
    if (has_all) add(kWindow, "window", {kLight, kGameLight, kWindowVertex}, {kToned, kNight, kShoulder, kLight, kShining, kPanes, kJewels, kBrighter, kWindowFragment});
    else add(kWindow, "window", {kLight, kGameLight, kDull, kNight, kWindowVertex}, {kToned, kShoulder, kPanes, kJewels, kBrighter, kWindowFragment});
    if (has_all) add(kTallWindow, "tall window", {kLight, kGameLight, kTallWindowVertex}, {kToned, kNight, kShoulder, kLight, kShining, kPanes, kWetGlass, kBrighter, kTallWindowFragment});
    else add(kTallWindow, "tall window", {kLight, kGameLight, kDull, kNight, kTallWindowVertex}, {kToned, kShoulder, kPanes, kWetGlass, kBrighter, kTallWindowFragment});
    add_flat(kSunbeam, "light below a window", {kPanes, kSunbeamFragment});
    add(kShaft, "shaft of light", {kShaftVertex}, {kPanes, kWetGlass, kShaftFragment});
    add_flat(kLava, "lava", {kPatternReads, kSharp, kShoulder, kBrighter, kLavaFragment});
    add(kWay, "way", {kLight, kDull, kWayVertex}, {kToned, kSharp, kShoulder, kWayFragment});
    add_flat(kFlame, "flame", {kBrighter, kBurning, kRisingFlame, kCoals, kFlameFragment});
    add_flat(kTorch, "torch", {kBrighter, kBurning, kRisingFlame, kTorchFragment});
    add(kEmber, "ember", {kEmberVertex}, {kBrighter, kBurning, kRisingFlame, kCoals, kEmberFragment});
    add_flat(kGlow, "glow of a moment", {kBrighter, kGlowFragment});
    add_flat(kScreenLight, "light of a screen", {kScreenLightFragment});
    add(kBodyOfLight, "body of light", {kGusts, kBodyCorner, kBodyOfLightVertex}, {kShoulder, kBrighter, kBodyOfLightFragment});
    if (is_lit) add_flat(kFringe, "mist at the edges", {kFringeMist, kFringeFragment});
    else add(kFringe, "mist at the edges", {kFringeMist, kFringeNetVertex}, {kFringeNetFragment});
    add(kFringeThing, "what drifts in it", {kFringeThingVertex}, {kFringeThingFragment});
    add(kStairwell, "stairwell", {kStairwellVertex}, {kShoulder, kStairwellFragment});
    add(kParticle, "particles", {kParticleVertex}, {kBrighter, kBurning, kRisingFlame, kParticleFragment});
    add(kSign, "signs", {kSignVertex}, {kBrighter, kSignFragment});
    add(kRain, "rain", {kRainVertex}, {kRainFragment});
    if (is_lit) add(kFog, "fog", {kLight, kNight, kFogVertex}, {kPatternReads, kShoulder, kFogFragment});

    // --- What they are drawn with --------------------------------------------------------------------------------------
    add_flat(kShoreWide, "wide shore", {kShoreWideFragment});
    add_flat(kShoreAcross, "shore across", {"#define FIRST\n", kShoreSoftFragment});
    add_flat(kShoreDown, "shore down", {kShoreSoftFragment});
    add_flat(kShore, "shore", {kShoreFragment});
    add(kTouch, "touch", {kTouchVertex}, {kTouchFragment});
    if (!has_all) add_flat(kSunPatch, "light from windows", {kPanes, kWetGlass, kSunlightFragment});
    add(kMovingShade, "shade of who moves", {kMovingShadeVertex}, {kMovingShadeFragment});
    add(kFireShadow, "shadow of a lamp", {kFireShadowVertex}, {kKeptUntil, kFireShadowFragment});
    if (has_all) {
        add_flat(kOutline, "outlines of figures", {kOutlineFragment});
        add(kRoamingShade, "shade of lamps that go about", {kRoamingVertex}, {kKeptUntil, kRoamingFragment});
        add(kSwayingShade, "shade of lamps that stand still", {kRoamingVertex}, {kSwayingFragment});
    }
    add(kMark, "marks on the floor", {kMarkVertex}, {kMarkFragment});
    if (!has_all) add_flat(kStillOnFloor, "shade on the floors", {kStillOnFloorFragment});
    add_flat(kShape, "shape", {kShapeFragment});
    add(kBough, "shade of boughs", {kTouchVertex}, {kBoughFragment});
    if (has_all) add_flat(kThrown, "light from the floors", {kLight, kStill, kNight, kToned, kPanes, kWetGlass, kSunlight, kOnWarm, kFromWindows, kKeptThere, kThrownFragment});
    else add_flat(kThrown, "light from the floors", {kLight, kStill, kNight, kToned, kSunlightOnCanvas, kOnWarm, kFromWindows, kKeptThere, kThrownFragment});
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
        add_flat(kStars, "stars", {kBrighter, kStarsFragment});
    }
    if (has_all) {
        add(kPrint, "prints of feet", {kPrintVertex}, {kPrintFragment});
        add_flat(kFineSkin, "skin of finer drawings", {kFineSkinFragment});
        add(kBodyMirrored, "mirrored bodies", {kLight, kGameLight, kGusts, kBodyCorner, kBodyMirroredVertex}, {kBodyMirroredFragment});
        add(kPlantMirrored, "mirrored plants", {kGusts, kGrowing, kWoodCorner, kPlantCorner, kPlantMirroredVertex}, {kPlantShape, kPlantMirroredFragment});
        add(kWallMirrored, "mirrored walls", {kWallMirroredVertex}, {kWallMirroredFragment});
        add(kMeadowMirrored, "mirrored meadow", {kGusts, kGrowing, kMeadowCorner, kMeadowMirroredVertex}, {kMeadowShape, kMeadowMirroredFragment});
    } else if (is_lit) {
        add(kReliefLight, "light of the relief", {kReliefCorner, kReliefLightVertex},
            {kSharp, kNight, kWetness, kShoulder, kLight, kLightLines, kShining, kSunlightOnCanvas, kOnWarm, kKeptThere, kBetweenWalls, kStreak, kThrownBack, kPolishOnCanvas, kSmoothStone, kDrawn, kReliefLightHead, kWays, kReliefLightMain});
    } else {
        add(kFloorLight, "light of a floor", {kFloorLightVertex}, {kShoulder, kLight, kNight, kLightLines, kShining, "uniform vec4 Pane, SunFall;\nuniform vec3 Sun;\n", kKeptThere, kBetweenWalls, kStreak, kThrownBack, kPolishOnCanvas, kFloorLightFragment});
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
int ShaderSet::add_game_figure(Kind kind, const char* name, Quality quality, const char* vertex, Pieces fragment) {
    const int original = graphics_.find_shader("shd_PixelRender");
    if (original < 0) return -1;
    std::string texts[2] = {std::string(graphics_.vertex_text(original)), std::string(graphics_.fragment_text(original))};
    for (std::string& text : texts) {
        const size_t main = text.find("void main");
        if (main == std::string::npos) return -1;
        text.replace(main, 9, "void drawn_by_the_game");
    }
    return add_shader(kind, original, name, complete(quality, wants_bright_, texts[0] + vertex), kDerivatives + complete(quality, wants_bright_, texts[1] + join(fragment)));
}

void ShaderSet::want_bright(bool is_bright) {
    if (is_bright != wants_bright_) asked_since_ = Stopwatch::now();
    wants_bright_ = is_bright;
}

void ShaderSet::add(Quality quality) {
    const int number = set_of(quality);
    if (!added_[number]) add_all(quality);
    added_[number] = true;
}

void ShaderSet::choose(Quality quality) {
    add(quality);
    chosen_ = set_of(quality);
    is_chosen_ = true;
    // What another quality has left in one that both have is not meant for this one.
    for (const int shader : numbers_[chosen_]) graphics_.clear_uniforms(shader);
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

void ShaderSet::ask_for(Quality quality, const std::vector<int>& more) {
    if (asked_ != static_cast<int>(quality)) asked_since_ = Stopwatch::now();
    asked_ = static_cast<int>(quality);
    more_ = more;
}

double ShaderSet::asked_for() const { return Stopwatch::now() - asked_since_; }

bool ShaderSet::are_there(const std::vector<int>& shaders) const {
    return std::all_of(shaders.begin(), shaders.end(), [&](int shader) { return graphics_.is_prepared(shader); });
}

bool ShaderSet::are_there() const { return asked_ < 0 ? are_there(first_pages_) : ready(static_cast<Quality>(asked_)); }

bool ShaderSet::ready(Quality quality) const {
    const int number = set_of(quality);
    if (!added_[number] || count_missing(quality) > 0) return false;
    for (int pattern = 0; pattern < kPatterns; pattern++) {
        if (needs(quality, static_cast<Pattern>(pattern)) && !patterns_[pattern]) return false;
    }
    return are_there(first_pages_) && are_there(pages_) && are_there(more_);
}

int ShaderSet::count_missing(Quality quality) const {
    const int number = set_of(quality);
    if (!added_[number]) return kKinds;
    return static_cast<int>(std::count_if(std::begin(numbers_[number]), std::end(numbers_[number]), [&](int shader) { return !graphics_.is_prepared(shader); }));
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
    const int number = set_of(quality);
    if (!added_[number]) return add(quality), true;
    if (std::any_of(std::begin(numbers_[number]), std::end(numbers_[number]), [&](int shader) { return prepare(shader); }) || prepare(more_)) return true;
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

bool ShaderSet::work() {
    constexpr double kPortion = 0.025;  // seconds. Hardly anything moves on a page that waits, so 30 pictures in one are enough for it
    if (first_pages_.empty() && pages_.empty()) find_pages();
    longest_part_ = {};
    if (are_there()) return waits_since_ = 0, false;
    const double begun = Stopwatch::now();
    count(begun);
    waits_since_ = begun;
    is_translating_ = false;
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
    if (pattern == kBark) graphics_.add_smaller(patterns_[pattern]);
    if (pattern == kNoise) noise_ = std::move(making_[pattern]);
    making_[pattern] = {};
    return true;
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

void ShaderSet::lay_beds() {
    if (beds_state_ != kPainted) return;
    const Pixels& beds = beds_->picture();
    graphics_.fill_texture(patterns_[kGrain], {kGrainWidth - beds.width, 0, beds.width, beds.height}, beds.rgba.data());
    beds_.reset();
    beds_state_ = kLaid;
}

}  // namespace beyond
