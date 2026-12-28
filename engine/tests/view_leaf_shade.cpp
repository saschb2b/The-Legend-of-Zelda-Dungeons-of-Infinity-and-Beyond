// The shadow of a tree beside an opening of the ruins (view/leaf_shade.h): its crown ends the light of that, some leaves hang into it and sway, and beside that light
// nothing gets darker.
#include "view/leaf_shade.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/shader_set.h"

using namespace beyond;

namespace {

constexpr int kSide = 160;            // pixels of the part of a room that is looked at
constexpr float kWide = 22, kEnd = 120;  // half as wide is the light, and so far down it ends if it comes from the north

LeafField field_from(bool west, float side, int tree, float own = 0) {
    LeafField field;
    field.x = west ? kEnd : kSide / 2.0f;
    field.y = west ? kSide / 2.0f : kEnd;
    field.aside_x = west ? 0 : side;
    field.aside_y = west ? side : 0;
    field.back_x = west ? -1 : 0;
    field.back_y = west ? 0 : -1;
    field.wide = kWide;
    field.much = 1;
    field.tree = tree;
    field.own = own;
    return field;
}

class Canvas {
public:
    Canvas(Graphics& graphics, Quality quality) : graphics_(graphics), shaders_(graphics), leaves_(graphics, shaders_), canvas_(graphics.add_surface(kSide, kSide)) {
        shaders_.choose(quality);
        leaves_.open();
    }
    ~Canvas() {
        leaves_.close();
        graphics_.remove_texture(canvas_);
    }
    // From 0 to 1, by rows
    std::vector<float> shade(const LeafField& field, float time) {
        graphics_.set_target(canvas_);
        graphics_.clear(0);
        graphics_.set_view(0, 0, kSide, kSide, {0, 0, kSide, kSide});
        leaves_.draw(field, time);
        graphics_.reset_target();
        std::vector<uint8_t> seen(kSide * kSide * 4);
        graphics_.read(canvas_, {0, 0, kSide, kSide}, seen.data());
        std::vector<float> all;
        for (size_t i = 0; i < seen.size(); i += 4) {
            others_ += seen[i] + seen[i + 1] + seen[i + 2];
            all.push_back(static_cast<float>(seen[i + 3]) / 255);
        }
        return all;
    }
    int others() const { return others_; }  // of what takes other light

private:
    Graphics& graphics_;
    ShaderSet shaders_;
    LeafShade leaves_;
    int canvas_, others_ = 0;
};

// A place of the field: pixels from the middle of the light towards the tree, and from its end to the wall
float at(const std::vector<float>& shade, const LeafField& field, float aside, float back) {
    const int x = static_cast<int>(field.x + field.aside_x * aside + field.back_x * back), y = static_cast<int>(field.y + field.aside_y * aside + field.back_y * back);
    return shade[static_cast<size_t>(y * kSide + x)];
}

template <typename Look>
void each_place(float least, float most, float from, float to, const Look& look) {
    for (float back = from + 0.5f; back < to; back++) {
        for (float aside = least + 0.5f; aside < most; aside++) look(aside, back);
    }
}

// The crown ends the sun itself. A solid strip on the shadow map used to darken the sky light there too.
void test_field(Canvas& canvas, const LeafField& field, const std::string& name) {
    const std::vector<float> shade = canvas.shade(field, 100);
    float beside = 0, leaves = 0, edge = 0;
    int places = 0;
    each_place(-60, 60, -30, 90, [&](float aside, float back) {
        if (std::fabs(aside) > kWide + 5 || back < -7) beside = std::max(beside, at(shade, field, aside, back));
    });
    each_place(-kWide, kWide, 0, 10, [&](float aside, float back) { edge += at(shade, field, aside, back); });
    each_place(-kWide, kWide, 30, 80, [&](float aside, float back) { leaves += at(shade, field, aside, back), places++; });
    leaves /= static_cast<float>(places);
    const auto crown = [&](float back) { return shade_of_crown(field, field.x + field.back_x * back, field.y + field.back_y * back); };
    check(crown(10) == 1 && crown(26) == 0 && crown(18) > crown(21), name + "the crown ends the sun gradually");
    check(edge < 0.50f * 2 * kWide * 10, name + "the crown casts no solid strip over the sky light");
    check(beside < 0.05f, name + "beside that light and behind its end nothing gets darker: " + std::to_string(beside));
    check(leaves > 0.08f && leaves < 0.40f, name + "a few leaves hang into the rest of it: " + std::to_string(leaves));
}

// Of what two of them take below their leaves, so much both do. `side` -1 lays the second one over the first as in a mirror.
float alike(const std::vector<float>& shade, const std::vector<float>& other, const LeafField& field, float side) {
    float both = 0, any = 0;
    each_place(-kWide + 2, kWide - 2, 28, 80, [&](float aside, float back) {
        const float one = at(shade, field, aside, back), two = at(other, field, side * aside, back);
        both += std::min(one, two), any += std::max(one, two);
    });
    return both / any;
}

// The stones of a floor are often laid as in a mirror. Its leaves are not, and no two openings have the same ones.
void test_own(Canvas& canvas) {
    std::vector<std::vector<float>> all;
    const LeafField field = field_from(false, 1, 0);  // where all of them are looked at
    float mirrored = 0, same = 0;
    for (int tree = 0; tree < LeafShade::kTrees; tree++) {
        for (const float own : {-0.9f, -0.35f, 0.2f, 0.8f}) {
            all.push_back(canvas.shade(field_from(false, 1, tree, own), 100));
            mirrored = std::max(mirrored, alike(all.back(), all.back(), field, -1));
        }
    }
    for (size_t i = 0; i < all.size(); i++) {
        for (size_t j = 0; j < i; j++) same = std::max({same, alike(all[i], all[j], field, 1), alike(all[i], all[j], field, -1)});
    }
    check(mirrored < 0.5f, "one half of its leaves is no mirror of the other: at most " + std::to_string(mirrored) + " of them");
    check(same < 0.7f, "and no two openings have the same: at most " + std::to_string(same) + " of them");
}

// Two shafts of light move a little with the boughs, each on one side of the opening.
void test_rays() {
    RoomWindow window;
    window.middle = {132, 32, 138};
    bool apart = true, within = true, own = true, slow = true, moves = true;
    for (int room = 0; room < 64; room++) {
        const SunRays rest = sun_rays(room, window, 0), other = sun_rays(room + 1, window, 0);
        check(rest.in_air(rest.here[0], rest.here[1]) >= 1 && rest.in_air(rest.here[2], rest.here[3]) >= 0.73f && rest.in_air(0, 48) == 0,
              "dust shows inside both shafts and disappears in the shade");
        own = own && (rest.here[0] != other.here[0] || rest.here[1] != other.here[1]);
        for (int i = 0; i < 4; i += 2) {
            double far = 0;
            SunRays last = rest;
            for (int step = 1; step <= 360; step++) {
                const SunRays now = sun_rays(room, window, static_cast<float>(step) * SunRays::kSway);
                const double x = now.here[i], y = now.here[i + 1];
                within = within && std::fabs(x) < 17 && y > -19 && y < 31;
                for (int j = 0; j < i; j += 2) apart = apart && std::hypot(x - now.here[j], y - now.here[j + 1]) > 9;
                slow = slow && std::hypot(x - last.here[i], y - last.here[i + 1]) < 0.05;
                far = std::max(far, std::hypot(x - rest.here[i], y - rest.here[i + 1]));
                last = now;
            }
            moves = moves && far > 1 && far < 4;
        }
    }
    check(own, "the shafts lie in a different place in each room");
    check(within && apart, "each stays in the opening, clear of the others");
    check(slow && moves, "the wind moves them a little at a time");
}

// It comes back to nearly the same place in some six seconds, and is never quick.
void test_sway(Canvas& canvas, const LeafField& field) {
    constexpr int kSteps = 720;
    float quickest = 0;
    float least[2] = {1000, 1000}, most[2] = {-1000, -1000};
    std::vector<float> before = canvas.shade(field, 0);
    for (int step = 1; step <= kSteps; step++) {
        if (step % 24 > 1) continue;
        const std::vector<float> now = canvas.shade(field, static_cast<float>(step));
        float all = 0, middle[2] = {0, 0};
        each_place(-kWide - 4, kWide + 4, 30, 80, [&](float aside, float back) {
            const float dark = at(now, field, aside, back);
            if (step % 24 == 1) quickest = std::max(quickest, std::fabs(dark - at(before, field, aside, back)));
            all += dark, middle[0] += dark * aside, middle[1] += dark * back;
        });
        for (int i = 0; i < 2; i++) least[i] = std::min(least[i], middle[i] / all), most[i] = std::max(most[i], middle[i] / all);
        before = now;
    }
    const float far = std::hypot(most[0] - least[0], most[1] - least[1]);
    check(far > 0.8f && far < 3, "the middle of its leaves goes to and fro by " + std::to_string(far));
    check(quickest < 0.13f, "and never quickly: " + std::to_string(quickest) + " at one place in a step");
}

}  // namespace

int main() {
    test_rays();
    if (!test::open_context(64, 64)) return 1;
    {
        Graphics graphics;
        std::string error;
        if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
        for (const Quality quality : {Quality::kSmallest, Quality::kBest}) {
            Canvas canvas(graphics, quality);
            for (int tree = 0; tree < LeafShade::kTrees; tree++) {
                for (const bool west : {false, true}) {
                    for (const float side : {-1.0f, 1.0f}) test_field(canvas, field_from(west, side, tree), "tree " + std::to_string(tree) + (west ? " in the west, " : " in the north, "));
                }
                test_sway(canvas, field_from(false, 1, tree));
            }
            test_own(canvas);
            float all = 0;
            for (const float dark : canvas.shade({}, 0)) all += dark;
            check(all == 0 && canvas.others() == 0, "without a tree there is nothing, and it only takes the main light");
        }
        graphics.stop();
    }
    test::close_context();
    return result();
}
