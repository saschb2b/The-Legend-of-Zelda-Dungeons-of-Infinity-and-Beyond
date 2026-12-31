// The part of HdrScreen that gets everything there: Vulkan, the window's places for pictures, and the pictures that both share.
#include <SDL.h>
#if defined(__linux__) && !defined(__ANDROID__)
#include <SDL_syswm.h>
#endif

#include <algorithm>
#include <cstring>
#include <iterator>
#include <type_traits>

#include "system/hdr_screen.h"
#include "system/platform.h"

namespace beyond {

using namespace vulkan;

namespace {

bool has_extension(const std::vector<ExtensionProperties>& extensions, const char* name) {
    return std::any_of(extensions.begin(), extensions.end(), [&](const ExtensionProperties& each) { return std::strcmp(each.name, name) == 0; });
}

// Vulkan gives a list in two steps: first how long it is.
template <class Thing, class Ask>
std::vector<Thing> list_of(const Ask& ask) {
    uint32_t count = 0;
    std::vector<Thing> things;
    if (ask(&count, nullptr) < 0 || count == 0) return things;
    things.resize(count);
    if (ask(&count, things.data()) < 0) count = 0;
    things.resize(count);
    return things;
}

}  // namespace

bool HdrScreen::load_vulkan() {
#if defined(__linux__) && !defined(__ANDROID__)
    // Steam's compositor gives HDR only with a part of its own in Vulkan. It is switched on for games there, but not for all other programs.
    if (!environment("GAMESCOPE_WAYLAND_DISPLAY").empty() && environment("ENABLE_GAMESCOPE_WSI").empty()) set_environment("ENABLE_GAMESCOPE_WSI", "1");
    // It stays loaded, because not every driver survives to be thrown out.
    static void* const library = SDL_LoadObject("libvulkan.so.1");
    if (!library) return fail("there is no libvulkan.so.1");
    vulkan_.GetInstanceProcAddr = reinterpret_cast<decltype(vulkan_.GetInstanceProcAddr)>(SDL_LoadFunction(library, "vkGetInstanceProcAddr"));
    if (!vulkan_.GetInstanceProcAddr) return fail("Vulkan's library has no vkGetInstanceProcAddr");
#define BEYOND_FIND(result, name, arguments) \
    vulkan_.name = reinterpret_cast<decltype(vulkan_.name)>(vulkan_.GetInstanceProcAddr(nullptr, "vk" #name)); \
    if (!vulkan_.name) return fail("Vulkan has no vk" #name);
    BEYOND_VULKAN_START(BEYOND_FIND)
#undef BEYOND_FIND
    return true;
#else
    return fail("there is no way to a display with HDR on this system yet");
#endif
}

bool HdrScreen::make_instance() {
    const auto extensions = list_of<ExtensionProperties>(
        [&](uint32_t* count, ExtensionProperties* list) { return vulkan_.EnumerateInstanceExtensionProperties(nullptr, count, list); });
    std::vector<const char*> wanted = {"VK_KHR_surface"};
    for (const char* const name : {"VK_KHR_xlib_surface", "VK_KHR_wayland_surface", "VK_EXT_swapchain_colorspace"}) {
        if (has_extension(extensions, name)) wanted.push_back(name);
    }
    if (!has_extension(extensions, wanted[0])) return fail("Vulkan has no windows here");
    if (!ordinary_ && std::strcmp(wanted.back(), "VK_EXT_swapchain_colorspace") != 0) return fail("Vulkan has no HDR here");
    ApplicationInfo application;
    application.name = application.engine = "beyond";
    application.api_version = kVersion11;
    InstanceCreateInfo info;
    info.application = &application;
    info.extension_count = static_cast<uint32_t>(wanted.size());
    info.extensions = wanted.data();
    if (const int answer = vulkan_.CreateInstance(&info, nullptr, &instance_)) {
        instance_ = nullptr;
        return fail("Vulkan does not start", answer);
    }
#define BEYOND_FIND(result, name, arguments) \
    vulkan_.name = reinterpret_cast<decltype(vulkan_.name)>(vulkan_.GetInstanceProcAddr(instance_, "vk" #name)); \
    if (!vulkan_.name) return fail("Vulkan has no vk" #name);
    BEYOND_VULKAN_INSTANCE(BEYOND_FIND)
#undef BEYOND_FIND
    const auto find = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(vulkan_.GetInstanceProcAddr(instance_, name));
    };
    find(vulkan_.CreateXlibSurfaceKHR, "vkCreateXlibSurfaceKHR");
    find(vulkan_.CreateWaylandSurfaceKHR, "vkCreateWaylandSurfaceKHR");
    return true;
}

bool HdrScreen::make_surface() {
#if defined(__linux__) && !defined(__ANDROID__)
    SDL_SysWMinfo system;
    SDL_VERSION(&system.version);
    if (!SDL_GetWindowWMInfo(window_, &system)) return fail("SDL does not say what kind of window this is");
    int answer = 0;
#if defined(SDL_VIDEO_DRIVER_X11)
    if (system.subsystem == SDL_SYSWM_X11 && vulkan_.CreateXlibSurfaceKHR) {
        XlibSurfaceCreateInfo info;
        info.display = system.info.x11.display;
        info.window = system.info.x11.window;
        answer = vulkan_.CreateXlibSurfaceKHR(instance_, &info, nullptr, &surface_);
    }
#endif
#if defined(SDL_VIDEO_DRIVER_WAYLAND)
    if (system.subsystem == SDL_SYSWM_WAYLAND && vulkan_.CreateWaylandSurfaceKHR) {
        WaylandSurfaceCreateInfo info;
        info.display = system.info.wl.display;
        info.surface = system.info.wl.surface;
        answer = vulkan_.CreateWaylandSurfaceKHR(instance_, &info, nullptr, &surface_);
    }
#endif
    if (answer) surface_ = 0;
    if (!surface_) return fail("Vulkan cannot use this window", answer);
    return true;
#else
    return fail("there is no such window on this system");
#endif
}

// The one that OpenGL draws with. Only its own driver knows how the memory is laid out.
bool HdrScreen::find_chip() {
    PhysicalDeviceIdProperties wanted;
    int chips = 0;
    opengl_.GetIntegerv(shared_gl::kChips, &chips);
    if (chips != 1) return fail("OpenGL does not say which chip it draws with");
    opengl_.GetUnsignedBytei_vEXT(shared_gl::kChipId, 0, wanted.device);
    opengl_.GetUnsignedBytevEXT(shared_gl::kDriverId, wanted.driver);
    const auto devices = list_of<PhysicalDevice>([&](uint32_t* count, PhysicalDevice* list) {  //
        return vulkan_.EnumeratePhysicalDevices(instance_, count, list);
    });
    for (const PhysicalDevice device : devices) {
        PhysicalDeviceIdProperties id;
        PhysicalDeviceProperties properties;
        properties.next = &id;
        vulkan_.GetPhysicalDeviceProperties2(device, &properties);
        if (std::memcmp(id.device, wanted.device, sizeof id.device) != 0 || std::memcmp(id.driver, wanted.driver, sizeof id.driver) != 0) continue;
        chip_ = device;
        chip_name_ = properties.name;
        period_ = properties.period();
    }
    if (!chip_) return fail("Vulkan has another driver than OpenGL");
    const auto extensions = list_of<ExtensionProperties>(
        [&](uint32_t* count, ExtensionProperties* list) { return vulkan_.EnumerateDeviceExtensionProperties(chip_, nullptr, count, list); });
    for (const char* const name : {"VK_KHR_swapchain", "VK_KHR_external_memory_fd", "VK_KHR_external_semaphore_fd"}) {
        if (!has_extension(extensions, name)) return fail("Vulkan cannot share memory with OpenGL");
    }
    can_wait_ = has_extension(extensions, "VK_KHR_present_id") && has_extension(extensions, "VK_KHR_present_wait");

    uint32_t count = 0;
    vulkan_.GetPhysicalDeviceQueueFamilyProperties(chip_, &count, nullptr);
    std::vector<QueueFamilyProperties> families(count);
    vulkan_.GetPhysicalDeviceQueueFamilyProperties(chip_, &count, families.data());
    for (family_ = 0; family_ < count; family_++) {
        uint32_t shows = 0;
        if (!(families[family_].flags & kGraphicsQueue)) continue;
        if (vulkan_.GetPhysicalDeviceSurfaceSupportKHR(chip_, family_, surface_, &shows) == kSuccess && shows) break;
    }
    if (family_ == count) return fail("this chip cannot show anything in this window");
    if (families[family_].time_bits < 64) period_ = 0;
    return true;
}

bool HdrScreen::find_format() {
    const auto formats = list_of<SurfaceFormat>(
        [&](uint32_t* count, SurfaceFormat* list) { return vulkan_.GetPhysicalDeviceSurfaceFormatsKHR(chip_, surface_, count, list); });
    const auto take = [&](uint32_t format, uint32_t colours) {
        for (const SurfaceFormat& each : formats) {
            if (each.format != format || each.colours != colours || format_.format) continue;
            format_ = each;
        }
    };
    // The first ones have the order of the picture that OpenGL draws, so they need no change of it.
    if (ordinary_) {
        take(kFormatRgba8, kColoursOrdinary);
        take(kFormatBgra8, kColoursOrdinary);
    } else {
        take(kFormatRgb10, kColoursHdr10);
        take(kFormatBgr10, kColoursHdr10);
    }
    if (!format_.format) return fail(ordinary_ ? "the display takes no colours with 8 bits" : "the display takes no HDR now");
    return true;
}

bool HdrScreen::make_device() {
    PresentIdFeatures id;
    PresentWaitFeatures wait;
    PhysicalDeviceFeatures features;
    if (can_wait_) {
        features.next = &id;
        id.next = &wait;
        vulkan_.GetPhysicalDeviceFeatures2(chip_, &features);
        can_wait_ = id.present_id && wait.present_wait;
    }
    const auto extensions = list_of<ExtensionProperties>(
        [&](uint32_t* count, ExtensionProperties* list) { return vulkan_.EnumerateDeviceExtensionProperties(chip_, nullptr, count, list); });
    std::vector<const char*> wanted = {"VK_KHR_swapchain", "VK_KHR_external_memory_fd", "VK_KHR_external_semaphore_fd"};
    if (can_wait_) wanted.insert(wanted.end(), {"VK_KHR_present_id", "VK_KHR_present_wait"});
    if (!ordinary_ && has_extension(extensions, "VK_EXT_hdr_metadata")) wanted.push_back("VK_EXT_hdr_metadata");
    const float priority = 1;
    DeviceQueueCreateInfo queue;
    queue.family = family_;
    queue.count = 1;
    queue.priorities = &priority;
    DeviceCreateInfo info;
    if (can_wait_) info.next = &id;
    info.queue_count = 1;
    info.queues = &queue;
    info.extension_count = static_cast<uint32_t>(wanted.size());
    info.extensions = wanted.data();
    if (const int answer = vulkan_.CreateDevice(chip_, &info, nullptr, &device_)) {
        device_ = nullptr;
        return fail("Vulkan does not start with this chip", answer);
    }
#define BEYOND_FIND(result, name, arguments) \
    vulkan_.name = reinterpret_cast<decltype(vulkan_.name)>(vulkan_.GetDeviceProcAddr(device_, "vk" #name)); \
    complete = complete && vulkan_.name;
    bool complete = true;
    BEYOND_VULKAN_DEVICE(BEYOND_FIND)
#undef BEYOND_FIND
    if (!complete) {  // close() needs some of them
        vulkan_.DestroyDevice(device_, nullptr);
        device_ = nullptr;
        return fail("Vulkan is not complete");
    }
    const auto find = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(vulkan_.GetDeviceProcAddr(device_, name));
    };
    if (can_wait_) find(vulkan_.WaitForPresentKHR, "vkWaitForPresentKHR");
    can_wait_ = vulkan_.WaitForPresentKHR != nullptr;
    if (wanted.back() == std::string("VK_EXT_hdr_metadata")) find(vulkan_.SetHdrMetadataEXT, "vkSetHdrMetadataEXT");
    vulkan_.GetDeviceQueue(device_, family_, 0, &queue_);

    CommandPoolCreateInfo pool;
    pool.family = family_;
    if (const int answer = vulkan_.CreateCommandPool(device_, &pool, nullptr, &pool_)) return fail("Vulkan takes no commands", answer);
    CommandBufferAllocateInfo buffers;
    buffers.pool = pool_;
    buffers.count = 2 * kPictures;
    CommandBuffer commands[2 * kPictures];
    if (const int answer = vulkan_.AllocateCommandBuffers(device_, &buffers, commands)) return fail("Vulkan has no room for commands", answer);
    if (period_ > 0) {
        QueryPoolCreateInfo times;
        times.count = 2 * kPictures;
        if (vulkan_.CreateQueryPool(device_, &times, nullptr, &times_)) times_ = 0;  // it also goes without
    }
    FenceCreateInfo fence;
    fence.flags = 1;
    for (int i = 0; i < kPictures; i++) {
        copies_[i].commands = commands[i];
        pictures_[i].give_back = commands[kPictures + i];
        if (!make_semaphore(copies_[i].place_free, false)) return false;
        if (const int answer = vulkan_.CreateFence(device_, &fence, nullptr, &copies_[i].done)) return fail("Vulkan has no fence", answer);
    }
    return true;
}

bool HdrScreen::make_semaphore(Semaphore& semaphore, bool shared) {
    ExportSemaphoreCreateInfo exported;
    exported.handles = kHandleFile;
    SemaphoreCreateInfo info;
    if (shared) info.next = &exported;
    const int answer = vulkan_.CreateSemaphore(device_, &info, nullptr, &semaphore);
    return answer ? fail("Vulkan has no semaphore", answer) : true;
}

// --- The size of the window ----------------------------------------------------------------------------------------------

// Leaves the old one where the window has no size at the moment.
bool HdrScreen::make_swapchain() {
    SurfaceCapabilities can;
    if (const int answer = vulkan_.GetPhysicalDeviceSurfaceCapabilitiesKHR(chip_, surface_, &can)) return fail("the window is gone", answer);
    if (!(can.usage & kUseCopyTarget)) return fail("nothing can be copied into this window");
    Extent2D size = can.size;
    if (size.width == ~0u) {
        int across = 0, down = 0;
        SDL_GL_GetDrawableSize(window_, &across, &down);
        size.width = std::clamp(static_cast<uint32_t>(across), can.smallest.width, can.largest.width);
        size.height = std::clamp(static_cast<uint32_t>(down), can.smallest.height, can.largest.height);
    }
    if (size.width == 0 || size.height == 0) return swapchain_ ? true : fail("the window has no size");
    SDL_GL_GetDrawableSize(window_, &window_width_, &window_height_);

    SwapchainCreateInfo info;
    info.surface = surface_;
    info.least_images = std::max<uint32_t>(can.least_images, 3u);  // one on the display, one that waits, one in work
    if (can.most_images) info.least_images = std::min(info.least_images, can.most_images);
    info.format = format_.format;
    info.colours = format_.colours;
    info.size = size;
    info.usage = kUseCopyTarget;
    info.turn = can.turn;
    info.alpha = can.alphas & 1 ? 1 : can.alphas & (~can.alphas + 1);  // opaque, or the first that there is
    info.old = swapchain_;
    Swapchain made = 0;
    const int answer = vulkan_.CreateSwapchainKHR(device_, &info, nullptr, &made);
    drop_swapchain();
    if (answer) return fail("Vulkan cannot show anything in this window", answer);
    swapchain_ = made;
    size_ = size;
    shown_ = 0;
    stale_ = false;
    places_ = list_of<Image>([&](uint32_t* count, Image* list) { return vulkan_.GetSwapchainImagesKHR(device_, swapchain_, count, list); });
    if (places_.empty()) return fail("the window has no room for pictures");
    ready_.assign(places_.size(), 0);
    for (Semaphore& ready : ready_) {
        if (!make_semaphore(ready, false)) return false;
    }
    if (announced_) announce_again();  // a new one does not know it
    return true;
}

void HdrScreen::drop_swapchain() {
    for (const Semaphore ready : ready_) {
        if (ready) vulkan_.DestroySemaphore(device_, ready, nullptr);
    }
    ready_.clear();
    places_.clear();
    if (swapchain_) vulkan_.DestroySwapchainKHR(device_, swapchain_, nullptr);
    swapchain_ = 0;
}

bool HdrScreen::make_pictures() {
    while (opengl_.GetError()) {
    }  // what happened before is not meant
    next_ = 0;
    last_ = -1;
    return std::all_of(std::begin(pictures_), std::end(pictures_), [&](Shared& picture) { return share(picture); });
}

bool HdrScreen::share(Shared& picture) {
    const uint32_t format = ordinary_ ? kFormatRgba8 : kFormatRgb10;
    // Both sides have to mean the same layout in memory, so it is made for everything that OpenGL may do with it.
    constexpr uint32_t kUsage = kUseCopySource | kUseCopyTarget | kUseTexture | kUseCanvas;
    ExternalImageFormatInfo outside;
    outside.handle = kHandleFile;
    ImageFormatInfo question;
    question.next = &outside;
    question.format = format;
    question.usage = kUsage;
    ExternalImageFormatProperties shares;
    ImageFormatProperties properties;
    properties.next = &shares;
    if (vulkan_.GetPhysicalDeviceImageFormatProperties2(chip_, &question, &properties) || !(shares.features & kCanBeExported)) {
        return fail("Vulkan cannot share pictures of this kind");
    }
    ExternalMemoryImageCreateInfo external;
    external.handles = kHandleFile;
    ImageCreateInfo info;
    info.next = &external;
    info.format = format;
    info.size = {size_.width, size_.height, 1};
    info.usage = kUsage;
    if (const int answer = vulkan_.CreateImage(device_, &info, nullptr, &picture.image)) return fail("Vulkan cannot make a picture", answer);

    MemoryRequirements needs;
    vulkan_.GetImageMemoryRequirements(device_, picture.image, &needs);
    MemoryProperties memory;
    vulkan_.GetPhysicalDeviceMemoryProperties(chip_, &memory);
    uint32_t kind = 0;
    while (kind < memory.type_count && !((needs.types >> kind & 1) && (memory.types[kind].flags & kMemoryOfChip))) kind++;
    if (kind == memory.type_count) return fail("there is no memory for a shared picture");
    MemoryDedicatedAllocateInfo dedicated;  // some drivers write the layout beside memory that has only one picture in it, for the other side
    dedicated.image = picture.image;
    ExportMemoryAllocateInfo exported;
    exported.next = &dedicated;
    exported.handles = kHandleFile;
    MemoryAllocateInfo allocation;
    allocation.next = &exported;
    allocation.size = needs.size;
    allocation.memory_type = kind;
    if (const int answer = vulkan_.AllocateMemory(device_, &allocation, nullptr, &picture.memory)) return fail("there is not enough memory", answer);
    if (const int answer = vulkan_.BindImageMemory(device_, picture.image, picture.memory, 0)) return fail("the memory does not fit", answer);

    // OpenGL closes each of these files, unless it cannot take it.
    MemoryGetFdInfo get;
    get.memory = picture.memory;
    get.handle = kHandleFile;
    int file = -1;
    if (const int answer = vulkan_.GetMemoryFdKHR(device_, &get, &file)) return fail("Vulkan does not give its memory away", answer);
    constexpr int kYes = 1;
    opengl_.CreateMemoryObjectsEXT(1, &picture.gl_memory);
    opengl_.MemoryObjectParameterivEXT(picture.gl_memory, shared_gl::kDedicated, &kYes);
    opengl_.ImportMemoryFdEXT(picture.gl_memory, needs.size, shared_gl::kFile, file);
    opengl_.GenTextures(1, &picture.texture);
    opengl_.BindTexture(shared_gl::kTexture2D, picture.texture);
    opengl_.TexParameteri(shared_gl::kTexture2D, shared_gl::kTiling, shared_gl::kOptimalTiling);
    opengl_.TexParameteri(shared_gl::kTexture2D, shared_gl::kMinFilter, shared_gl::kNearest);
    opengl_.TexParameteri(shared_gl::kTexture2D, shared_gl::kMagFilter, shared_gl::kNearest);
    opengl_.TexParameteri(shared_gl::kTexture2D, shared_gl::kWrapS, shared_gl::kClampToEdge);
    opengl_.TexParameteri(shared_gl::kTexture2D, shared_gl::kWrapT, shared_gl::kClampToEdge);
    opengl_.TexStorageMem2DEXT(shared_gl::kTexture2D, 1, ordinary_ ? shared_gl::kRgba8 : shared_gl::kRgb10, width(), height(), picture.gl_memory, 0);

    const auto share_semaphore = [&](Semaphore& semaphore, uint32_t& gl_semaphore) {
        if (!make_semaphore(semaphore, true)) return false;
        SemaphoreGetFdInfo ask;
        ask.semaphore = semaphore;
        ask.handle = kHandleFile;
        if (const int answer = vulkan_.GetSemaphoreFdKHR(device_, &ask, &file)) return fail("Vulkan does not give its semaphore away", answer);
        opengl_.GenSemaphoresEXT(1, &gl_semaphore);
        opengl_.ImportSemaphoreFdEXT(gl_semaphore, shared_gl::kFile, file);
        return true;
    };
    if (!share_semaphore(picture.drawn, picture.gl_drawn) || !share_semaphore(picture.copied, picture.gl_copied)) return false;
    if (const uint32_t error = opengl_.GetError()) return fail("OpenGL does not take Vulkan's memory", static_cast<int>(error));

    // These commands are always the same: OpenGL gets the picture back.
    CommandBufferBeginInfo begin;
    begin.flags = 4;  // may be on its way more than once
    ImageMemoryBarrier barrier;
    barrier.access_before = kReads;
    barrier.layout_before = barrier.layout_after = kLayoutCopySource;
    barrier.family_before = family_;
    barrier.family_after = kOutsideFamily;
    barrier.image = picture.image;
    vulkan_.BeginCommandBuffer(picture.give_back, &begin);
    vulkan_.CmdPipelineBarrier(picture.give_back, kStageCopy, kStageBottom, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    const int answer = vulkan_.EndCommandBuffer(picture.give_back);
    return answer ? fail("Vulkan takes no commands", answer) : true;
}

void HdrScreen::drop_pictures() {
    for (Shared& picture : pictures_) {
        if (picture.texture) opengl_.DeleteTextures(1, &picture.texture);
        if (picture.gl_memory) opengl_.DeleteMemoryObjectsEXT(1, &picture.gl_memory);
        for (const uint32_t semaphore : {picture.gl_drawn, picture.gl_copied}) {
            if (semaphore) opengl_.DeleteSemaphoresEXT(1, &semaphore);
        }
        for (const Semaphore semaphore : {picture.drawn, picture.copied}) {
            if (semaphore) vulkan_.DestroySemaphore(device_, semaphore, nullptr);
        }
        if (picture.image) vulkan_.DestroyImage(device_, picture.image, nullptr);
        if (picture.memory) vulkan_.FreeMemory(device_, picture.memory, nullptr);
        const CommandBuffer give_back = picture.give_back;
        picture = {};
        picture.give_back = give_back;
    }
    last_ = -1;
}

}  // namespace beyond
