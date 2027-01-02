// Run on the build machine. The first screen needs to appear before the game opens its pack,
// even when the pack is missing. Use the same composition and letters as in the game.
#include "welcome.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "system/first_window.h"

namespace {
using namespace beyond;
using namespace beyond::ctr;

bool load(const char* path, Pixels& image) {
    std::ifstream input(path, std::ios::binary);
    std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(input), {});
    return input && read_png({bytes.data(), bytes.size()}, image);
}

// letters.py draws each distance field in a 78 by 74 cell with a ten pixel margin.
// Alpha marks the advance. Red measures distance to the contour, with 128 at the edge.
void letters(std::ostream& out, const Pixels& sheet, const std::string& order, int size) {
    for (int c = 32; c < 32 + kSigns; ++c) {
        const size_t i = order.find(static_cast<char>(c));
        const int col = i == std::string::npos ? 0 : static_cast<int>(i % 8) * 78;
        const int row = i == std::string::npos ? 0 : static_cast<int>(i / 8) * 74;
        const auto channel = [&](int x, int y, int component) {
            return sheet.rgba[static_cast<size_t>(((row + y) * sheet.width + col + x) * 4 + component)];
        };
        if (!size) {
            int advance = 0;
            while (advance < 78 && channel(advance, 0, 3)) ++advance;
            out.put(static_cast<char>(i == std::string::npos ? 0 : advance - 20));
            continue;
        }
        const double scale = size / 78.;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                double ink = 0;
                for (double dx : {0.25, 0.75}) {
                    for (double dy : {0.25, 0.75}) {
                        const int u = static_cast<int>((x + dx) / scale), v = static_cast<int>((y + dy) / scale);
                        if (v >= 74 || i == std::string::npos) continue;
                        const double distance = (channel(u, v, 0) - 127.5) * 14 / 255;
                        ink += std::clamp(0.61 + distance * scale * 1.4, 0., 1.);
                    }
                }
                out.put(static_cast<char>(std::lround(ink * 255 / 4)));
            }
        }
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    FirstBackdrop picture;
    Pixels forest, logo, sheet;
    if (!load("setup/scene.png", forest) || !load("setup/title.png", logo) ||
        !picture.prepare(kTop, kHeight, forest, logo) || !load("pictures/sNovaSans.png", sheet) ||
        sheet.width != 8 * 78 || sheet.height % 74 != 0) return 1;
    // Keep the castle, its lights and rain. Progress belongs on the lower LCD.
    picture.draw(1.0, 0, 0);
    std::ifstream signs("pictures/letters.txt");
    std::string order;
    while (std::getline(signs, order) && order != "sheet sNovaSans") {}
    if (!std::getline(signs, order) || order.substr(0, 6) != "signs ") return 1;
    order.erase(0, 6);
    order.erase(std::find_if(order.begin(), order.end(), [](unsigned char c) { return c >= 128; }), order.end());
    if (order.empty() || order.size() > static_cast<size_t>(sheet.height / 74 * 8)) return 1;
    std::ofstream out(argv[1], std::ios::binary);
    for (int x = 0; x < kTop; ++x) {
        for (int y = kHeight - 1; y >= 0; --y) {
            const auto rgb = picture.pixels[static_cast<size_t>(y * kTop + x)];
            out.put(static_cast<char>(255)).put(static_cast<char>(rgb)).put(static_cast<char>(rgb >> 8)).put(static_cast<char>(rgb >> 16));
        }
    }
    for (int size : {0, kBody, kHeading}) letters(out, sheet, order, size);
    out.flush();
    return out && out.tellp() == static_cast<std::streamoff>(kWelcomeBytes) ? 0 : 1;
}
