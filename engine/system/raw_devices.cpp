#include "system/raw_devices.h"

#include <SDL.h>

namespace beyond {

#if defined(_WIN32) || defined(__APPLE__)

namespace {

// SDL asks for all devices too, while a thread may open one.
struct JoysticksLocked {
    JoysticksLocked() { SDL_LockJoysticks(); }
    ~JoysticksLocked() { SDL_UnlockJoysticks(); }
    JoysticksLocked(const JoysticksLocked&) = delete;
    JoysticksLocked& operator=(const JoysticksLocked&) = delete;
};

class CommonDevice : public RawDevice {
public:
    explicit CommonDevice(SDL_hid_device* device) : device_(device) {}
    ~CommonDevice() override { SDL_hid_close(device_); }

    int read(uint8_t* to, size_t most, int milliseconds) override { return SDL_hid_read_timeout(device_, to, most, milliseconds); }
    bool write(const std::vector<uint8_t>& report) override { return SDL_hid_write(device_, report.data(), report.size()) >= 0; }
    bool set(const std::vector<uint8_t>& report) override { return SDL_hid_send_feature_report(device_, report.data(), report.size()) >= 0; }

private:
    SDL_hid_device* const device_;
};

class CommonDevices : public RawDevices {
public:
    ~CommonDevices() override { SDL_hid_exit(); }

    bool changed() override {
        const Uint32 count = SDL_hid_device_change_count(), before = count_;
        count_ = count;
        return count != before;
    }

    std::vector<Place> list(int maker) override {
        constexpr int kOwnPages = 0xff00;  // from here on a page belongs to the maker
        const JoysticksLocked locked;
        std::vector<Place> places;
        SDL_hid_device_info* const all = SDL_hid_enumerate(static_cast<unsigned short>(maker), 0);
        for (const SDL_hid_device_info* one = all; one; one = one->next) {
            if (one->path && one->usage_page >= kOwnPages) places.push_back({one->path, one->product_id, one->interface_number, true});  // only open() can tell
        }
        SDL_hid_free_enumeration(all);
        return places;
    }

    std::unique_ptr<RawDevice> open(const std::string& path) override {
        const JoysticksLocked locked;
        SDL_hid_device* const device = SDL_hid_open_path(path.c_str(), 0);
        return device ? std::make_unique<CommonDevice>(device) : nullptr;
    }

private:
    Uint32 count_ = 0;
};

}  // namespace

std::unique_ptr<RawDevices> raw_devices(const std::string&) { return SDL_hid_init() == 0 ? std::make_unique<CommonDevices>() : nullptr; }

#elif !defined(__linux__) || defined(__ANDROID__)

std::unique_ptr<RawDevices> raw_devices(const std::string&) { return nullptr; }

#endif

}  // namespace beyond
