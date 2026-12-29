#include "app/hdr_picture.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/log.h"
#include "core/stopwatch.h"
#include "draw/shader.h"

namespace beyond {

namespace {

constexpr const char* kVertexShader = R"(
attribute vec2 in_Position;
uniform vec4 Turn;      // where a corner of the display finds its place in the picture: across, then down
varying highp vec2 place;
void main() {
    gl_Position = vec4(in_Position, 0.0, 1.0);
    place = vec2(dot(in_Position, Turn.xy), dot(in_Position, Turn.zw)) * 0.5 + 0.5;
}
)";

constexpr const char* kFragmentStart = R"(
precision highp float;
varying highp vec2 place;
uniform sampler2D picture;
uniform vec4 Rows[3];   // what makes red, green and blue those that the display takes
// How bright white is, from where on brighter light is bent, and how much more there is room for. All as parts of what the largest number stands for, and that
// itself in steps of 80 candelas
uniform vec4 Bend;
)";

// In Steam's Game Mode. The curve of ordinary programs is a power of 2.2. That of the display is PQ, with the numbers of ITU-R BT.2100.
constexpr const char* kForCandelas = R"(
vec3 light_of(vec3 seen) { return pow(seen, vec3(2.2)); }
vec3 number_of(vec3 light) {
    vec3 power = pow(light, vec3(0.1593017578125));
    return pow((0.8359375 + 18.8515625 * power) / (1.0 + 18.6875 * power), vec3(78.84375));
}
)";

// Phones and Windows show the numbers of an ordinary picture by the curve of sRGB, so up to white the light has to be exactly that. Above it the colours of the
// game go on as everywhere.
constexpr const char* kLightOfOrdinary = R"(
vec3 light_of(vec3 seen) {
    vec3 ordinary = mix(seen / 12.92, pow((seen + 0.055) / 1.055, vec3(2.4)), step(0.04045, seen));
    return mix(ordinary, pow(seen, vec3(2.2)), step(1.0, seen));
}
)";

// A phone takes all numbers for those of an ordinary picture.
constexpr const char* kForPhones = R"(
vec3 number_of(vec3 light) { return mix(light * 12.92, 1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, light)); }
)";

// Windows takes the light itself.
constexpr const char* kForWindows = R"(
vec3 number_of(vec3 light) { return light * Bend.w; }
)";

constexpr const char* kFragmentEnd = R"(
void main() {
    vec3 seen = texture2D(picture, place).rgb;
    seen = vec3(seen.r > 0.0 ? min(seen.r, 4.0) : 0.0, seen.g > 0.0 ? min(seen.g, 4.0) : 0.0, seen.b > 0.0 ? min(seen.b, 4.0) : 0.0);  // also what is no number
    vec3 light = light_of(seen) * Bend.x;
    float most = max(light.r, max(light.g, light.b));
    if (most > Bend.y) light *= (Bend.y + Bend.z * (1.0 - exp((Bend.y - most) / Bend.z))) / most;  // all three by as much, so that it keeps its colour
    vec3 wide = clamp(vec3(dot(light, Rows[0].rgb), dot(light, Rows[1].rgb), dot(light, Rows[2].rgb)), 0.0, 1.0);
    gl_FragColor = vec4(number_of(wide), 1.0);
}
)";

constexpr float kMostOfAll = 10000;  // candelas, the largest number of PQ
constexpr double kEvery = 1;         // seconds, for a look at the display

}  // namespace

void HdrPicture::start(const OpenGL& gl, Window& window) {
    gl_ = &gl;
    window_ = &window;
    look_ = [&window] { return look_at_hdr_display(window.handle()); };
    can_be_ = is_hdr_possible() && !window.takes_copies() && !window.hdr.never;
    // Shaders that expect it cost a little more. Where it is off as delivered nobody pays for it.
    window.hdr.may_come = can_be_ && fits_hdr_context() && (HdrChoice::kAtFirst || window.hdr.wanted);
    window.hdr.needs_context = false;
    // Whoever does not want it does not wait for that look either: Windows takes some milliseconds for the first one.
    if (!window.hdr.wanted) next_look_ = Stopwatch::now() + kEvery;
}

void HdrPicture::stop() {
    if (!gl_) return;
    if (way_) way_->close();
    if (framebuffer_) gl_->DeleteFramebuffers(1, &framebuffer_);
    if (target_) gl_->DeleteFramebuffers(1, &target_);
    if (texture_) gl_->DeleteTextures(1, &texture_);
    if (corners_) gl_->DeleteBuffers(1, &corners_);
    if (program_) gl_->DeleteProgram(program_);
    *this = {};
}

void HdrPicture::pretend(const HdrDisplay& display) {
    pretended_ = display;
    pretends_ = true;
    window_->hdr.may_come = (window_->hdr.wanted && !window_->hdr.is_away) || !window_->changes_for_hdr();
    next_look_ = 0;
    follow();
}

void HdrPicture::take_way(std::unique_ptr<HdrWay> way, std::function<HdrDisplay()> look) {
    way_ = std::move(way);
    look_ = std::move(look);
    can_be_ = window_->hdr.may_come = true;
}

void HdrPicture::follow() {
    constexpr double kMoment = 0.5;            // seconds
    constexpr float kLeast = 80, kMost = 500;  // candelas, whatever stands in the player's settings
    HdrChoice& choice = window_->hdr;
    if (choice.whole > 0) choice.whole--;
    const bool chosen = choice.wanted != chosen_.wanted || choice.white != chosen_.white || choice.light != chosen_.light;
    chosen_ = choice;
    if (!can_be_ && !pretends_) return;
    const double now = Stopwatch::now();
    if (way_ && way_->is_open() && way_->is_outdated()) {
        // The next pictures go to the window until this way is closed. A new one waits a moment, because a window that has begun to change goes on with it.
        is_on_ = false;
        next_look_ = now + kMoment;
        return;
    }
    if (tries_again_ > 0 && now >= tries_again_) gave_up_ = false, tries_again_ = next_look_ = 0;
    if (now < next_look_ && !chosen) return;
    next_look_ = now + kEvery;
    const HdrDisplay before = std::exchange(display_, pretends_ ? pretended_ : look_());
    if (choice.is_away) display_.on = false;
    choice.says_white = display_.on ? display_.white : 0;
    choice.says_light = display_.on && display_.measured ? display_.brightest : 0;
    if (choice.white > 0) display_.white = std::clamp(choice.white, kLeast, kMost);
    if (choice.light > 0) display_.brightest = std::min(choice.light, kMostOfAll);
    if (!display_.on || !choice.wanted) {
        if (is_on_) log_line(display_.on ? "The player wants no HDR" : "The display shows no HDR any more");
        forget_failures();
        is_bright_ = false;
    } else if (!is_on_ && !gave_up_) {
        open();
    } else if (is_on_ && !is_phone() && display_ != before) {
        announce();
    }
    const HdrChoice::State shown = is_phone() ? HdrChoice::kShownOnPhone : HdrChoice::kShown;
    const bool has_ended = gave_up_ && tries_again_ == 0;
    choice.state = !display_.on || has_ended ? HdrChoice::kNowhere : is_on_ ? shown : HdrChoice::kPossible;
}

void HdrPicture::open() {
    if (!window_->hdr.may_come) {
        window_->hdr.needs_context = true;
        return;
    }
    window_->begin_hdr();
    if (pretends_) {
        is_on_ = is_bright_ = make_programs();
        return;
    }
    const double begun = Stopwatch::now();
    if (taken_ == 0) log_line("%s", kHdrBegins);
    if (!way_) way_ = make_hdr_way();
    std::string reason = "OpenGL cannot translate the shader for it";
    if (!make_programs() || (!way_->is_open() && !way_->open(window_->handle(), reason))) return close(reason);
    begin();
    if (gl_->CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) return close("OpenGL cannot draw with colours brighter than white");
    is_on_ = is_bright_ = true;
    in_window_ = 0;
    headroom_ = {};
    told_.is_known = headroom_.now();  // so that the log says it when the display gives more
    log_line("The display shows HDR: %s, ready after %.0f ms", way_->description().c_str(), (Stopwatch::now() - begun) * 1000);
    if (!is_phone()) announce();
}

void HdrPicture::close(const std::string& why) {
    constexpr double kPause = 3;  // seconds
    constexpr int kTries = 3;
    // A phone that loads something can be too busy for a moment. On Windows a way that has worked ends when a chip begins anew or goes with its cable.
    const bool may_be_back = is_phone() || (display_.takes_light && taken_ > 0);
    log_line("The display has HDR, but the picture goes there without it: %s", why.c_str());
    is_on_ = false;
    gave_up_ = true;
    tries_again_ = may_be_back && ++failures_ < kTries ? Stopwatch::now() + kPause : 0;
    is_bright_ = is_bright_ && tries_again_ > 0;
    window_->hdr.state = tries_again_ > 0 ? HdrChoice::kPossible : HdrChoice::kNowhere;
}

void HdrPicture::forget_failures() {
    is_on_ = gave_up_ = false;
    tries_again_ = 0;
    failures_ = 0;
}

void HdrPicture::leave() {
    if (!is_on_ && way_ && way_->is_open() && ++in_window_ >= way_->pictures_until_closed()) way_->close();
}

void HdrPicture::rest() {
    if ((!is_phone() && !display_.takes_light) || pretends_) return;
    if (way_) way_->let_go();
    forget_failures();
    next_look_ = 0;
}

bool HdrPicture::make_programs() {
    if (program_) return true;
    const std::string ordinary = kLightOfOrdinary, numbers = is_phone() ? ordinary + kForPhones : display_.takes_light ? ordinary + kForWindows : kForCandelas;
    program_ = make_program(*gl_, "of HDR", kVertexShader, kFragmentStart + numbers + kFragmentEnd);
    if (!program_) return false;
    turn_place_ = gl_->GetUniformLocation(program_, "Turn");
    rows_place_ = gl_->GetUniformLocation(program_, "Rows");
    bend_place_ = gl_->GetUniformLocation(program_, "Bend");
    constexpr float kCorners[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    gl_->GenBuffers(1, &corners_);
    gl_->BindBuffer(gl::kArrayBuffer, corners_);
    gl_->BufferData(gl::kArrayBuffer, sizeof kCorners, kCorners, gl::kStaticDraw);
    gl_->BindBuffer(gl::kArrayBuffer, 0);
    gl_->GenTextures(1, &texture_);
    gl_->GenFramebuffers(1, &framebuffer_);
    gl_->GenFramebuffers(1, &target_);
    return true;
}

// The brightest light in the display's own measure: candelas, above white also where it does not know them, or so many times white.
float HdrPicture::brightest(bool whole) const {
    if (is_phone()) return pretends_ ? std::min(display_.headroom, kBrightest) : headroom_.now();
    const float can = whole ? kMostOfAll : display_.brightest;
    return std::max(std::min(display_.white * kBrightest, can), display_.white * 1.02f);
}

// Says how bright the picture really becomes, and what the display said of itself. One that cannot do all of that fits it in by itself, and this tells it
// how much there is to fit in.
void HdrPicture::announce() {
    // Bright rooms and pages of parchment are far below white in the middle. Only lightning makes all of the picture bright, for a moment.
    constexpr float kMean = 1.5f;  // times white
    const float white = display_.white, most = brightest();
    if (way_ && way_->is_open()) way_->announce(display_, most, std::min(white * kMean, most));
    const auto number = [](float value) { return static_cast<double>(value); };
    log_line("HDR: white has %.0f candelas, the brightest light %.0f. The display can do %.0f, and %.0f all over%s", number(white), number(most),
             number(display_.brightest), number(display_.whole), display_.measured ? "" : ", as far as anybody knows");
}

// What a player sends us has to say how much light the phone gave. It changes for a while after the first picture, so the log waits until it rests.
void HdrPicture::tell_headroom(double now) {
    constexpr double kRests = 3;  // seconds
    constexpr float kSame = 0.1f;
    constexpr int kMost = 20;
    const float has = headroom_.now();
    const auto is_like = [has](float other) { return std::fabs(has - other) < kSame * other; };
    if (!is_like(told_.rests)) told_.rests = has, told_.since = now;
    if (now - told_.since < kRests || is_like(told_.is_known) || told_.count >= kMost) return;
    told_.is_known = has;
    told_.count++;
    log_line("HDR: %s", way_->description().c_str());
}

// Gives the canvas the size of the window.
void HdrPicture::resize() {
    if (width_ == window_->whole_width() && height_ == window_->whole_height()) return;
    width_ = window_->whole_width();
    height_ = window_->whole_height();
    gl_->ActiveTexture(gl::kTexture0);
    gl_->BindTexture(gl::kTexture2D, texture_);
    gl_->TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), width_, height_, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    for (const uint32_t filter : {gl::kMinFilter, gl::kMagFilter}) gl_->TexParameteri(gl::kTexture2D, filter, gl::kNearest);
    for (const uint32_t wrap : {gl::kWrapS, gl::kWrapT}) gl_->TexParameteri(gl::kTexture2D, wrap, gl::kClampToEdge);
}

uint32_t HdrPicture::begin() {
    resize();
    gl_->BindFramebuffer(gl::kFramebuffer, framebuffer_);
    gl_->FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture_, 0);
    return framebuffer_;
}

// Into the framebuffer that is bound, turned clockwise by so many degrees.
void HdrPicture::draw_light(int width, int height, int turn, bool upside_down) {
    gl_->Viewport(0, 0, width, height);
    for (const uint32_t state : {gl::kBlend, gl::kScissorTest, gl::kCullFace, gl::kDepthTest, gl::kStencilTest, gl::kDither}) gl_->Disable(state);
    gl_->ColorMask(1, 1, 1, 1);
    gl_->UseProgram(program_);
    if (is_phone()) gl_->Clear(gl::kColourBuffer);  // so that its chip does not fetch what was there
    const float cosine = turn == 0 ? 1.0f : turn == 180 ? -1.0f : 0.0f, sine = turn == 90 ? 1.0f : turn == 270 ? -1.0f : 0.0f;
    const float up = upside_down ? -1.0f : 1.0f;
    const float places[4] = {cosine, -sine * up, sine, cosine * up};
    gl_->Uniform4fv(turn_place_, 1, places);
    const ColourChange change = ordinary_colours(display_);
    float rows[12] = {};
    for (int i = 0; i < 9; i++) rows[i / 3 * 4 + i % 3] = change.rows[i];
    gl_->Uniform4fv(rows_place_, 3, rows);
    // Nothing is brighter than what was announced, and that is reached softly.
    constexpr float kStraight = 0.7f, kSome = 0.001f, kStep = 80;
    const float most = brightest(window_->hdr.whole > 0), from = std::max(white(), most * kStraight), largest = is_phone() || display_.takes_light ? most : kMostOfAll;
    const float bend[4] = {white() / largest, from / largest, std::max(most - from, most * kSome) / largest, largest / kStep};
    gl_->Uniform4fv(bend_place_, 1, bend);
    gl_->ActiveTexture(gl::kTexture0);
    gl_->BindTexture(gl::kTexture2D, texture_);
    gl_->BindBuffer(gl::kArrayBuffer, corners_);
    gl_->EnableVertexAttribArray(0);
    gl_->VertexAttribPointer(0, 2, gl::kFloat, 0, 0, nullptr);
    constexpr uint32_t kTriangleStrip = 5;
    gl_->DrawArrays(kTriangleStrip, 0, 4);
    gl_->BindBuffer(gl::kArrayBuffer, 0);
}

// While HDR is on trial (hdr_trial.h). A picture with light in it that is another one half a second later has got there and moves, and nobody has to press
// anything for that. On a black one somebody presses keys as well, so those say nothing. Whether the display shows it only the player knows.
void HdrPicture::look_back() {
    constexpr uint32_t kSome = 30;  // pictures
    HdrChoice& choice = window_->hdr;
    if (!choice.looks || ++tried_ % kSome != 0) return;
    const uint32_t seen = choice.is_black ? 0 : pretends_ ? tried_ : way_->look_back();
    if (seen != 0 && last_seen_ != 0 && seen != last_seen_) choice.arrives = true;
    last_seen_ = seen;
}

bool HdrPicture::show() {
    if (pretends_) return look_back(), false;
    if (is_phone()) {
        const double now = Stopwatch::now();
        const float most = headroom_.follow(std::min(way_->headroom(), kBrightest), now);
        way_->announce(display_, most, most);
        tell_headroom(now);
    }
    const uint32_t picture = way_->begin();
    if (!picture) return close(way_->reason()), false;
    gl_->BindFramebuffer(gl::kFramebuffer, target_);
    gl_->FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, picture, 0);
    if (gl_->CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) return close("OpenGL cannot draw into the memory of the display"), false;
    draw_light(way_->width(), way_->height(), way_->turn(), true);
    if (!way_->show()) return close(way_->reason()), false;
    constexpr int kHolds = 600;
    if (taken_ < kHolds && ++taken_ == kHolds) log_line("%s", kHdrHolds);
    look_back();
    return true;
}

WidePixels HdrPicture::read_light() {
    WidePixels pixels{width_, height_, {}};
    uint32_t texture = 0;
    gl_->GenTextures(1, &texture);
    gl_->ActiveTexture(gl::kTexture0);
    gl_->BindTexture(gl::kTexture2D, texture);
    gl_->TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), width_, height_, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    gl_->BindFramebuffer(gl::kFramebuffer, target_);
    gl_->FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture, 0);
    draw_light(width_, height_, 0, true);
    const size_t count = static_cast<size_t>(width_) * static_cast<size_t>(height_);
    std::vector<float> numbers(4 * count);
    gl_->ReadPixels(0, 0, width_, height_, gl::kRgba, gl::kFloat, numbers.data());
    pixels.rgb.reserve(3 * count);
    for (size_t i = 0; i < numbers.size(); i++) {
        if (i % 4 < 3) pixels.rgb.push_back(static_cast<uint16_t>(std::lround(std::clamp(numbers[i], 0.0f, 1.0f) * 65535)));
    }
    gl_->DeleteTextures(1, &texture);
    gl_->BindFramebuffer(gl::kFramebuffer, framebuffer_);
    return pixels;
}

int HdrPicture::count_wrong() const {
    constexpr float kMost = 60000, kOpaque = 1.004f;  // Adding with 16 bits can end one step above 1.
    std::vector<float> numbers(4 * static_cast<size_t>(width_) * static_cast<size_t>(height_));
    gl_->BindFramebuffer(gl::kFramebuffer, framebuffer_);
    gl_->ReadPixels(0, 0, width_, height_, gl::kRgba, gl::kFloat, numbers.data());
    int wrong = 0;
    for (size_t i = 0; i < numbers.size(); i += 4) {
        const auto is_right = [&](size_t part, float most) { return numbers[i + part] >= 0 && numbers[i + part] <= most; };  // not what is no number
        wrong += !is_right(0, kMost) || !is_right(1, kMost) || !is_right(2, kMost) || !is_right(3, kOpaque);
    }
    return wrong;
}

}  // namespace beyond
