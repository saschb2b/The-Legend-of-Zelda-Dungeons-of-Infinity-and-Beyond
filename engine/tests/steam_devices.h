// Steam Controllers of 2026 that only exist in a test: what they send, and the devices from which the program reads it.
#pragma once

#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "system/raw_devices.h"

namespace beyond {

constexpr Uint16 kValve = 0x28de;

using Report = std::vector<uint8_t>;

// What one sends with these of its own bits, sticks up to 32767 with up as positive, and triggers from 0 to 32767.
inline Report state(uint32_t bits, std::vector<int> sticks = {0, 0, 0, 0}, int left = 0, int right = 0, uint8_t number = 0x42) {
    Report report = {number, 7};
    for (int i = 0; i < 4; i++) report.push_back(static_cast<uint8_t>(bits >> 8 * i));
    sticks.insert(sticks.begin(), {left, right});
    for (const int value : sticks) {
        report.push_back(static_cast<uint8_t>(value & 0xff));
        report.push_back(static_cast<uint8_t>(value >> 8 & 0xff));
    }
    report.resize(46);
    return report;
}

// One that only exists here: what it has sent and nobody has read, and what it was told.
class Pretended {
public:
    void send(const Report& report) {
        const std::lock_guard<std::mutex> hold(lock_);
        sent_.push_back(report);
    }
    void pull_out() {
        const std::lock_guard<std::mutex> hold(lock_);
        is_gone_ = true;
    }
    int take(uint8_t* to, size_t most) {
        const std::lock_guard<std::mutex> hold(lock_);
        if (is_gone_) return -1;
        if (sent_.empty()) return 0;
        const size_t count = std::min(most, sent_.front().size());
        std::copy_n(sent_.front().begin(), count, to);
        sent_.pop_front();
        return static_cast<int>(count);
    }
    void tell(const Report& report, bool is_long = false) {
        if (is_long) SDL_Delay(slowness);
        const std::lock_guard<std::mutex> hold(lock_);
        told_.push_back(report);
    }
    std::vector<Report> told() {
        const std::lock_guard<std::mutex> hold(lock_);
        return told_;
    }
    void open(int by) {
        const std::lock_guard<std::mutex> hold(lock_);
        opened_ += by;
    }
    int opened() {
        const std::lock_guard<std::mutex> hold(lock_);
        return opened_;
    }
    Uint32 slowness = 0;  // milliseconds that it takes to change a setting

private:
    std::mutex lock_;
    std::deque<Report> sent_;
    std::vector<Report> told_;
    int opened_ = 0;
    bool is_gone_ = false;
};

class PretendedDevice : public RawDevice {
public:
    explicit PretendedDevice(Pretended& pad) : pad_(pad) { pad_.open(1); }
    ~PretendedDevice() override { pad_.open(-1); }
    int read(uint8_t* to, size_t most, int milliseconds) override {
        for (int i = 0; i < milliseconds; i++) {
            if (const int count = pad_.take(to, most)) return count;
            SDL_Delay(1);
        }
        return 0;
    }
    bool write(const Report& report) override { return pad_.tell(report), true; }
    bool set(const Report& report) override { return pad_.tell(report, true), true; }

private:
    Pretended& pad_;
};

// By their paths. Each is opened in a thread of its own, so several of them may be asked for at the same time.
class Pads {
public:
    Pretended& operator[](const std::string& path) {
        const std::lock_guard<std::mutex> hold(lock_);
        return all_[path];
    }

private:
    std::mutex lock_;
    std::map<std::string, Pretended> all_;
};

struct Plugs {
    std::vector<RawDevices::Place> places;
    Pads pads;
    std::string users;                 // who has them open besides
    std::atomic<bool> refuses{false};  // to open them
};

class PretendedDevices : public RawDevices {
public:
    explicit PretendedDevices(Plugs& plugs) : plugs_(plugs) {}
    bool changed() override { return true; }
    std::vector<Place> list(int maker) override { return maker == kValve ? plugs_.places : std::vector<Place>(); }
    std::unique_ptr<RawDevice> open(const std::string& path) override {
        return plugs_.refuses ? nullptr : std::make_unique<PretendedDevice>(plugs_.pads[path]);
    }
    std::string users(const std::string&) override { return plugs_.users; }

private:
    Plugs& plugs_;
};

}  // namespace beyond
