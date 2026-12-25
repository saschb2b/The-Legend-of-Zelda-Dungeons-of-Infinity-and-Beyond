// The part of Vulkan that brings a picture to a display with HDR (hdr_screen.cpp), written from its public specification, https://docs.vulkan.org/spec.
// Nothing of Vulkan has to be installed to build the engine, and nothing is linked: its library is opened by name while the program runs.
//
// Structures and functions have the specification's names without their "Vk" and "vk", the fields are the same ones in the same order with
// names in our way of writing. `type` says which structure it is and `next` leads to one that adds something, both as Vulkan wants them.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace beyond {
namespace vulkan {

// Things that belong to Vulkan. The first ones are addresses, all others numbers of 64 bits.
using Instance = struct InstanceThing*;
using PhysicalDevice = struct PhysicalDeviceThing*;
using Device = struct DeviceThing*;
using Queue = struct QueueThing*;
using CommandBuffer = struct CommandBufferThing*;
using Surface = uint64_t;
using Swapchain = uint64_t;
using Image = uint64_t;
using Memory = uint64_t;
using Semaphore = uint64_t;
using Fence = uint64_t;
using CommandPool = uint64_t;
using QueryPool = uint64_t;

// Answers of functions. Everything below 0 is an error.
constexpr int kSuccess = 0, kNotReady = 1, kTimeout = 2, kIncomplete = 5, kSuboptimal = 1000001003, kOutOfDate = -1000001004;

constexpr uint32_t kVersion11 = 1u << 22 | 1u << 12;  // 1.1
constexpr uint32_t kFormatBgra8 = 44, kFormatRgba8 = 37;
constexpr uint32_t kFormatRgb10 = 64, kFormatBgr10 = 58;  // A2B10G10R10 and A2R10G10B10: the first has red in the lowest bits
constexpr uint32_t kColoursOrdinary = 0, kColoursHdr10 = 1000104008;
constexpr uint32_t kLayoutUndefined = 0, kLayoutCopySource = 6, kLayoutCopyTarget = 7, kLayoutPresent = 1000001002;
constexpr uint32_t kUseCopySource = 1, kUseCopyTarget = 2, kUseTexture = 4, kUseCanvas = 16;      // of images
constexpr uint32_t kReads = 0x800, kWrites = 0x1000;                                              // a copy does
constexpr uint32_t kStageTop = 1, kStageCopy = 0x1000, kStageBottom = 0x2000, kStageAll = 0x10000;
constexpr uint32_t kColourPart = 1, kGraphicsQueue = 1, kMemoryOfChip = 1, kWayFifo = 2;
constexpr uint32_t kHandleFile = 1;     // memory and semaphores are given to others as file descriptors that say nothing more
constexpr uint32_t kCanBeExported = 2;
constexpr uint32_t kNoFamily = ~0u, kOutsideFamily = ~1u;  // no queue in particular, and what is not Vulkan

struct ExtensionProperties {
    char name[256];
    uint32_t version;
};

struct ApplicationInfo {
    uint32_t type = 0;
    const void* next = nullptr;
    const char* name = nullptr;
    uint32_t version = 0;
    const char* engine = nullptr;
    uint32_t engine_version = 0;
    uint32_t api_version = 0;
};

struct InstanceCreateInfo {
    uint32_t type = 1;
    const void* next = nullptr;
    uint32_t flags = 0;
    const ApplicationInfo* application = nullptr;
    uint32_t layer_count = 0;
    const char* const* layers = nullptr;
    uint32_t extension_count = 0;
    const char* const* extensions = nullptr;
};

struct XlibSurfaceCreateInfo {
    uint32_t type = 1000004000;
    const void* next = nullptr;
    uint32_t flags = 0;
    void* display = nullptr;
    unsigned long window = 0;
};

struct WaylandSurfaceCreateInfo {
    uint32_t type = 1000006000;
    const void* next = nullptr;
    uint32_t flags = 0;
    void* display = nullptr;
    void* surface = nullptr;
};

struct PhysicalDeviceIdProperties {
    uint32_t type = 1000071004;
    void* next = nullptr;
    uint8_t device[16] = {};
    uint8_t driver[16] = {};
    uint8_t windows_id[8] = {};
    uint32_t windows_nodes = 0;
    uint32_t windows_id_valid = 0;
};

struct PhysicalDeviceProperties {
    uint32_t type = 1000059001;
    void* next = nullptr;
    uint32_t api_version = 0;
    uint32_t driver_version = 0;
    uint32_t vendor = 0;
    uint32_t device = 0;
    uint32_t kind = 0;
    char name[256] = {};
    uint8_t cache_id[16] = {};
    alignas(8) uint8_t limits[504] = {};  // more than a hundred numbers. Only period() looks into them
    uint32_t sparse[5] = {};

    // How many nanoseconds one step of a time stamp takes. 0 on systems with 32 bits, where that number is somewhere else.
    float period() const {
        float nanoseconds = 0;
        if (sizeof(void*) == 8) std::memcpy(&nanoseconds, limits + 424, sizeof nanoseconds);
        return nanoseconds;
    }
};

struct Extent2D {
    uint32_t width, height;
};
struct Extent3D {
    uint32_t width, height, depth;
};
struct Offset3D {
    int32_t x, y, z;
};

struct QueueFamilyProperties {
    uint32_t flags;
    uint32_t count;
    uint32_t time_bits;
    Extent3D granularity;
};

struct MemoryProperties {
    uint32_t type_count;
    struct {
        uint32_t flags, heap;
    } types[32];
    uint32_t heap_count;
    struct {
        uint64_t size;
        uint32_t flags;
    } heaps[16];
};

struct PresentIdFeatures {
    uint32_t type = 1000294001;
    void* next = nullptr;
    uint32_t present_id = 0;
};

struct PresentWaitFeatures {
    uint32_t type = 1000248000;
    void* next = nullptr;
    uint32_t present_wait = 0;
};

struct PhysicalDeviceFeatures {
    uint32_t type = 1000059000;
    void* next = nullptr;
    uint32_t features[55] = {};
};

struct ExternalImageFormatInfo {
    uint32_t type = 1000071000;
    const void* next = nullptr;
    uint32_t handle = 0;
};

struct ImageFormatInfo {
    uint32_t type = 1000059004;
    const void* next = nullptr;
    uint32_t format = 0;
    uint32_t kind = 1;    // a picture with width and height
    uint32_t tiling = 0;  // in the order that suits the chip
    uint32_t usage = 0;
    uint32_t flags = 0;
};

struct ExternalImageFormatProperties {
    uint32_t type = 1000071001;
    void* next = nullptr;
    uint32_t features = 0;
    uint32_t from_imported = 0;
    uint32_t compatible = 0;
};

struct ImageFormatProperties {
    uint32_t type = 1000059003;
    void* next = nullptr;
    Extent3D largest = {};
    uint32_t levels = 0;
    uint32_t layers = 0;
    uint32_t samples = 0;
    uint64_t most_bytes = 0;
};

struct DeviceQueueCreateInfo {
    uint32_t type = 2;
    const void* next = nullptr;
    uint32_t flags = 0;
    uint32_t family = 0;
    uint32_t count = 0;
    const float* priorities = nullptr;
};

struct DeviceCreateInfo {
    uint32_t type = 3;
    const void* next = nullptr;
    uint32_t flags = 0;
    uint32_t queue_count = 0;
    const DeviceQueueCreateInfo* queues = nullptr;
    uint32_t layer_count = 0;
    const char* const* layers = nullptr;
    uint32_t extension_count = 0;
    const char* const* extensions = nullptr;
    const void* features = nullptr;
};

struct ExternalMemoryImageCreateInfo {
    uint32_t type = 1000072001;
    const void* next = nullptr;
    uint32_t handles = 0;
};

struct ImageCreateInfo {
    uint32_t type = 14;
    const void* next = nullptr;
    uint32_t flags = 0;
    uint32_t kind = 1;
    uint32_t format = 0;
    Extent3D size = {};
    uint32_t levels = 1;
    uint32_t layers = 1;
    uint32_t samples = 1;
    uint32_t tiling = 0;
    uint32_t usage = 0;
    uint32_t sharing = 0;
    uint32_t family_count = 0;
    const uint32_t* families = nullptr;
    uint32_t layout = kLayoutUndefined;
};

struct MemoryRequirements {
    uint64_t size, alignment;
    uint32_t types;
};

struct MemoryDedicatedAllocateInfo {
    uint32_t type = 1000127001;
    const void* next = nullptr;
    Image image = 0;
    uint64_t buffer = 0;
};

struct ExportMemoryAllocateInfo {
    uint32_t type = 1000072002;
    const void* next = nullptr;
    uint32_t handles = 0;
};

struct MemoryAllocateInfo {
    uint32_t type = 5;
    const void* next = nullptr;
    uint64_t size = 0;
    uint32_t memory_type = 0;
};

struct MemoryGetFdInfo {
    uint32_t type = 1000074002;
    const void* next = nullptr;
    Memory memory = 0;
    uint32_t handle = 0;
};

struct ExportSemaphoreCreateInfo {
    uint32_t type = 1000077000;
    const void* next = nullptr;
    uint32_t handles = 0;
};

struct SemaphoreCreateInfo {
    uint32_t type = 9;
    const void* next = nullptr;
    uint32_t flags = 0;
};

struct SemaphoreGetFdInfo {
    uint32_t type = 1000079001;
    const void* next = nullptr;
    Semaphore semaphore = 0;
    uint32_t handle = 0;
};

struct FenceCreateInfo {
    uint32_t type = 8;
    const void* next = nullptr;
    uint32_t flags = 0;  // 1: signalled from the beginning
};

struct QueryPoolCreateInfo {
    uint32_t type = 11;
    const void* next = nullptr;
    uint32_t flags = 0;
    uint32_t kind = 2;  // time stamps
    uint32_t count = 0;
    uint32_t statistics = 0;
};

struct CommandPoolCreateInfo {
    uint32_t type = 39;
    const void* next = nullptr;
    uint32_t flags = 2;  // each buffer of commands may be written again
    uint32_t family = 0;
};

struct CommandBufferAllocateInfo {
    uint32_t type = 40;
    const void* next = nullptr;
    CommandPool pool = 0;
    uint32_t level = 0;
    uint32_t count = 0;
};

struct CommandBufferBeginInfo {
    uint32_t type = 42;
    const void* next = nullptr;
    uint32_t flags = 1;  // given to the chip once
    const void* inherits = nullptr;
};

struct ImageRange {
    uint32_t part = kColourPart, level = 0, levels = 1, layer = 0, layers = 1;
};
struct ImageLayers {
    uint32_t part = kColourPart, level = 0, layer = 0, layers = 1;
};

struct ImageMemoryBarrier {
    uint32_t type = 45;
    const void* next = nullptr;
    uint32_t access_before = 0;
    uint32_t access_after = 0;
    uint32_t layout_before = 0;
    uint32_t layout_after = 0;
    uint32_t family_before = kNoFamily;
    uint32_t family_after = kNoFamily;
    Image image = 0;
    ImageRange range;
};

struct ImageCopy {
    ImageLayers from;
    Offset3D from_place = {};
    ImageLayers to;
    Offset3D to_place = {};
    Extent3D size = {};
};

struct ImageBlit {
    ImageLayers from;
    Offset3D from_corners[2] = {};
    ImageLayers to;
    Offset3D to_corners[2] = {};
};

struct SubmitInfo {
    uint32_t type = 4;
    const void* next = nullptr;
    uint32_t wait_count = 0;
    const Semaphore* waits = nullptr;
    const uint32_t* wait_stages = nullptr;
    uint32_t buffer_count = 0;
    const CommandBuffer* buffers = nullptr;
    uint32_t signal_count = 0;
    const Semaphore* signals = nullptr;
};

struct SurfaceCapabilities {
    uint32_t least_images, most_images;  // no most if it is 0
    Extent2D size, smallest, largest;    // the first is ~0 where the swapchain decides
    uint32_t most_layers;
    uint32_t turns, turn;
    uint32_t alphas;
    uint32_t usage;
};

struct SurfaceFormat {
    uint32_t format, colours;
};

struct SwapchainCreateInfo {
    uint32_t type = 1000001000;
    const void* next = nullptr;
    uint32_t flags = 0;
    Surface surface = 0;
    uint32_t least_images = 0;
    uint32_t format = 0;
    uint32_t colours = 0;
    Extent2D size = {};
    uint32_t layers = 1;
    uint32_t usage = 0;
    uint32_t sharing = 0;
    uint32_t family_count = 0;
    const uint32_t* families = nullptr;
    uint32_t turn = 0;
    uint32_t alpha = 0;
    uint32_t way = kWayFifo;  // one after the other, each with the display's next refresh
    uint32_t clipped = 1;
    Swapchain old = 0;
};

struct PresentId {
    uint32_t type = 1000294000;
    const void* next = nullptr;
    uint32_t swapchain_count = 0;
    const uint64_t* ids = nullptr;
};

struct PresentInfo {
    uint32_t type = 1000001001;
    const void* next = nullptr;
    uint32_t wait_count = 0;
    const Semaphore* waits = nullptr;
    uint32_t swapchain_count = 0;
    const Swapchain* swapchains = nullptr;
    const uint32_t* images = nullptr;
    int* results = nullptr;
};

struct Chromaticity {
    float x, y;
};

struct HdrMetadata {
    uint32_t type = 1000105000;
    const void* next = nullptr;
    Chromaticity red = {}, green = {}, blue = {}, white = {};
    float brightest = 0;  // these in candelas for each square metre
    float darkest = 0;
    float brightest_content = 0;
    float brightest_mean = 0;
};

#if defined(_WIN32)
#define BEYOND_VULKAN_CALL __stdcall
#else
#define BEYOND_VULKAN_CALL
#endif

// clang-format off
// What can be asked for without an instance, with one, and with a device.
#define BEYOND_VULKAN_START(X) \
    X(int, CreateInstance, (const InstanceCreateInfo* info, const void* memory, Instance* instance)) \
    X(int, EnumerateInstanceExtensionProperties, (const char* layer, uint32_t* count, ExtensionProperties* extensions))
#define BEYOND_VULKAN_INSTANCE(X) \
    X(void, DestroyInstance, (Instance instance, const void* memory)) \
    X(int, EnumeratePhysicalDevices, (Instance instance, uint32_t* count, PhysicalDevice* devices)) \
    X(int, EnumerateDeviceExtensionProperties, (PhysicalDevice device, const char* layer, uint32_t* count, ExtensionProperties* extensions)) \
    X(void, GetPhysicalDeviceProperties2, (PhysicalDevice device, PhysicalDeviceProperties* properties)) \
    X(void, GetPhysicalDeviceFeatures2, (PhysicalDevice device, PhysicalDeviceFeatures* features)) \
    X(void, GetPhysicalDeviceQueueFamilyProperties, (PhysicalDevice device, uint32_t* count, QueueFamilyProperties* families)) \
    X(void, GetPhysicalDeviceMemoryProperties, (PhysicalDevice device, MemoryProperties* memory)) \
    X(int, GetPhysicalDeviceImageFormatProperties2, (PhysicalDevice device, const ImageFormatInfo* info, ImageFormatProperties* properties)) \
    X(int, GetPhysicalDeviceSurfaceSupportKHR, (PhysicalDevice device, uint32_t family, Surface surface, uint32_t* supported)) \
    X(int, GetPhysicalDeviceSurfaceCapabilitiesKHR, (PhysicalDevice device, Surface surface, SurfaceCapabilities* capabilities)) \
    X(int, GetPhysicalDeviceSurfaceFormatsKHR, (PhysicalDevice device, Surface surface, uint32_t* count, SurfaceFormat* formats)) \
    X(void, DestroySurfaceKHR, (Instance instance, Surface surface, const void* memory)) \
    X(int, CreateDevice, (PhysicalDevice device, const DeviceCreateInfo* info, const void* memory, Device* created)) \
    X(Function, GetDeviceProcAddr, (Device device, const char* name))
#define BEYOND_VULKAN_DEVICE(X) \
    X(void, DestroyDevice, (Device device, const void* memory)) \
    X(int, DeviceWaitIdle, (Device device)) \
    X(void, GetDeviceQueue, (Device device, uint32_t family, uint32_t number, Queue* queue)) \
    X(int, QueueSubmit, (Queue queue, uint32_t count, const SubmitInfo* submits, Fence fence)) \
    X(int, CreateImage, (Device device, const ImageCreateInfo* info, const void* memory, Image* image)) \
    X(void, DestroyImage, (Device device, Image image, const void* memory)) \
    X(void, GetImageMemoryRequirements, (Device device, Image image, MemoryRequirements* requirements)) \
    X(int, AllocateMemory, (Device device, const MemoryAllocateInfo* info, const void* memory, Memory* allocated)) \
    X(void, FreeMemory, (Device device, Memory freed, const void* memory)) \
    X(int, BindImageMemory, (Device device, Image image, Memory memory, uint64_t offset)) \
    X(int, GetMemoryFdKHR, (Device device, const MemoryGetFdInfo* info, int* file)) \
    X(int, CreateSemaphore, (Device device, const SemaphoreCreateInfo* info, const void* memory, Semaphore* semaphore)) \
    X(void, DestroySemaphore, (Device device, Semaphore semaphore, const void* memory)) \
    X(int, GetSemaphoreFdKHR, (Device device, const SemaphoreGetFdInfo* info, int* file)) \
    X(int, CreateFence, (Device device, const FenceCreateInfo* info, const void* memory, Fence* fence)) \
    X(void, DestroyFence, (Device device, Fence fence, const void* memory)) \
    X(int, WaitForFences, (Device device, uint32_t count, const Fence* fences, uint32_t all, uint64_t nanoseconds)) \
    X(int, ResetFences, (Device device, uint32_t count, const Fence* fences)) \
    X(int, CreateQueryPool, (Device device, const QueryPoolCreateInfo* info, const void* memory, QueryPool* pool)) \
    X(void, DestroyQueryPool, (Device device, QueryPool pool, const void* memory)) \
    X(int, GetQueryPoolResults, (Device device, QueryPool pool, uint32_t first, uint32_t count, size_t size, void* data, uint64_t stride, uint32_t flags)) \
    X(int, CreateCommandPool, (Device device, const CommandPoolCreateInfo* info, const void* memory, CommandPool* pool)) \
    X(void, DestroyCommandPool, (Device device, CommandPool pool, const void* memory)) \
    X(int, AllocateCommandBuffers, (Device device, const CommandBufferAllocateInfo* info, CommandBuffer* buffers)) \
    X(int, BeginCommandBuffer, (CommandBuffer buffer, const CommandBufferBeginInfo* info)) \
    X(int, EndCommandBuffer, (CommandBuffer buffer)) \
    X(void, CmdPipelineBarrier, (CommandBuffer buffer, uint32_t stages_before, uint32_t stages_after, uint32_t flags, uint32_t memory_count, \
        const void* memory_barriers, uint32_t buffer_count, const void* buffer_barriers, uint32_t image_count, const ImageMemoryBarrier* image_barriers)) \
    X(void, CmdCopyImage, (CommandBuffer buffer, Image from, uint32_t from_layout, Image to, uint32_t to_layout, uint32_t count, const ImageCopy* copies)) \
    X(void, CmdBlitImage, (CommandBuffer buffer, Image from, uint32_t from_layout, Image to, uint32_t to_layout, uint32_t count, const ImageBlit* blits, \
        uint32_t filter)) \
    X(void, CmdResetQueryPool, (CommandBuffer buffer, QueryPool pool, uint32_t first, uint32_t count)) \
    X(void, CmdWriteTimestamp, (CommandBuffer buffer, uint32_t stage, QueryPool pool, uint32_t number)) \
    X(int, CreateSwapchainKHR, (Device device, const SwapchainCreateInfo* info, const void* memory, Swapchain* swapchain)) \
    X(void, DestroySwapchainKHR, (Device device, Swapchain swapchain, const void* memory)) \
    X(int, GetSwapchainImagesKHR, (Device device, Swapchain swapchain, uint32_t* count, Image* images)) \
    X(int, AcquireNextImageKHR, (Device device, Swapchain swapchain, uint64_t nanoseconds, Semaphore semaphore, Fence fence, uint32_t* image)) \
    X(int, QueuePresentKHR, (Queue queue, const PresentInfo* info))
// clang-format on

using Function = void(BEYOND_VULKAN_CALL*)();

struct Functions {
    Function(BEYOND_VULKAN_CALL* GetInstanceProcAddr)(Instance instance, const char* name) = nullptr;
#define BEYOND_VULKAN_POINTER(result, name, arguments) result(BEYOND_VULKAN_CALL* name) arguments = nullptr;
    BEYOND_VULKAN_START(BEYOND_VULKAN_POINTER)
    BEYOND_VULKAN_INSTANCE(BEYOND_VULKAN_POINTER)
    BEYOND_VULKAN_DEVICE(BEYOND_VULKAN_POINTER)
#undef BEYOND_VULKAN_POINTER

    // Only there with their extensions.
    int(BEYOND_VULKAN_CALL* CreateXlibSurfaceKHR)(Instance, const XlibSurfaceCreateInfo* info, const void* memory, Surface* surface) = nullptr;
    int(BEYOND_VULKAN_CALL* CreateWaylandSurfaceKHR)(Instance, const WaylandSurfaceCreateInfo* info, const void* memory, Surface* surface) = nullptr;
    int(BEYOND_VULKAN_CALL* WaitForPresentKHR)(Device, Swapchain swapchain, uint64_t id, uint64_t nanoseconds) = nullptr;
    void(BEYOND_VULKAN_CALL* SetHdrMetadataEXT)(Device, uint32_t count, const Swapchain* swapchains, const HdrMetadata* metadata) = nullptr;
};

}  // namespace vulkan
}  // namespace beyond
