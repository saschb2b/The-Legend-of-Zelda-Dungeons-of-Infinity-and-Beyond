#include "system/hdr_phone.h"

#if defined(__ANDROID__)

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <SDL.h>
#include <SDL_syswm.h>
#include <android/data_space.h>
#include <android/hardware_buffer.h>
#include <android/surface_control.h>
#include <dlfcn.h>
#include <poll.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <utility>

#include "core/log.h"
#include "system/activity.h"

namespace beyond {

namespace {

constexpr int kPictures = 3;     // One is on the display, one on its way there, and into one OpenGL draws.
constexpr int kPatience = 5000;  // milliseconds, for an answer that comes with the next refresh, or once a busy chip has drawn the picture before
// So many times white is what we would like to have. A display spends no more light than its programs ask for. The flames of the game have three times
// white and so stay as they are, and only glints are bent a little (app/hdr_picture.cpp). More costs more of the battery, and leaves too few of the
// numbers with 10 bits for what is dark.
constexpr float kWished = 4;
constexpr auto kLights = static_cast<ADataSpace>(ADATASPACE_STANDARD_DCI_P3 | ADATASPACE_TRANSFER_SRGB | ADATASPACE_RANGE_EXTENDED);

// --- What the system has for it ------------------------------------------------------------------------------------------

using Hears = void (*)(void* change, ASurfaceTransactionStats* news);

// clang-format off
#define BEYOND_PHONE_FUNCTIONS(X) \
    X(int, AHardwareBuffer_allocate, (const AHardwareBuffer_Desc* wanted, AHardwareBuffer** buffer)) \
    X(int, AHardwareBuffer_isSupported, (const AHardwareBuffer_Desc* wanted)) \
    X(void, AHardwareBuffer_release, (AHardwareBuffer* buffer)) \
    X(ASurfaceControl*, ASurfaceControl_fromJava, (JNIEnv* java, jobject surface)) \
    X(void, ASurfaceControl_release, (ASurfaceControl* surface)) \
    X(ASurfaceTransaction*, ASurfaceTransaction_create, ()) \
    X(void, ASurfaceTransaction_delete, (ASurfaceTransaction* change)) \
    X(void, ASurfaceTransaction_apply, (ASurfaceTransaction* change)) \
    X(void, ASurfaceTransaction_reparent, (ASurfaceTransaction* change, ASurfaceControl* surface, ASurfaceControl* parent)) \
    X(void, ASurfaceTransaction_setBuffer, (ASurfaceTransaction* change, ASurfaceControl* surface, AHardwareBuffer* buffer, int drawn)) \
    X(void, ASurfaceTransaction_setBufferDataSpace, (ASurfaceTransaction* change, ASurfaceControl* surface, ADataSpace space)) \
    X(void, ASurfaceTransaction_setBufferTransform, (ASurfaceTransaction* change, ASurfaceControl* surface, int32_t turn)) \
    X(void, ASurfaceTransaction_setBufferTransparency, (ASurfaceTransaction* change, ASurfaceControl* surface, ASurfaceTransactionTransparency kind)) \
    X(void, ASurfaceTransaction_setEnableBackPressure, (ASurfaceTransaction* change, ASurfaceControl* surface, bool on)) \
    X(void, ASurfaceTransaction_setExtendedRangeBrightness, (ASurfaceTransaction* change, ASurfaceControl* surface, float ratio, float wished)) \
    X(void, ASurfaceTransaction_setZOrder, (ASurfaceTransaction* change, ASurfaceControl* surface, int32_t height)) \
    X(void, ASurfaceTransaction_setOnCommit, (ASurfaceTransaction* change, void* context, Hears hears)) \
    X(void, ASurfaceTransaction_setOnComplete, (ASurfaceTransaction* change, void* context, Hears hears)) \
    X(void, ASurfaceTransactionStats_getASurfaceControls, (ASurfaceTransactionStats* news, ASurfaceControl*** surfaces, size_t* count)) \
    X(void, ASurfaceTransactionStats_releaseASurfaceControls, (ASurfaceControl** surfaces)) \
    X(int, ASurfaceTransactionStats_getPreviousReleaseFenceFd, (ASurfaceTransactionStats* news, ASurfaceControl* surface))
// clang-format on

struct System {
#define BEYOND_POINTER(result, name, arguments) result(*name) arguments = nullptr;
    BEYOND_PHONE_FUNCTIONS(BEYOND_POINTER)
#undef BEYOND_POINTER
    bool is_complete = false;

    System() {
        constexpr int kAndroid14 = 34;
        void* const library = SDL_GetAndroidSDKVersion() >= kAndroid14 ? dlopen("libandroid.so", RTLD_NOW) : nullptr;
        if (!library) return;
        is_complete = true;
#define BEYOND_FIND(result, name, arguments) \
    name = reinterpret_cast<decltype(name)>(dlsym(library, #name)); \
    is_complete = is_complete && name;
        BEYOND_PHONE_FUNCTIONS(BEYOND_FIND)
#undef BEYOND_FIND
    }
};

const System& android() {
    static const System all;
    return all;
}

// What of OpenGL is needed here, in the present context. The last three may be missing.
struct Chip {
    EGLDisplay display = EGL_NO_DISPLAY;
    PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC client_of = nullptr;
    PFNEGLCREATEIMAGEKHRPROC make_image = nullptr;
    PFNEGLDESTROYIMAGEKHRPROC drop_image = nullptr;
    void (*show_image)(uint32_t target, void* image) = nullptr;
    void (*make_textures)(int count, uint32_t* textures) = nullptr;
    void (*drop_textures)(int count, const uint32_t* textures) = nullptr;
    void (*bind)(uint32_t target, uint32_t texture) = nullptr;
    void (*set)(uint32_t target, uint32_t what, int value) = nullptr;
    uint32_t (*error)() = nullptr;
    void (*flush)() = nullptr;
    void (*finish)() = nullptr;
    PFNEGLCREATESYNCKHRPROC make_sign = nullptr;
    PFNEGLDESTROYSYNCKHRPROC drop_sign = nullptr;
    PFNEGLDUPNATIVEFENCEFDANDROIDPROC file_of_sign = nullptr;

    bool load() {
        void* const library = dlopen("libEGL.so", RTLD_NOW);
        const auto present = library ? reinterpret_cast<EGLDisplay (*)()>(dlsym(library, "eglGetCurrentDisplay")) : nullptr;
        display = present ? present() : EGL_NO_DISPLAY;
        const auto find = [](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_GL_GetProcAddress(name));
            return function != nullptr;
        };
        if (display == EGL_NO_DISPLAY || !find(client_of, "eglGetNativeClientBufferANDROID") || !find(make_image, "eglCreateImageKHR") ||
            !find(drop_image, "eglDestroyImageKHR") || !find(show_image, "glEGLImageTargetTexture2DOES") || !find(make_textures, "glGenTextures") ||
            !find(drop_textures, "glDeleteTextures") || !find(bind, "glBindTexture") || !find(set, "glTexParameteri") || !find(error, "glGetError") ||
            !find(flush, "glFlush") || !find(finish, "glFinish")) {
            return false;
        }
        const bool has_signs = find(make_sign, "eglCreateSyncKHR") && find(drop_sign, "eglDestroySyncKHR") && find(file_of_sign, "eglDupNativeFenceFDANDROID");
        if (!has_signs) make_sign = nullptr;
        return true;
    }

    // Lets the chip begin, and gives a file that says when it is through with all it was told, or -1 if it is.
    int sign() const {
        EGLSyncKHR const made = make_sign ? make_sign(display, EGL_SYNC_NATIVE_FENCE_ANDROID, nullptr) : EGL_NO_SYNC_KHR;
        int file = -1;
        if (made != EGL_NO_SYNC_KHR) {
            flush();
            file = file_of_sign(display, made);
            drop_sign(display, made);
        }
        if (file < 0) finish();
        return file;
    }
};

// --- What it tells of the pictures ------------------------------------------------------------------------------------------

// It does so on a thread of its own, and perhaps when nobody wants to know any more. So every change on its way keeps this alive.
struct Told {
    std::mutex mutex;
    std::condition_variable news;
    uint64_t taken = 0;  // the number of the last change that the system took for a refresh of the display
    struct {
        bool is_free = true;
        int sign = -1;  // says when the display does not read it any more. -1 if that is so already
    } pictures[kPictures];

    ~Told() {
        for (const auto& picture : pictures) {
            if (picture.sign >= 0) ::close(picture.sign);
        }
    }
};

struct Change {
    std::shared_ptr<Told> told;
    ASurfaceControl* surface = nullptr;
    uint64_t number = 0;
    int replaced = -1;  // the picture that was there before
    int waits = 2;      // for so many words
};

// The system ends the program if it is asked for a surface that it does not know any more.
int sign_of_replaced(ASurfaceTransactionStats* news, ASurfaceControl* surface) {
    ASurfaceControl** surfaces = nullptr;
    size_t count = 0;
    android().ASurfaceTransactionStats_getASurfaceControls(news, &surfaces, &count);
    if (!surfaces) return -1;
    const bool is_there = std::find(surfaces, surfaces + count, surface) != surfaces + count;
    android().ASurfaceTransactionStats_releaseASurfaceControls(surfaces);
    return is_there ? android().ASurfaceTransactionStats_getPreviousReleaseFenceFd(news, surface) : -1;
}

void hear(Change* change, bool is_shown, int sign) {
    Told& told = *change->told;
    std::unique_lock lock(told.mutex);
    told.taken = std::max(told.taken, change->number);
    if (is_shown && change->replaced >= 0) told.pictures[change->replaced] = {true, sign};
    told.news.notify_all();
    const bool was_last = --change->waits == 0;
    lock.unlock();
    if (was_last) delete change;
}

void hear_taken(void* change, ASurfaceTransactionStats*) { hear(static_cast<Change*>(change), false, -1); }

void hear_shown(void* given, ASurfaceTransactionStats* news) {
    Change* const change = static_cast<Change*>(given);
    hear(change, true, change->replaced >= 0 ? sign_of_replaced(news, change->surface) : -1);
}

bool wait_for_sign(int file) {
    pollfd wanted{file, POLLIN, 0};
    int answer = 0;
    do answer = poll(&wanted, 1, kPatience);
    while (answer < 0 && errno == EINTR);
    return answer > 0;
}

// --- The display --------------------------------------------------------------------------------------------------------------

// android/Light.java
struct Seen {
    bool has_hdr = false;
    float now = 1, most = 0;
    int turn = -1;         // that suits the display best, if somebody knows
    bool is_alone = true;  // Nobody else shows it, or a television would get a picture that is much too dark.
};

Seen look() {
    Seen seen;
    const Activity activity;
    const jmethodID method = activity.find("light", "()[F");
    const jfloatArray found = method ? static_cast<jfloatArray>(activity.java->CallObjectMethod(activity.self, method)) : nullptr;
    if (!found || activity.java->ExceptionCheck()) return seen;
    constexpr int kNumbers = 4;
    jfloat numbers[kNumbers] = {};
    if (activity.java->GetArrayLength(found) == kNumbers) activity.java->GetFloatArrayRegion(found, 0, kNumbers, numbers);
    activity.java->DeleteLocalRef(found);
    seen.has_hdr = numbers[0] >= 1 && std::isfinite(numbers[0]);
    seen.is_alone = numbers[3] != 0;
    if (seen.has_hdr) seen.now = seen.is_alone ? numbers[0] : 1, seen.most = numbers[1];
    // Mirrored ones would only be a mistake.
    switch (static_cast<int>(numbers[2])) {
        case ANATIVEWINDOW_TRANSFORM_IDENTITY: seen.turn = 0; break;
        case ANATIVEWINDOW_TRANSFORM_ROTATE_90: seen.turn = 90; break;
        case ANATIVEWINDOW_TRANSFORM_ROTATE_180: seen.turn = 180; break;
        case ANATIVEWINDOW_TRANSFORM_ROTATE_270: seen.turn = 270; break;
        default: break;
    }
    return seen;
}

// What the system has to do with a picture that comes turned.
int32_t back_from(int turn) {
    switch (turn) {
        case 90: return ANATIVEWINDOW_TRANSFORM_ROTATE_270;
        case 180: return ANATIVEWINDOW_TRANSFORM_ROTATE_180;
        case 270: return ANATIVEWINDOW_TRANSFORM_ROTATE_90;
        default: return ANATIVEWINDOW_TRANSFORM_IDENTITY;
    }
}

std::string words() {
    const Activity activity;
    const jmethodID method = activity.find("aboutLight", "()Ljava/lang/String;");
    const jstring text = method ? static_cast<jstring>(activity.java->CallObjectMethod(activity.self, method)) : nullptr;
    if (!text || activity.java->ExceptionCheck()) return "";
    const char* const letters = activity.java->GetStringUTFChars(text, nullptr);
    const std::string result = letters ? letters : "";
    if (letters) activity.java->ReleaseStringUTFChars(text, letters);
    activity.java->DeleteLocalRef(text);
    return result;
}

AHardwareBuffer_Desc memory_for(int width, int height) {
    AHardwareBuffer_Desc wanted = {};
    wanted.width = static_cast<uint32_t>(width);
    wanted.height = static_cast<uint32_t>(height);
    wanted.layers = 1;
    wanted.format = AHARDWAREBUFFER_FORMAT_R10G10B10A2_UNORM;
    wanted.usage = AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY;
    return wanted;
}

// Android gives its functions a surface that lies in the window's own, too. That one would be cut to the picture that came there last, and this may have been
// one of before the phone was turned. So it is made in Java, beside that of the window.
ASurfaceControl* make_surface() {
    const Activity activity;
    JNIEnv* const java = activity.java;
    const jmethodID method = activity.find("surfaceAbove", "()Landroid/view/SurfaceControl;");
    const jobject made = method ? java->CallObjectMethod(activity.self, method) : nullptr;
    if (!made || java->ExceptionCheck()) return nullptr;
    ASurfaceControl* const surface = android().ASurfaceControl_fromJava(java, made);
    const jclass type = java->GetObjectClass(made);
    if (const jmethodID release = java->GetMethodID(type, "release", "()V")) java->CallVoidMethod(made, release);  // This side has a reference of its own.
    java->DeleteLocalRef(type);
    java->DeleteLocalRef(made);
    return surface;
}

ANativeWindow* window_of(SDL_Window* window) {
    SDL_SysWMinfo system;
    SDL_VERSION(&system.version);
    return SDL_GetWindowWMInfo(window, &system) && system.subsystem == SDL_SYSWM_ANDROID ? system.info.android.window : nullptr;
}

bool is_across(int turn) { return turn == 90 || turn == 270; }

float wished(const Seen& seen) { return seen.is_alone ? kWished : 1; }

}  // namespace

HdrDisplay look_at_hdr_display(SDL_Window*) {
    HdrDisplay display;
    const Seen seen = look();
    display.on = seen.has_hdr;
    display.headroom = seen.now;
    return display;
}

// --- The surface ------------------------------------------------------------------------------------------------------------------

struct HdrPhone::Parts {
    struct Picture {
        AHardwareBuffer* buffer = nullptr;
        EGLImageKHR image = EGL_NO_IMAGE_KHR;
        uint32_t texture = 0;
    };

    Parts() = default;
    ~Parts();
    Parts(const Parts&) = delete;
    Parts& operator=(const Parts&) = delete;

    const char* make(SDL_Window* its_window);
    bool make(Picture& picture) const;
    void apply(ASurfaceTransaction* change, int replaced);
    template <class Ready>
    bool wait(const Ready& ready) const {
        std::unique_lock lock(told->mutex);
        return told->news.wait_for(lock, std::chrono::milliseconds(kPatience), ready);
    }
    // Until the system has taken the last change. That sets the pace: it takes one with each refresh of the display.
    bool wait_for_last() const {
        return wait([&] { return told->taken >= number; });
    }

    Chip chip;
    SDL_Window* window = nullptr;
    ANativeWindow* native = nullptr;  // SDL's, when it was opened
    int across = 0, down = 0;         // that it had then
    ASurfaceControl* surface = nullptr;
    Picture pictures[kPictures];
    int width = 0, height = 0;        // of each,
    int turn = 0;                     // and so it lies in there
    Seen seen;                        // before the last picture
    int next = 0, last = -1;          // which picture is drawn, and which was shown last
    uint64_t number = 0;              // of the last change
    float ratio = 1;
    std::shared_ptr<Told> told = std::make_shared<Told>();
};

const char* HdrPhone::Parts::make(SDL_Window* its_window) {
    window = its_window;
    native = window_of(window);
    SDL_GL_GetDrawableSize(window, &across, &down);
    seen = look();
    if (!native || across <= 0 || down <= 0) return "there is no window now";
    if (!chip.load()) return "OpenGL cannot draw into memory of the system";
    turn = std::max(seen.turn, 0);
    width = is_across(turn) ? down : across;
    height = is_across(turn) ? across : down;
    for (Picture& picture : pictures) {
        if (!make(picture)) return "OpenGL and the display share no memory with 10 bits for a colour";
    }
    surface = make_surface();
    return surface ? nullptr : "the window gets no surface for it";
}

bool HdrPhone::Parts::make(Picture& picture) const {
    const AHardwareBuffer_Desc wanted = memory_for(width, height);
    if (!android().AHardwareBuffer_isSupported(&wanted) || android().AHardwareBuffer_allocate(&wanted, &picture.buffer) != 0) return false;
    constexpr EGLint kKeep[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    picture.image = chip.make_image(chip.display, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, chip.client_of(picture.buffer), kKeep);
    if (picture.image == EGL_NO_IMAGE_KHR) return false;
    constexpr uint32_t kTexture = 0x0DE1;
    chip.make_textures(1, &picture.texture);
    chip.bind(kTexture, picture.texture);
    for (int i = 0; i < 8 && chip.error(); i++) {}  // what others have left
    chip.show_image(kTexture, picture.image);
    const bool is_there = chip.error() == 0;
    for (const uint32_t filter : {0x2800u, 0x2801u}) chip.set(kTexture, filter, 0x2600);  // the nearest pixel
    for (const uint32_t wrap : {0x2802u, 0x2803u}) chip.set(kTexture, wrap, 0x812F);      // to the edge
    return is_there;
}

// The system keeps what it still shows.
HdrPhone::Parts::~Parts() {
    if (surface) {
        ASurfaceTransaction* const change = android().ASurfaceTransaction_create();
        android().ASurfaceTransaction_reparent(change, surface, nullptr);
        android().ASurfaceTransaction_apply(change);
        android().ASurfaceTransaction_delete(change);
        android().ASurfaceControl_release(surface);
    }
    for (const Picture& picture : pictures) {
        if (picture.texture) chip.drop_textures(1, &picture.texture);
        if (picture.image != EGL_NO_IMAGE_KHR) chip.drop_image(chip.display, picture.image);
        if (picture.buffer) android().AHardwareBuffer_release(picture.buffer);
    }
}

void HdrPhone::Parts::apply(ASurfaceTransaction* change, int replaced) {
    Change* const context = new Change{told, surface, ++number, replaced};
    android().ASurfaceTransaction_setOnCommit(change, context, hear_taken);
    android().ASurfaceTransaction_setOnComplete(change, context, hear_shown);
    android().ASurfaceTransaction_apply(change);
    android().ASurfaceTransaction_delete(change);
}

HdrPhone::HdrPhone() = default;
HdrPhone::~HdrPhone() = default;

// The log says in any case what there is, for players who look for the choice in the options and do not find it.
bool HdrPhone::is_possible() {
    if (!android().is_complete) return log_line("HDR: not before Android 14"), false;
    const AHardwareBuffer_Desc wanted = memory_for(64, 64);
    const bool has_memory = Chip().load() && android().AHardwareBuffer_isSupported(&wanted);
    log_line("HDR: %s%s", words().c_str(), has_memory ? "" : ", but OpenGL cannot draw into memory of the system");
    return has_memory;
}

bool HdrPhone::fail(const std::string& what) {
    reason_ = what;
    return false;
}

bool HdrPhone::open(SDL_Window* window, std::string& reason) {
    close();
    parts_ = std::make_unique<Parts>();
    const char* const missing = parts_->make(window);
    if (!missing) return true;
    close();
    reason = missing;
    return fail(missing);
}

void HdrPhone::close() { parts_.reset(); }

bool HdrPhone::is_outdated() const {
    if (!parts_) return false;
    int across = 0, down = 0;
    SDL_GL_GetDrawableSize(parts_->window, &across, &down);
    return across != parts_->across || down != parts_->down || window_of(parts_->window) != parts_->native ||
           (parts_->seen.turn >= 0 && is_across(parts_->seen.turn) != is_across(parts_->turn));
}

int HdrPhone::width() const { return parts_ ? parts_->width : 0; }
int HdrPhone::height() const { return parts_ ? parts_->height : 0; }
int HdrPhone::turn() const { return parts_ ? parts_->turn : 0; }

float HdrPhone::headroom() {
    if (!parts_) return 1;
    const Seen& seen = parts_->seen = look();
    // The other way round the same memory will do. If not is_outdated() says so before the next picture.
    if (seen.turn >= 0 && is_across(seen.turn) == is_across(parts_->turn)) parts_->turn = seen.turn;
    return std::min(seen.now, kWished);
}

void HdrPhone::announce(const HdrDisplay&, float brightest, float) {
    if (parts_) parts_->ratio = std::isfinite(brightest) ? std::max(brightest, 1.0f) : 1;  // the system ends a program that says less than 1
}

uint32_t HdrPhone::begin() {
    if (!parts_) return 0;
    const int next = parts_->next;
    auto& picture = parts_->told->pictures[next];
    if (!parts_->wait([&] { return picture.is_free; })) return fail("the system does not give a picture back"), 0;
    const int sign = std::exchange(picture.sign, -1);
    if (sign < 0) return parts_->pictures[next].texture;
    const bool is_over = wait_for_sign(sign);
    ::close(sign);
    return is_over ? parts_->pictures[next].texture : (fail("the display does not stop reading a picture"), 0);
}

bool HdrPhone::show() {
    if (!parts_) return false;
    Parts& parts = *parts_;
    const int drawn = parts.chip.sign();
    if (!parts.wait_for_last()) {
        if (drawn >= 0) ::close(drawn);
        return fail("the system does not take the pictures");
    }
    parts.told->pictures[parts.next].is_free = false;
    const System& system = android();
    ASurfaceTransaction* const change = system.ASurfaceTransaction_create();
    system.ASurfaceTransaction_setBuffer(change, parts.surface, parts.pictures[parts.next].buffer, drawn);  // and it closes the sign
    system.ASurfaceTransaction_setBufferDataSpace(change, parts.surface, kLights);
    system.ASurfaceTransaction_setBufferTransform(change, parts.surface, back_from(parts.turn));
    system.ASurfaceTransaction_setBufferTransparency(change, parts.surface, ASURFACE_TRANSACTION_TRANSPARENCY_OPAQUE);
    system.ASurfaceTransaction_setZOrder(change, parts.surface, 1);  // the window's has 0
    system.ASurfaceTransaction_setEnableBackPressure(change, parts.surface, true);
    system.ASurfaceTransaction_setExtendedRangeBrightness(change, parts.surface, parts.ratio, wished(parts.seen));
    parts.apply(change, parts.last);
    parts.last = std::exchange(parts.next, (parts.next + 1) % kPictures);
    return true;
}

// A change that changes nothing is taken with the next refresh as well.
bool HdrPhone::show_again() {
    if (!parts_ || parts_->last < 0) return false;
    if (!parts_->wait_for_last()) return fail("the system does not take the pictures");
    ASurfaceTransaction* const change = android().ASurfaceTransaction_create();
    android().ASurfaceTransaction_setBufferTransparency(change, parts_->surface, ASURFACE_TRANSACTION_TRANSPARENCY_OPAQUE);
    parts_->apply(change, -1);
    return true;
}

std::string HdrPhone::description() const {
    if (!parts_) return "";
    const Seen& seen = parts_->seen;
    const auto number = [](float value) { return static_cast<double>(value); };
    char most[40] = "", text[200];
    if (seen.most > 0) std::snprintf(most, sizeof most, "%.3g at most, ", number(seen.most));  // Before Android 16 nobody says it.
    std::snprintf(text, sizeof text, "%.3g times white now, %.3g wished, %s%d x %d pixels turned by %d, 10 bits for a colour, 4 bytes for a pixel",
                  number(seen.now), number(wished(seen)), most, parts_->width, parts_->height, parts_->turn);
    const std::string more = words();
    return more.empty() ? text : text + (", " + more);
}

}  // namespace beyond

#endif
