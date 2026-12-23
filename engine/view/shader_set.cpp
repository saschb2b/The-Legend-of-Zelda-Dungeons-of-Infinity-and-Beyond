#include "view/shader_set.h"

#include <algorithm>

#include "view/air_shaders.h"
#include "view/body_shaders.h"
#include "view/figure_page_shaders.h"
#include "view/figure_shaders.h"
#include "view/floor_shaders.h"
#include "view/fog_shaders.h"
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
#include "view/stage_shaders.h"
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
        add(kRelief, "relief", {kReliefCorner, kReliefVertex}, {kSharp, kPatternReads, kGusts, kNight, kWetness, kShoulder, kLight, kLightLines, kShining, kDrawn, kLedge, kWater, kPour, kRings, kMud, kWays, kReliefFull});
        add(kBody, "body", {kGusts, kBodyCorner, kBodyVertex}, {kSharp, kPatternReads, kNight, kWetness, kShoulder, kLight, kShining, kSoftShade, kRows, kBodyFull});
        add(kPlant, "plant", {kLight, kNight, kGusts, kGrowing, kPlantCorner, kPlantVertex}, {kNight, kShoulder, kLight, kShining, kPlantShape, kPlantFull});
        add(kMeadow, "meadow", {kLight, kGusts, kGrowing, kMeadowCorner, kMeadowVertex}, {kNight, kShoulder, kLight, kMeadowShape, kMeadowFragment, kWays, kMeadowMain});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {"#define LIT\n", kSharp, kPatternReads, kNight, kWetness, kShoulder, kLight, kShining, kGate, kWading, kCardReads, kIce, kCardFull});
    } else {
        add(kRelief, "relief", {kLight, kDull, kNight, kReliefCorner, kLedge, kReliefVertex}, {kSharp, kPatternReads, kGusts, kNight, kShoulder, kDrawn, kWater, is_lit ? kPour : "", kRings, kPuddles, kReliefPlain});
        add(kBody, "body", {kLight, kDull, kNight, kGusts, kBodyCorner, kBodyVertex}, {kSharp, kShoulder, kSoftShade, kRows, kBodyPlain});
        add(kSingleLeaves, "leaves", {kLight, kDull, kNight, kGusts, kGrowing, kPlantCorner, kPlantVertex}, {"#undef smoothstep\n", kShoulder, kLight, kShining, kPlantShape, kPlantPlain});
        add(kSingleBlades, "blades", {kGusts, kGrowing, kMeadowCorner, kMeadowPictureVertex}, {"#undef smoothstep\n", kShoulder, kMeadowShape, kMeadowPictureFragment});
        add(kPlant, "plant", {kLight, kDull, kNight, kGusts, kGrowing, kPlantCorner, kPlantNet, kMeadowCorner, kPlantNetVertex}, {kShoulder, kPlantNetFragment});
        add(kCard, "card", {kFigureVertex, kFigureVertexMain}, {kSharp, kShoulder, kGate, kWading, kCardReads, kIcePlain, kCardPlain});
    }
    add(kFigure, "figure", {kFigureVertex, kFigureVertexMain}, {kFigureFragment, kShoulder, kGate, kFigurePlain, kFigureMain});
    numbers[kGameFigure] = add_game_figure(define, {kShoulder, kGate, kFigurePlain, kFigureMain});
    add(kFall, "fall", {kLight, kDull, kFallVertex}, {kShoulder, kFallFragment});
    add(kBack, "back", {kBackVertex}, {kBackFragment});
    add(kRill, "threads of water", {kLight, kDull, kNight, kRillVertex}, {kShoulder, kRillFragment});
    add_flat(kShaft, "shaft", {kShaftFragment});
    add_flat(kRays, "rays", {kRaysFragment});
    if (is_lit) add_flat(kLava, "lava", {kPatternReads, kSharp, kShoulder, kLavaFragment});
    add(kWay, "way", {kLight, kDull, kWayVertex}, {kSharp, kShoulder, kWayFragment});
    add_flat(kFlame, "flame", {kFlameFragment});
    add_flat(kTorch, "torch", {kTorchFragment});
    add_flat(kGlow, "glow of a moment", {kGlowFragment});
    add(kParticle, "particles", {kParticleVertex}, {kParticleFragment});
    add(kRain, "rain", {kRainVertex}, {kRainFragment});
    if (is_lit) add(kFog, "fog", {kLight, kNight, kFogVertex}, {kPatternReads, kShoulder, kFogFragment});

    // --- What they are drawn with --------------------------------------------------------------------------------------
    if (is_lit) add_flat(kShoreWide, "wide shore", {kShoreWideFragment});
    add_flat(kShoreAcross, "shore across", {"#define FIRST\n", kShoreSoftFragment});
    add_flat(kShoreDown, "shore down", {kShoreSoftFragment});
    add_flat(kShore, "shore", {kShoreFragment});
    add(kTouch, "touch", {kTouchVertex}, {kTouchFragment});
    if (is_lit) {
        add(kMist, "mist", {kLight, kDull, kGusts, kShoulder, kMistVertex}, {kMistFragment});
        add_flat(kFigureHeight, "heights of figures", {kPageReads, kHeightFragment});
        add_flat(kFigureSlope, "slopes of figures", {kPageReads, kSlopeFragment});
    }
    add_flat(kFigurePaint, "colours of figures", {kPageReads, kPaintFragment});
    if (is_lit) {
        add(kWallShade, "shade of walls", {kWallShadeVertex}, {kWallShadeFragment});
        add(kBodyShade, "shade of bodies", {kGusts, kBodyCorner, kBodyShadeVertex}, {kBodyShadeFragment});
        if (has_all) add(kPlantShade, "shade of plants", {kGusts, kGrowing, kPlantCorner, kPlantShadeVertex}, {kPlantShape, kPlantShadeFragment});
        else add(kPlantShade, "shade of plants", {kGusts, kGrowing, kPlantCorner, kPlantNet, kPlantNetShadeVertex}, {kPlantNetShadeFragment});
        add_flat(kShape, "shape", {kShapeFragment});
        add_flat(kStars, "stars", {kStarsFragment});
    }
    if (has_all) {
        add_flat(kStructure, "structure", {kStructureFragment});
        add(kPrint, "prints of feet", {kPrintVertex}, {kPrintFragment});
        add_flat(kBodyStructure, "structure of bodies", {"#define STANDS\n", kStructureFragment});
        add_flat(kShadeAcross, "soft shades across", {kReadPlain, kBlur, kBlurMain});
        add_flat(kShadeDown, "soft shades down", {kReadPlain, kBlur, kBlurMain});
        add(kBodyMirrored, "mirrored bodies", {kGusts, kBodyCorner, kBodyMirroredVertex}, {kBodyMirroredFragment});
        add(kPlantMirrored, "mirrored plants", {kGusts, kGrowing, kPlantCorner, kPlantMirroredVertex}, {kPlantShape, kPlantMirroredFragment});
        add(kMeadowMirrored, "mirrored meadow", {kGusts, kGrowing, kMeadowCorner, kMeadowMirroredVertex}, {kMeadowShape, kMeadowMirroredFragment});
    } else if (is_lit) {
        add(kReliefLight, "light of the relief", {kReliefCorner, kReliefLightVertex},
            {kSharp, kNight, kWetness, kShoulder, kLight, kShining, kDrawn, kReliefLightHead, kWays, kReliefLightMain});
    } else {
        add(kFloorLight, "light of a floor", {kFloorLightVertex}, {kShoulder, kLight, kNight, kShining, kFloorLightFragment});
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
