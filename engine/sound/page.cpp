#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

#include "sound/mixer.h"

namespace beyond {

namespace {

EM_JS(void, listen_to_speaker, (Mixer* mixer, uint32_t* reports, size_t size), {
    Module["sound"].listen(data => {
        if (data.length !== size) return Module["sound"].close();
        HEAPU8.set(data, reports);
        Module["_receive_reports"](mixer, reports);
    });
});

EM_JS(int, send_orders_to_speaker, (const uint8_t* data, size_t size), {
    if (!Module["sound"].rate) return 0;
    if (size) Module["sound"].send(HEAPU8.slice(data, data + size));
    return 1;
});

}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void receive_reports(Mixer* mixer, const SoundLink::Reports* reports) {
    SoundLink::receive(*mixer, *reports);
}

void Mixer::open_worklet() {
    worklet_ = std::make_unique<SoundLink>();
    listen_to_speaker(this, reports_.data(), sizeof(reports_));
}

bool Mixer::send_orders() {
    const Bytes orders = worklet_->take(*this);
    if (send_orders_to_speaker(orders.data, orders.size)) return true;
    worklet_->return_to_device(*this);
    worklet_.reset();
    return false;
}

}  // namespace beyond
#endif
