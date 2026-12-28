#include "catalogue/shapes.h"

#include <array>
#include <cmath>
#include <string_view>

#include "catalogue/portraits.h"
#include "core/base64.h"
#include "core/zip.h"
#include "view/atlas.h"
#include "view/props.h"

namespace beyond {

namespace {

constexpr double kPlace = 64, kPixel = 16;  // so many steps for a pixel of the game, and for one of a drawing
constexpr size_t kCorner = 20;              // bytes
constexpr int kOnLeaf = 8191;               // of the numbers of a plant: where a corner is on its leaf, and what tells that from others
constexpr int kPainted = 1 << 15;
constexpr int kBehind = 1 << 15;            // among the marks of a face: the camera of the game does not see it
constexpr std::string_view kPicture = "data:image/png;base64,";

Bytes bytes(const std::vector<uint8_t>& all) { return {all.data(), all.size()}; }

// Files from before 27 December 2026 do not say which faces the camera of the game sees. Most of those look to it, and most of the others look away.
size_t count_of_seen(const std::vector<Corner>& corners) {
    size_t best = corners.size();
    int sum = 0, most = 0;
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        const Corner* const face = &corners[first];
        const auto place = [&](size_t which) { return spot_of(face[which], false); };
        const Vector normal = cross(place(1) - place(0), place(2) - place(0)) + cross(place(1) - place(3), place(2) - place(3)) * -1;
        double across = 0, down = 0;
        for (size_t i = 0; i < 4; i++) across += (face[i].colour & 255) - 128.0, down += (face[i].colour >> 8 & 255) - 128.0;
        const double agrees = (normal.x * across + normal.y * down) / std::max(length(normal) * 127, 1e-9), to_camera = normal.y * 0.559 + normal.z * 0.829;
        if (std::fabs(agrees) > 0.05) sum += (agrees > 0) == (to_camera > 0) ? 1 : -1;
        if (sum >= most) most = sum, best = first + 4;
    }
    return best;
}

}  // namespace

std::vector<uint8_t> shape_of(const Built& built, const std::vector<int>& makers, const std::vector<uint16_t>& marks) {
    std::vector<uint8_t> out;
    out.reserve(built.faces() * 4 * kCorner);
    const auto put16 = [&](int value) { out.push_back(static_cast<uint8_t>(value & 255)), out.push_back(static_cast<uint8_t>(value >> 8 & 255)); };
    const auto put = [&](double value, double least, double most) { put16(static_cast<int>(std::lround(std::clamp(value, least, most)))); };
    size_t face = 0;
    const auto add = [&](const std::vector<Corner>& corners, bool grows, int more) {
        for (size_t first = 0; first + 4 <= corners.size(); first += 4, face++) {
            for (const size_t which : {size_t{0}, size_t{1}, size_t{grows ? 3u : 2u}, size_t{grows ? 2u : 3u}}) {
                const Corner& corner = corners[first + which];
                const Vector at = spot_of(corner, grows);
                for (const double way : {at.x, at.y, at.z}) put(way * kPlace, -32768, 32767);
                const bool card = !grows && corner.colour >> 24 & kIsCard;
                out.push_back(static_cast<uint8_t>(corner.colour)), out.push_back(static_cast<uint8_t>(corner.colour >> 8));
                out.push_back(card ? uint8_t{255} : static_cast<uint8_t>(corner.colour >> 16)), out.push_back(static_cast<uint8_t>(corner.colour >> 24));
                if (grows) {
                    put16(static_cast<int>(corner.u) & kOnLeaf), put16(0);
                } else {
                    double column = 0, row = 0;
                    const bool painted = Paints::place(corner.u, corner.v, column, row);
                    put(column * kPixel, 0, 32000), put16(static_cast<int>(std::lround(std::clamp(row * kPixel, 0.0, 32000.0))) | (painted ? kPainted : 0));
                }
                put16(face < makers.size() ? makers[face] : -1);
                out.push_back(grows), out.push_back(card);
                put16((!grows && face < marks.size() ? marks[face] : 0) | more);
            }
        }
    };
    add(built.seen, false, 0);
    add(built.behind, false, kBehind);
    add(built.plants, true, 0);
    return out;
}

std::vector<uint8_t> script_of(const std::string& name, const std::vector<uint8_t>& shape, const Pixels& drawing) {
    const std::string packed = to_base64(bytes(zip(bytes(shape)))), picture = drawing.width ? std::string(kPicture) + to_base64(bytes(write_png(drawing))) : "";
    const std::string script = "gotShape(\"" + name + "\",\"" + packed + "\",\"" + picture + "\")\n";
    return {script.begin(), script.end()};
}

bool read_script(Bytes script, Built& built, Pixels& drawing) {
    const std::string_view text(reinterpret_cast<const char*>(script.data), script.size);
    std::array<std::string_view, 3> words;
    size_t from = 0;
    for (std::string_view& word : words) {
        const size_t first = text.find('"', from), last = first == std::string_view::npos ? first : text.find('"', first + 1);
        if (last == std::string_view::npos) return false;
        word = text.substr(first + 1, last - first - 1), from = last + 1;
    }
    std::vector<uint8_t> shape;
    if (!unzip(bytes(from_base64(words[1])), shape)) return false;
    if (!words[2].empty() && (words[2].substr(0, kPicture.size()) != kPicture || !read_png(bytes(from_base64(words[2].substr(kPicture.size()))), drawing))) return false;
    std::vector<Corner> solid;
    size_t seen = 0;
    const Bytes all = bytes(shape);
    for (size_t first = 0; first + 4 * kCorner <= all.size; first += 4 * kCorner) {
        const bool grows = all.u8(first + 16);
        if (!grows && !(all.u16(first + 18) & kBehind)) seen = solid.size() + 4;
        for (const size_t which : {size_t{0}, size_t{1}, size_t{grows ? 3u : 2u}, size_t{grows ? 2u : 3u}}) {
            const size_t at = first + which * kCorner;
            Corner corner;
            corner.x = static_cast<float>(all.i16(at) / kPlace), corner.y = static_cast<float>(all.i16(at + 2) / kPlace), corner.z = static_cast<float>(all.i16(at + 4) / kPlace);
            corner.colour = all.u32(at + 6);
            if (all.u8(at + 17)) corner.colour &= 0xff00ffff;  // Its height is in its place already.
            const int column = all.u16(at + 10), row = all.u16(at + 12);
            corner.u = static_cast<float>(grows ? column : column / kPixel), corner.v = static_cast<float>((row & ~kPainted) / kPixel);
            if (row & kPainted) corner.u += Props::kOnCanvas, corner.v += static_cast<float>(Atlas::kRoofsTop);
            (grows ? built.plants : solid).push_back(corner);
        }
    }
    const auto border = solid.begin() + static_cast<std::ptrdiff_t>(seen < solid.size() ? seen : count_of_seen(solid));
    built.seen.assign(solid.begin(), border), built.behind.assign(border, solid.end());
    return true;
}

}  // namespace beyond
