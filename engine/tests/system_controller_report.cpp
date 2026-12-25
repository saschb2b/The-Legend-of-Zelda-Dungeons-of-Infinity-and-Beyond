// Tries the report about controllers with some that only exist here: what gets into it, what counts as pressed, and what must not get into it.
#include "tests/system_devices.h"

#include <string>

#include "system/controller_report.h"
#include "system/steam_reports.h"
#include "tests/steam_devices.h"

using namespace beyond;

namespace {

#if SDL_VERSION_ATLEAST(2, 24, 0)

int count(const std::string& text, const std::string& part) {
    int found = 0;
    for (size_t at = text.find(part); at != text.npos; at = text.find(part, at + 1)) found++;
    return found;
}

struct Heard {
    Program program{true};
    ControllerReport report;
    Plugs plugs;

    // Until the threads have read everything. Whether somebody has pressed something.
    bool wait(int steps = 20) {
        for (int i = 0; i < steps; i++) {
            program.step();
            report.update();
            if (i + 1 < steps) SDL_Delay(5);
        }
        return report.take_press();
    }
    bool has(const std::string& part) const { return count(report.text(), part) > 0; }
};

void check_read_here() {
    Heard heard;
    heard.plugs.places = {{"cable", 0x1302, 2, true}};
    Pretended& pad = heard.plugs.pads["cable"];
    heard.program.input.controllers.read_ourselves(heard.report.listen_to(std::make_unique<PretendedDevices>(heard.plugs)));
    heard.report.listen();
    heard.wait();
    check(heard.has("opened cable"), "the device is opened");
    check(heard.has("told 01 87 03 09"), "and told to type no keys");
    check(heard.has("a joystick comes") && heard.has("SDL: \"Steam Controller\", 28de:1302"), "SDL gets a controller");

    for (int i = 0; i < 6; i++) pad.send(state(0, {200 * i, 0, 0, 0}));
    check(!heard.wait(), "a stick that trembles is no press");
    check_same(count(heard.report.text(), "sent 42 07 00 00 00 00"), 3, "only the first reports are in it");
    pad.send(state(0x1));
    check(heard.wait(), "a button is");
    check(heard.has("sent 42 07 01 00 00 00") && heard.has("SDL: a down"), "with all that comes of it");
    pad.send(state(0));
    check(!heard.wait() && heard.has("SDL: a up"), "it is let go, which is none");
    pad.send(state(0, {0, 0, 0, 0}, 0, 32767));
    check(heard.wait() && heard.has("SDL: righttrigger at 3276"), "a trigger");
    pad.send(state(0, {-32768, 0, 0, 0}));
    check(heard.wait() && heard.has("SDL: leftx at -32768"), "a stick");
    pad.send(state(0));
    check(!heard.wait(), "that goes back");
    pad.send(state(0x800000));
    check(!heard.wait() && heard.has("sent 42 07 00 00 80 00"), "a button that nobody knows can be seen");

    pad.send({0x44, 'F', 'X', 'A', '9', '9'});
    pad.send({0x79, 1});
    heard.wait();
    check(heard.has("sent 6 bytes with the number 44") && !heard.has("46 58 41"), "what nobody knows is not told, because it may be a name");
    check(heard.has("sent 79 01") && heard.has("a joystick goes"), "the controller goes to sleep");
    heard.program.input.controllers.read_ourselves(nullptr);
    check(heard.has("closed"), "and the device is closed");
}

void check_everything_else() {
    Heard heard;
    const auto device = make_controller(0x1303, "Steam Ctrl (BT) FXA991290BD2C", kValve);
    heard.wait();
    heard.report.listen();
    check(heard.has("SDL: \"Steam Ctrl (BT)\", 28de:1303"), "a controller of the system is in it");
    check(!heard.has("FXA991290BD2C"), "without its number");
    device->button(SDL_CONTROLLER_BUTTON_X, true);
    check(heard.wait(1) && heard.has("SDL: x down") && heard.has("button 2 down"), "its button");
    device->button(SDL_CONTROLLER_BUTTON_X, false);
    check(!heard.wait(1) && heard.has("SDL: x up"), "is let go");
    send_key(SDL_SCANCODE_ESCAPE, true);
    check(heard.wait(1) && heard.has("key Escape down"), "a key");
    send_key(SDL_SCANCODE_ESCAPE, false);
    check(!heard.wait(1) && heard.has("key Escape up"), "and its end");
    heard.report.hear(ControllerReport::kPress, "the game: gp_face1");
    check(heard.report.take_press() && heard.has("  the game: gp_face1"), "what somebody else has seen");
    check(!heard.report.take_press(), "is told once");
    for (int i = 0; i < 9000; i++) heard.report.say("again");
    check(count(heard.report.text(), "again") < 8000, "it does not grow for ever");
}

#endif

}  // namespace

int main() {
#if SDL_VERSION_ATLEAST(2, 24, 0)
    ignore_real_controllers("0x28de/0x1302,0x28de/0x1303,");
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    check_read_here();
    check_everything_else();
#endif
    return result();
}
