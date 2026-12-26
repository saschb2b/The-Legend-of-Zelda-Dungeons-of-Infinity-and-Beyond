// What Linux says about a device that no driver knows: system/raw_devices_linux.cpp, in a folder that looks like /sys. It is made where the program runs.
#include "system/raw_devices.h"
#include "tests/fuzz/input.h"

#if defined(__linux__) && !defined(__ANDROID__)

#include <filesystem>
#include <system_error>

namespace beyond {

namespace {

constexpr const char* kDevice = "/sys/0003:28DE:1304.0005";

std::string make_folders() {
    namespace fs = std::filesystem;
    const std::string root = (fs::current_path() / "devices").string(), link = root + "/sys/class/hidraw/hidraw0/device";
    std::error_code problem;
    for (const char* const folder : {"/dev", "/sys/class/hidraw/hidraw0", kDevice}) fs::create_directories(root + folder, problem);
    if (!fs::is_symlink(link, problem)) fs::create_symlink("../../../0003:28DE:1304.0005", link, problem);
    must(fs::is_symlink(link, problem), "it can make a folder where it runs");
    return root;
}

void write_text(const std::string& path, std::string_view text) { must(write_file(path, {text.begin(), text.end()}), "it can write where it runs"); }

}  // namespace

void fuzz_devices(Bytes file) {
    static const std::string root = make_folders();
    static const std::unique_ptr<RawDevices> devices = raw_devices(root);
    Pieces in(file);
    const size_t descriptor = in.byte() * size_t{4};
    write_text(root + kDevice + "/report_descriptor", in.text(descriptor));
    write_text(root + kDevice + "/uevent", in.text(in.left()));
    for (const RawDevices::Place& place : devices->list(0x28DE)) must(place.product == 0x1304 && place.path == root + "/dev/hidraw0", "it is this device");
}

}  // namespace beyond

#else

namespace beyond {

void fuzz_devices(Bytes) {}

}  // namespace beyond

#endif
