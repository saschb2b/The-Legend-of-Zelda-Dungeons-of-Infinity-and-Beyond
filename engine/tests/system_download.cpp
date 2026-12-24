// Tries what is known of a server's answer without a network. With an address it loads that and says how it went, for tests/network.py.
//
//   test_system_download ADDRESS [FROM [SECONDS [any]]]     SECONDS to wait before the first byte is taken. `any` takes any certificate
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <algorithm>
#include <cstdlib>

#include "core/sha256.h"
#include "system/connection.h"
#include "system/download.h"
#include "system/program.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_addresses() {
    for (const char* address : {"https://example.org/a", "http://localhost:80/a", "http://127.0.0.1/a", "http://localhost"}) {
        check(can_be_loaded(address), std::string("may be loaded: ") + address);
    }
    for (const char* address : {"", "http://example.org/a", "http://localhost.example.org/a", "http://127.0.0.1.example.org", "ftp://localhost/a",
                                "file:///etc/passwd", "http://localhost@example.org/", "http://localhost:80@example.org/", "HTTPS", "-o"}) {
        const bool alone = std::string(address).find('@') != std::string::npos;
        check(!can_be_loaded(address), std::string("may not be loaded: ") + address + (alone ? " (a name in front of the server)" : ""));
    }
}

Answer read(std::initializer_list<const char*> lines) {
    Answer answer;
    for (const char* line : lines) answer.read_line(line);
    return answer;
}

void check_answers() {
    Answer answer = read({"HTTP/1.1 200 OK", "Server: x", "Content-Length: 45939526"});
    check(answer.status == 200 && answer.size == 45939526 && answer.first == 0, "a whole file");
    answer = read({"HTTP/2 206 ", "content-length: 10", "content-range: bytes 90-99/100"});
    check(answer.status == 206 && answer.size == 100 && answer.first == 90, "a part of one");
    answer = read({"HTTP/1.1 206 Partial Content", "Content-Range: bytes 90-99/*", "Content-Length: 10"});
    check(answer.status == 206 && answer.size == 0 && answer.first == 90, "a part of nobody knows how much");
    answer = read({"HTTP/1.1 302 Found", "Location: https://example.org/b", "Content-Length: 5", "HTTP/1.1 200 OK"});
    check(answer.status == 200 && answer.size == 0 && !answer.leaves_https, "led to another address");
    answer = read({"HTTP/1.1 302 Found", "location: http://example.org/b", "HTTP/1.1 200 OK", "Content-Length: 5"});
    check(answer.status == 200 && answer.leaves_https, "led away from https");
    answer = read({"HTTP/1.1 200 OK", "Location: http://example.org/b", "Content-Length: five"});
    check(!answer.leaves_https && answer.size == 0, "a place that leads nowhere and a length that is none");
    answer = read({"HTTP/", "", ":", "Content-Length", "Content-Range:", "HTTP/1.1 206", "Content-Range: bytes"});
    check(answer.status == 206 && answer.first == 0 && answer.size == 0, "nonsense");
}

const char* name_of(Download::Problem problem) {
    switch (problem) {
        case Download::Problem::kNone: return "none";
        case Download::Problem::kNoNetwork: return "no network";
        case Download::Problem::kNoAnswer: return "no answer";
        case Download::Problem::kNotThere: return "not there";
        case Download::Problem::kCertificate: return "certificate";
        case Download::Problem::kBrokenOff: return "broken off";
        default: return "no way";
    }
}

double now() { return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(SDL_GetPerformanceFrequency()); }

// Loads an address as a game would: a look at it in every frame.
struct Loading {
    Loading(const char* address, uint64_t from, double wait, Download::Proof proof) {
        const double before = now();
        download.start(address, from, proof);
        starting = now() - before;
        first = now() + wait;
    }

    bool frame() {
        if (now() < first) return true;
        while (download.running()) {
            const double before = now();
            const Bytes bytes = download.take();
            longest = std::max(longest, now() - before);
            checksum.add(bytes);
            count += bytes.size;
            if (bytes.size > 0) continue;
            if (!kCalledByDisplay) SDL_Delay(2);
            return true;
        }
        return false;
    }

    int stop() {
        printf("{\"problem\": \"%s\", \"count\": %llu, \"size\": %llu, \"checksum\": \"%s\", \"proven\": %s, \"starting\": %.4f, \"longest\": %.4f}\n",
               name_of(download.problem()), static_cast<unsigned long long>(count), static_cast<unsigned long long>(download.size()),
               checksum.finish().c_str(), download.proven() ? "true" : "false", starting, longest);
        return 0;
    }

    Download download;
    Sha256 checksum;
    uint64_t count = 0;
    double first = 0, starting = 0, longest = 0;
};

}  // namespace

int main(int count, char** arguments) {
    if (count > 1) {
        static Loading loading(arguments[1], count > 2 ? strtoull(arguments[2], nullptr, 10) : 0, count > 3 ? atof(arguments[3]) : 0,
                               count > 4 ? Download::Proof::kChecksum : Download::Proof::kCertificate);
        return run(loading);
    }
    check_addresses();
    check_answers();
    return result();
}
