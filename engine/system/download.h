// Loads an address while the program goes on.
//
//     Download download;
//     download.start("https://…");
//     // in every frame
//     for (Bytes bytes = download.take(); bytes.size > 0; bytes = download.take()) use(bytes);
//     if (!download.running()) …download.problem()…
//
// Nothing in it waits for the network, and it keeps at most a few megabytes that nobody has taken. Then the server has to wait.
// How a system does it is in a file of its own: connection.h.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace beyond {

class Download {
public:
    enum class Problem {
        kNone,
        kNoNetwork,    // the server's name cannot be found
        kNoAnswer,     // the server cannot be reached or says nothing
        kNotThere,     // it answers, but not with the file, or it leads away from https
        kCertificate,  // it cannot prove who it is. Nearly always the date of the device is wrong
        kBrokenOff,    // the connection ended in the middle
        kNoWay,        // nothing on this device can load an address
    };

    // What shows that the right thing comes.
    enum class Proof {
        kCertificate,  // the server proves who it is
        kChecksum,     // nobody has to, because whoever wants the file knows its checksum. The browser asks for a certificate all the same
    };

    Download();
    ~Download();

    // Loads this address from now on and nothing else. It has to begin with https://, or lie on this computer. What comes before the
    // byte `from` is known already and is left out, also if the server begins at 0 all the same.
    void start(const std::string& address, uint64_t from = 0, Proof proof = Proof::kCertificate);
    void stop();

    // The next of what has arrived, at most so many bytes. Empty if nothing is there at the moment. They stay until the next call.
    Bytes take(size_t most = 64 * 1024);
    // Whether something may still come. If not, take() has given everything.
    bool running() const { return running_; }
    // What went wrong, kNone as long as it runs and if everything has come.
    Problem problem() const { return problem_; }

    // How much the whole is, from its byte 0 on. 0 as long as the server has not said it.
    uint64_t size() const { return size_; }
    // Whether the server has proved who it is. It need not with kChecksum, and the smallest loaders cannot check it.
    bool proven() const;

    struct Connection;  // connection.h

private:
    bool check_answer();
    void end(Problem problem);

    std::unique_ptr<Connection> connection_;
    std::vector<uint8_t> piece_;
    bool running_ = false, answered_ = false;
    Problem problem_ = Problem::kNone;
    uint64_t from_ = 0;  // the first byte that is wanted
    uint64_t at_ = 0;    // the place of the next one in the whole
    uint64_t size_ = 0;
};

// Whether an address may be loaded: with https://, or from this computer, for tests.
bool can_be_loaded(const std::string& address);

}  // namespace beyond
