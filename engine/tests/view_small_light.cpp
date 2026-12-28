// What is polished, in every quality of the HD-2D view: it has no more light than something dull where no lamp is seen in it. Where one is, that light is nearly white, in gold half
// as yellow as that, and in beaten gold as yellow. No light makes gold cream: of all metals only silver turns white.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "draw_context.h"
#include "system_checks.h"
#include "view/camera.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"

using namespace beyond;

namespace {

// Whether a body lends its colour and how bright a light is that is seen in it share one number between corners and pixels. Behind a lens that is never quite what the corners said.
void test_polished(Graphics& graphics, Quality quality) {
    constexpr int kSide = 96;
    constexpr float kX = 128, kY = 112, kHalf = 24;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas, grey, skin;
    canvas.width = canvas.height = grey.width = grey.height = skin.width = skin.height = 1;
    canvas.rgba = {150, 110, 30, 255};
    grey.rgba = {130, 130, 134, 255};
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), silver = graphics.add_texture(grey), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    float surfaces[8 * Matter::kKinds] = {}, shining[2 * Matter::kKinds];
    for (int i = 0; i < 2 * Matter::kKinds; i++) shining[i] = i % 2 ? 20.0f : 72.0f;  // no gloss, only that light
    for (int i = 0; i < Matter::kKinds; i++) surfaces[8 * i + 1] = 0.5f, surfaces[8 * i + 7] = -0.72f;
    surfaces[8 * Matter::kGold + 2] = surfaces[8 * Matter::kSteel + 2] = 1;
    TiltedCamera camera;
    camera.aim(0);
    constexpr float kFromSouth[] = {0, 1, 0.1f}, kInIt[] = {0, -1.12f, 0.83f};  // so an eye there does not see it, and so it does
    const auto draw = [&](bool polished, int matter, const float (&shines)[3], int colours) {
        std::vector<Corner> corners;
        const uint32_t colour = (polished ? 0x00ff8080 : 0x00fe8080) | static_cast<uint32_t>(matter) << 24;  // the last digit of its light
        for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
            corners.push_back({kHalf * static_cast<float>(x), kHalf * static_cast<float>(y), 0, colour, 0.5f, 0.5f + static_cast<float>(Modeller::kPlain)});
        }
        const int mesh = graphics.add_mesh(corners.data(), 1);
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_view(0, 0, static_cast<float>(TiltedCamera::kWidth), static_cast<float>(TiltedCamera::kHeight), {0, 0, kSide, kSide});
        graphics.set_matrix(Graphics::kView, camera.ground());
        graphics.set_matrix(Graphics::kProjection, camera.projection());
        graphics.set_shader(shaders[ShaderSet::kBody]);
        const TiltedCamera::Way eye = camera.eye();
        put(graphics, "Canvas", {1, 1, 1, 1});
        put(graphics, "Ambient", {0.75f, 0.75f, 0.75f});
        put(graphics, "KeyFrom", {0, 0, 1});
        put(graphics, "KeyShine", shines);
        put(graphics, "EyeAt", {eye.x, eye.y, eye.z});
        put(graphics, "Strength", {1, 0.5f, 1});
        put(graphics, "Stands", {kX, kY, 0});
        put(graphics, "Surfaces", surfaces);
        put(graphics, "Shining", shining);
        put_texture(graphics, "Structure", structure, Graphics::kFiltered);
        graphics.draw_mesh(mesh, 0, 1, colours);
        graphics.set_shader(-1);
        graphics.reset_target();
        std::vector<uint8_t> seen(kSide * kSide * 4);
        graphics.read(target, {0, 0, kSide, kSide}, seen.data());
        graphics.remove_block(mesh);
        return seen;
    };
    const std::vector<uint8_t> dull = draw(false, Matter::kBone, kFromSouth, texture), polished = draw(true, Matter::kBone, kFromSouth, texture);
    int wrong = 0, all = 0;
    for (size_t i = 0; i < dull.size(); i += 4) {
        if (dull[i + 3] < 255) continue;
        all++;
        wrong += std::abs(dull[i] - polished[i]) > 4;
    }
    check(all > 100 && wrong == 0, "in quality " + std::to_string(static_cast<int>(quality) + 1) + " what is polished has as much light as before where nothing is seen in it, but not at " + std::to_string(wrong) + " of " + std::to_string(all) + " pixels");
    constexpr size_t kMiddle = 4 * (kSide * (kSide / 2) + kSide / 2);
    const auto seen = [&](bool is_polished, int matter, int colours) {
        const std::vector<uint8_t> all_of_it = draw(is_polished, matter, kInIt, colours);
        return std::array<int, 3>{all_of_it[kMiddle], all_of_it[kMiddle + 1], all_of_it[kMiddle + 2]};
    };
    const auto gold = seen(false, Matter::kGold, texture), strap = seen(true, Matter::kGold, texture), sheet = seen(true, static_cast<int>(Matter::kGold) | kBeaten, texture),
               blade = seen(true, Matter::kSteel, silver);
    const std::string where = "in quality " + std::to_string(static_cast<int>(quality) + 1);
    check(strap[0] > gold[0] + 40 && strap[2] > gold[2] + 50 && sheet[0] > gold[0] + 40 && 2 * sheet[2] < sheet[0],
          where + " a light in gold is pale, and one in beaten gold yellow: " + std::to_string(strap[2]) + " and " + std::to_string(sheet[2]) + " of " + std::to_string(sheet[0]) + " are blue");
    check(4 * strap[2] < 3 * strap[0] && 8 * blade[2] > 7 * blade[0] && blade[2] > 150,
          where + " silver turns white and gold does not: " + std::to_string(blade[2]) + " of " + std::to_string(blade[0]) + " are blue there, and here " + std::to_string(strap[2]) + " of " + std::to_string(strap[0]));
    for (const int one : {texture, silver, target, structure}) graphics.remove_texture(one);
}

}  // namespace

int main() {
    if (!test::open_context(64, 64)) return 1;
    std::string error;
    {
        Graphics graphics;
        if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
        for (int quality = 0; quality < kQualities; quality++) test_polished(graphics, static_cast<Quality>(quality));
        graphics.stop();
    }
    test::close_context();
    return result();
}
