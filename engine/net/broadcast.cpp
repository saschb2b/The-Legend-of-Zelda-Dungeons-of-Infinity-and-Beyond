#include "net/broadcast.h"

#if !defined(__EMSCRIPTEN__) && !defined(BEYOND_OFFLINE)
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include "system/windows_parts.h"
#elif defined(__SWITCH__)
#include <arpa/inet.h>
#include <switch.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#endif

#include <SDL_thread.h>

namespace beyond::home {

namespace {

void collect(Broadcasts& out) {
#if defined(BEYOND_XBOX)
    (void)out;  // Use the ordinary broadcast address without loading the desktop adapter library.
#elif defined(_WIN32)
    static HMODULE const library = LoadLibraryExW(L"iphlpapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static const auto adapters = function_of<decltype(&GetAdaptersAddresses)>(library, "GetAdaptersAddresses");
    if (!adapters) return;
    ULONG size = 15 * 1024;
    constexpr ULONG skip = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::vector<uint8_t> buffer(size);
        auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        const auto result = adapters(AF_INET, skip, nullptr, list, &size);
        if (result == ERROR_BUFFER_OVERFLOW) continue;
        if (result != NO_ERROR) return;
        for (auto* adapter = list; adapter; adapter = adapter->Next) {
            const bool broadcast = adapter->IfType == IF_TYPE_ETHERNET_CSMACD || adapter->IfType == IF_TYPE_IEEE80211;
            for (auto* item = adapter->FirstUnicastAddress; item; item = item->Next) {
                const auto* ip = reinterpret_cast<const sockaddr_in*>(item->Address.lpSockaddr);
                const unsigned bits = item->OnLinkPrefixLength;
                if (!ip || ip->sin_family != AF_INET || bits == 0 || bits > 30) continue;
                out.add(ntohl(ip->sin_addr.s_addr), UINT32_MAX << (32 - bits), adapter->OperStatus == IfOperStatusUp, broadcast);
            }
        }
        return;
    }
#elif defined(__SWITCH__)
    if (R_FAILED(nifmInitialize(NifmServiceType_User))) return;
    u32 ip = 0, mask = 0;
    if (R_SUCCEEDED(nifmGetCurrentIpConfigInfo(&ip, &mask, nullptr, nullptr, nullptr))) out.add(ntohl(ip), ntohl(mask), true, true);
    nifmExit();
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return;
    for (auto* item = list; item; item = item->ifa_next) {
        if (!item->ifa_addr || item->ifa_addr->sa_family != AF_INET || !item->ifa_netmask) continue;
        const auto ip = reinterpret_cast<const sockaddr_in*>(item->ifa_addr)->sin_addr.s_addr;
        const auto mask = reinterpret_cast<const sockaddr_in*>(item->ifa_netmask)->sin_addr.s_addr;
        out.add(ntohl(ip), ntohl(mask), item->ifa_flags & IFF_UP, item->ifa_flags & IFF_BROADCAST);
    }
    freeifaddrs(list);
#endif
}

}  // namespace

int Networks::read(void* data) {
    const std::unique_ptr<std::shared_ptr<Search>> work(static_cast<std::shared_ptr<Search>*>(data));
    collect((*work)->found);
    (*work)->done = true;
    return 0;
}

// Asking Windows for its adapters can take longer than a picture. The first knock need not wait for them.
const Broadcasts& Networks::destinations(double now) {
    if (search && search->done) {
        last = std::move(search->found);
        search.reset();
    }
    if (!search && now >= again) {
        again = now + 2;
        search = std::make_shared<Search>();
        auto* shared = new std::shared_ptr<Search>(search);
        if (auto* thread = SDL_CreateThread(read, "home networks", shared)) SDL_DetachThread(thread);
        else {
            delete shared;
            search.reset();
        }
    }
    return last;
}

}  // namespace beyond::home
#endif
