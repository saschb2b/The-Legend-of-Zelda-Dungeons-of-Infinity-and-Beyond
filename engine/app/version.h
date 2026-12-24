// Which version of the game this is.
#pragma once

namespace beyond {

// "3.0.0", "3.0.0-beta.2" or "3.0.0-rc.1", or "dev" for a build without a number (-DBEYOND_VERSION=…).
const char* version();

}  // namespace beyond
