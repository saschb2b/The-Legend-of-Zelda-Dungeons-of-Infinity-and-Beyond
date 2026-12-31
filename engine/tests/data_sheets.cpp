// A flat renderer can forget the decoded sheet and ask for it again. The frames and the widths of letters must survive that.
#include "data/additions.h"

#include <cstdio>
#include <cstring>

#include "tests/archives.h"

using namespace beyond;

int main() {
    Pixels sheet{8, 8, std::vector<uint8_t>(8 * 8 * 4, 240)};
    for (size_t y = 0; y < 8; ++y) {
        for (size_t x = 0; x < 8; ++x) sheet.rgba[32 * y + 4 * x] = static_cast<uint8_t>(y * 8 + x);
        sheet.rgba[32 * y + 3] = 0;
        sheet.rgba[32 * y + 31] = 0;
    }
    const auto png = write_png(sheet);
    for (const bool packed : {false, true}) {
        for (const bool apart : {false, true}) {
            Game game;
            std::string error;
            std::string list = "sprite three\n  size 4 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 3 a.png\n";
            if (apart) list += "  apart\n";
            list += "sprite single\n  size 8 8\n  origin 0 0\n  box 0 0 7 7\n  picture 0 a.png\n";
            if (!add_additions(make_archive({{"additions.txt", bytes_of(list)}, {"a.png", png, packed}}), game, error)) {
                std::fprintf(stderr, "%s\n", error.c_str());
                return 1;
            }
            if (game.texture_items.size() != 4 || game.sprites.at(0).pictures.size() != 3 || game.textures.front().apart != apart ||
                game.texture_items[0].empty_left != 1 || game.texture_items[1].empty_right != 1 || game.texture_items[2].empty_left != 1) return 2;
            // Three frames, one spare cell on the last row. Compare only the rectangle drawn for each frame.
            for (size_t frame = 0; frame < 3; ++frame) {
                const size_t start = (frame / 2) * 4 * 32 + (frame % 2) * 16;
                const auto& item = game.texture_items.at(static_cast<size_t>(game.sprites.at(0).pictures.at(frame)));
                Pixels pixels;
                if (!read_page(game.textures.at(static_cast<size_t>(item.page)), pixels) || item.source_width != 4 || item.source_height != 4) return 6;
                for (int y = 0; y < 4; ++y) {
                    const auto from = 4 * ((item.source_y + y) * pixels.width + item.source_x);
                    if (std::memcmp(pixels.rgba.data() + from, sheet.rgba.data() + start + 32 * y, 16)) return 7;
                }
            }
            for (const Game::Texture& page : game.textures) {
#ifdef BEYOND_SDL_FLAT
                if (page.file.size != png.size() || !page.patches.empty()) return 3;
#endif
                Pixels first, again;
                if (!read_page(page, first) || !read_page(page, again) || first.rgba != again.rgba) return 4;
                if (first.width == sheet.width && first.rgba != sheet.rgba) return 5;
            }
        }
    }
    std::puts("Sprite sheets: four storage and layout combinations read twice, margins unchanged");
}
