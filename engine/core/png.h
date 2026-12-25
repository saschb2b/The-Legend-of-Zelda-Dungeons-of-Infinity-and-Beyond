// Pictures and PNG files.
#pragma once

#include <cstdint>
#include <vector>

#include "core/bytes.h"
#include "core/zip.h"

namespace beyond {

// A picture with 4 bytes for each pixel (red, green, blue, alpha; not premultiplied), row by row from the top.
struct Pixels {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;  // width * height * 4 bytes
};

// Reads a PNG file with 8 bits for each value: grey, grey with alpha, RGB, RGBA or a palette, with or without tRNS.
// False if the file is damaged, cut off, interlaced or has another depth.
bool read_png(Bytes file, Pixels& picture);

// Only the size, from the beginning of the file.
bool read_png_size(Bytes file, int& width, int& height);

// A PNG file of a picture, as RGBA, or as RGB if every pixel is opaque.
std::vector<uint8_t> write_png(const Pixels& picture, Packing packing = Packing::kSmall);

// A picture as a display with HDR takes it: 16 bits each for red, green and blue, row by row from the top, with the curve PQ and the wide colours of
// ITU-R BT.2020.
struct WidePixels {
    int width = 0;
    int height = 0;
    std::vector<uint16_t> rgb;  // width * height * 3 numbers
};

// Its PNG file, which says so. A program that knows HDR shows it as it is meant.
std::vector<uint8_t> write_png(const WidePixels& picture, Packing packing = Packing::kSmall);

}  // namespace beyond
