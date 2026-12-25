// Controllers with no driver in between: the bytes that they send, and what they can be told. Only for those that no driver knows
// (system/steam_pads.h). Several programs may have the same one open, and then each of them gets everything.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace beyond {

// One that is open. While one thread reads, another one may tell it something.
class RawDevice {
public:
    virtual ~RawDevice() = default;
    // The next report. It waits so many milliseconds for it, and gives 0 if none came. Below 0 the device is gone.
    virtual int read(uint8_t* to, size_t most, int milliseconds) = 0;
    // An output report and a feature report, each with its number in the first byte. By radio they may take a while.
    virtual bool write(const std::vector<uint8_t>& report) = 0;
    virtual bool set(const std::vector<uint8_t>& report) = 0;
};

class RawDevices {
public:
    // A part of a device that says something in its maker's own language. What is only a keyboard or a mouse is left out where the system tells.
    struct Place {
        std::string path;
        int product = 0;       // the number of USB
        int part = -1;         // the number of its interface, -1 if nobody knows
        bool is_free = false;  // this program may open it
    };

    virtual ~RawDevices() = default;
    // Whether list() is worth asking again. It takes a moment.
    virtual bool changed() = 0;
    virtual std::vector<Place> list(int maker) = 0;
    // Null if that is not possible. Any thread may do it.
    virtual std::unique_ptr<RawDevice> open(const std::string& path) = 0;
    // The names of the programs that have it open, as far as the system says it.
    virtual std::string users(const std::string&) { return {}; }
};

// Those of this system. Null on phones, on the Switch and in a browser, where a program does not get at them. A test on Linux has its own `root`.
std::unique_ptr<RawDevices> raw_devices(const std::string& root = {});

}  // namespace beyond
