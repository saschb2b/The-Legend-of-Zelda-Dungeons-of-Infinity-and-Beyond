#include "system/window_curve.h"

#include <cstdint>
#include <cstdlib>
#include <type_traits>

#if defined(_WIN32) && !defined(_WIN64)
#define BEYOND_CALL __stdcall
#else
#define BEYOND_CALL
#endif

namespace beyond {

namespace {

// From the specifications of OpenGL ES 3, EXT_sRGB_write_control and ARB_framebuffer_sRGB, which have the same numbers
constexpr uint32_t kBends = 0x8DB9, kEncoding = 0x8210, kCurved = 0x8C40;
constexpr uint32_t kFramebuffer = 0x8D40, kFramebufferBinding = 0x8CA6, kColours = 0x8CE0, kComplete = 0x8CD5, kBack = 0x0405, kBackLeft = 0x0402;
constexpr uint32_t kTexture = 0x0DE1, kRgb = 0x1907, kRgba = 0x1908, kBytes = 0x1401, kColourBuffer = 0x4000, kVersion = 0x1F02;

struct Gl {
    uint32_t(BEYOND_CALL* GetError)();
    const uint8_t*(BEYOND_CALL* GetString)(uint32_t what);
    void(BEYOND_CALL* GetIntegerv)(uint32_t what, int* value);
    void(BEYOND_CALL* GetFramebufferAttachmentParameteriv)(uint32_t target, uint32_t part, uint32_t what, int* value);
    void(BEYOND_CALL* Disable)(uint32_t what);
    void(BEYOND_CALL* ClearColor)(float red, float green, float blue, float alpha);
    void(BEYOND_CALL* Clear)(uint32_t mask);
    void(BEYOND_CALL* GenTextures)(int count, uint32_t* textures);
    void(BEYOND_CALL* BindTexture)(uint32_t target, uint32_t texture);
    void(BEYOND_CALL* TexImage2D)(uint32_t target, int level, int form, int width, int height, int border, uint32_t format, uint32_t type, const void* pixels);
    void(BEYOND_CALL* CopyTexSubImage2D)(uint32_t target, int level, int to_x, int to_y, int x, int y, int width, int height);
    void(BEYOND_CALL* DeleteTextures)(int count, const uint32_t* textures);
    void(BEYOND_CALL* GenFramebuffers)(int count, uint32_t* framebuffers);
    void(BEYOND_CALL* BindFramebuffer)(uint32_t target, uint32_t framebuffer);
    void(BEYOND_CALL* FramebufferTexture2D)(uint32_t target, uint32_t part, uint32_t kind, uint32_t texture, int level);
    uint32_t(BEYOND_CALL* CheckFramebufferStatus)(uint32_t target);
    void(BEYOND_CALL* DeleteFramebuffers)(int count, const uint32_t* framebuffers);
    void(BEYOND_CALL* ReadPixels)(int x, int y, int width, int height, uint32_t format, uint32_t type, void* pixels);

    bool load(void* (*find)(const char* name));
    bool forget_errors() const;
    bool copy_corner() const;
    int look(uint32_t window) const;
};

bool Gl::load(void* (*find)(const char* name)) {
    bool complete = true;
    const auto take = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(find(name));
        complete = complete && function;
    };
#define BEYOND_TAKE(name) take(name, "gl" #name)
    BEYOND_TAKE(GetError);
    BEYOND_TAKE(GetString);
    BEYOND_TAKE(GetIntegerv);
    BEYOND_TAKE(GetFramebufferAttachmentParameteriv);
    BEYOND_TAKE(Disable);
    BEYOND_TAKE(ClearColor);
    BEYOND_TAKE(Clear);
    BEYOND_TAKE(GenTextures);
    BEYOND_TAKE(BindTexture);
    BEYOND_TAKE(TexImage2D);
    BEYOND_TAKE(CopyTexSubImage2D);
    BEYOND_TAKE(DeleteTextures);
    BEYOND_TAKE(GenFramebuffers);
    BEYOND_TAKE(BindFramebuffer);
    BEYOND_TAKE(FramebufferTexture2D);
    BEYOND_TAKE(CheckFramebufferStatus);
    BEYOND_TAKE(DeleteFramebuffers);
    BEYOND_TAKE(ReadPixels);
#undef BEYOND_TAKE
    return complete;
}

// Answers whether there was none. A context that was lost goes on telling one for ever.
bool Gl::forget_errors() const {
    const bool is_good = GetError() == 0;
    for (int i = 0; i < 16 && GetError() != 0; i++) continue;
    return is_good;
}

// Into the texture that is bound. A window without an alpha cannot be copied into one that has it.
bool Gl::copy_corner() const {
    for (const uint32_t format : {kRgba, kRgb}) {
        TexImage2D(kTexture, 0, static_cast<int>(format), 1, 1, 0, format, kBytes, nullptr);
        forget_errors();
        CopyTexSubImage2D(kTexture, 0, 0, 0, 0, 0, 1, 1);
        if (forget_errors()) return true;
    }
    return false;
}

// Draws the grey and gives what the window has made of it, 0 if nobody can tell. That is asked of a copy, because a driver may take the curve off again for
// somebody who reads the window.
int Gl::look(uint32_t window) const {
    constexpr float kLight = static_cast<float>(WindowCurve::kGrey) / 255;
    uint32_t texture = 0, framebuffer = 0;
    uint8_t pixel[4] = {};
    ClearColor(kLight, kLight, kLight, 1);
    Clear(kColourBuffer);
    GenTextures(1, &texture);
    BindTexture(kTexture, texture);
    const bool is_copied = copy_corner();
    GenFramebuffers(1, &framebuffer);
    BindFramebuffer(kFramebuffer, framebuffer);
    FramebufferTexture2D(kFramebuffer, kColours, kTexture, texture, 0);
    if (is_copied && CheckFramebufferStatus(kFramebuffer) == kComplete) ReadPixels(0, 0, 1, 1, kRgba, kBytes, pixel);
    const int seen = forget_errors() ? pixel[0] : 0;
    BindFramebuffer(kFramebuffer, window);
    DeleteFramebuffers(1, &framebuffer);
    BindTexture(kTexture, 0);
    DeleteTextures(1, &texture);
    ClearColor(0, 0, 0, 0);
    Clear(kColourBuffer);
    return seen;
}

}  // namespace

WindowCurve WindowCurve::switch_off(void* (*find)(const char* name), bool is_curved, bool looks) {
    WindowCurve curve;
    Gl gl{};
    if (!gl.load(find)) return curve;
    // Only the version of a normal OpenGL begins with its number, that of an ES with a name.
    const uint8_t* const version = gl.GetString(kVersion);
    const bool is_normal = version && *version >= '0' && *version <= '9';
    int window = 0, encoding = 0;
    gl.GetIntegerv(kFramebufferBinding, &window);  // some systems draw their windows through one that is not 0
    gl.forget_errors();
    gl.GetFramebufferAttachmentParameteriv(kFramebuffer, window ? kColours : is_normal ? kBackLeft : kBack, kEncoding, &encoding);
    if (gl.forget_errors() && encoding == static_cast<int>(kCurved)) is_curved = true;  // an OpenGL ES 2 does not know the question
    if (!is_curved && !looks) return curve;

    const auto is_near = [](int grey, int other) { return std::abs(grey - other) < 12; };
    constexpr int kBent = 172;
    curve.before = gl.look(static_cast<uint32_t>(window));
    if (!is_curved && !is_near(curve.before, kBent)) return curve;
    gl.Disable(kBends);
    const bool is_switched = gl.forget_errors() || is_normal;
    curve.after = gl.look(static_cast<uint32_t>(window));
    // What the window holds says more than what its driver says.
    curve.state = is_near(curve.after, kGrey) || (is_switched && !is_near(curve.after, kBent)) ? kOff : kOn;
    return curve;
}

std::string WindowCurve::describe() const {
    const std::string grey = " A grey of " + std::to_string(kGrey), was = std::to_string(before), is = std::to_string(after);
    switch (state) {
        case kNone: return "The window is linear." + (before ? grey + " is " + was + " in it." : "");
        case kOff: return "The window is sRGB, and that is switched off." + (before && after ? grey + " was " + was + " in it and is " + is + " now." : "");
        default: return "The window is sRGB, and this driver does not let that be switched off." + (after ? grey + " is " + is + " in it." : "");
    }
}

}  // namespace beyond
