#include "system/hdr_display.h"

#include <SDL.h>
#if defined(__linux__) && !defined(__ANDROID__)
#include <SDL_syswm.h>
#endif

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "system/platform.h"

namespace beyond {

bool operator==(const HdrDisplay& one, const HdrDisplay& other) {
    const auto is_same = [](const ColourPlace& a, const ColourPlace& b) { return a.x == b.x && a.y == b.y; };
    return one.on == other.on && one.white == other.white && one.brightest == other.brightest && one.whole == other.whole && one.measured == other.measured &&
           is_same(one.red, other.red) && is_same(one.green, other.green) && is_same(one.blue, other.blue) && is_same(one.neutral, other.neutral) &&
           one.spread == other.spread && one.headroom == other.headroom && one.takes_light == other.takes_light;
}

// --- The display's own words -------------------------------------------------------------------------------------------

namespace {

constexpr size_t kBlock = 128;
constexpr ColourPlace kDaylight{0.3127f, 0.3290f};

// The part about HDR in an addition of the kind CTA-861: which curves the display knows and how bright it gets.
void read_brightness(const uint8_t* block, HdrDisplay& display) {
    const size_t end = block[2];  // detailed timings begin there
    for (size_t at = 4; at < end && at < kBlock;) {
        const size_t kind = block[at] >> 5, length = block[at] & 31;
        const uint8_t* const data = block + at + 1;
        at += 1 + length;
        constexpr size_t kExtended = 7;
        constexpr uint8_t kHdr = 6, kKnowsPq = 4;
        if (at > kBlock || kind != kExtended || length < 3 || data[0] != kHdr || !(data[1] & kKnowsPq)) continue;
        if (length >= 4 && data[3]) {
            display.measured = true;
            display.brightest = 50 * std::exp2(static_cast<float>(data[3]) / 32);
            display.whole = display.brightest / 2;
        }
        if (length >= 5 && data[4]) display.whole = 50 * std::exp2(static_cast<float>(data[4]) / 32);
    }
}

}  // namespace

void read_edid(const std::vector<uint8_t>& words, HdrDisplay& display) {
    constexpr uint8_t kStart[] = {0, 255, 255, 255, 255, 255, 255, 0};
    if (words.size() < kBlock || std::memcmp(words.data(), kStart, sizeof kStart) != 0) return;
    // Ten bits for each number: the upper eight have a byte of their own, the lower two share theirs with three others.
    const auto number = [&](size_t upper, size_t lower, int shift) {
        return static_cast<float>(words[upper] << 2 | (words[lower] >> shift & 3)) / 1024;
    };
    const ColourPlace red{number(27, 25, 6), number(28, 25, 4)}, green{number(29, 25, 2), number(30, 25, 0)};
    const ColourPlace blue{number(31, 26, 6), number(32, 26, 4)}, neutral{number(33, 26, 2), number(34, 26, 0)};
    // Some displays have nonsense there.
    if (red.x > green.x && red.x > blue.x && green.y > red.y && green.y > blue.y && neutral.x > blue.x && neutral.x < red.x && neutral.y > 0) {
        display.red = red;
        display.green = green;
        display.blue = blue;
        display.neutral = neutral;
    }
    constexpr uint8_t kCta861 = 2;
    for (size_t block = kBlock; block + kBlock <= words.size(); block += kBlock) {
        if (words[block] == kCta861) read_brightness(words.data() + block, display);
    }
}

// --- Its colours ---------------------------------------------------------------------------------------------------------

namespace {

using Matrix = std::array<double, 9>;  // row after row

Matrix times(const Matrix& a, const Matrix& b) {
    Matrix product{};
    for (size_t row = 0; row < 3; row++) {
        for (size_t column = 0; column < 3; column++) {
            for (size_t i = 0; i < 3; i++) product[3 * row + column] += a[3 * row + i] * b[3 * i + column];
        }
    }
    return product;
}

Matrix inverse(const Matrix& m) {
    Matrix result{};
    double determinant = 0;
    for (size_t row = 0; row < 3; row++) {
        for (size_t column = 0; column < 3; column++) {
            const size_t r1 = 3 * ((column + 1) % 3), r2 = 3 * ((column + 2) % 3), c1 = (row + 1) % 3, c2 = (row + 2) % 3;
            result[3 * row + column] = m[r1 + c1] * m[r2 + c2] - m[r1 + c2] * m[r2 + c1];
        }
        determinant += m[row] * result[3 * row];
    }
    for (double& each : result) each /= determinant;
    return result;
}

// Makes amounts of three lights what an eye sees of them (CIE XYZ), so that one of each gives white with a brightness of 1.
Matrix lights(const ColourPlace& red, const ColourPlace& green, const ColourPlace& blue, const ColourPlace& white) {
    const ColourPlace all[] = {red, green, blue};
    Matrix places{};
    for (size_t i = 0; i < 3; i++) {
        const double x = all[i].x, y = all[i].y;
        places[i] = x;
        places[3 + i] = y;
        places[6 + i] = 1 - x - y;
    }
    const Matrix back = inverse(places);
    const double x = white.x, y = white.y;
    const double seen[] = {x / y, 1, (1 - x - y) / y};
    for (size_t i = 0; i < 3; i++) {
        const double amount = back[3 * i] * seen[0] + back[3 * i + 1] * seen[1] + back[3 * i + 2] * seen[2];
        for (size_t row = 0; row < 3; row++) places[3 * row + i] *= amount;
    }
    return places;
}

ColourPlace between(const ColourPlace& a, const ColourPlace& b, float part) { return {a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part}; }

}  // namespace

// Steam's compositor takes the numbers of an ordinary picture as amounts of the display's own lights. Only on a display with very full colours can the
// player choose, and then it is something between those and the colours of ordinary displays (ITU-R BT.709). A phone sees to all of that by itself.
ColourChange ordinary_colours(const HdrDisplay& display) {
    if (display.takes_light) return {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    const bool wide = display.red.x > 0.650f && display.red.y < 0.320f;
    const float spread = !wide || display.spread < 0 ? 1 : display.spread;
    const Matrix ordinary = lights(between({0.640f, 0.330f}, display.red, spread), between({0.300f, 0.600f}, display.green, spread),
                                   between({0.150f, 0.060f}, display.blue, spread), display.neutral);
    const Matrix wanted = display.headroom > 0 ? lights({0.680f, 0.320f}, {0.265f, 0.690f}, {0.150f, 0.060f}, kDaylight)
                                               : lights({0.708f, 0.292f}, {0.170f, 0.797f}, {0.131f, 0.046f}, kDaylight);
    const Matrix change = times(inverse(wanted), ordinary);
    ColourChange result;
    for (size_t i = 0; i < 9; i++) result.rows[i] = static_cast<float>(change[i]);
    return result;
}

// --- Steam's Game Mode -----------------------------------------------------------------------------------------------------

#if defined(__linux__) && !defined(__ANDROID__) && defined(SDL_VIDEO_DRIVER_X11)

namespace {

// The few functions of the X Window System's library that are needed here. SDL has opened it already, under the same name.
struct XLibrary {
    decltype(&XOpenDisplay) open = nullptr;
    decltype(&XDisplayString) name = nullptr;
    decltype(&XDefaultRootWindow) root = nullptr;
    decltype(&XInternAtom) atom = nullptr;
    decltype(&XGetWindowProperty) property = nullptr;
    decltype(&XFree) free = nullptr;

    XLibrary() {
        void* const library = SDL_LoadObject("libX11.so.6");
        if (!library) return;
        const auto find = [&](auto& function, const char* its_name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_LoadFunction(library, its_name));
        };
        find(open, "XOpenDisplay");
        find(name, "XDisplayString");
        find(root, "XDefaultRootWindow");
        find(atom, "XInternAtom");
        find(property, "XGetWindowProperty");
        find(free, "XFree");
    }
    bool complete() const { return open && name && root && atom && property && free; }

    // What the compositor wrote there, a text or numbers. Empty if there is nothing.
    std::string read(::Display* display, const char* its_name, int wanted_bits) const {
        std::string text;
        const Atom wanted = atom(display, its_name, True);
        if (wanted == 0) return text;  // nobody has ever used that name
        Atom kind = 0;
        int bits = 0;
        unsigned long count = 0, rest = 0;
        unsigned char* data = nullptr;
        if (property(display, root(display), wanted, 0, 1024, False, AnyPropertyType, &kind, &bits, &count, &rest, &data) != 0) return text;
        const size_t size = bits == 32 ? sizeof(long) : 1;  // that is how it comes
        if (data && bits == wanted_bits) text.assign(reinterpret_cast<const char*>(data), count * size);
        if (data) free(data);
        return text;
    }
    bool read(::Display* display, const char* its_name, uint32_t& number) const {
        const std::string bytes = read(display, its_name, 32);
        unsigned long value = 0;
        if (bytes.size() < sizeof value) return false;
        std::memcpy(&value, bytes.data(), sizeof value);
        number = static_cast<uint32_t>(value);
        return true;
    }
    bool read(::Display* display, const char* its_name, float& number) const {
        uint32_t bits = 0;
        if (!read(display, its_name, bits)) return false;
        std::memcpy(&number, &bits, sizeof number);
        return true;
    }
};

// Games get an X display of their own there. What the player chooses in Steam stands on the first one, on which Steam itself is.
::Display* steams_display(const XLibrary& x, ::Display* ours) {
    uint32_t number = 0;
    const char* const colon = std::strrchr(x.name(ours), ':');
    if (!x.read(ours, "GAMESCOPE_XWAYLAND_SERVER_ID", number) || number == 0 || !colon) return ours;
    static ::Display* first = nullptr;  // for as long as the program runs, like the one of SDL
    static bool tried = false;
    if (!tried) {
        tried = true;
        first = x.open((":" + std::to_string(std::atoi(colon + 1) - static_cast<int>(number))).c_str());
        if (first && (!x.read(first, "GAMESCOPE_XWAYLAND_SERVER_ID", number) || number != 0)) first = nullptr;
    }
    return first ? first : ours;
}

std::vector<uint8_t> read_small_file(const std::string& path) {
    std::vector<uint8_t> bytes(4096);
    FILE* const file = path.empty() ? nullptr : std::fopen(path.c_str(), "rb");
    bytes.resize(file ? std::fread(bytes.data(), 1, bytes.size(), file) : 0);
    if (file) std::fclose(file);
    return bytes;
}

}  // namespace

HdrDisplay look_at_hdr_display(SDL_Window* window) {
    HdrDisplay display;
    static const XLibrary x;
    SDL_SysWMinfo system;
    SDL_VERSION(&system.version);
    if (!x.complete() || !SDL_GetWindowWMInfo(window, &system) || system.subsystem != SDL_SYSWM_X11) return display;
    ::Display* const ours = system.info.x11.display;
    uint32_t on = 0;
    display.on = x.read(ours, "GAMESCOPE_HDR_OUTPUT_FEEDBACK", on) && on;
    if (!display.on) return display;
    ::Display* const steams = steams_display(x, ours);
    float white = 0;
    if (x.read(steams, "GAMESCOPE_SDR_ON_HDR_CONTENT_BRIGHTNESS", white) && white >= 10 && white <= 10000) display.white = white;
    if (!x.read(steams, "GAMESCOPE_COLOR_SDR_GAMUT_WIDENESS", display.spread)) display.spread = -1;
    const std::string file = x.read(ours, "GAMESCOPE_DISPLAY_EDID_PATH", 8);
    read_edid(read_small_file(file.empty() ? environment("GAMESCOPE_PATCHED_EDID_FILE") : file), display);
    return display;
}

#elif !defined(__ANDROID__) && !defined(_WIN32)

HdrDisplay look_at_hdr_display(SDL_Window*) { return {}; }

#endif

}  // namespace beyond
