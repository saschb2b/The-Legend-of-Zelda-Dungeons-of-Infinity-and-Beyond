#include "view/chip_test.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/stopwatch.h"
#include "view/camera.h"
#include "view/quality_choice.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/title_time.h"

namespace beyond {

namespace {

constexpr int kSide = 192;       // pixels of the canvas in a row and in a column
constexpr int kSeveral = 3;      // so many times the same work is measured beside once
constexpr double kMillion = 1e6;
// So many million pixels of the test take as long as the title in the light quality for each 256 x 224 of its own (docs/VIEW.md).
constexpr double kLikeTitle = 0.13;

// Eight lamps, each after a read. Where the next one is looked for depends on what the last one gave, and no compiler knows `Way`. So nothing can be left out.
constexpr const char* kFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform vec3 Way;
void main() {
    vec3 sum = vec3(place, tint.x), way = normalize(Way + sum);
    for (int i = 0; i < 8; i++) {
        vec4 seen = texture2D(gm_BaseTexture, place * 0.7 + sum.xy * 0.3);
        vec3 to = seen.rgb * 2.0 - 1.0 - way * sum.z;
        float far = dot(to, to) + 0.1;
        to *= inversesqrt(far);
        float light = max(dot(to, way), 0.0) / (1.0 + far * 0.7), shine = pow(max(to.z, 0.01), 4.0 + seen.a);
        sum = clamp(mix(sum, seen.rgb * light + shine, 0.4), 0.0, 1.0);
        way = normalize(way.yzx + to * 0.3);
    }
    gl_FragColor = vec4(sum, 0.5);
}
)";

// A picture in which no two pixels beside each other are alike
Pixels make_picture() {
    constexpr int kPicture = 128;
    Pixels picture{kPicture, kPicture, {}};
    uint32_t number = 1;
    for (int i = 0; i < 4 * kPicture * kPicture; i++) {
        number = number * 1664525 + 1013904223;
        picture.rgba.push_back(static_cast<uint8_t>(number >> 24));
    }
    return picture;
}

}  // namespace

bool ChipTest::start(Graphics& graphics) {
    stop();
    static const std::string kVertex = std::string(kPrecision) + kPlainVertex, kText = std::string(kPrecision) + kFragment;
    shader_ = graphics.add_shader("test of the chip", kVertex, kText);
    if (!graphics.shader_works(shader_)) return false;
    graphics_ = &graphics;
    canvas_ = graphics.add_surface(kSide, kSide);
    picture_ = graphics.add_texture(make_picture());
    draw(1, true);  // Some systems only get a shader ready when it is used.
    return true;
}

void ChipTest::stop() {
    if (graphics_) graphics_->remove_texture(canvas_), graphics_->remove_texture(picture_);
    *this = {};
}

// Gives the seconds until the chip was through with it, if somebody waits. Reading a pixel does.
double ChipTest::draw(int layers, bool waits) {
    const Graphics::Settings before = graphics_->settings();
    uint8_t pixel[4];
    if (waits) graphics_->read(canvas_, {0, 0, 1, 1}, pixel);
    const double begun = Stopwatch::now();
    graphics_->set_target(canvas_);
    graphics_->set_blend_mode(0);
    graphics_->set_blending(true);  // so that what lies below counts as well
    graphics_->set_filter(true);
    graphics_->set_shader(shader_);
    put(*graphics_, "Way", {0.3f, 0.5f, 0.8f});
    for (int i = 0; i < layers; i++) put_part(*graphics_, picture_, {0, 0, kSide, kSide}, {0, 0, 1, 1}, 0xff000000u + static_cast<uint32_t>(i % 256));
    graphics_->reset_target();
    graphics_->set_settings(before);
    if (!waits) return graphics_->submit(), 0.0;
    graphics_->read(canvas_, {0, 0, 1, 1}, pixel);
    return Stopwatch::now() - begun;
}

// Seconds for a million pixels, if once and several times took that long
double ChipTest::find_each(std::vector<double> one, std::vector<double> several) const {
    return without_waits(typical(one), typical(several), kSeveral) / (layers_ * (kSide * kSide / kMillion));
}

void ChipTest::work(double seconds, const Size& window) {
    constexpr size_t kSamples = 4;  // so many of the last count
    const double end = Stopwatch::now() + seconds;
    bool is_through = false;
    while (!is_through && Stopwatch::now() < end) {
        const double one = draw(layers_, true), several = draw(kSeveral * layers_, true);
        if (is_too_little(one, several)) {  // also while it wakes up
            layers_ *= 2;
            one_.clear(), several_.clear();
            continue;
        }
        one_.push_back(one), several_.push_back(several);
        if (one_.size() > kSamples) one_.erase(one_.begin()), several_.erase(several_.begin());
        time_.add(several / layers_, one + several);
        is_through = time_.is_known() || (one_.size() == kSamples && is_hopeless(find_each(one_, several_), window));
    }
    if (is_through) each_ = find_each(one_, several_);
    else draw(kSeveral * layers_, false);
}

// A driver may wait for 10 ms until it hears of a picture that took one. So there have to be so many layers that three times as many take clearly longer. But
// nobody shall wait for long because something else has disturbed one of the two.
bool ChipTest::is_too_little(double one, double several) {
    constexpr double kLeast = 0.004, kMuch = 0.030, kClearly = 1.8;  // seconds, and times
    return several < kLeast || (several < kClearly * one && several < kMuch);
}

double ChipTest::takes(double each, Quality quality, double pixels) {
    return each * kLikeTitle * QualityChoice::kCosts[static_cast<int>(quality)] * (1.4 + pixels / (TiltedCamera::kWidth * TiltedCamera::kHeight));
}

Quality ChipTest::best_for(double each, const Size& window) {
    const Size turned{window.height, window.width};
    // With four fifths of the time to spare even an underestimate can afford the finer title. Otherwise try High first.
    constexpr double kForBest = QualityChoice::kMost / 5;
    for (const Quality quality : {Quality::kBest, Quality::kFull, Quality::kLight}) {
        const double seconds = takes(each, quality, std::max(TitleTime::count(window, quality), TitleTime::count(turned, quality)));
        if (quality == Quality::kBest ? seconds <= kForBest : QualityChoice::has_time(seconds, true)) return quality;
    }
    return Quality::kSmallest;
}

}  // namespace beyond
