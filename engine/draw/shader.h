// One of the game's shaders: its program and the values of its uniforms.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "draw/gl.h"

namespace beyond {

struct Shader {
    static constexpr int kStages = 8;  // textures that a shader can use at once. Every OpenGL ES 2 has as many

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
    enum { kNew, kReady, kBroken } condition = kNew;
    uint32_t program = 0;
    int matrices = -1;                    // OpenGL's place of gm_Matrices, or -1
    std::vector<Uniform> uniforms;        // without the matrices and the samplers
    std::vector<std::string> samplers;    // the one at place n reads texture stage n, the first is always gm_BaseTexture
    std::vector<uint32_t> wanted;         // the uniforms' numbers as scripts set them last, floats or ints
    std::vector<uint32_t> sent;           // as OpenGL has them
    std::vector<int> touched;             // uniforms that were set since the last drawing with this shader
    size_t noted = 0;                     // where Graphics keeps the values of that drawing
    uint32_t noted_in = 0;                // and for which submit
    uint32_t matrices_sent = 0;           // the number of those that OpenGL has
    int original = -1;                    // the shader that this one was made from
    std::vector<int> shared;              // for each uniform its number there, or -1
    int shared_stages[kStages] = {-1, -1, -1, -1, -1, -1, -1, -1};  // the same for the stages of textures

    int find_uniform(std::string_view uniform) const;  // -1 if there is none
    int find_sampler(std::string_view sampler) const;
    void set(int uniform, const float* values, size_t count);
    void set(int uniform, const int* values, size_t count);

    // Translates the texts and lists the uniforms. Leaves its own program in use.
    void prepare(const OpenGL& open_gl);
    void share_with(const Shader& from);

private:
    uint32_t* touch(int uniform, size_t& count);
};

// Makes a program of two texts, or gives 0 and writes the reasons to the log.
// The places of the vertices' numbers are fixed: in_Position 0, in_Colour 1, in_TextureCoord 2.
uint32_t make_program(const OpenGL& open_gl, std::string_view name, std::string_view vertex, std::string_view fragment);

}  // namespace beyond
