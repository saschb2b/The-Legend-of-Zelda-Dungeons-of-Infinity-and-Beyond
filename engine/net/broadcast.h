// A computer can have a cable, Wi-Fi and a virtual network at the same time.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace beyond::home {

struct Broadcasts {
    std::vector<uint32_t> addresses;
    void add(uint32_t ip, uint32_t mask, bool up, bool broadcast) {
        const uint32_t hosts = ~mask;
        if (!up || !broadcast || !ip || !mask || hosts < 3 || (hosts & (hosts + 1))) return;
        const uint32_t address = ip | hosts;
        if (std::find(addresses.begin(), addresses.end(), address) == addresses.end()) addresses.push_back(address);
    }
};

struct Networks {
    const std::vector<uint32_t>& destinations(double now);

private:
    struct Search {
        Broadcasts found;
        std::atomic<bool> done{false};
    };
    static int read(void* data);
    std::shared_ptr<Search> search;
    Broadcasts last;
    double again = 0;
};

}  // namespace beyond::home
