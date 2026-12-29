// What a player can tell us about a device: library/device_report.h, without one.
#include "library/device_report.h"

#include "language/texts.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

std::string shown(const std::vector<std::string>& parts) {
    std::string line;
    for (const std::string& part : parts) line += "[" + part + "]";
    return line;
}

void check_chips() {
    const auto is = [](const char* name, const char* should_be) { check_same(short_name_of_chip(name), should_be, name); };
    is("Adreno (TM) 650", "Adreno 650");
    is("Mali-G57 MC2", "Mali-G57 MC2");
    is("Mali-G31 (Panfrost)", "Mali-G31");
    is("PowerVR Rogue GE8320", "PowerVR Rogue GE8320");
    is("Mesa Intel(R) UHD Graphics 620 (KBL GT2)", "Intel UHD Graphics 620");
    is("NVIDIA GeForce RTX 3060/PCIe/SSE2", "NVIDIA GeForce RTX 3060");
    is("AMD Custom GPU 0405 (radeonsi, vangogh, LLVM 17.0.6, DRM 3.54, 6.5.0)", "AMD Custom GPU 0405");
    is("llvmpipe (LLVM 17.0.6, 256 bits)", "llvmpipe");
    is("zink Vulkan 1.3(Turnip Adreno (TM) 650 (MESA_TURNIP))", "Turnip Adreno 650");
    is("ANGLE (NVIDIA, NVIDIA GeForce RTX 3060 Direct3D11 vs_5_0 ps_5_0, D3D11)", "NVIDIA GeForce RTX 3060");
    is("ANGLE (Intel, Mesa Intel(R) UHD Graphics 620 (KBL GT2), OpenGL 4.6)", "Intel UHD Graphics 620");
    is("ANGLE (Qualcomm, Adreno (TM) 740, OpenGL ES 3.2)", "Adreno 740");
    is("ANGLE (ARM, Vulkan 1.3.278 (Mali-G715 (0xB8A21000)), Mali-44.1.0)", "Mali-G715");
    is("ANGLE (Apple, ANGLE Metal Renderer: Apple M1, Unspecified Version)", "Apple M1");
    is("ANGLE (Intel(R) HD Graphics 620 Direct3D11 vs_5_0 ps_5_0)", "Intel HD Graphics 620");
    is("ANGLE (NVIDIA, NVIDIA GeForce GTX 980 Direct3D11 vs_5_0 ps_5_0), or similar", "NVIDIA GeForce GTX 980");
    is("ANGLE (Intel(R) HD Graphics Direct3D11 vs_5_0 ps_5_0), or similar", "Intel HD Graphics");
    is("GeForce GTX 980, or similar", "GeForce GTX 980");
    is("Apple GPU", "Apple GPU");
    is("", "");
}

void check_lines() {
    DeviceReport report;
    report.version = "2.4.0";
    report.device = {"Android 14", "Retroid Pocket Flip 2"};
    report.chip = "Adreno (TM) 650";
    report.width = report.whole_width = 1920;
    report.height = report.whole_height = 1080;
    report.looks = "High, automatic";
    Pace pace;
    double now = 0;
    const auto see = [&](const char* name, double seconds, double each) {
        for (const double end = now + seconds; now < end;) pace.show(name, true), pace.shown(now += each);
    };
    report.pace = &pace;
    check_same(shown(report.parts()[0]), "[2.4.0][Android 14][Retroid Pocket Flip 2][Adreno 650]", "what it is");
    check_same(shown(report.parts()[1]), "[1920x1080][High, automatic]", "before there is a picture");
    see("The forest", 30, 0.02);
    see("Floor 1, Hyrule Castle", 200, 1.0 / 60);
    report.refreshes = 59.94;
    check_same(shown(report.parts()[1]), "[1920x1080][High, automatic][60 a second, slowest 17 ms][60 Hz display]", "how it runs");
    report.limit = 30;
    check_same(shown(report.parts()[1]), "[1920x1080][High, automatic][60 a second, slowest 17 ms][60 Hz display][limit 30]", "with a frame limit");
    report.limit = 0;

    report.controller = "Xbox Wireless Controller 045e:0b13";
    check_same(shown(report.parts()[0]), "[2.4.0][Android 14][Retroid Pocket Flip 2][Adreno 650][Xbox Wireless Controller 045e:0b13]", "with a controller");
    report.controller.clear();

    report.view = "What the view does.";
    report.start = "How it began.";
    report.window = "What the window makes of colours.";
    const std::vector<std::string> lines = report.lines();
    check(lines.size() == 7, "seven lines: " + std::to_string(lines.size()));
    if (lines.size() != 7) return;
    check_same(lines[0], "2.4.0, Android 14, Retroid Pocket Flip 2, Adreno 650", "the first line");
    check_same(lines[3], "How it began.", "a sentence");
    check_same(lines[4], "What the window makes of colours.", "another sentence");
    check_same(lines[5], "The forest: 50 pictures a second in its slowest 10 seconds, the slowest took 20 ms, seen for 30 seconds", "a place");
    check_same(lines[6], "Floor 1, Hyrule Castle: 60 pictures a second in its slowest 10 seconds, the slowest took 17 ms, the first 17 ms, seen for 3 minutes",
               "another one");
    see("Floor 2, Castle Basement", 1, 0.1);
    check_same(describe(*pace.latest()), "Floor 2, Castle Basement: 10 pictures a second, the slowest took 100 ms (elsewhere 100), the first 100 ms (elsewhere 100), "
               "seen for 1 second", "a short one");

    see("Floor 3, Castle Prison", 20, 2.5);
    check_same(describe(*pace.latest()), "Floor 3, Castle Prison: 0.4 pictures a second in its slowest 10 seconds, the slowest took 2500 ms (elsewhere 2500), "
               "the first 2500 ms (elsewhere 2500), seen for 18 seconds", "a very slow one");

    // A phone that is held upright, with buttons below the picture, whose name nobody knows.
    report.device.name.clear();
    report.width = 1080, report.height = 608, report.whole_width = 1080, report.whole_height = 2400;
    check_same(shown(report.parts()[0]), "[2.4.0][Android 14][Adreno 650]", "no name");
    Texts language;
    language.speak("mine", R"(msgctxt "system.decimal_sign"
msgid "."
msgstr ","

msgctxt "options.device.line.speed"
msgid "{rate} a second, slowest {wait}"
msgstr "{wait} at {rate}"
)");
    check_same(shown(report.parts(&language)[1]), "[1080x608 of 1080x2400][High, automatic][2500 ms at 0,4][60 Hz display]", "the page follows the language");
    check_same(shown(report.parts()[1]), "[1080x608 of 1080x2400][High, automatic][0.4 a second, slowest 2500 ms][60 Hz display]", "a part of the window");
}

}  // namespace

int main() {
    check_chips();
    check_lines();
    return result();
}
