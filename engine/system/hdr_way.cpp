#include "system/hdr_way.h"

#if defined(__ANDROID__)
#include "system/hdr_phone.h"
#elif defined(_WIN32)
#include "system/hdr_windows.h"
#else
#include "system/hdr_screen.h"
#include "system/platform.h"
#endif

namespace beyond {

#if defined(__ANDROID__)

bool is_hdr_possible() { return HdrPhone::is_possible(); }
bool fits_hdr_context() { return true; }
std::unique_ptr<HdrWay> make_hdr_way() { return std::make_unique<HdrPhone>(); }

#elif defined(_WIN32)

bool is_hdr_possible() { return HdrWindows::is_possible(); }
bool fits_hdr_context() { return HdrWindows::fits_context(); }
std::unique_ptr<HdrWay> make_hdr_way() { return std::make_unique<HdrWindows>(); }

#else

// On Linux only Steam's compositor tells of its display so far, and its programs have this name in their environment.
bool is_hdr_possible() { return !environment("GAMESCOPE_WAYLAND_DISPLAY").empty(); }
bool fits_hdr_context() { return true; }
std::unique_ptr<HdrWay> make_hdr_way() { return std::make_unique<HdrScreen>(); }

#endif

}  // namespace beyond
