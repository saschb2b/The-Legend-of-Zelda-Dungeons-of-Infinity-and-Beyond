// Windows brings WinHTTP, with proxies and certificates. It waits for the network, so it does that in a thread of its own.
#if defined(_WIN32)

#include <SDL.h>
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <vector>

#include "core/log.h"
#include "system/connection.h"

namespace beyond {

using Problem = Download::Problem;

// What both threads know. The one that loads may still wait for a server when nobody is interested any more, so it holds it, too.
struct Download::Connection::System {
    System() : lock(SDL_CreateMutex()), taken(SDL_CreateCond()) {}
    ~System() {
        SDL_DestroyCond(taken);
        SDL_DestroyMutex(lock);
    }
    System(const System&) = delete;
    System& operator=(const System&) = delete;

    std::wstring address;
    uint64_t from = 0;
    bool checked = true;

    SDL_mutex* const lock;  // for everything that follows
    SDL_cond* const taken;  // somebody has taken bytes or has gone
    std::vector<uint8_t> bytes;
    size_t begin = 0;       // those before it were taken
    Answer answer;
    Problem problem = Problem::kNone;
    bool ended = false, left = false;
};

namespace {

using System = Download::Connection::System;

constexpr size_t kMost = 4 * 1024 * 1024;  // bytes that wait to be taken

struct Locked {
    explicit Locked(System& system) : lock(system.lock) { SDL_LockMutex(lock); }
    ~Locked() { SDL_UnlockMutex(lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    SDL_mutex* const lock;
};

struct Handle {
    Handle() = default;
    ~Handle() {
        if (it) WinHttpCloseHandle(it);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    HINTERNET it = nullptr;
};

Problem problem_of(DWORD error) {
    switch (error) {
        case ERROR_WINHTTP_NAME_NOT_RESOLVED: return Problem::kNoNetwork;
        case ERROR_WINHTTP_REDIRECT_FAILED:
        case ERROR_WINHTTP_INVALID_SERVER_RESPONSE:
        case ERROR_WINHTTP_UNRECOGNIZED_SCHEME: return Problem::kNotThere;
        case ERROR_WINHTTP_SECURE_FAILURE:
        case ERROR_WINHTTP_SECURE_CHANNEL_ERROR:
        case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID:
        case ERROR_WINHTTP_SECURE_CERT_CN_INVALID:
        case ERROR_WINHTTP_SECURE_CERT_REV_FAILED:
        case ERROR_WINHTTP_SECURE_CERT_REVOKED:
        case ERROR_WINHTTP_SECURE_CERT_WRONG_USAGE:
        case ERROR_WINHTTP_SECURE_INVALID_CA:
        case ERROR_WINHTTP_SECURE_INVALID_CERT: return Problem::kCertificate;
        default: return Problem::kNoAnswer;
    }
}

std::string header(HINTERNET request, DWORD which) {
    wchar_t text[128];
    DWORD size = sizeof text;
    if (!WinHttpQueryHeaders(request, which, WINHTTP_HEADER_NAME_BY_INDEX, text, &size, WINHTTP_NO_HEADER_INDEX)) return {};
    return std::filesystem::path(text).u8string();
}

Answer read_answer(HINTERNET request) {
    Answer answer;
    answer.status = atoi(header(request, WINHTTP_QUERY_STATUS_CODE).c_str());
    answer.read_length(header(request, WINHTTP_QUERY_CONTENT_LENGTH));
    answer.read_range(header(request, WINHTTP_QUERY_CONTENT_RANGE));
    return answer;
}

bool open_request(const System& system, Handle& session, Handle& server, Handle& request) {
    URL_COMPONENTS parts = {};
    parts.dwStructSize = sizeof parts;
    parts.dwHostNameLength = parts.dwUrlPathLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(system.address.c_str(), 0, 0, &parts)) return false;
    session.it = WinHttpOpen(L"app", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.it) session.it = WinHttpOpen(L"app", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.it) return false;
    WinHttpSetTimeouts(session.it, 20000, 20000, 30000, 30000);  // milliseconds for the name, the connection, sending and receiving
    DWORD protocol = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;  // old versions of Windows know it, but do not use it by themselves
    WinHttpSetOption(session.it, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocol, sizeof protocol);
    server.it = WinHttpConnect(session.it, std::wstring(parts.lpszHostName, parts.dwHostNameLength).c_str(), parts.nPort, 0);
    if (!server.it) return false;
    request.it = WinHttpOpenRequest(server.it, L"GET", parts.lpszUrlPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                    parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!request.it) return false;
    DWORD ignored = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
                    SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
    return system.checked || WinHttpSetOption(request.it, WINHTTP_OPTION_SECURITY_FLAGS, &ignored, sizeof ignored);
}

// Everything that waits. Gives the error, 0 for none. Redirects are followed by themselves, but never from https to http.
DWORD load(System& system) {
    Handle session, server, request;
    if (!open_request(system, session, server, request)) return GetLastError();
    const std::wstring range = L"Range: bytes=" + std::to_wstring(system.from) + L"-";
    if (!WinHttpSendRequest(request.it, system.from > 0 ? range.c_str() : WINHTTP_NO_ADDITIONAL_HEADERS, static_cast<DWORD>(-1),
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) return GetLastError();
    if (!WinHttpReceiveResponse(request.it, nullptr)) return GetLastError();
    {
        const Locked locked(system);
        system.answer = read_answer(request.it);
    }
    std::vector<uint8_t> piece(64 * 1024);
    while (true) {
        DWORD count = 0;
        if (!WinHttpReadData(request.it, piece.data(), static_cast<DWORD>(piece.size()), &count)) return GetLastError();
        if (count == 0) return 0;
        const Locked locked(system);
        system.bytes.insert(system.bytes.end(), piece.begin(), piece.begin() + count);
        while (system.bytes.size() - system.begin > kMost && !system.left) SDL_CondWait(system.taken, system.lock);
        if (system.left) return 0;
    }
}

int run(void* argument) {
    const std::unique_ptr<std::shared_ptr<System>> shared(static_cast<std::shared_ptr<System>*>(argument));
    System& system = **shared;
    const DWORD error = load(system);
    const Locked locked(system);
    if (error != 0 && !system.left) log_line("WinHTTP: error %lu", error);
    system.problem = error == 0 ? Problem::kNone : problem_of(error);
    system.ended = true;
    return 0;
}

}  // namespace

Download::Connection::Connection() : system(std::make_shared<System>()) {}

Download::Connection::~Connection() {
    const Locked locked(*system);
    system->left = true;
    SDL_CondSignal(system->taken);
}

void Download::Connection::start(const std::string& address, uint64_t from, bool checked) {
    system->address = std::filesystem::u8path(address).wstring();
    system->from = from;
    system->checked = checked;
    auto* const shared = new std::shared_ptr<System>(system);
    SDL_Thread* const thread = SDL_CreateThread(run, "download", shared);
    if (thread) return SDL_DetachThread(thread);
    delete shared;
    ended = true;
    problem = Problem::kNoWay;
}

size_t Download::Connection::read(uint8_t* to, size_t most) {
    const Locked locked(*system);
    answer = system->answer;
    std::vector<uint8_t>& bytes = system->bytes;
    const size_t count = std::min(most, bytes.size() - system->begin);
    if (count > 0) memcpy(to, bytes.data() + system->begin, count);
    system->begin += count;
    if (system->begin == bytes.size() || system->begin > kMost / 2) {
        bytes.erase(bytes.begin(), bytes.begin() + static_cast<ptrdiff_t>(system->begin));
        system->begin = 0;
        SDL_CondSignal(system->taken);
    }
    ended = system->ended && bytes.empty();
    problem = system->problem;
    return count;
}

}  // namespace beyond

#endif
