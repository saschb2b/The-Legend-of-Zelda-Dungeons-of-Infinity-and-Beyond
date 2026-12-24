#include "view/shader_set.h"

#include <algorithm>

#include "view/air_shaders.h"
#include "view/body_shaders.h"
#include "view/figure_page_shaders.h"
#include "view/figure_shaders.h"
#include "view/fire_shaders.h"
#include "view/floor_light_shaders.h"
#include "view/floor_shaders.h"
#include "view/fog_shaders.h"
#include "view/fringe_shaders.h"
#include "view/lava_shaders.h"
#include "view/lens_shaders.h"
#include "view/made_pictures.h"
#include "view/night_shaders.h"
#include "view/particle_shaders.h"
#include "view/meadow_shaders.h"
#include "view/mud_shaders.h"
#include "view/plant_page_shaders.h"
#include "view/plant_shaders.h"
#include "view/rain_shaders.h"
#include "view/relief_shaders.h"
#include "view/shaders.h"
#include "view/skin_shaders.h"
#include "view/stage_shaders.h"
#include "view/stairwell_shaders.h"
#include "view/tone_shaders.h"
#include "view/torch_shaders.h"
#include "view/water_shaders.h"
#include "view/way_shaders.h"

namespace beyond {

std::string_view ShaderSet::join(Pieces pieces) {
    std::string& text = texts_.emplace_back();
    for (const char* piece : pieces) text += piece;
    return text;
}

void ShaderSet::add_all(int quality) {
    const bool is_lit = quality > 0, has_all = is_full(static_cast<Quality>(quality));
    const char* const define = quality == static_cast<int>(Quality::kBest) ? kBest : has_all ? kFull : is_lit ? "" : kSmall;
    int(&numbers)[kKinds] = numbers_[quality];
    std::fill(numbers, numbers + kKinds, -1);
    // Both halves of a shader share some uniforms, which must have the same precision in them.
    const auto add = [&](Kind kind, const char* name, Pieces vertex, Pieces fragment) {
        const std::string_view first = join({define, kPrecision}), second = join({kDerivatives, define, kPrecision, kStraight});
        numbers[kind] = graphics_.add_shader(name, join({first.data(), join(vertex).data()}), join({second.data(), join(fragment).data()}));
    };
    const auto add_flat = [&](Kind kind, const char* name, Pieces fragment) { add(kind, name, {kPlainVertex}, fragment); };

    // --- The scene ---------------------------------------------------------------------------------------------------
    if (has_all) {
        add(kRelief, "relief", {kReliefCorner, kFamily, kReliefVertex}, {kToned, kSharp, kSkin, kPatternReads, kGusts, kNight, kWetness, kShoulder, kLight, kLightLines, kShining, kDrawn, kLedge, kWater, kStrokes, kPour, kRings, kMud, kWays, "uniform sampler2D Shadow;\n", kBetweenWalls, kReliefFull});
        add(kBody, "body", {kGusts, kBodyCorner, kFamily, kBodyVertex}, {kToned, kSharp, kSkin, kPatternReads, kNight, kWetness, kShoulder, kLight, kGameLight, kShining, kSoftShade, kRows, kOnItsFloor, kBodyFull});
        add(kPlant, "plant", {kLight, kNight, kGusts, kGrowing, kToned, kPlantCorner, kPlantVertex}, {kNight, kShoulder, kLight, kShining, kPlantShape, kPlantFull});
        add(kMeadow, "meadow", {kLight, kGusts, kGrowing, kMeadowCorner, kMeadowVertex}, {kToned, kNight, kShoulder, kLight, kMeadowShape, kMeadowFragment, kWays, kMeadowMain});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {"#define LIT\n", kSharp, kPatternReads, kNight, kWetness, kShoulder, kLight, kShining, kGate, kWading, kCardReads, kIce, kCardFull});
    } else {
        add(kRelief, "relief", {kLight, kDull, kNight, kReliefCorner, kFamily, kLedge, kReliefVertex}, {kToned, kSharp, kSkinPlain, kPatternReads, kGusts, kNight, kShoulder, kDrawn, kWater, kStrokes, kPour, kRings, kPuddles, kReliefPlain});
        add(kBody, "body", {kLight, kGameLight, kDull, kNight, kGusts, kBodyCorner, kFamily, kBodyVertex}, {kToned, kSharp, kSkinPlain, kShoulder, kSoftShade, kRows, kOnItsFloor, kBodyPlain});
        add(kSingleLeaves, "leaves", {kLight, kDull, kNight, kGusts, kGrowing, kPlantCorner, kPlantVertex}, {"#undef smoothstep\n", kToned, kInItsArea, kShoulder, kLight, kShining, kPlantShape, kPlantPlain});
        add(kSingleBlades, "blades", {kGusts, kGrowing, kMeadowCorner, kMeadowPictureVertex}, {"#undef smoothstep\n", kToned, kInItsArea, kShoulder, kMeadowShape, kMeadowPictureFragment});
        add(kPlant, "plant", {kLight, kDull, kNight, kGusts, kGrowing, kPlantCorner, kPlantNet, kMeadowCorner, kPlantNetVertex}, {kShoulder, kPlantNetFragment});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {kSharp, kShoulder, kGate, kWading, kCardReads, kIcePlain, kCardPlain});
    }
    add(kFigure, "figure", {kFigureVertex, kFigureVertexMain}, {kFigureFragment, kShoulder, kGate, kFigurePlain, kFigureMain});
    numbers[kGameFigure] = add_game_figure(define, {kShoulder, kGate, kFigurePlain, kFigureMain});
    add(kFall, "fall", {kLight, kDull, kFallVertex}, {kShoulder, kStrokes, kFallFragment});
    add(kBack, "back", {kBackVertex}, {kBackFragment});
    add(kRill, "threads of water", {kLight, kDull, kNight, kRillVertex}, {kShoulder, kRillFragment});
    if (is_lit) add_flat(kSunbeam, "light below a window", {kSunbeamFragment});
    add_flat(kLava, "lava", {kPatternReads, kSharp, kShoulder, kLavaFragment});
    add(kWay, "way", {kLight, kDull, kWayVertex}, {kToned, kSharp, kShoulder, kWayFragment});
    add_flat(kFlame, "flame", {kBurning, kTongue, kFlameFragment});
    add_flat(kTorch, "torch", {kBurning, kTongue, kTorchFragment});
    add_flat(kGlow, "glow of a moment", {kGlowFragment});
    add_flat(kFringe, "mist at the edges", {kFringeFragment});
    add(kFringeThing, "what drifts in it", {kFringeThingVertex}, {kFringeThingFragment});
    add(kStairwell, "stairwell", {kStairwellVertex}, {kShoulder, kStairwellFragment});
    add(kParticle, "particles", {kParticleVertex}, {kBurning, kTongue, kParticleFragment});
    add(kRain, "rain", {kRainVertex}, {kRainFragment});
    if (is_lit) add(kFog, "fog", {kLight, kNight, kFogVertex}, {kPatternReads, kShoulder, kFogFragment});

    // --- What they are drawn with --------------------------------------------------------------------------------------
    add_flat(kShoreWide, "wide shore", {kShoreWideFragment});
    add_flat(kShoreAcross, "shore across", {"#define FIRST\n", kShoreSoftFragment});
    add_flat(kShoreDown, "shore down", {kShoreSoftFragment});
    add_flat(kShore, "shore", {kShoreFragment});
    add(kTouch, "touch", {kTouchVertex}, {kTouchFragment});
    add(kOpening, "openings", {kOpeningVertex}, {kOpeningFragment});
    add(kBough, "shade of boughs", {kTouchVertex}, {kBoughFragment});
    add_flat(kLampShade, "shade of walls from lamps", {kLampShadeFragment});
    add_flat(kThrown, "light from the floors", {kLight, kToned, kThrownFragment});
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
        if (has_all) add(kPlantShade, "shade of plants", {kGusts, kGrowing, kPlantCorner, kPlantShadeVertex}, {kPlantShape, kPlantShadeFragment});
        else add(kPlantShade, "shade of plants", {kGusts, kGrowing, kPlantCorner, kPlantNet, kPlantNetShadeVertex}, {kPlantNetShadeFragment});
        add_flat(kShape, "shape", {kShapeFragment});
        add_flat(kStars, "stars", {kStarsFragment});
    }
    if (has_all) {
        add(kPrint, "prints of feet", {kPrintVertex}, {kPrintFragment});
        add_flat(kFineSkin, "skin of finer drawings", {kFineSkinFragment});
        add_flat(kShadeAcross, "soft shades across", {kReadPlain, kBlur, kBlurMain});
        add_flat(kShadeDown, "soft shades down", {kReadPlain, kBlur, kBlurMain});
        add(kBodyMirrored, "mirrored bodies", {kLight, kGameLight, kGusts, kBodyCorner, kBodyMirroredVertex}, {kBodyMirroredFragment});
        add(kPlantMirrored, "mirrored plants", {kGusts, kGrowing, kPlantCorner, kPlantMirroredVertex}, {kPlantShape, kPlantMirroredFragment});
        add(kMeadowMirrored, "mirrored meadow", {kGusts, kGrowing, kMeadowCorner, kMeadowMirroredVertex}, {kMeadowShape, kMeadowMirroredFragment});
    } else if (is_lit) {
        add(kReliefLight, "light of the relief", {kReliefCorner, kReliefLightVertex},
            {kSharp, kNight, kWetness, kShoulder, kLight, kShining, kBetweenWalls, kDrawn, kReliefLightHead, kWays, kReliefLightMain});
    } else {
        add(kFloorLight, "light of a floor", {kFloorLightVertex}, {kShoulder, kLight, kNight, kShining, kBetweenWalls, kFloorLightFragment});
    }

    // --- The lens ------------------------------------------------------------------------------------------------------
    if (has_all) add_flat(kReduced, "reduced", {kReadScene, kReduce, kBlurMain});
    add_flat(kSoftAcross, "soft across", {kReadScene, kBlur, kBlurMain});
    add_flat(kSoftDown, "soft down", {kReadPlain, kBlur, kBlurMain});
    add_flat(kWideAcross, "glow", {kReadGlow, kWideBlur, kBlurMain});
    add_flat(kWideDown, "air", {kReadPlain, kWideBlur, kAirMain});
    add(kLens, "lens", {kFocus, kLensVertex}, {kFocus, kGrading, kLensMain});
    add(kStagedLens, "staged lens", {kFocus, kLensVertex}, {"#define STAGED\n", kFocus, kGrading, kStaged, kLensMain});
}

// The game draws many things with a shader of its own, for its palettes and dark rooms. Our light comes on top of what that gives.
int ShaderSet::add_game_figure(const char* define, Pieces fragment) {
    const int original = graphics_.find_shader("shd_PixelRender");
    if (original < 0) return -1;
    std::string texts[2] = {std::string(graphics_.vertex_text(original)), std::string(graphics_.fragment_text(original))};
    for (std::string& text : texts) {
        const size_t main = text.find("void main");
        if (main == std::string::npos) return -1;
        text.replace(main, 9, "void drawn_by_the_game");
    }
    return graphics_.add_variant(original, "game figure", join({define, texts[0].c_str(), kFigureVertexMain}),
                                 join({kDerivatives, define, texts[1].c_str(), join(fragment).data()}));
}

void ShaderSet::make(Pattern pattern, Quality quality) {
    if (patterns_[pattern] || (quality == Quality::kSmallest && pattern == kGrain)) return;
    if (pattern == kNoise) noise_ = make_noise();
    patterns_[pattern] = graphics_.add_texture(pattern == kNoise ? noise_ : pattern == kGrain ? make_grain() : make_leaves());
}

bool ShaderSet::prepare(Quality quality) {
    const int wanted = static_cast<int>(quality);
    if (!added_[wanted]) add_all(wanted);
    added_[wanted] = true;
    int& ready = ready_[wanted];
    if (ready < kKinds) graphics_.shader_works(numbers_[wanted][ready]);
    else if (ready < kSteps) make(static_cast<Pattern>(ready - kKinds), quality);
    ready = std::min(ready + 1, kSteps);
    return prepared(quality);
}

}  // namespace beyond
