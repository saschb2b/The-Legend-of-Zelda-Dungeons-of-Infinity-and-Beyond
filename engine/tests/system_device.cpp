// What the system says about the device: system/device.h. Prints what this one is.
#include "system/device.h"

#include <algorithm>
#include <cstdlib>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_names() {
    check_same(name_of_device("Retroid", "Retroid Pocket Flip 2"), "Retroid Pocket Flip 2", "the maker is in the name");
    check_same(name_of_device("samsung", "SM-S918B"), "samsung SM-S918B", "the maker is not in the name");
    check_same(name_of_device("Google", "Pixel 8"), "Google Pixel 8", "a phone");
    check_same(name_of_device("Valve", "Jupiter"), "Valve Jupiter", "a Steam Deck");
    check_same(name_of_device("Dell Inc.", "XPS 13 9310"), "Dell XPS 13 9310", "a company");
    check_same(name_of_device("Micro-Star International Co., Ltd.", "MS-7C91"), "Micro-Star International MS-7C91", "a longer one");
    check_same(name_of_device("HP", "HP EliteBook 840 G5"), "HP EliteBook 840 G5", "letters that it begins with");
    check_same(name_of_device("To Be Filled By O.E.M.", "To Be Filled By O.E.M."), "", "nobody has filled it in");
    check_same(name_of_device("ASUS", "System Product Name"), "", "nor here");
    check_same(name_of_device("", "anbernic,rg353p"), "anbernic,rg353p", "no maker");
    check_same(name_of_device("Somebody", ""), "", "no name");
}

void check_this() {
    const Device device = this_device();
    printf("this is \"%s\", \"%s\"\n", device.system.c_str(), device.name.c_str());
    check(!device.system.empty(), "every system has a name");
    const std::string text = device.system + device.name;
    check(std::all_of(text.begin(), text.end(), [](char letter) { return letter >= ' ' && letter <= '~' && letter != '{' && letter != '}'; }),
          "letters that the game can draw");
}

#if defined(__linux__) && !defined(__ANDROID__)
// PortMaster's start script knows it better than the system.
void check_handheld() {
    setenv("CFW_NAME", "ROCKNIX", 1);
    setenv("CFW_VERSION", "20250517", 1);
    setenv("DEVICE_NAME", "Retroid Pocket Flip 2", 1);
    const Device device = this_device();
    check_same(device.system, "ROCKNIX 20250517", "the system of a handheld");
    check_same(device.name, "Retroid Pocket Flip 2", "its name");
}
#endif

}  // namespace

int main() {
    check_names();
    check_this();
#if defined(__linux__) && !defined(__ANDROID__)
    check_handheld();
#endif
    return result();
}
