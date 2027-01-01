// Fixed-function drawing for the handhelds that cannot run GLSL. Shares Graphics' commands, passes and recordings.
#pragma once

#if defined(BEYOND_SDL_FLAT)

#include <SDL.h>

#include "draw/graphics.h"

namespace beyond {

class SdlFlat {
public:
    bool open(OpenGL::Find find, int& largest, std::string& error);
    static void prepare(Shader& shader);
#if defined(__3DS__)
    static void prepare_letters(Graphics& graphics, int texture, std::string_view sheet);
    static void prepare_tiles(Graphics& graphics, int texture);
    static void before_room(Graphics& graphics);
#endif
    static void letters(Pixels& page, std::string_view sheet);
    void make(Graphics::Texture& texture, const void* pixels, bool surface);
    void remove(uint32_t name);
    void fill(uint32_t name, const Area& part, const void* pixels, bool small);
    void read(uint32_t name, const Area& part, uint8_t* pixels);
    void send(const Graphics& graphics, const Graphics::Command& command);
    size_t memory() const;

private:
    friend class Graphics;
    friend class Graphics;
    struct Free {
        void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); }
    };
    struct Image {
        std::unique_ptr<SDL_Texture, Free> texture;
        std::function<bool(Pixels&)> decode;
        uint64_t last = 0;
        size_t bytes = 0;
#if defined(__3DS__)
        bool glyphs = false;
#endif
    };
    struct Palette {
        uint32_t source = 0, table = 0, page = 0;
        std::array<float, 4> box{};
        float column = 0;
    };
    uint32_t next();
    uint32_t colours(uint32_t source, uint32_t table, const std::array<float, 4>& box, float column);
    std::array<Palette, 16> colours_{};
    SDL_Texture* picture(const Graphics::Texture& texture, bool heart);
    bool target(uint32_t name);
    SDL_Renderer* renderer_ = nullptr;
    bool software_ = false;
    std::vector<Image> images_{1};
    std::vector<uint32_t> spare_;
    std::vector<SDL_Vertex> vertices_;
    std::vector<int> indices_;
    uint64_t clock_ = 0;
    void trim(size_t limit);
    size_t pages_ = 0;
};

}  // namespace beyond
#endif
