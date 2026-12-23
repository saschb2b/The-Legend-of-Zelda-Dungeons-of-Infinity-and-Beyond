// Bytes as text with 64 characters (RFC 4648).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"

namespace beyond {

// With `=` at the end, so that the length is a multiple of 4.
std::string to_base64(Bytes in);

// The `=` at the end may be missing. Characters that do not belong into such a text are passed over, like line breaks.
std::vector<uint8_t> from_base64(std::string_view text);

}  // namespace beyond
