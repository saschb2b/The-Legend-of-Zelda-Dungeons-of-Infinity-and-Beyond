#include "app/version.h"

namespace beyond {

const char* version() {
#if defined(BEYOND_VERSION)
    return BEYOND_VERSION;
#else
    return "dev";
#endif
}

}  // namespace beyond
