// The part of OpenGL that shares memory with Vulkan (GL_EXT_memory_object_fd, GL_EXT_semaphore_fd), and what else hdr_screen.h needs of it, with the
// numbers that go with them.
#pragma once

#include <cstdint>

namespace beyond {

struct SharedOpenGl {
    const uint8_t* (*GetString)(uint32_t what) = nullptr;
    uint32_t (*GetError)() = nullptr;
    void (*GetIntegerv)(uint32_t what, int* value) = nullptr;
    void (*GetUnsignedBytevEXT)(uint32_t what, uint8_t* bytes) = nullptr;
    void (*GetUnsignedBytei_vEXT)(uint32_t what, uint32_t number, uint8_t* bytes) = nullptr;
    void (*Flush)() = nullptr;
    void (*Finish)() = nullptr;
    void (*GenTextures)(int count, uint32_t* textures) = nullptr;
    void (*DeleteTextures)(int count, const uint32_t* textures) = nullptr;
    void (*BindTexture)(uint32_t target, uint32_t texture) = nullptr;
    void (*TexParameteri)(uint32_t target, uint32_t what, int value) = nullptr;
    void (*TexStorageMem2DEXT)(uint32_t target, int levels, uint32_t format, int width, int height, uint32_t memory, uint64_t offset) = nullptr;
    void (*CreateMemoryObjectsEXT)(int count, uint32_t* memories) = nullptr;
    void (*DeleteMemoryObjectsEXT)(int count, const uint32_t* memories) = nullptr;
    void (*MemoryObjectParameterivEXT)(uint32_t memory, uint32_t what, const int* value) = nullptr;
    void (*ImportMemoryFdEXT)(uint32_t memory, uint64_t size, uint32_t kind, int file) = nullptr;
    void (*GenSemaphoresEXT)(int count, uint32_t* semaphores) = nullptr;
    void (*DeleteSemaphoresEXT)(int count, const uint32_t* semaphores) = nullptr;
    void (*ImportSemaphoreFdEXT)(uint32_t semaphore, uint32_t kind, int file) = nullptr;
    void (*WaitSemaphoreEXT)(uint32_t semaphore, uint32_t buffer_count, const uint32_t* buffers, uint32_t texture_count, const uint32_t* textures,
                             const uint32_t* layouts) = nullptr;
    void (*SignalSemaphoreEXT)(uint32_t semaphore, uint32_t buffer_count, const uint32_t* buffers, uint32_t texture_count, const uint32_t* textures,
                               const uint32_t* layouts) = nullptr;

    // Looks for all of them in the present context. False if it cannot share memory.
    bool load();
};

namespace shared_gl {
constexpr uint32_t kTexture2D = 0x0DE1, kExtensions = 0x1F03, kRgba8 = 0x8058, kRgb10 = 0x8059;
constexpr uint32_t kMagFilter = 0x2800, kMinFilter = 0x2801, kWrapS = 0x2802, kWrapT = 0x2803;
constexpr int kNearest = 0x2600, kClampToEdge = 0x812F;
constexpr uint32_t kTiling = 0x9580, kDedicated = 0x9581, kFile = 0x9586, kLayoutCopySource = 0x9592;
constexpr int kOptimalTiling = 0x9584;
constexpr uint32_t kChips = 0x9596, kChipId = 0x9597, kDriverId = 0x9598;
}  // namespace shared_gl

}  // namespace beyond
