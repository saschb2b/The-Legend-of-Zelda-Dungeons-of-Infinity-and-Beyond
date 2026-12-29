#include "app/touch_picture.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/png.h"
#include "draw/shader.h"
#include "language/keys.h"

namespace beyond {

namespace {

constexpr const char* kVertexShader = R"(
attribute vec2 in_Position;
attribute vec4 in_TextureCoord;
varying vec4 place;
void main() {
    gl_Position = vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
}
)";

// The colours of the picture are already multiplied by their alpha, so that nothing dark or bright gets in where it is made smaller.
// Half a step towards its larger versions keeps thin lines clear.
constexpr const char* kButtons = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec4 place;
uniform sampler2D picture;
void main() {
    gl_FragColor = texture2D(picture, place.xy, -0.5) * vec4(vec3(place.z), place.z * place.w);
}
)";

// A dark blue that gets a little brighter towards the thumbs, with a golden line below the game's picture and its shadow, which lies
// 10 units lower and has edges 48 units wide. `place` and `game` (left, top, right, bottom) are in units. Without light it is black.
constexpr const char* kAround = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec4 place;
uniform vec4 game;
uniform float height;
uniform float light;
void main() {
    const vec3 middle = vec3(17.0, 41.0, 53.0);
    float down = place.y / height;
    vec3 colour = down < 0.65 ? mix(vec3(2.0, 9.0, 14.0), middle, down / 0.65)
                              : mix(middle, vec3(7.0, 19.0, 28.0), (down - 0.65) / 0.35);
    vec2 shadow_place = place.xy - vec2(0.0, 10.0);
    vec2 shadow = smoothstep(-24.0, 24.0, shadow_place - game.xy) * smoothstep(-24.0, 24.0, game.zw - shadow_place);
    colour = mix(colour, vec3(2.0, 11.0, 20.0), 0.7 * shadow.x * shadow.y);
    if (place.x > game.x && place.x < game.z && place.y > game.w && place.y < game.w + 1.0) colour = vec3(181.0, 142.0, 80.0);
    gl_FragColor = vec4(colour * light / 255.0, 1.0);
}
)";

// The shapes of the editor, and a button with a thing on it. `place` counts pixels from the middle of one. `shape` says how far it reaches from there, the radius of its corners, and half of
// the line around it.
constexpr const char* kMarks = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec4 place;
uniform vec4 shape;
uniform float soft;
uniform vec4 colour;
void main() {
    vec2 beyond = abs(place.xy) - shape.xy + shape.z;
    float away = length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0) - shape.z;
    if (shape.w > 0.0) away = abs(away) - shape.w;
    gl_FragColor = colour * (clamp(0.5 - away / soft, 0.0, 1.0) * place.z);
}
)";

constexpr uint32_t kGold = 0xF8D060, kCream = 0xF4EEE0, kInk = 0x140F1A;  // NovaGold, NovaCream and NovaInk
constexpr float kEdits = 0.15f;                                         // seconds, until all of the editor is there

// A round button as in tools/touch_picture.html, where its radius is 36: the colours of its rim, at rest and pressed.
struct Rim {
    uint32_t rest, pressed;
};
constexpr Rim kRims[] = {{0x4FC4A2, 0xADFFD7}, {0xFA7864, 0xFFBEA0}, {0x6EAADB, 0xB1E6FF}, {0xF2B64C, 0xFFECAB}};
constexpr float kRadius = 36, kRim = 1.5f;

uint32_t mix(uint32_t from, uint32_t to, float part) {
    uint32_t colour = 0;
    for (const int shift : {0, 8, 16}) {
        const float a = static_cast<float>(from >> shift & 0xFF), b = static_cast<float>(to >> shift & 0xFF);
        colour |= static_cast<uint32_t>(std::lround(a + (b - a) * part)) << shift;
    }
    return colour;
}

// A small picture on a dark disc needs more to be seen as well as the letters on the others.
float clearer(float opacity) { return 1 - (1 - opacity) * (1 - opacity); }

}  // namespace

bool TouchPicture::start(Bytes picture, std::string& error, const std::vector<uint8_t>& labels) {
    started_ = true;
    void(BEYOND_GL_CALL * make_smaller)(uint32_t target) = nullptr;
    make_smaller = reinterpret_cast<decltype(make_smaller)>(Window::find_function("glGenerateMipmap"));
    const char* missing = make_smaller ? gl_.load(Window::find_function) : "glGenerateMipmap";
    if (missing) {
        error = std::string("OpenGL has no ") + missing;
        return false;
    }
    gl_.GenBuffers(1, &buffer_);
    around_ = make_program(gl_, "around the game", kVertexShader, kAround);
    buttons_ = make_program(gl_, "of the buttons", kVertexShader, kButtons);
    marks_ = make_program(gl_, "of their frames", kVertexShader, kMarks);
    if (!around_ || !buttons_ || !marks_) {
        error = "OpenGL cannot translate the shaders of the buttons";
        return false;
    }
    game_place_ = gl_.GetUniformLocation(around_, "game");
    height_place_ = gl_.GetUniformLocation(around_, "height");
    light_place_ = gl_.GetUniformLocation(around_, "light");
    shape_place_ = gl_.GetUniformLocation(marks_, "shape");
    soft_place_ = gl_.GetUniformLocation(marks_, "soft");
    colour_place_ = gl_.GetUniformLocation(marks_, "colour");

    Pixels pixels;
    if (!read_png(picture, pixels)) {
        error = "touch/controls.png is missing or cannot be read";
        return false;
    }
    // The last row has 44 empty cells. Only the current language's labels are unpacked.
    size_t at = 0;
    for (int column = 20; at < labels.size() && column < TouchLetters::kInRow; column++) {
        const size_t start = at;
        while (at < labels.size() && labels[at] != '\n') at++;
        if (at == labels.size() || labels.size() - ++at < TouchLetters::kWidth * TouchLetters::kHeight ||
            pixels.width < TouchLetters::kInRow * TouchLetters::kWidth || pixels.height < TouchLetters::kRows[2] + TouchLetters::kHeight) break;
        extra_.append(reinterpret_cast<const char*>(labels.data() + start), at - start);
        for (int y = 0; y < TouchLetters::kHeight; y++) {
            auto* p = pixels.rgba.data() + 4 * ((TouchLetters::kRows[2] + y) * pixels.width + column * TouchLetters::kWidth);
            for (int x = 0; x < TouchLetters::kWidth; x++, p += 4) {
                p[0] = 240;
                p[1] = 211;
                p[2] = 171;
                p[3] = labels[at++];
            }
        }
    }
    for (size_t i = 0; i < pixels.rgba.size(); i += 4) {
        const int alpha = pixels.rgba[i + 3];
        for (size_t channel = i; channel < i + 3; channel++) {
            pixels.rgba[channel] = static_cast<uint8_t>((pixels.rgba[channel] * alpha + 127) / 255);
        }
    }
    row_height_ = static_cast<float>(pixels.width) / 8 / static_cast<float>(pixels.height);
    gl_.GenTextures(1, &texture_);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgba), pixels.width, pixels.height, 0, gl::kRgba, gl::kByte,
                   pixels.rgba.data());
    make_smaller(gl::kTexture2D);
    constexpr int kLinearInSmallerOnes = 0x2703;  // GL_LINEAR_MIPMAP_LINEAR
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, kLinearInSmallerOnes);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kLinear);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    return true;
}

void TouchPicture::stop() {
    if (texture_) gl_.DeleteTextures(1, &texture_);
    if (buffer_) gl_.DeleteBuffers(1, &buffer_);
    for (const uint32_t program : {buttons_, around_, marks_}) {
        if (program) gl_.DeleteProgram(program);
    }
    *this = {};
}

// A word that needs a letter which the picture does not have is English.
void TouchPicture::name(TouchControls& touch, const Texts& texts, std::string_view letters) {
    language_ = texts.language();
    TouchLetters glass;
    glass.read(std::string(letters) + extra_);
    TouchControls::Words words;
    const int said[] = {text::play_glass_pause, text::play_glass_bag, text::play_glass_status};
    for (size_t i = 0; i < words.size(); i++) {
        words[i] = glass.write(texts.say(said[i]), language_ == "tr");
        if (words[i].letters.empty()) words[i] = glass.write(Texts::english(said[i]).text);
        if (words[i].letters.empty()) return;
    }
    touch.name(words);
}

// Two triangles for a rectangle of the window.
void TouchPicture::add(float x, float y, float width, float height, float u, float v, float u_width, float v_height, float opacity, float covers) {
    for (const int corner : {0, 1, 2, 2, 1, 3}) {
        const float across = static_cast<float>(corner % 2), down = static_cast<float>(corner / 2);
        corners_.push_back({2 * (x + across * width) / width_ - 1, 1 - 2 * (y + down * height) / height_, u + across * u_width,
                            v + down * v_height, opacity, covers});
    }
}

void TouchPicture::draw_corners(uint32_t program, size_t first, size_t end) {
    if (first == end) return;
    gl_.UseProgram(program);
    gl_.DrawArrays(gl::kTriangles, static_cast<int>(first), static_cast<int>(end - first));
}

// --- Shapes ----------------------------------------------------------------------------------------------------------

void TouchPicture::add_mark(const Mark& mark) {
    constexpr float kDegree = 0.01745329f;
    const float reach = mark.line / 2 + mark.soft, half_x = mark.width / 2 + reach, half_y = mark.height / 2 + reach;
    const float sine = std::sin(mark.turn * kDegree), cosine = std::cos(mark.turn * kDegree);
    for (const int corner : {0, 1, 2, 2, 1, 3}) {
        const float u = corner % 2 ? half_x : -half_x, v = corner / 2 ? half_y : -half_y;
        const float x = mark.x + mark.width / 2 + u * cosine - v * sine, y = mark.y + mark.height / 2 + u * sine + v * cosine;
        corners_.push_back({2 * x / width_ - 1, 1 - 2 * y / height_, u, v, mark.opacity, 1});
    }
    shapes_.push_back(mark);
}

void TouchPicture::draw_marks(size_t corner, size_t first, size_t end) {
    gl_.UseProgram(marks_);
    for (size_t i = first; i < end; i++, corner += 6) {
        const Mark& mark = shapes_[i];
        const auto part = [&](int shift) { return static_cast<float>(mark.colour >> shift & 0xFF) / 255; };
        const float shape[4] = {mark.width / 2, mark.height / 2, mark.round, mark.line / 2}, colour[4] = {part(16), part(8), part(0), 1};
        gl_.Uniform4fv(shape_place_, 1, shape);
        gl_.Uniform1fv(soft_place_, 1, &mark.soft);
        gl_.Uniform4fv(colour_place_, 1, colour);
        draw_corners(marks_, corner, corner + 6);
    }
}

// --- A thing on its button -------------------------------------------------------------------------------------------

// A line of this width in a circle around x, y, or without one a disc.
void TouchPicture::add_ring(float x, float y, float radius, float line, uint32_t colour, float opacity, float soft) {
    if (opacity > 0) add_mark({x - radius, y - radius, 2 * radius, 2 * radius, colour, opacity, radius, line, soft});
}

// The button without its letter. Its light goes out from it twice, or only shines for who wants less movement.
void TouchPicture::add_disc(const TouchControls::Disc& disc, bool still) {
    const Rim& rim = kRims[disc.control];
    const float step = disc.radius / kRadius, inside = disc.radius - kRim * step, rest = disc.opacity * (1 - disc.held);
    const uint32_t light = rim.pressed;
    if (still) add_ring(disc.x, disc.y, disc.radius, 4 * step, light, 0.9f * std::sin(3.14159265f * disc.light), 12 * step);
    else for (const float begin : {0.0f, 0.3f}) {
        const float part = (disc.light - begin) / 0.7f, left = 1 - part;
        if (part > 0 && part < 1) add_ring(disc.x, disc.y, disc.radius * (1 + 0.6f * (1 - left * left * left)), 3 * step, light, 0.9f * left * left, 5 * step);
    }
    add_ring(disc.x, disc.y, disc.radius, 5 * step, rim.rest, 0.7f * disc.opacity * disc.held, 11 * step);
    add_ring(disc.x, disc.y + step, disc.radius + step, 3 * step, 0x041321, 0.65f * rest);
    add_ring(disc.x, disc.y, inside, 0, 0x06121F, 0.88f * clearer(disc.opacity));
    add_ring(disc.x, disc.y, inside - step, 2 * step, 0, 0.4f * rest);
    add_ring(disc.x, disc.y, disc.radius - kRim / 2 * step, kRim * step, mix(rim.rest, rim.pressed, disc.held), disc.opacity);
}

// What lies on them, six corners for each from this one on. Graphics sets its textures up anew before it goes on.
void TouchPicture::draw_things(const TouchControls& touch, const Graphics& graphics, size_t corner) {
    for (const TouchControls::Disc& disc : touch.discs()) {
        if (graphics.is_surface(disc.thing)) {
            gl_.BindTexture(gl::kTexture2D, graphics.open_gl_texture(disc.thing));
            for (const uint32_t filter : {gl::kMinFilter, gl::kMagFilter}) gl_.TexParameteri(gl::kTexture2D, filter, gl::kLinear);
            for (const uint32_t wrap : {gl::kWrapS, gl::kWrapT}) gl_.TexParameteri(gl::kTexture2D, wrap, gl::kClampToEdge);
            draw_corners(buttons_, corner, corner + 6);
        }
        corner += 6;
    }
}

// --- The editor ------------------------------------------------------------------------------------------------------

void TouchPicture::add_of_editor(Mark mark) {
    mark.opacity *= edits_;
    add_mark(mark);
}

// What is in line with something else, in gold with a little light around it.
void TouchPicture::add_line(const TouchEditor::Line& line) {
    const float wide = 1.2f * unit_, width = std::fabs(line.end_x - line.x), height = std::fabs(line.end_y - line.y);
    const Mark mark = {std::min(line.x, line.end_x) - wide / 2, std::min(line.y, line.end_y) - wide / 2, width + wide, height + wide, kGold, 0.85f, wide / 2};
    Mark light = mark;
    light.opacity = 0.3f;
    light.soft = 9 * unit_;
    add_of_editor(light);
    add_of_editor(mark);
}

// A thin line so many units beside it, on a soft dark one, so that it can be seen in front of everything.
void TouchPicture::add_frame(const TouchControls::Shape& shape, float beside, uint32_t colour, float opacity) {
    const float out = beside * unit_, width = shape.width + 2 * out, height = shape.height + 2 * out;
    Mark mark = {shape.x - out, shape.y - out, width, height, kInk, 0.6f * opacity};
    mark.round = shape.round ? width / 2 : std::min(12 * unit_, height / 2);
    mark.line = 2.4f * unit_;
    mark.soft = 2.4f * unit_;
    add_of_editor(mark);
    mark.colour = colour;
    mark.opacity = opacity;
    mark.line = 1.3f * unit_;
    mark.soft = 1;
    add_of_editor(mark);
}

// A disc with an arrow to both ends of a diagonal. `rises`: to the upper right.
void TouchPicture::add_handle(const TouchControls::Shape& handle, bool rises) {
    const float x = handle.x + handle.width / 2, y = handle.y + handle.height / 2, disc = TouchEditor::kHandleRadius * unit_, wide = 1.8f * unit_, tip = 4.2f * unit_, head = 4.4f * unit_;
    add_of_editor({x - disc, y - disc, 2 * disc, 2 * disc, kInk, 0.5f, disc, 0, 5 * unit_});
    add_of_editor({x - disc, y - disc, 2 * disc, 2 * disc, kGold, 1, disc});
    const float down = rises ? -tip : tip, length = 2.83f * tip;
    add_of_editor({x - length / 2, y - wide / 2, length, wide, kInk, 1, wide / 2, 0, 1, rises ? -45.0f : 45.0f});
    for (const float end : {1.0f, -1.0f}) {
        const float at_x = x + end * tip, at_y = y + end * down, back_x = at_x - end * head, back_y = at_y - (rises ? -end : end) * head;
        add_of_editor({std::min(at_x, back_x) - wide / 2, at_y - wide / 2, head + wide, wide, kInk, 1, wide / 2});
        add_of_editor({at_x - wide / 2, std::min(at_y, back_y) - wide / 2, wide, head + wide, kInk, 1, wide / 2});
    }
}

void TouchPicture::add_frames(const TouchControls& touch, const TouchEditor& editor) {
    for (int i = 0; i < TouchControls::kControls; i++) {
        const bool is_there = touch.has(static_cast<TouchControls::Control>(i), TouchControls::kPlay);
        if (is_there && !(editor.picked() >> i & 1)) add_frame(touch.shapes()[i], TouchEditor::kFrame, kCream, 0.55f);
    }
    if (!editor.picked()) return;
    add_frame(editor.around(), TouchEditor::kPickedFrame, kGold, 1);
    add_handle(editor.handle(), editor.handle_rises());
}

// ---------------------------------------------------------------------------------------------------------------------

void TouchPicture::draw(TouchControls& touch, const TouchEditor& editor, const Graphics& graphics, Window& window, double time, bool is_full, bool is_new) {
    if (!buttons_ || !around_) return;
    width_ = static_cast<float>(window.whole_width());
    height_ = static_cast<float>(window.whole_height());
    const float unit = unit_ = window.touch_screen().density, passed = static_cast<float>(std::clamp(time - drawn_, 0.0, 1.0)) / kEdits;
    drawn_ = time;
    edits_ = std::clamp(edits_ + (editor.is_moving() ? passed : -passed), 0.0f, 1.0f);
    corners_.clear();
    shapes_.clear();

    // Above, below, left and right of the game.
    const float left = static_cast<float>(window.game().x), top = static_cast<float>(window.game().y);
    const float right = left + static_cast<float>(window.width()), bottom = top + static_cast<float>(window.height());
    const float parts[4][4] = {{0, 0, width_, top}, {0, bottom, width_, height_}, {0, top, left, bottom}, {right, top, width_, bottom}};
    for (const auto& [x1, y1, x2, y2] : parts) {
        if (!is_full && x1 < x2 && y1 < y2) add(x1, y1, x2 - x1, y2 - y1, x1 / unit, y1 / unit, (x2 - x1) / unit, (y2 - y1) / unit, 1);
    }
    const size_t lines = corners_.size();
    for (const TouchEditor::Line& line : editor.lines()) add_line(line);
    const size_t line_shapes = shapes_.size(), buttons = corners_.size();
    for (const TouchControls::Piece& piece : touch.pieces(time, is_new)) {
        const float column = static_cast<float>(piece.place % 8), row = static_cast<float>(piece.place / 8);
        if (!texture_) break;
        add(piece.x, piece.y, piece.width, piece.height, (column + piece.left) / 8, (row + piece.top) * row_height_,
            (piece.right - piece.left) / 8, (piece.bottom - piece.top) * row_height_, piece.opacity, piece.light ? 0 : 1);
    }
    const size_t discs = corners_.size();
    for (const TouchControls::Disc& disc : touch.discs()) add_disc(disc, touch.screen().still);
    const size_t things = corners_.size(), disc_shapes = shapes_.size();
    for (const TouchControls::Disc& disc : touch.discs()) {
        add(std::round(disc.x - disc.radius), std::round(disc.y - disc.radius), 2 * disc.radius, 2 * disc.radius, 0, 0, 1, 1, clearer(disc.opacity));
    }
    const size_t frames = corners_.size();
    if (edits_ > 0) add_frames(touch, editor);

    gl_.Viewport(0, 0, window.whole_width(), window.whole_height());
    for (const uint32_t state : {gl::kBlend, gl::kScissorTest, gl::kCullFace, gl::kDepthTest, gl::kStencilTest}) gl_.Disable(state);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.BindBuffer(gl::kArrayBuffer, buffer_);
    gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(corners_.size() * sizeof(Corner)), corners_.data(), gl::kStreamDraw);
    constexpr uint32_t kPosition = 0, kPlace = 2;  // as make_program gives them out
    gl_.EnableVertexAttribArray(kPosition);
    gl_.EnableVertexAttribArray(kPlace);
    gl_.VertexAttribPointer(kPosition, 2, gl::kFloat, 0, sizeof(Corner), nullptr);
    gl_.VertexAttribPointer(kPlace, 4, gl::kFloat, 0, sizeof(Corner), reinterpret_cast<const void*>(offsetof(Corner, u)));

    gl_.UseProgram(around_);
    const float game[4] = {left / unit, top / unit, right / unit, bottom / unit};
    // After a picture that went on behind the buttons it comes out of the dark.
    constexpr double kComes = 0.6;  // seconds
    if (touch.is_filled() || is_full) filled_ = time;
    const float part = static_cast<float>(std::clamp((time - filled_) / kComes, 0.0, 1.0));
    const float high = height_ / unit, light = touch.upright() ? part * part * (3 - 2 * part) : 0;
    gl_.Uniform4fv(game_place_, 1, game);
    gl_.Uniform1fv(height_place_, 1, &high);
    gl_.Uniform1fv(light_place_, 1, &light);
    draw_corners(around_, 0, lines);

    gl_.Enable(gl::kBlend);
    gl_.BlendEquation(gl::kAdd);
    gl_.BlendFuncSeparate(gl::kOne, gl::kOneMinusSourceAlpha, gl::kOne, gl::kOneMinusSourceAlpha);
    draw_marks(lines, 0, line_shapes);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    draw_corners(buttons_, buttons, discs);
    draw_marks(discs, line_shapes, disc_shapes);
    draw_things(touch, graphics, things);
    draw_marks(frames, disc_shapes, shapes_.size());

    gl_.Disable(gl::kBlend);
    gl_.DisableVertexAttribArray(kPosition);
    gl_.DisableVertexAttribArray(kPlace);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
}

}  // namespace beyond
