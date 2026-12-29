// The first start: makes zeldadoi.port, the one file with the original game, out of what the player's device downloads.
//
// That is either PortMaster's zeldadoi.zip, in which the file lies packed, or the file itself, which browsers get in two halves. The
// bytes go in as they arrive, one after the other, and are not kept. Their beginning says which of the two it is.
//
//   Setup setup;
//   bool good = setup.start(folder, error);
//   while (good && more bytes come) good = setup.put(bytes, error);
//   good = good && setup.finish(error);
//
// The newer package wraps its ZIP in gzip. Keep only five files from it.
// Nothing in it waits for the network: a put() takes as long as unpacking and writing its bytes, so give
// it as many in each frame as the device can do in that time. A false comes with a reason for the player, and then only a new Setup
// can try again. Until finish() was right the file has another name, and it disappears with the Setup.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/archive.h"
#include "core/bytes.h"
#include "core/sha256.h"
#include "system/real_files.h"

namespace beyond {

// Version 1.1.6 as PortMaster has it. Tests take a smaller one.
struct OriginalGame {
    uint64_t size = 104829399;     // of zeldadoi.port, in bytes
    uint64_t zip_size = 45939526;  // of zeldadoi.zip around it
    std::string_view checksum = "df37214a5b1dd7e91050a4df686103ade56b53c935792ada0f96766c4413cade";  // SHA-256 of zeldadoi.port
};

// Five files in a stored ZIP, made from the package of 12 December 2026.
inline constexpr OriginalGame kNewer{19333274, 44244370, "340dce8ce405fd5b0d8c9648e7eb76242e30db386de7719b6ea068d1ac4c0957"};

class Setup {
public:
    explicit Setup(const OriginalGame& original = {}) : original_(original) {}

    // Makes the folder if it is not there. What an earlier setup left unfinished is replaced.
    bool start(const std::string& folder, std::string& error);
    // The next bytes, in pieces of any size.
    bool put(Bytes bytes, std::string& error);
    // How many have come. A download that broke off goes on from there.
    uint64_t received() const { return received_; }
    // How much of everything that is, from 0 to 1.
    double progress() const;
    // How many bytes will come. As long as nobody knows which of the two files it is, those of the package.
    uint64_t expected() const { return source_ == Source::kFile ? original_.size : original_.zip_size; }
    // After the last byte. If everything is there, on the disk and right, the file gets its name.
    bool finish(std::string& error);
    // Whether the last false was because of the disk or the folder, and not because of the bytes.
    bool cannot_write() const { return cannot_write_; }

private:
    bool write(Bytes bytes, std::string& error);
    bool unpack(Bytes bytes, std::string& error);
    bool keep(Bytes bytes, std::string& error);
    bool not_written(std::string& error);

    enum class Source { kUnknown, kZip, kFile };

    OriginalGame original_;
    Source source_ = Source::kUnknown;
    std::vector<uint8_t> beginning_;  // while the source is unknown
    ArchiveStream archive_;
    std::unique_ptr<UnzipStream> gzip_;
    size_t skip_ = 10, expanded_ = 0, index_ = 0;
    std::vector<uint8_t> list_;
    Sha256 checksum_;
    FileWriter file_;
    uint64_t received_ = 0, written_ = 0;
    bool cannot_write_ = false;
};

// The same with one of the two files, for --install.
bool install(const std::string& package, const std::string& folder, std::string& error);

}  // namespace beyond
