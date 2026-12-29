// The functions of OpenGL that the engine uses. They are part of OpenGL ES 2.0, of WebGL 1 and, with the same names, of
// every normal OpenGL from 3.0 on. All of them are looked up by name while the program runs, so nothing has to be linked.
#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_WIN32) && !defined(_WIN64)
#define BEYOND_GL_CALL __stdcall
#else
#define BEYOND_GL_CALL
#endif

namespace beyond {

using GlText = const uint8_t*;  // the lists below need one word for it

// clang-format off
#define BEYOND_GL_FUNCTIONS(X) \
    X(void, ActiveTexture, (uint32_t unit)) \
    X(void, AttachShader, (uint32_t program, uint32_t shader)) \
    X(void, BindAttribLocation, (uint32_t program, uint32_t place, const char* name)) \
    X(void, BindBuffer, (uint32_t target, uint32_t buffer)) \
    X(void, BindFramebuffer, (uint32_t target, uint32_t framebuffer)) \
    X(void, BindTexture, (uint32_t target, uint32_t texture)) \
    X(void, BlendColor, (float red, float green, float blue, float alpha)) \
    X(void, BlendEquation, (uint32_t mode)) \
    X(void, BlendFuncSeparate, (uint32_t source, uint32_t target, uint32_t source_alpha, uint32_t target_alpha)) \
    X(void, BufferData, (uint32_t target, ptrdiff_t size, const void* data, uint32_t usage)) \
    X(void, BufferSubData, (uint32_t target, ptrdiff_t offset, ptrdiff_t size, const void* data)) \
    X(uint32_t, CheckFramebufferStatus, (uint32_t target)) \
    X(void, Clear, (uint32_t mask)) \
    X(void, ClearColor, (float red, float green, float blue, float alpha)) \
    X(void, ColorMask, (uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)) \
    X(void, CompileShader, (uint32_t shader)) \
    X(uint32_t, CreateProgram, ()) \
    X(uint32_t, CreateShader, (uint32_t kind)) \
    X(void, DeleteBuffers, (int count, const uint32_t* buffers)) \
    X(void, DeleteFramebuffers, (int count, const uint32_t* framebuffers)) \
    X(void, DeleteProgram, (uint32_t program)) \
    X(void, DeleteShader, (uint32_t shader)) \
    X(void, DeleteTextures, (int count, const uint32_t* textures)) \
    X(void, DepthFunc, (uint32_t passes)) \
    X(void, CullFace, (uint32_t side)) \
    X(void, DepthMask, (uint8_t on)) \
    X(void, Disable, (uint32_t what)) \
    X(void, DisableVertexAttribArray, (uint32_t place)) \
    X(void, DrawArrays, (uint32_t mode, int first, int count)) \
    X(void, DrawElements, (uint32_t mode, int count, uint32_t type, const void* first)) \
    X(void, Enable, (uint32_t what)) \
    X(void, EnableVertexAttribArray, (uint32_t place)) \
    X(void, FramebufferTexture2D, (uint32_t target, uint32_t where, uint32_t kind, uint32_t texture, int level)) \
    X(void, GenBuffers, (int count, uint32_t* buffers)) \
    X(void, GenFramebuffers, (int count, uint32_t* framebuffers)) \
    X(void, GenTextures, (int count, uint32_t* textures)) \
    X(void, GenerateMipmap, (uint32_t target)) \
    X(void, GetActiveUniform, (uint32_t program, uint32_t number, int room, int* length, int* size, uint32_t* type, char* name)) \
    X(void, GetIntegerv, (uint32_t what, int* value)) \
    X(void, GetProgramInfoLog, (uint32_t program, int room, int* length, char* text)) \
    X(void, GetProgramiv, (uint32_t program, uint32_t what, int* value)) \
    X(void, GetShaderInfoLog, (uint32_t shader, int room, int* length, char* text)) \
    X(void, GetShaderiv, (uint32_t shader, uint32_t what, int* value)) \
    X(beyond::GlText, GetString, (uint32_t what)) \
    X(int, GetUniformLocation, (uint32_t program, const char* name)) \
    X(void, LinkProgram, (uint32_t program)) \
    X(void, PixelStorei, (uint32_t what, int value)) \
    X(void, PolygonOffset, (float factor, float units)) \
    X(void, ReadPixels, (int x, int y, int width, int height, uint32_t format, uint32_t type, void* pixels)) \
    X(void, Scissor, (int x, int y, int width, int height)) \
    X(void, ShaderSource, (uint32_t shader, int count, const char* const* texts, const int* lengths)) \
    X(void, TexImage2D, (uint32_t target, int level, int form, int width, int height, int border, uint32_t format, uint32_t type, const void* pixels)) \
    X(void, TexParameteri, (uint32_t target, uint32_t what, int value)) \
    X(void, TexSubImage2D, (uint32_t target, int level, int x, int y, int width, int height, uint32_t format, uint32_t type, const void* pixels)) \
    X(void, Uniform1fv, (int place, int count, const float* values)) \
    X(void, Uniform2fv, (int place, int count, const float* values)) \
    X(void, Uniform3fv, (int place, int count, const float* values)) \
    X(void, Uniform4fv, (int place, int count, const float* values)) \
    X(void, Uniform1iv, (int place, int count, const int* values)) \
    X(void, Uniform2iv, (int place, int count, const int* values)) \
    X(void, Uniform3iv, (int place, int count, const int* values)) \
    X(void, Uniform4iv, (int place, int count, const int* values)) \
    X(void, UniformMatrix4fv, (int place, int count, uint8_t transpose, const float* values)) \
    X(void, UseProgram, (uint32_t program)) \
    X(void, VertexAttribPointer, (uint32_t place, int size, uint32_t type, uint8_t normalized, int stride, const void* first)) \
    X(void, Viewport, (int x, int y, int width, int height))
// clang-format on

struct OpenGL {
#define BEYOND_GL_POINTER(result, name, arguments) result(BEYOND_GL_CALL* name) arguments = nullptr;
    BEYOND_GL_FUNCTIONS(BEYOND_GL_POINTER)
#undef BEYOND_GL_POINTER

    // Gives the address of a function from its name, for example SDL_GL_GetProcAddress.
    using Find = void* (*)(const char* name);

    // Fills all pointers. Gives nullptr, or the name of a function that is missing.
    const char* load(Find find);

    // Whether it takes shaders in the language of OpenGL ES 2, GLSL ES 1.00, in which all of them are written. A normal OpenGL has to only with
    // GL_ARB_ES2_compatibility, and that of macOS has it not. There shader.cpp turns them into its own, older language, GLSL 1.20. With
    // BEYOND_OPENGL=old in the environment it does that wherever there is a normal OpenGL.
    bool takes_es_shaders = true;
    bool is_es = true;  // and whether it is an OpenGL ES itself

    // Whether it is nouveau, the driver of the Switch. The console draws everything as it should, but its emulators do not know three things that
    // this driver does, and only with them can the game be tried there without one. When a shader leaves main() with `return`, it goes on for them,
    // perhaps for ever, so main() only calls what was in it (shader.cpp). Of a picture that is read as a whole they give a quarter of each row, so
    // read() takes it in two parts. And what was drawn is lost when the driver moves it to make room for smaller copies (Graphics::make_room).
    bool is_nouveau = false;

    // Whether it is Qualcomm's driver for the Adreno chips of the seven hundreds. On an Adreno 740 with Android 13 the floor took on the colour in which
    // an enemy flashes when it is hit, and kept it. Its shader is told that colour with all others, but nobody ever switched it on there. It looks just
    // as if the driver put the switch, a `uniform bool`, in the place of the colour's fourth number, which the shader does not read: whoever tells the
    // colour then switches it on. So no shader asks for a switch there, and after a vector all that is smaller is told once more (switches.cpp).
    bool mixes_uniforms = false;

    // The pixels of a part of the bound framebuffer, 4 bytes each, the lowest row first.
    void read(int x, int y, int width, int height, uint8_t* rgba) const;
    // The same of one whose numbers go on above 1 (Graphics::set_bright). What is brighter than white becomes white.
    void read_bright(int x, int y, int width, int height, uint8_t* rgba) const;

    // Whether the greater one of two colours can stay (gl::kMost). Every OpenGL ES 3 and every normal OpenGL can do that, and nearly every ES 2
    // (EXT_blend_minmax).
    bool keeps_most = false;

    // Whether shaders are translated on the side while the program goes on (KHR_parallel_shader_compile).
    bool on_the_side = false, parallel_khr = false;

    // Take a translated program out and put it in again (OES_get_program_binary). Not every system has them.
    void(BEYOND_GL_CALL* GetProgramBinary)(uint32_t program, int room, int* length, uint32_t* format, void* code) = nullptr;
    void(BEYOND_GL_CALL* ProgramBinary)(uint32_t program, uint32_t format, const void* code, int length) = nullptr;

    // Whether shaders get the colours of textures in 32 bits a number. Else the driver may choose 16, which is faster and changes a
    // colour by one step now and then. Only pictures that are compared with GameMaker's need it.
    bool fine_colours = false;

    // Whether something may be drawn on a canvas whose numbers have 16 bits and go on above 1, for a display with HDR. A window makes of whatever comes
    // what it can show, and such a canvas keeps it. So every shader sees to that by itself then (shader.cpp).
    bool has_bright_canvases = false;
};

// The numbers that go with them, from the OpenGL ES 2.0 specification.
namespace gl {
constexpr uint32_t kLines = 0x0001, kTriangles = 0x0004;
constexpr uint32_t kZero = 0, kOne = 1, kSourceColour = 0x0300, kOneMinusSourceColour = 0x0301, kSourceAlpha = 0x0302,
                   kOneMinusSourceAlpha = 0x0303, kTargetAlpha = 0x0304, kOneMinusTargetAlpha = 0x0305, kTargetColour = 0x0306,
                   kOneMinusTargetColour = 0x0307, kSourceAlphaSaturate = 0x0308, kConstantAlpha = 0x8003;
constexpr uint32_t kAdd = 0x8006, kMost = 0x8008, kReverseSubtract = 0x800B;
constexpr uint32_t kBlend = 0x0BE2, kScissorTest = 0x0C11, kCullFace = 0x0B44, kDepthTest = 0x0B71, kStencilTest = 0x0B90,
                   kDither = 0x0BD0;
constexpr uint32_t kByte = 0x1401, kShort = 0x1403, kFloat = 0x1406;  // the first two are the unsigned ones
constexpr uint32_t kTexture2D = 0x0DE1, kTexture0 = 0x84C0, kRgb = 0x1907, kRgba = 0x1908, kShort565 = 0x8363;
constexpr uint32_t kHalfFloat = 0x140B, kRgbaHalfFloats = 0x881A;  // these two are of OpenGL ES 3
constexpr uint32_t kMagFilter = 0x2800, kMinFilter = 0x2801, kWrapS = 0x2802, kWrapT = 0x2803;
constexpr int kNearest = 0x2600, kLinear = 0x2601, kLinearMipmapLinear = 0x2703, kRepeat = 0x2901, kClampToEdge = 0x812F;
constexpr uint32_t kArrayBuffer = 0x8892, kIndexBuffer = 0x8893, kStreamDraw = 0x88E0, kStaticDraw = 0x88E4;
constexpr uint32_t kFramebuffer = 0x8D40, kColourAttachment = 0x8CE0, kFramebufferComplete = 0x8CD5, kFramebufferBinding = 0x8CA6;
constexpr uint32_t kColourBuffer = 0x4000;
constexpr uint32_t kDepthBuffer = 0x0100, kDepthAttachment = 0x8D00, kDepths = 0x1902, kDepths24 = 0x81A6, kWhole = 0x1405, kEqual = 0x0202, kLessOrEqual = 0x0203, kMoved = 0x8037, kFront = 0x0404;
constexpr uint32_t kFragmentShader = 0x8B30, kVertexShader = 0x8B31, kCompileStatus = 0x8B81, kLinkStatus = 0x8B82,
                   kActiveUniforms = 0x8B86, kIsTranslated = 0x91B1,  // the last one only with a system that translates on the side,
                   kProgramLength = 0x8741, kProgramFormats = 0x87FE;                           // and these with one that gives programs out
constexpr uint32_t kVendor = 0x1F00, kRenderer = 0x1F01, kVersion = 0x1F02, kExtensions = 0x1F03;
constexpr uint32_t kUnpackAlignment = 0x0CF5, kPackAlignment = 0x0D05, kMaxTextureSize = 0x0D33, kMaxCornerTextures = 0x8B4C, kMaxTextures = 0x8B4D;
constexpr uint32_t kFloat2 = 0x8B50, kFloat3 = 0x8B51, kFloat4 = 0x8B52, kInt1 = 0x1404, kInt2 = 0x8B53, kInt3 = 0x8B54,
                   kInt4 = 0x8B55, kBool = 0x8B56, kBool2 = 0x8B57, kBool3 = 0x8B58, kBool4 = 0x8B59, kSampler2D = 0x8B5E;
}  // namespace gl

}  // namespace beyond
