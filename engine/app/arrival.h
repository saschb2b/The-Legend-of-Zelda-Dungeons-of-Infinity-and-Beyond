// Brings the original game into the folder of the app at the first start, out of a package that lies there or out of the network.
// FirstStart decides, this does it, in small pieces between two pictures.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "app/first_start.h"
#include "app/setup.h"
#include "system/download.h"
#include "system/real_files.h"

namespace beyond {

class Arrival {
public:
    // PortMaster's package.
    static constexpr const char* kAddress =
        "https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip";

    static constexpr const char* kSecond =
        "https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2026-12-12_2010/zeldadoi.zip";

    struct Request {
        std::string folder;          // where zeldadoi.port will lie
        std::string beside_program;  // where else the player may have put zeldadoi.zip, or empty
        std::string address = kAddress;
        bool fingers = false;        // see FirstStart::Words
        OriginalGame original;       // tests take a smaller one
        std::string second = {};     // only when the program chooses the servers
    };

    Arrival(const Texts& texts, Request request);

    // Whether the game is there, in its right size. More is not looked at, because it only gets its name when it is right.
    static bool is_there(const Request& request);
    // Looks at every byte of it, which takes seconds on a slow device.
    static bool is_right(const Request& request);

    // Does as much as fits into so many seconds. False when the game is there.
    bool work(double seconds);
    // The player has pressed something.
    void press();
    FirstStart::Page page() const { return start_.page(); }

    // For the statistics.
    struct Story {
        bool from_network = true, arrived = false;
        double seconds = 0;
        std::string trouble;  // FirstStart::trouble()
    };
    Story story() const;

private:
    std::string find_package() const;
    void begin();
    void load(uint64_t from);
    bool try_second();
    bool take();
    void finish();
    void fail(const std::string& error);

    const Texts* texts_;
    Request request_;
    FirstStart start_;
    FolderLock lock_;
    std::optional<Setup> setup_;
    // One of these two brings the bytes: a package that lies there, or the network.
    std::string package_;         // its path, empty if it is the network
    FileReader file_;
    std::vector<uint8_t> piece_;  // of it
    Download download_;
    bool second_ = false;
    bool refused_ = false;        // the package was not the right one
    bool loads_ = false, done_ = false;
    double since_;                // when it was asked for
};

}  // namespace beyond
