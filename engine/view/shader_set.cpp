#include "view/shader_set.h"

#include <algorithm>

#include "view/lens_shaders.h"
#include "view/light_shaders.h"
#include "view/shaders.h"

namespace beyond {

namespace {
// Random numbers, the same in every game.
Pixels make_noise() {
    constexpr int kSide = 64;
    Pixels noise{kSide, kSide, std::vector<uint8_t>(4 * kSide * kSide)};
    uint32_t number = 2463534242u;
    for (uint8_t& value : noise.rgba) {
        number ^= number << 13;
        number ^= number >> 17;
        number ^= number << 5;
        value = static_cast<uint8_t>(number >> 24);
    }
    return noise;
}
}  // namespace

std::string_view ShaderSet::join(std::initializer_list<const char*> pieces) {
    std::string& text = texts_.emplace_back();
    for (const char* piece : pieces) text += piece;
    return text;
}

void ShaderSet::add_all(int quality) {
    const bool is_lit = quality > 0, is_best = quality == static_cast<int>(Quality::kFull);
    const char *const lit = is_lit ? kLit : "", *const best = is_best ? kBest : "", *const light = is_lit ? kLight : "";
    int(&numbers)[kKinds] = numbers_[quality];
    std::fill(numbers, numbers + kKinds, -1);
    const auto add = [&](Kind kind, const char* name, std::string_view vertex, std::initializer_list<const char*> fragment) {
        numbers[kind] = graphics_.add_shader(name, vertex, join(fragment));
    };
    add(kRelief, "relief", kReliefVertex, {kPrecision, lit, best, kSharp, kSoftened, is_lit ? kNoise : "", is_lit ? kGround : "", is_lit ? kSea : "", is_best ? kWet : "", light, kReliefFragment});
    add(kScenery, "scenery", join({kSceneryCorner, kSceneryVertex}), {kPrecision, lit, kSharp, kSoftened, light, kSceneryFragment});
    add(kBeyond, "beyond", kBeyondVertex, {kPrecision, kGlow, kBeyondFragment});
    add(kShape, "shape", kPlainVertex, {kPrecision, kShapeFragment});
    add(kSceneryShadow, "scenery shadow", join({kSceneryCorner, kSceneryShadowVertex}), {kPrecision, kSceneryShadowFragment});
    add(kSoftAcross, "soft across", kPlainVertex, {kPrecision, is_lit ? kReadScene : kReadPlain, kBlur, kBlurMain});
    add(kSoftDown, "soft down", kPlainVertex, {kPrecision, kReadPlain, kBlur, kBlurMain});
    if (!is_lit) {
        add(kWideAcross, "wide across", kPlainVertex, {kPrecision, kReadPlain, kBlur, kBlurMain});
        add(kWideDown, "wide down", kPlainVertex, {kPrecision, kReadPlain, kBlur, kBlurMain});
        add(kLens, "lens", kLensVertex, {kPrecision, kFocus, kGrading, kSmallLensMain});
        return;
    }
    if (!noise_) noise_ = graphics_.add_texture(make_noise());
    add(kFigure, "figure", kFigureVertex, {kDerivatives, kPrecision, best, kFigureFragment, kSoftened, kFigureLight, kFigureMain});
    numbers[kGameFigure] = add_game_figure(best);
    add(kBack, "back", join({kGlow, kBackVertex}), {kPrecision, kBackFragment});
    add(kShaft, "shaft", kPlainVertex, {kPrecision, kShaftFragment});
    add(kRays, "rays", kPlainVertex, {kPrecision, kRaysFragment});
    add(kReliefLight, "relief light", kReliefLightVertex, {kPrecision, best, kNoise, kGround, kLamps, is_best ? kWet : "", kReliefLightFragment});
    if (is_best) add(kMirrored, "mirrored scenery", join({kSceneryCorner, "#define MIRRORED\n", kSceneryVertex}), {kPrecision, kSharp, kSceneryFragment});
    add(kSceneryLight, "scenery light", join({kSceneryCorner, kSceneryLightVertex}), {kDerivatives, kPrecision, best, kNoise, kLamps, kSceneryLightFragment});
    add(kWideAcross, "glow", kPlainVertex, {kPrecision, kReadGlow, kWideBlur, kBlurMain});
    add(kWideDown, "air", kPlainVertex, {kPrecision, best, kNoise, kReadPlain, kWideBlur, kAirMain});
    add(kLens, "lens", kLensVertex, {kPrecision, kFocus, kGrading, kLensMain});
}

// The game draws many things with a shader of its own, for its palettes and dark rooms. Our light comes on top of what that gives.
int ShaderSet::add_game_figure(const char* defines) {
    const int original = graphics_.find_shader("shd_PixelRender");
    if (original < 0) return -1;
    std::string text(graphics_.fragment_text(original));
    const size_t main = text.find("void main");
    if (main == std::string::npos) return -1;
    text.replace(main, 9, "void drawn_by_the_game");
    const std::string_view fragment = join({kDerivatives, text.c_str(), defines, kSoftened, kFigureLight,
                                            "void main() {\n    drawn_by_the_game();\n    gl_FragColor = in_light(gl_FragColor);\n}\n"});
    return graphics_.add_variant(original, "game figure", graphics_.vertex_text(original), fragment);
}

bool ShaderSet::prepare(Quality quality) {
    const int wanted = static_cast<int>(quality);
    if (!added_[wanted]) add_all(wanted);
    added_[wanted] = true;
    if (ready_[wanted] < kKinds) graphics_.shader_works(numbers_[wanted][ready_[wanted]++]);
    return prepared(quality);
}

}  // namespace beyond
