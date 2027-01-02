// The flat 3DS renderer uploads large sprite pages a row at a time to avoid a second full-sized buffer.
#pragma once

#if defined(__3DS__) && defined(BEYOND_SDL_FLAT)
#include "core/bytes.h"

namespace beyond {

// As read_png, but the dimensions must agree and the caller takes each RGBA row before the next one is read.
// Discard the whole result on failure. The checksum is known only at the end.
bool read_png_rows(Bytes file, int width, int height, void* target, bool (*take)(void*, int, Bytes));

}  // namespace beyond
#endif
