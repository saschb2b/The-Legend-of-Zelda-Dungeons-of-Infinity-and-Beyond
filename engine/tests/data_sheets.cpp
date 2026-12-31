// A flat renderer can forget the decoded sheet and ask for it again. The frames and the widths of letters must survive that.
#include "data/additions.h"

#include <cstdio>

#include "tests/archives.h"

using namespace beyond;

int main() {
    Pixels sheet{8, 4, std::vector<uint8_t>(8 * 4 * 4, 240)};
    for (size_t y = 0; y < 4; ++y) {
        sheet.rgba[32 * y + 3] = 0;
        sheet.rgba[32 * y + 31] = 0;
    }
    const auto png = write_png(sheet);
    for (const bool packed : {false, true}) {
        for (const bool apart : {false, true}) {
            Game game;
            std::string error;
            std::string list = "sprite pair\n  size 4 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 2 a.png\n";
            if (apart) list += "  apart\n";
            list += "sprite single\n  size 8 4\n  origin 0 0\n  box 0 0 7 3\n  picture 0 a.png\n";
            if (!add_additions(make_archive({{"additions.txt", bytes_of(list)}, {"a.png", png, packed}}), game, error)) {
                std::fprintf(stderr, "%s\n", error.c_str());
                return 1;
            }
            if (game.texture_items.size() != 3 || game.texture_items[0].empty_left != 1 || game.texture_items[1].empty_right != 1 ||
                game.textures.front().apart != apart) return 2;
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
