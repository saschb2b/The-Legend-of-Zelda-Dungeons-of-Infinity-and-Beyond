#include "catalogue/traces.h"

#ifdef BEYOND_TRACES
#include <dlfcn.h>
#endif

namespace beyond {

namespace {

thread_local Trace* now_tracing = nullptr;

#ifdef BEYOND_TRACES
// Where the program lies in memory, which is another place every time
uintptr_t first_address() {
    static const uintptr_t first = [] {
        Dl_info info;
        return dladdr(reinterpret_cast<const void*>(&first_address), &info) ? reinterpret_cast<uintptr_t>(info.dli_fbase) : 0;
    }();
    return first;
}
#else
uintptr_t first_address() { return 0; }
#endif

}  // namespace

Trace::Trace(const Built& watched) : watched_(watched) { now_tracing = this; }
Trace::~Trace() { now_tracing = nullptr; }

void Trace::enter(void* function, void* from) {
    if (busy_) return;  // whatever this calls may tell of itself, too
    busy_ = true;
    const uintptr_t place = reinterpret_cast<uintptr_t>(function) - first_address();
    const int by = open_.empty() ? -1 : open_.back().call;
    int call = by + 1;
    const int all = static_cast<int>(calls_.size());
    while (call < all && (calls_[static_cast<size_t>(call)].by != by || calls_[static_cast<size_t>(call)].function != place)) call++;
    if (call == all) calls_.push_back({by, place, reinterpret_cast<uintptr_t>(from) - first_address(), 0, 0});
    calls_[static_cast<size_t>(call)].calls++;
    open_.push_back({call, watched_.faces()});
    busy_ = false;
}

void Trace::leave() {
    if (busy_ || open_.empty()) return;
    busy_ = true;
    const Open last = open_.back();
    open_.pop_back();
    const size_t faces = watched_.faces();
    calls_[static_cast<size_t>(last.call)].faces += static_cast<int>(faces) - static_cast<int>(last.before);
    makers_.resize(faces, -1);
    for (size_t face = last.before; face < faces; face++) {
        if (makers_[face] < 0) makers_[face] = last.call;
    }
    busy_ = false;
}

}  // namespace beyond

#ifdef BEYOND_TRACES
extern "C" {
void __cyg_profile_func_enter(void* function, void* from);
void __cyg_profile_func_exit(void* function, void* from);
void __cyg_profile_func_enter(void* function, void* from) {
    if (beyond::now_tracing) beyond::now_tracing->enter(function, from);
}
void __cyg_profile_func_exit(void*, void*) {
    if (beyond::now_tracing) beyond::now_tracing->leave();
}
}
#endif
