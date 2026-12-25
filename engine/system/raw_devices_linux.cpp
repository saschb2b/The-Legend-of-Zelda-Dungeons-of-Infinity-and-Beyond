#if defined(__linux__) && !defined(__ANDROID__)

#include <dirent.h>
#include <fcntl.h>
#include <linux/hidraw.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "system/clock.h"
#include "system/raw_devices.h"

namespace beyond {

namespace {

class LinuxDevice : public RawDevice {
public:
    explicit LinuxDevice(int file) : file_(file) {}
    ~LinuxDevice() override { ::close(file_); }

    int read(uint8_t* to, size_t most, int milliseconds) override {
        pollfd waiting{file_, POLLIN, 0};
        const int ready = ::poll(&waiting, 1, milliseconds);
        if (ready == 0 || (ready < 0 && errno == EINTR)) return 0;
        if (ready < 0 || waiting.revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;
        const ssize_t count = ::read(file_, to, most);
        if (count < 0) return errno == EAGAIN || errno == EINTR ? 0 : -1;
        return static_cast<int>(count);
    }
    bool write(const std::vector<uint8_t>& report) override { return ::write(file_, report.data(), report.size()) >= 0; }
    bool set(const std::vector<uint8_t>& report) override { return ::ioctl(file_, HIDIOCSFEATURE(report.size()), report.data()) >= 0; }

private:
    const int file_;
};

// The files of /sys have no size that anybody could trust.
std::string read_small_file(const std::string& path) {
    std::string text;
    const int file = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) return text;
    char part[4096];
    for (ssize_t count; (count = ::read(file, part, sizeof part)) > 0;) text.append(part, static_cast<size_t>(count));
    ::close(file);
    return text;
}

// The description of a device is a list of items. Whether one of them opens a page of its maker's, which have the highest numbers, or a report for settings.
bool has_own_language(const std::string& description) {
    const auto byte = [&](size_t at) { return at < description.size() ? static_cast<uint8_t>(description[at]) : 0; };
    for (size_t at = 0; at < description.size();) {
        const int item = byte(at), size = (item & 3) == 3 ? 4 : item & 3;
        if (item == 0xfe) {  // a long one, which nobody uses
            at += static_cast<size_t>(3 + byte(at + 1));
            continue;
        }
        if (((item & 0xfc) == 0x04 && size == 2 && byte(at + 2) == 0xff) || (item & 0xfc) == 0xb0) return true;
        at += static_cast<size_t>(1 + size);
    }
    return false;
}

// The rest of the line that begins with this.
std::string find_line(const std::string& text, const std::string& begin) {
    size_t at = text.compare(0, begin.size(), begin) == 0 ? 0 : text.find("\n" + begin);
    if (at == text.npos) return {};
    at = text.find('=', at) + 1;
    return text.substr(at, text.find('\n', at) - at);
}

class LinuxDevices : public RawDevices {
public:
    explicit LinuxDevices(const std::string& root) : system_(root + "/sys/class/hidraw"), devices_(root + "/dev") {}

    // Asking once a second costs less than anything that listens.
    bool changed() override {
        const double now = Clock::now();
        if (now < next_) return false;
        next_ = now + 1;
        return true;
    }

    std::vector<Place> list(int maker) override {
        std::vector<Place> places;
        DIR* const folder = ::opendir(system_.c_str());
        if (!folder) return places;
        while (const dirent* const entry = ::readdir(folder)) {
            const std::string name = entry->d_name, device = system_ + "/" + name + "/device";
            // This leads to a folder with the numbers in its name, like 0003:28DE:1304.0005. Only what is Valve's has to be asked for more then.
            char folder_name[512];
            const ssize_t length = ::readlink(device.c_str(), folder_name, sizeof folder_name - 1);
            if (length <= 0) continue;
            folder_name[length] = 0;
            const char* const last = std::strrchr(folder_name, '/');
            unsigned whose = 0, product = 0;
            if (std::sscanf(last ? last + 1 : folder_name, "%*x:%x:%x", &whose, &product) != 2 || static_cast<int>(whose) != maker) continue;
            if (!has_own_language(read_small_file(device + "/report_descriptor"))) continue;
            Place place;
            place.path = devices_ + "/" + name;
            place.product = static_cast<int>(product);
            const std::string plug = find_line(read_small_file(device + "/uevent"), "HID_PHYS=");
            const size_t part = plug.rfind("/input");
            if (part != plug.npos) place.part = std::atoi(plug.c_str() + part + 6);
            place.is_free = ::access(place.path.c_str(), R_OK | W_OK) == 0;
            places.push_back(place);
        }
        ::closedir(folder);
        return places;
    }

    std::unique_ptr<RawDevice> open(const std::string& path) override {
        const int file = ::open(path.c_str(), O_RDWR | O_CLOEXEC | O_NONBLOCK);
        return file < 0 ? nullptr : std::make_unique<LinuxDevice>(file);
    }

    // Only of the same person's programs.
    std::string users(const std::string& path) override {
        std::string names;
        DIR* const programs = ::opendir("/proc");
        while (const dirent* const program = programs ? ::readdir(programs) : nullptr) {
            const std::string folder = std::string("/proc/") + program->d_name;
            if (program->d_name[0] < '1' || program->d_name[0] > '9' || !has_open(folder + "/fd", path)) continue;
            const std::string name = read_small_file(folder + "/comm");
            names += (names.empty() ? "" : ", ") + name.substr(0, name.find('\n'));
        }
        if (programs) ::closedir(programs);
        return names;
    }

private:
    static bool has_open(const std::string& files, const std::string& path) {
        bool found = false;
        DIR* const folder = ::opendir(files.c_str());
        while (const dirent* const file = folder && !found ? ::readdir(folder) : nullptr) {
            char target[256];
            const ssize_t length = ::readlink((files + "/" + file->d_name).c_str(), target, sizeof target);
            found = length > 0 && path.compare(0, path.npos, target, static_cast<size_t>(length)) == 0;
        }
        if (folder) ::closedir(folder);
        return found;
    }

    const std::string system_, devices_;
    double next_ = 0;
};

}  // namespace

std::unique_ptr<RawDevices> raw_devices(const std::string& root) { return std::make_unique<LinuxDevices>(root); }

}  // namespace beyond

#endif
