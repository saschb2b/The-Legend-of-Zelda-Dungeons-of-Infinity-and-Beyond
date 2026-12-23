#include "core/base64.h"

#include <array>

namespace beyond {
namespace {

constexpr char kCharacters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr uint8_t kNone = 64;

// The value of each character, or kNone.
constexpr std::array<uint8_t, 256> make_values() {
    std::array<uint8_t, 256> values{};
    for (size_t i = 0; i < 256; ++i) values[i] = kNone;
    for (uint8_t i = 0; i < 64; ++i) values[static_cast<uint8_t>(kCharacters[i])] = i;
    return values;
}
constexpr std::array<uint8_t, 256> kValues = make_values();

}  // namespace

// Three bytes become four characters of 6 bits each, the highest bits first.
std::string to_base64(Bytes in) {
    std::string out;
    out.reserve((in.size + 2) / 3 * 4);
    for (size_t at = 0; at < in.size; at += 3) {
        const uint32_t three = uint32_t{in.u8(at)} << 16 | uint32_t{in.u8(at + 1)} << 8 | in.u8(at + 2);
        out += kCharacters[three >> 18];
        out += kCharacters[three >> 12 & 63];
        out += at + 1 < in.size ? kCharacters[three >> 6 & 63] : '=';
        out += at + 2 < in.size ? kCharacters[three & 63] : '=';
    }
    return out;
}

std::vector<uint8_t> from_base64(std::string_view text) {
    std::vector<uint8_t> out;
    out.reserve(text.size() / 4 * 3 + 3);
    uint32_t bits = 0;
    int filled = 0;
    for (const char character : text) {
        if (character == '=') break;
        const uint8_t value = kValues[static_cast<uint8_t>(character)];
        if (value == kNone) continue;
        bits = bits << 6 | value;
        filled += 6;
        if (filled < 8) continue;
        filled -= 8;
        out.push_back(static_cast<uint8_t>(bits >> filled));
    }
    return out;
}

}  // namespace beyond
