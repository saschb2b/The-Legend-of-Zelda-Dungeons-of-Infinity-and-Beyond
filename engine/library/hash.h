// Fingerprints of bytes, as texts of hexadecimal digits: MD5 (RFC 1321) and SHA-1 (RFC 3174).
#pragma once

#include <string>

#include "core/bytes.h"

namespace beyond {

std::string md5(Bytes bytes);
std::string sha1(Bytes bytes);

}  // namespace beyond
