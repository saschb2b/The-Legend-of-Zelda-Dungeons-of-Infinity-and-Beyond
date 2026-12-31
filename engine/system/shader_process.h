// Copies of this executable with one private pipe each. Closing the job also ends an unresponsive copy.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace beyond {

bool shader_answer(uintptr_t pipe, uint8_t value);

// One zero-filled integer. The parent holds the mapping, each child takes its next index atomically.
class ShaderQueue {
public:
    ShaderQueue() = default;
    ~ShaderQueue();
    ShaderQueue(const ShaderQueue&) = delete;
    ShaderQueue& operator=(const ShaderQueue&) = delete;
    bool create();
    bool join(uintptr_t handle);
    unsigned next();
    uintptr_t handle() const { return handle_; }

private:
    uintptr_t handle_ = 0;
#if (defined(_WIN64) && !defined(BEYOND_XBOX)) || (defined(__linux__) && !defined(__ANDROID__))  // the others start no copies, and their compiler wants every member used
    void* counter_ = nullptr;
#endif
};

class ShaderProcess {
public:
    ShaderProcess() = default;
    ~ShaderProcess();
    ShaderProcess(const ShaderProcess&) = delete;
    ShaderProcess& operator=(const ShaderProcess&) = delete;

    bool start(const std::string& program, const ShaderQueue& queue, const std::vector<std::string>& arguments);
    enum State { kBusy, kEnded, kFailed };
    // Never waits for a pipe or a process. Only a zero exit code is kEnded.
    State read(std::vector<uint8_t>& answers);

private:
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    void *job_ = nullptr, *process_ = nullptr, *pipe_ = nullptr;
#elif defined(__linux__) && !defined(__ANDROID__)
    int process_ = -1, pipe_ = -1;
#endif
};

}  // namespace beyond
