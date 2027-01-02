// Fetch one of the game's two pinned PortMaster packages, then return the socket memory before play.
#include "prepare.h"

#include <3ds.h>
#include <curl/curl.h>
#include <malloc.h>

#include "system/certificates.h"

namespace beyond::ctr {
namespace {

struct Network {
    static constexpr size_t kBytes = 1024 * 1024;
    u32* buffer = static_cast<u32*>(memalign(4096, kBytes));
    bool sockets = buffer && R_SUCCEEDED(socInit(buffer, kBytes));
    // The port of Mbed TLS gets its random bytes from ssl:C.
    bool ssl = sockets && R_SUCCEEDED(sslcInit(0));
    bool started = ssl && curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;

    ~Network() {
        if (started) curl_global_cleanup();
        if (ssl) sslcExit();
        if (sockets) socExit();
        free(buffer);
    }
};

size_t write_bytes(char* bytes, size_t size, size_t count, void* context) {
    auto& package = *static_cast<Package*>(context);
    const size_t n = count * size;
    return package.put({reinterpret_cast<const uint8_t*>(bytes), n}, Page::Downloading) ? n : 0;
}

int check_input(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    auto& package = *static_cast<Package*>(context);
    if (!package.screen.running()) package.stopped = true;
    return package.stopped ? 1 : 0;
}

}  // namespace

Result download(Package& package, const char* url) {
    Network network;
    if (!network.started) return Result::Offline;
    std::string certificates;
    for (auto root : kRoots) {
        certificates.append(root);
        certificates += '\n';
    }
    curl_blob roots{certificates.data(), certificates.size(), CURL_BLOB_NOCOPY};
    CURL* curl = curl_easy_init();
    if (!curl) return Result::Offline;
    const auto set = [&](CURLoption option, auto value) { return curl_easy_setopt(curl, option, value) == CURLE_OK; };
    const bool ready =
        set(CURLOPT_URL, url) && set(CURLOPT_USERAGENT, "Dungeons-of-Infinity-and-Beyond") &&
        set(CURLOPT_CAINFO_BLOB, &roots) && set(CURLOPT_SSL_VERIFYPEER, 1L) && set(CURLOPT_SSL_VERIFYHOST, 2L) &&
        set(CURLOPT_PROTOCOLS_STR, "https") && set(CURLOPT_REDIR_PROTOCOLS_STR, "https") &&
        set(CURLOPT_FOLLOWLOCATION, 1L) && set(CURLOPT_MAXREDIRS, 5L) && set(CURLOPT_FAILONERROR, 1L) &&
        set(CURLOPT_NOSIGNAL, 1L) && set(CURLOPT_CONNECTTIMEOUT, 20L) && set(CURLOPT_LOW_SPEED_LIMIT, 1L) &&
        set(CURLOPT_LOW_SPEED_TIME, 30L) && set(CURLOPT_TIMEOUT, 1800L) &&
        set(CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(package.length)) &&
        set(CURLOPT_WRITEFUNCTION, write_bytes) && set(CURLOPT_WRITEDATA, &package) &&
        set(CURLOPT_NOPROGRESS, 0L) && set(CURLOPT_XFERINFOFUNCTION, check_input) && set(CURLOPT_XFERINFODATA, &package);
    const CURLcode code = ready ? curl_easy_perform(curl) : CURLE_FAILED_INIT;
    curl_easy_cleanup(curl);
    if (code == CURLE_PEER_FAILED_VERIFICATION) return Result::Clock;
    return code == CURLE_OK ? Result::Ready : Result::Offline;
}

}  // namespace beyond::ctr
