#include "system/hdr_way.h"

#if defined(__ANDROID__)
#include "system/hdr_phone.h"
#else
#include "system/hdr_screen.h"
#include "system/platform.h"
#endif

namespace beyond {

#if defined(__ANDROID__)

bool is_hdr_possible() { return HdrPhone::is_possible(); }
std::unique_ptr<HdrWay> make_hdr_way() { return std::make_unique<HdrPhone>(); }

#else

// Of all systems with windows only Steam's compositor tells of its display so far, and its programs have this name in their environment.
bool is_hdr_possible() { return !environment("GAMESCOPE_WAYLAND_DISPLAY").empty(); }
std::unique_ptr<HdrWay> make_hdr_way() { return std::make_unique<HdrScreen>(); }

#endif

}  // namespace beyond
