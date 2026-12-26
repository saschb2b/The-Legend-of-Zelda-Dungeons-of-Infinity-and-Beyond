// Windows brings WinHTTP, with proxies and certificates.
#if defined(_WIN32)

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <filesystem>
#include <vector>

#include "core/log.h"
#include "system/loading_thread.h"

namespace beyond {

using Problem = Download::Problem;

namespace {

using System = Download::Connection::System;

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

std::wstring wide(const std::string& text) { return std::filesystem::u8path(text).wstring(); }

bool open_request(const Request& wanted, Handle& session, Handle& server, Handle& request) {
    URL_COMPONENTS parts = {};
    parts.dwStructSize = sizeof parts;
    parts.dwHostNameLength = parts.dwUrlPathLength = static_cast<DWORD>(-1);
    const std::wstring address = wide(wanted.address), agent = wanted.sends() ? wide(wanted.message.agent) : L"app";
    if (!WinHttpCrackUrl(address.c_str(), 0, 0, &parts)) return false;
    for (const DWORD proxy : {WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY}) {
        if (!session.it) session.it = WinHttpOpen(agent.c_str(), proxy, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!session.it) return false;
    WinHttpSetTimeouts(session.it, 20000, 20000, 30000, 30000);  // milliseconds for the name, the connection, sending and receiving
    DWORD protocol = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;  // old versions of Windows know it, but do not use it by themselves
    WinHttpSetOption(session.it, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocol, sizeof protocol);
    server.it = WinHttpConnect(session.it, std::wstring(parts.lpszHostName, parts.dwHostNameLength).c_str(), parts.nPort, 0);
    if (!server.it) return false;
    request.it = WinHttpOpenRequest(server.it, wanted.sends() ? L"POST" : L"GET", parts.lpszUrlPath, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                    parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!request.it) return false;
    DWORD ignored = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
                    SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
    return wanted.checked || WinHttpSetOption(request.it, WINHTTP_OPTION_SECURITY_FLAGS, &ignored, sizeof ignored);
}

// Everything that waits. Gives the error, 0 for none. Redirects are followed by themselves, but never from https to http.
DWORD transfer(System& system) {
    Handle session, server, request;
    if (!open_request(system.request, session, server, request)) return GetLastError();
    const Download::Message& message = system.request.message;
    std::string lines;
    if (system.request.from > 0) lines += "Range: bytes=" + std::to_string(system.request.from) + "-\r\n";
    if (system.request.sends()) lines += std::string(Request::kKind) + "\r\n";
    if (!message.header.empty()) lines += message.header + "\r\n";
    const DWORD size = static_cast<DWORD>(message.json.size());
    if (!WinHttpSendRequest(request.it, lines.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : wide(lines).c_str(), static_cast<DWORD>(-1),
                            size > 0 ? const_cast<char*>(message.json.data()) : WINHTTP_NO_REQUEST_DATA, size, size, 0)) return GetLastError();
    if (!WinHttpReceiveResponse(request.it, nullptr)) return GetLastError();
    system.say(read_answer(request.it));
    std::vector<uint8_t> piece(64 * 1024);
    while (true) {
        // Without this question reading waits until the piece is full, and until then nobody hears of what a slow server has sent.
        DWORD count = 0;
        if (!WinHttpQueryDataAvailable(request.it, &count)) return GetLastError();
        if (count == 0) return 0;
        if (!WinHttpReadData(request.it, piece.data(), std::min(count, static_cast<DWORD>(piece.size())), &count)) return GetLastError();
        if (count == 0 || !system.put(piece.data(), count)) return 0;
    }
}

}  // namespace

Problem load(System& system) {
    const DWORD error = transfer(system);
    if (error == 0) return Problem::kNone;
    if (system.is_wanted()) log_line("WinHTTP: error %lu", error);
    return problem_of(error);
}

}  // namespace beyond

#endif
