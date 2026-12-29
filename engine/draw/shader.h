// One of the game's shaders: its program and the values of its uniforms.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "draw/gl.h"
#include "draw/kept_programs.h"

namespace beyond {

struct Shader {
    // Textures that a shader can use at once: eight in its second half, as every OpenGL ES 2 has, and two more in its first half where the system
    // allows that (Graphics::corners_read).
    static constexpr int kOfPixels = 8, kOfCorners = 2, kStages = kOfPixels + kOfCorners;

    struct Uniform {
        std::string name;
        int place = 0;       // OpenGL's number of it
        int parts = 1;       // numbers in one element: 3 for a vec3
        int elements = 1;    // more than 1 for an array
        bool whole = false;  // int and bool, else floats
        bool touched = false;
        size_t first = 0;    // of its numbers in `wanted`
        size_t count() const { return static_cast<size_t>(parts) * static_cast<size_t>(elements); }
    };

    std::string_view name, vertex, fragment;
    enum { kNew, kSent, kJoined, kReady, kBroken } condition = kNew;
    uint32_t program = 0;
    // A driver may translate a program once more for every combination of target, colour mask and blending.
    using Way = std::array<uint32_t, 7>;
    std::vector<Way> ways;
    uint32_t halves[2] = {};              // of the program, as long as it is not ready
    uint64_t key = 0;                     // of it among those that are kept
    int asked = 0;                        // so many times whether that is so
    int matrices = -1;                    // OpenGL's place of gm_Matrices, or -1
    int to_screen = -1;                   // and of the last of them alone, for whoever needs no other: `uniform mat4 ToScreen`
    std::vector<Uniform> uniforms;        // without the matrices and the samplers
    std::vector<std::string> samplers;    // the one at place n reads texture stage n, the first is always gm_BaseTexture
    std::vector<uint32_t> wanted;         // the uniforms' numbers as scripts set them last, floats or ints
    std::vector<uint32_t> sent;           // as OpenGL has them
    std::vector<int> touched;             // uniforms that were set since the last drawing with this shader
    size_t noted = 0;                     // where Graphics keeps the values of that drawing
    uint32_t noted_in = 0;                // and for which submit
    size_t sent_last = 0;                 // where Graphics keeps those that it sent last,
    uint32_t sent_in = 0;                 // and in which submit
    uint32_t matrices_sent = 0;           // the number of those that OpenGL has
    int original = -1;                    // the shader that this one was made from
    std::vector<int> shared;              // for each uniform its number there, or -1
    int shared_stages[kStages] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};  // the same for the stages of textures
    std::vector<int> switches;            // its uniforms that are a `uniform bool`, only with a driver that mixes them up (OpenGL::mixes_uniforms),
    std::vector<int> settled;             // and for each setting of them the shader that has it in its text (switches.cpp)

    // -1 if there is none. Those who draw ask for the same names again and again, and always with the same text, so the answers are kept where
    // that lies.
    int find_uniform(std::string_view uniform) const;
    struct Answer {
        std::string name;
        int number = -1;
    };
    mutable std::vector<Answer> answers;
    int find_sampler(std::string_view sampler) const;
    void set(int uniform, const float* values, size_t count);
    void set(int uniform, const int* values, size_t count);
    void clear();                         // sets all of them to 0

    // Does the next part of what has to be done before the shader can be used: gives both texts to the system, joins them, and lists the
    // uniforms, which leaves its program in use. False if there is nothing to do, because it is done, or because the system still translates
    // it on the side and nobody wants to wait for that. One that was kept is there at once.
    bool prepare(const OpenGL& open_gl, KeptPrograms& kept, bool waits);
    bool is_done() const { return condition >= kReady; }
    bool is_under_way() const { return condition == kSent || condition == kJoined; }
    bool was_kept = false;                // it came from the last start of the program
    uint64_t key_in(const OpenGL& open_gl) const;
    void lose();                          // its program has gone with the context, or to somebody else. Names, numbers and values stay as they are
    void share_with(const Shader& from);

private:
    bool recall(const OpenGL& open_gl, KeptPrograms& kept);
    void keep(const OpenGL& open_gl, KeptPrograms& kept) const;
    bool list_uniforms(const OpenGL& open_gl);  // false if there are too many textures
    uint32_t* touch(int uniform, size_t& count);
};

// Makes a program of two texts, or gives 0 and writes the reasons to the log.
// The places of the vertices' numbers are fixed: in_Position 0, in_Colour 1, in_TextureCoord 2.
uint32_t make_program(const OpenGL& open_gl, std::string_view name, std::string_view vertex, std::string_view fragment);

}  // namespace beyond
