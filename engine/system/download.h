// Loads an address while the program goes on, or sends something there.
//
//     Download download;
//     download.start("https://…");  // or download.send("https://…", message);
//     // in every frame
//     for (Bytes bytes = download.take(); bytes.size > 0; bytes = download.take()) use(bytes);
//     if (!download.running()) …download.problem()…
//
// Nothing in it waits for the network, and it keeps at most a few megabytes that nobody has taken. Then the server has to wait. One that sends next
// to nothing for half a minute is given up (patience.h).
// How a system does it is in a file of its own: connection.h.
#pragma once

#include <SDL_platform.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "system/patience.h"

namespace beyond {

struct Request;  // connection.h

class Download {
public:
    enum class Problem {
        kNone,
        kNoNetwork,    // the server's name cannot be found
        kNoAnswer,     // the server cannot be reached or says nothing, or next to nothing
        kNotThere,     // it answers, but not with the file, or it leads away from https. status() says with what
        kCertificate,  // it cannot prove who it is. Nearly always the date of the device is wrong
        kBrokenOff,    // the connection ended in the middle
        kNoWay,        // nothing on this device can load an address
    };

    // What shows that the right thing comes.
    enum class Proof {
        kCertificate,  // the server proves who it is
        kChecksum,     // nobody has to, because whoever wants the file knows its checksum. The browser asks for a certificate all the same
    };

    // What is sent to a server, in letters from space to ~.
    struct Message {
        std::string json;
        std::string agent;     // who sends it, for the line "User-Agent". A browser says what it wants there
        std::string header;    // one more line, "Name: value". Empty for none
        bool is_last = false;  // the program ends now and takes no answer. Only with kOutlivesProgram it still gets there
    };

    Download();
    ~Download();

    // Loads this address from now on and nothing else. It has to begin with https://, or lie on this computer. What comes before the
    // byte `from` is known already and is left out, also if the server begins at 0 all the same.
    void start(const std::string& address, uint64_t from = 0, Proof proof = Proof::kCertificate);
    // Sends this and loads what the server answers. It has to prove who it is.
    void send(const std::string& address, const Message& message);
    void stop();

    // The next of what has arrived, at most so many bytes. Empty if nothing is there at the moment. They stay until the next call.
    Bytes take(size_t most = 64 * 1024);
    // Whether something may still come. If not, take() has given everything.
    bool running() const { return running_; }
    // What went wrong, kNone as long as it runs and if everything has come.
    Problem problem() const { return problem_; }
    // The number with which the server has answered: 200, 404, … 0 as long as it has said nothing.
    int status() const { return status_; }

    // How much the whole is, from its byte 0 on. 0 as long as the server has not said it.
    uint64_t size() const { return size_; }
    // Whether the server has proved who it is, asked at the end. It need not with kChecksum, and the smallest loaders cannot check it.
    bool proven() const;

    struct Connection;  // connection.h

private:
    void begin(const Request& request);
    bool check_answer();
    void end(Problem problem);

    std::unique_ptr<Connection> connection_;
    std::vector<uint8_t> piece_;
    Patience patience_;
    bool running_ = false, answered_ = false;
    Problem problem_ = Problem::kNone;
    uint64_t from_ = 0;  // the first byte that is wanted
    uint64_t at_ = 0;    // the place of the next one in the whole
    uint64_t size_ = 0;
    int status_ = 0;
};

// Whether an address may be loaded: with https://, or from this computer, for tests.
bool can_be_loaded(const std::string& address);

// Whether this device can send something to a server that has to prove who it is. Linux and macOS need a program for that, and certificates.
bool can_send();
// Whether something that is sent gets there also when this program has ended at once.
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__MACOSX__) || defined(__EMSCRIPTEN__)
constexpr bool kOutlivesProgram = true;
#else
constexpr bool kOutlivesProgram = false;
#endif
// Whether a program that leaves the display stands still from then on and may be ended there without a word. What it sends right before that still arrives.
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__) || defined(__IPHONEOS__)
constexpr bool kMayEndAway = true;
#else
constexpr bool kMayEndAway = false;
#endif

}  // namespace beyond
