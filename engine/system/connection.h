// How a system loads an address or sends something there, for Download. Each has a file of its own: download_program.cpp for Linux and macOS,
// download_windows.cpp, download_switch.cpp, download_android.cpp, download_ios.mm and download_browser.cpp. A new system has to bring what is
// not in download.cpp. One that waits for the network can take loading_thread.h.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "system/download.h"

namespace beyond {

// What is asked of a server.
struct Request {
    std::string address;
    uint64_t from = 0;          // the first byte that is wanted
    bool checked = true;        // without it the server's certificate does not matter
    Download::Message message;  // what is sent there

    bool sends() const { return !message.json.empty(); }
    static constexpr const char* kKind = "Content-Type: application/json";  // of the message
};

// What a server says before the first byte.
struct Answer {
    int status = 0;         // 200, 206, 404 …, 0 as long as it has said nothing
    uint64_t first = 0;     // the place of the first byte in the whole
    uint64_t size = 0;      // of the whole, 0 if it does not say
    bool leaves_https = false;

    // One line of it, like "HTTP/1.1 200 OK" or "Content-Length: 12". After being led to another address they begin anew.
    void read_line(std::string_view line);
    // The same for systems that give the parts, as texts.
    void read_length(std::string_view length);
    void read_range(std::string_view range);
};

// What curl means with the number that it gives at the end, as a program and as a library.
Download::Problem problem_of_curl(int code);

struct Download::Connection {
    Connection();
    ~Connection();  // ends at once, whatever it is doing

    void start(const Request& request);
    // Copies at most so many of the bytes that have arrived. 0 if there are none at the moment. `answer` is complete before the first.
    size_t read(uint8_t* to, size_t most);

    Answer answer;
    bool ended = false;  // nothing comes any more, and read() has given everything
    Problem problem = Problem::kNone;  // when it has ended
    bool proven = true;  // whether the certificate was looked at

    struct System;
    std::shared_ptr<System> system;
};

}  // namespace beyond
