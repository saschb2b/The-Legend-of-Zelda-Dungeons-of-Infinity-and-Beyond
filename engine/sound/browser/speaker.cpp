// One instance per AudioWorkletNode. Only the message handler grows storage. The worklet can ask
// for any number of frames in pieces up to kBlock, including the usual 128 all at once.
#include <emscripten/emscripten.h>

#include "sound/link.h"
#include "sound/mixer.h"

namespace beyond {

namespace {

constexpr int kBlock = 512;

struct Speaker {
    explicit Speaker(int rate) : mixer(rate) {}
    Mixer mixer;
    SoundLink link;
    SoundLink::Reports reports;
    std::vector<uint8_t> message;
    float stereo[2 * kBlock];
};

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE Speaker* open_speaker(int rate) { return new Speaker(rate); }
EMSCRIPTEN_KEEPALIVE int block_size() { return kBlock; }
EMSCRIPTEN_KEEPALIVE uint8_t* message(Speaker* speaker, size_t size) {
    speaker->message.resize(size);
    return speaker->message.data();
}
EMSCRIPTEN_KEEPALIVE void accept_orders(Speaker* speaker) {
    speaker->link.give(speaker->mixer, {speaker->message.data(), speaker->message.size()});
}
EMSCRIPTEN_KEEPALIVE float* render(Speaker* speaker, int frames) {
    speaker->mixer.mix(speaker->stereo, frames);
    return speaker->stereo;
}
EMSCRIPTEN_KEEPALIVE int report_size() { return sizeof(SoundLink::Reports); }
EMSCRIPTEN_KEEPALIVE const uint32_t* reports(Speaker* speaker) {
    SoundLink::report(speaker->mixer, speaker->reports);
    return speaker->reports.data();
}

}  // extern "C"
}  // namespace beyond
