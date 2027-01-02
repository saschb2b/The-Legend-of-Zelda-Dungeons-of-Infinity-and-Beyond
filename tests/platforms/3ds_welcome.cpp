// Render the same two LCDs as the ARM build and check every message in the safe area.
#include "../../platforms/3ds/welcome.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/png.h"

using namespace beyond;
using namespace beyond::ctr;

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 1;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<uint8_t> art(std::istreambuf_iterator<char>(in), {});
    if (art.size() != kWelcomeBytes) return 1;
    Pixels screens{kTop, 2 * kHeight, {}};
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kTop; ++x) {
            const auto* data = &art[static_cast<size_t>(4 * ((x + 1) * kHeight - 1 - y))];
            screens.rgba.insert(screens.rgba.end(), {data[3], data[2], data[1], data[0]});
        }
    }
    if (std::all_of(screens.rgba.begin(), screens.rgba.end(), [](uint8_t v) { return v == 0 || v == 255; })) return 1;
    if (!behind_cover("Room_Init", 0, 0) || !behind_cover("Room_Title", 524, 540) ||
        behind_cover("Room_Title", 540, 540) || behind_cover("Room_Menu", 524, 540) ||
        behind_cover("Room_Title", 0, 0)) return 1;
    static Panel panel, before;
    for (int i = 0; i <= static_cast<int>(Page::CannotStart); ++i) {
        const auto page = static_cast<Page>(i);
        welcome(before, art.data(), page, 0);
        welcome(panel, art.data(), page, 68);
        const bool active = page == Page::Opening || page == Page::Connecting || page == Page::Mirror;
        if ((panel != before) != (active || page == Page::Reading || page == Page::Downloading)) return 1;
        screens.rgba.resize(kUpperBytes);
        for (int y = 0; y < kHeight; ++y) {
            const auto* row = panel.data() + kBottom * y;
            for (int x = -40; x < kBottom + 40; ++x) {
                const auto pixel = x < 0 || x >= kBottom ? 255u : row[x];
                if (x >= 0 && x < kBottom && (x < 12 || x >= kBottom - 12) && pixel != row[0]) {
                    std::fprintf(stderr, "Page %d overflow at %d, %d\n", i, x, y);
                    return 1;
                }
                for (int n : {24, 16, 8, 0}) screens.rgba.push_back(static_cast<uint8_t>(pixel >> n));
            }
        }
        if (argc == 3) {
            const auto png = write_png(screens);
            std::ofstream out(std::string(argv[2]) + "/" + std::to_string(i) + ".png", std::ios::binary);
            if (!out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()))) return 1;
        }
    }
    std::puts("New 3DS welcome screens passed");
}
