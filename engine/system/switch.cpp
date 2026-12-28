#include "system/switch.h"

#if defined(__SWITCH__)

#include <SDL.h>
#include <switch.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string_view>

#include "core/log.h"
#include "system/platform.h"

// What the console's library asks a program for by these names, to call it when it has crashed: a stack for that, and the function.
alignas(16) u8 __nx_exception_stack[0x4000];
u64 __nx_exception_stack_size = sizeof __nx_exception_stack;
extern "C" void __libnx_exception_handler(ThreadExceptionDump* crash);

extern "C" void _start();       // the first instruction of the program, which lies at another place in memory with every start
extern "C" int __system_argc;   // what main() gets
extern "C" char** __system_argv;
extern "C" char *fake_heap_start, *fake_heap_end;  // all the memory that malloc() can ever give

namespace beyond {

// --- How it began ---------------------------------------------------------------------------------------------------------------------

std::string switch_program() {
    const std::string path = __system_argc > 0 && __system_argv[0] ? __system_argv[0] : "";
    return path.find('/') != path.npos ? path : "sdmc:/switch/Dungeons-of-Infinity-and-Beyond-Switch.nro";
}

std::string switch_language() {
    if (R_FAILED(setInitialize())) return {};
    u64 code = 0;  // up to 8 letters
    const bool is_known = R_SUCCEEDED(setGetSystemLanguage(&code));
    setExit();
    char text[sizeof code + 1] = {};
    if (is_known) std::memcpy(text, &code, sizeof code);
    return text;
}

int switch_memory() { return static_cast<int>((fake_heap_end - fake_heap_start) >> 20); }

std::string switch_start() {
    const AppletType type = appletGetAppletType();
    const bool is_title = type == AppletType_Application || type == AppletType_SystemApplication;
    char text[160];
    std::snprintf(text, sizeof text, "Opened %s, with %d MB of memory. The console is %s", is_title ? "in place of a game" : "from the album", switch_memory(),
                  appletGetOperationMode() == AppletOperationMode_Console ? "in its dock" : "not in its dock");
    return text;
}

void fit_switch(int& width, int& height) {
    const bool is_docked = appletGetOperationMode() == AppletOperationMode_Console;
    if (width <= 0) width = is_docked ? kSwitchWidth : 1280, height = is_docked ? kSwitchHeight : 720;
    nwindowSetCrop(nwindowGetDefault(), 0, kSwitchHeight - height, width, kSwitchHeight);  // here 0 is above
}

// --- Buttons ---------------------------------------------------------------------------------------------------------------------------

const char* const kSwitchButtons =
    "000038f853776974636820436f6e7400,Switch Controller,a:b1,b:b0,x:b2,y:b3,leftstick:b4,rightstick:b5,leftshoulder:b6,rightshoulder:b7,"
    "lefttrigger:b8,righttrigger:b9,start:b10,back:b11,dpleft:b12,dpup:b13,dpright:b14,dpdown:b15,leftx:a0,lefty:a1,rightx:a2,righty:a3";

bool holds_right_half(int player) {
    if (player < 0 || player > 7) return false;
    const u32 styles = hidGetNpadStyleSet(static_cast<HidNpadIdType>(HidNpadIdType_No1 + player));
    return (styles & HidNpadStyleTag_NpadJoyRight) && !(styles & (HidNpadStyleTag_NpadJoyLeft | HidNpadStyleTag_NpadJoyDual));
}

// SDL's rumble only knows full strength there, and only one of the two halves. A motor there makes two tones at the same time: the low one does what
// the strong motor of other controllers does, the high one what the weak one does.
void shake_switch(int player, double strong, double weak) {
    struct Kind { HidNpadStyleTag style; int motors; };
    constexpr Kind kinds[] = {{HidNpadStyleTag_NpadHandheld, 2}, {HidNpadStyleTag_NpadFullKey, 2}, {HidNpadStyleTag_NpadJoyDual, 2},
                              {HidNpadStyleTag_NpadJoyLeft, 1}, {HidNpadStyleTag_NpadJoyRight, 1}};
    constexpr int kPlayers = 8;
    static HidVibrationDeviceHandle motors[kPlayers][std::size(kinds)][2];
    static bool are_ready[kPlayers][std::size(kinds)];
    if (player < 0 || player >= kPlayers) return;
    const HidVibrationValue value = {static_cast<float>(strong), 160, static_cast<float>(weak), 320}, both[] = {value, value};
    for (size_t i = 0; i < std::size(kinds); i++) {
        const bool in_hands = kinds[i].style == HidNpadStyleTag_NpadHandheld;  // then the console itself is the controller, and that is the first player's
        const auto id = static_cast<HidNpadIdType>(in_hands ? HidNpadIdType_Handheld : HidNpadIdType_No1 + player);
        if ((in_hands && player > 0) || !(hidGetNpadStyleSet(id) & kinds[i].style)) continue;
        bool& is_ready = are_ready[player][i];
        is_ready = is_ready || R_SUCCEEDED(hidInitializeVibrationDevices(motors[player][i], kinds[i].motors, id, kinds[i].style));
        if (is_ready) hidSendVibrationValues(motors[player][i], both, kinds[i].motors);
    }
}

// --- The player looks away, or uses the dock -------------------------------------------------------------------------------------------

namespace {

void say(Uint8 what) {
    SDL_Event event;
    SDL_zero(event);  // {} only has to empty the first member of a union
    event.type = SDL_WINDOWEVENT;
    event.window.event = what;
    SDL_PushEvent(&event);
}

// While the HOME menu is open or the console sleeps, nothing of a program runs. So most of the time it only hears afterwards that it was away.
void hear(AppletHookType what, void*) {
    if (what == AppletHookType_OnOperationMode) say(SDL_WINDOWEVENT_SIZE_CHANGED);
    if (what != AppletHookType_OnFocusState && what != AppletHookType_OnResume) return;
    say(SDL_WINDOWEVENT_FOCUS_LOST);
    if (appletGetFocusState() == AppletFocusState_InFocus) say(SDL_WINDOWEVENT_FOCUS_GAINED);
}

// The C library only knows the time of Greenwich. The console knows how far away its own is.
void set_local_time() {
    u64 now = 0;
    TimeCalendarTime date;
    TimeCalendarAdditionalInfo more;
    if (R_FAILED(timeGetCurrentTime(TimeType_Default, &now)) || R_FAILED(timeToCalendarTimeWithMyRule(now, &date, &more))) return;
    const int minutes = std::abs(more.offset) / 60;
    char text[24];
    std::snprintf(text, sizeof text, "HERE%c%d:%02d", more.offset > 0 ? '-' : '+', minutes / 60, minutes % 60);  // it counts to the west
    set_environment("TZ", text);
}

}  // namespace

void hold_switch() {
    set_local_time();
    static AppletHookCookie hook;
    appletHook(&hook, hear, nullptr);
    if (appletGetAppletType() == AppletType_Application) appletSetFocusHandlingMode(AppletFocusHandlingMode_SuspendHomeSleepNotify);
    appletLockExit();
}

void let_switch_go() { appletUnlockExit(); }

void hurry_switch(bool much_to_do) {
    if (hosversionAtLeast(7, 0, 0)) appletSetCpuBoostMode(much_to_do ? ApmCpuBoostMode_FastLoad : ApmCpuBoostMode_Normal);
}

// --- A crash --------------------------------------------------------------------------------------------------------------------------

namespace {

// Text without the C library, whose locks may be held by the thread that has crashed.
class CrashLine {
public:
    CrashLine& say(std::string_view text) {
        for (const char letter : text) {
            if (size_ < sizeof text_) text_[size_++] = letter;
        }
        return *this;
    }
    CrashLine& say(u64 number) {
        say("0x");
        int digits = 1;
        while (digits < 16 && number >> digits * 4) digits++;
        while (digits-- > 0) say(std::string_view(&"0123456789abcdef"[number >> digits * 4 & 15], 1));
        return *this;
    }
    // A place in the program, as aarch64-none-elf-addr2line wants it.
    CrashLine& place(u64 address) { return say(address - reinterpret_cast<u64>(&_start)); }
    void write() {
        say("\n");
        const int file = log_file() ? fileno(log_file()) : -1;
        if (file < 0 || lseek(file, 0, SEEK_END) < 0) return;
        if (::write(file, text_, size_) > 0) fsync(file);
    }

private:
    char text_[300];
    size_t size_ = 0;
};

// Every function leaves the place of its caller's frame on the stack, and beside it where that goes on, right after the call.
void say_callers(const ThreadExceptionDump& crash, u64 begin, u64 end) {
    constexpr u64 kCall = 4;  // bytes
    CrashLine line;
    line.say("It was called from").say(" ").place(crash.lr.x - kCall);
    u64 frame = crash.fp.x;
    for (int i = 0; i < 12 && frame >= begin && frame + 16 <= end && frame % 8 == 0; i++) {
        const u64* const two = reinterpret_cast<const u64*>(frame);
        line.say(" ").place(two[1] - kCall);
        if (two[0] <= frame) break;
        frame = two[0];
    }
    line.write();
}

void say_crash(const ThreadExceptionDump& crash) {
    const Thread* const thread = threadGetSelf();
    const u64 begin = thread ? reinterpret_cast<u64>(thread->stack_mirror) : 0, end = thread ? begin + thread->stack_sz : 0;
    CrashLine line;
    line.say(kCrashes).say(" at ").place(crash.pc.x).say(" of beyond.elf, with error ").say(u64{crash.error_desc});
    line.say(" at the address ").say(crash.far.x);
    if (crash.far.x < begin && crash.far.x + 0x10000 >= begin) line.say(", where the stack ends");
    line.write();
    say_callers(crash, begin, end);
}

}  // namespace

}  // namespace beyond

void __libnx_exception_handler(ThreadExceptionDump* crash) {
    beyond::say_crash(*crash);
    svcReturnFromException(0xf801);  // the system goes on as if nobody had heard of it, with a report of its own
}

#endif
