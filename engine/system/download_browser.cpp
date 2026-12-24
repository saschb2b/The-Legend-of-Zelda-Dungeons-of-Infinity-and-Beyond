// The browser loads with fetch. Its promises go on between two pictures.
#if defined(__EMSCRIPTEN__)

#include <emscripten.h>

#include "system/connection.h"

namespace beyond {

namespace {

// How much comes is not said: the browser unpacks what a server packs for the way.
EM_JS(int, begin_download, (const char* address, double from), {
    const most = 4 << 20;  // bytes that wait to be taken
    const all = Module.beyondDownloads = Module.beyondDownloads || [];
    const own = {pieces: [], waiting: 0, status: 0, range: "", left: false, ended: false, failed: false, stop: new AbortController(), wake: null};
    const load = async (address) => {
        const headers = from > 0 ? {Range: "bytes=" + from + "-"} : {};
        const answer = await fetch(address, {headers, signal: own.stop.signal, credentials: "omit", referrerPolicy: "no-referrer"});
        own.status = answer.status;
        own.left = address.startsWith("https:") && answer.url.startsWith("http:");
        own.range = answer.headers.get("content-range") || "";
        for (const reader = answer.body.getReader(); ;) {
            const {done, value} = await reader.read();
            if (done) return;
            own.pieces.push(value);
            own.waiting += value.length;
            while (own.waiting > most) await new Promise((wake) => own.wake = wake);
        }
    };
    load(UTF8ToString(address)).catch(() => own.failed = true).finally(() => own.ended = true);
    return all.push(own) - 1;
});

EM_JS(int, take_piece, (int number, uint8_t* to, int most), {
    const own = Module.beyondDownloads[number], piece = own.pieces[0];
    if (!piece) return 0;
    const some = piece.subarray(0, most);
    HEAPU8.set(some, to);
    if (some.length < piece.length) own.pieces[0] = piece.subarray(some.length);
    else own.pieces.shift();
    own.waiting -= some.length;
    if (own.wake) own.wake();
    return some.length;
});

EM_JS(int, status_of, (int number), { return Module.beyondDownloads[number].status; });
EM_JS(double, first_of, (int number), { return Number((/^bytes ([0-9]+)-/.exec(Module.beyondDownloads[number].range) || [0, 0])[1]); });
EM_JS(int, has_left_https, (int number), { return Module.beyondDownloads[number].left; });
EM_JS(int, has_ended, (int number), { return Module.beyondDownloads[number].ended; });
EM_JS(int, has_failed, (int number), { return Module.beyondDownloads[number].failed; });
EM_JS(int, is_online, (), { return navigator.onLine !== false; });
EM_JS(void, leave_download, (int number), {
    const own = Module.beyondDownloads[number];
    own.stop.abort();
    if (own.wake) own.wake();
    own.pieces = [];
});

}  // namespace

struct Download::Connection::System {
    int number = -1;
};

Download::Connection::Connection() : system(std::make_shared<System>()) {}
Download::Connection::~Connection() {
    if (system->number >= 0) leave_download(system->number);
}

// The browser always looks at the certificate.
void Download::Connection::start(const std::string& address, uint64_t from, bool) {
    system->number = begin_download(address.c_str(), static_cast<double>(from));
}

size_t Download::Connection::read(uint8_t* to, size_t most) {
    if (ended) return 0;
    const int count = take_piece(system->number, to, static_cast<int>(most));
    answer.status = status_of(system->number);
    answer.first = static_cast<uint64_t>(first_of(system->number));
    answer.leaves_https = has_left_https(system->number) != 0;
    if (count > 0 || !has_ended(system->number)) return static_cast<size_t>(count);
    ended = true;
    if (has_failed(system->number)) problem = is_online() ? Problem::kNoAnswer : Problem::kNoNetwork;
    return 0;
}

}  // namespace beyond

#endif
