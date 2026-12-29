// The Switch: libcurl is a part of the program, and leaves the encryption to the console's own service.
#if defined(__SWITCH__)

#include <curl/curl.h>
#include <switch.h>

#include "core/log.h"
#include "system/certificates.h"
#include "system/loading_thread.h"
#include "system/switch.h"

namespace beyond {

namespace {

using System = Download::Connection::System;

// The console's network, from the first download on until the program ends. Then it has to be given back.
struct Network {
    Network() : there(R_SUCCEEDED(socketInitializeDefault())) { curl_global_init(CURL_GLOBAL_DEFAULT); }
    ~Network() {
        curl_global_cleanup();
        if (there) socketExit();
    }
    Network(const Network&) = delete;
    Network& operator=(const Network&) = delete;
    const bool there;
};

}  // namespace

bool switch_network() {
    static const Network network;
    return network.there;
}

namespace {

struct Transfer {
    explicit Transfer(System& to) : system(to), curl(curl_easy_init()) {}
    ~Transfer() {
        curl_easy_cleanup(curl);
        curl_slist_free_all(lines);
    }
    Transfer(const Transfer&) = delete;
    Transfer& operator=(const Transfer&) = delete;

    System& system;
    CURL* const curl;
    curl_slist* lines = nullptr;  // that the request has besides its own
    Answer answer;
    bool said = false;  // the game knows the answer
};

// One line of what the server says.
size_t read_line(char* text, size_t size, size_t count, void* transfer) {
    std::string_view line(text, size * count);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.remove_suffix(1);
    static_cast<Transfer*>(transfer)->answer.read_line(line);
    return size * count;
}

size_t read_bytes(char* bytes, size_t size, size_t count, void* to) {
    Transfer& transfer = *static_cast<Transfer*>(to);
    if (!transfer.said) transfer.system.say(transfer.answer);
    transfer.said = true;
    return transfer.system.put(reinterpret_cast<const uint8_t*>(bytes), size * count) ? size * count : 0;
}

// Is asked at least once a second. Everything but 0 ends the transfer.
int is_over(void* transfer, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return !static_cast<Transfer*>(transfer)->system.is_wanted(); }

CURLcode add_roots(CURL*, void* context, void*) {
    for (const std::string_view root : kRoots) {
        sslContextImportServerPki(static_cast<SslContext*>(context), root.data(), static_cast<u32>(root.size()), SslCertificateFormat_Pem, nullptr);
    }
    return CURLE_OK;
}

void set_up(Transfer& transfer) {
    CURL* const curl = transfer.curl;
    const Request& request = transfer.system.request;
    curl_easy_setopt(curl, CURLOPT_URL, request.address.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, request.sends() ? request.message.agent.c_str() : "app");
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS | CURLPROTO_HTTP));  // Download has looked at the address
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, is_over);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, read_line);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, read_bytes);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_SSL_CTX_FUNCTION, add_roots);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, request.checked ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, request.checked ? 2L : 0L);
    // curl waits for bytes on the line, and the last ones can lie with the console's service already, decrypted: half a minute went by until
    // it gave up. A server that ends the connection after its answer wakes it.
    transfer.lines = curl_slist_append(nullptr, "Connection: close");
    if (request.sends()) {
        // Without the second one it would ask the server first whether it may send more than a little.
        for (const char* line : {Request::kKind, "Expect:", request.message.header.c_str()}) {
            if (*line) transfer.lines = curl_slist_append(transfer.lines, line);
        }
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(request.message.json.size()));
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.message.json.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, transfer.lines);
}

}  // namespace

Download::Problem load(System& system) {
    if (!switch_network()) return Download::Problem::kNoNetwork;
    Transfer transfer(system);
    if (!transfer.curl) return Download::Problem::kNoWay;
    set_up(transfer);
    const std::string range = std::to_string(system.request.from) + "-";
    if (system.request.from > 0) curl_easy_setopt(transfer.curl, CURLOPT_RANGE, range.c_str());
    const CURLcode code = curl_easy_perform(transfer.curl);
    system.say(transfer.answer);  // also if it had no bytes for us
    if (code != CURLE_OK && system.is_wanted()) log_line("curl: %s", curl_easy_strerror(code));
    return problem_of_curl(code);
}

}  // namespace beyond

#endif
