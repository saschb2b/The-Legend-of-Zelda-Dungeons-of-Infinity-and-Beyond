#include "system/shader_process.h"

#if defined(_WIN64) && !defined(BEYOND_XBOX)
#include <windows.h>

#include <filesystem>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace beyond {

#if defined(_WIN64) && !defined(BEYOND_XBOX)

bool ShaderQueue::create() {
    SECURITY_ATTRIBUTES security = {sizeof security, nullptr, TRUE};
    handle_ = reinterpret_cast<uintptr_t>(CreateFileMappingW(INVALID_HANDLE_VALUE, &security, PAGE_READWRITE, 0, sizeof(LONG), nullptr));
    return handle_ != 0;
}

bool ShaderQueue::join(uintptr_t handle) {
    counter_ = MapViewOfFile(reinterpret_cast<HANDLE>(handle), FILE_MAP_WRITE, 0, 0, sizeof(LONG));
    return counter_ != nullptr;
}

unsigned ShaderQueue::next() { return static_cast<unsigned>(InterlockedIncrement(static_cast<LONG*>(counter_)) - 1); }

ShaderQueue::~ShaderQueue() {
    if (counter_) UnmapViewOfFile(counter_);
    if (handle_) CloseHandle(reinterpret_cast<HANDLE>(handle_));
}

bool shader_answer(uintptr_t pipe, uint8_t value) {
    const HANDLE out = reinterpret_cast<HANDLE>(pipe);
    DWORD sent = 0;
    return GetFileType(out) == FILE_TYPE_PIPE && WriteFile(out, &value, 1, &sent, nullptr) && sent == 1;
}

ShaderProcess::~ShaderProcess() {
    if (job_) CloseHandle(job_);
    if (process_) CloseHandle(process_);
    if (pipe_) CloseHandle(pipe_);
}

bool ShaderProcess::start(const std::string& program, const ShaderQueue& queue, const std::vector<std::string>& arguments) {
    job_ = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof limits)) return false;

    const auto path = std::filesystem::u8path(program);
    std::wstring line = L"\"" + path.wstring() + L"\" --prepare-shaders ";
    // The numbers and a file name. A quote is not a character of a Windows file name.
    std::wstring tail;
    for (const auto& word : arguments) {
        if (word.find('"') != word.npos) return false;
        tail += L" \"" + std::filesystem::u8path(word).wstring() + L"\"";
    }

    // Only the writing end and the counter go across, never the log, another pipe or the lock on the saves.
    STARTUPINFOEXW how = {};
    how.StartupInfo.cb = sizeof how;
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<uint8_t> bytes(size);
    how.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes.data());
    if (!size || !InitializeProcThreadAttributeList(how.lpAttributeList, 1, 0, &size)) return false;
    SECURITY_ATTRIBUTES security = {sizeof security, nullptr, TRUE};
    HANDLE out = nullptr;
    PROCESS_INFORMATION child = {};
    bool started = false;
    if (CreatePipe(&pipe_, &out, &security, 0)) {
        HANDLE shared[] = {out, reinterpret_cast<HANDLE>(queue.handle())};
        line += std::to_wstring(reinterpret_cast<uintptr_t>(out)) + L" " + std::to_wstring(queue.handle()) + tail;
        const DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT;
        started = UpdateProcThreadAttribute(how.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, shared, sizeof shared, nullptr, nullptr) &&
                  CreateProcessW(path.c_str(), line.data(), nullptr, nullptr, TRUE, flags, nullptr, nullptr, &how.StartupInfo, &child);
        CloseHandle(out);
    }
    DeleteProcThreadAttributeList(how.lpAttributeList);
    if (!started) return false;
    process_ = child.hProcess;
    const bool ready = AssignProcessToJobObject(job_, process_) && ResumeThread(child.hThread) != static_cast<DWORD>(-1);
    CloseHandle(child.hThread);
    if (!ready) TerminateProcess(process_, 1);
    return ready;
}

ShaderProcess::State ShaderProcess::read(std::vector<uint8_t>& answers) {
    const DWORD state = WaitForSingleObject(process_, 0);
    DWORD left = 0;
    if (PeekNamedPipe(pipe_, nullptr, 0, nullptr, &left, nullptr)) {
        if (left > 512) return kFailed;
        if (left) {
            const size_t from = answers.size();
            answers.resize(from + left);
            DWORD got = 0;
            if (!ReadFile(pipe_, answers.data() + from, left, &got, nullptr) || got != left) return kFailed;
        }
    } else if (GetLastError() != ERROR_BROKEN_PIPE) return kFailed;
    if (state == WAIT_TIMEOUT) return kBusy;
    DWORD code = 1;
    return state == WAIT_OBJECT_0 && GetExitCodeProcess(process_, &code) && code == 0 ? kEnded : kFailed;
}

#elif defined(__linux__) && !defined(__ANDROID__)

// Only for the Mesa test. The program itself chooses this route on Windows alone.
bool ShaderQueue::create() {
    const int file = memfd_create("next shader", MFD_CLOEXEC);
    if (file < 0) return false;
    handle_ = static_cast<uintptr_t>(file);
    return ftruncate(file, sizeof(unsigned)) == 0;
}

bool ShaderQueue::join(uintptr_t handle) {
    const int file = static_cast<int>(handle);
    struct stat status = {};
    if (file < 3 || static_cast<uintptr_t>(file) != handle || fstat(file, &status) || status.st_size != sizeof(unsigned)) return false;
    counter_ = mmap(nullptr, sizeof(unsigned), PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    return counter_ != MAP_FAILED;
}

unsigned ShaderQueue::next() { return __atomic_fetch_add(static_cast<unsigned*>(counter_), 1u, __ATOMIC_RELAXED); }

ShaderQueue::~ShaderQueue() {
    if (counter_ && counter_ != MAP_FAILED) munmap(counter_, sizeof(unsigned));
    if (handle_) close(static_cast<int>(handle_));
}

bool shader_answer(uintptr_t pipe, uint8_t value) {
    struct stat status = {};
    const int out = static_cast<int>(pipe);
    return out > 2 && static_cast<uintptr_t>(out) == pipe && fstat(out, &status) == 0 && S_ISFIFO(status.st_mode) && write(out, &value, 1) == 1;
}

ShaderProcess::~ShaderProcess() {
    if (pipe_ >= 0) close(pipe_);
    if (process_ <= 0) return;
    kill(process_, SIGKILL);
    while (waitpid(process_, nullptr, 0) < 0 && errno == EINTR) {}
}

bool ShaderProcess::start(const std::string& program, const ShaderQueue& queue, const std::vector<std::string>& arguments) {
    std::vector<std::string> words = {program, "--prepare-shaders", "3", "4"};
    words.insert(words.end(), arguments.begin(), arguments.end());
    std::vector<char*> args;
    for (auto& word : words) args.push_back(word.data());
    args.push_back(nullptr);
    int pair[2];
    if (pipe2(pair, O_CLOEXEC) != 0) return false;
    pipe_ = pair[0];
    posix_spawn_file_actions_t actions;
    bool started = false;
    if (fcntl(pipe_, F_SETFL, O_NONBLOCK) == 0 && posix_spawn_file_actions_init(&actions) == 0) {
        pid_t child = -1;
        started = posix_spawn_file_actions_adddup2(&actions, static_cast<int>(queue.handle()), 4) == 0 &&
                  posix_spawn_file_actions_adddup2(&actions, pair[1], 3) == 0 &&
                  posix_spawn(&child, program.c_str(), &actions, nullptr, args.data(), environ) == 0;
        if (started) process_ = child;
        posix_spawn_file_actions_destroy(&actions);
    }
    close(pair[1]);
    return started;
}

ShaderProcess::State ShaderProcess::read(std::vector<uint8_t>& answers) {
    int status = 0;
    const int ended = waitpid(process_, &status, WNOHANG);
    if (ended == -1 && errno != EINTR) {
        process_ = -1;
        return kFailed;
    }
    if (ended > 0) process_ = -1;
    uint8_t bytes[512];
    ssize_t n;
    do n = ::read(pipe_, bytes, sizeof bytes); while (n < 0 && errno == EINTR);
    if (n > 0) answers.insert(answers.end(), bytes, bytes + n);
    else if (n < 0 && errno != EAGAIN) return kFailed;
    if (ended <= 0) return kBusy;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? kEnded : kFailed;
}

#else

ShaderQueue::~ShaderQueue() = default;
bool ShaderQueue::create() { return false; }
bool ShaderQueue::join(uintptr_t) { return false; }
unsigned ShaderQueue::next() { return 0; }

bool shader_answer(uintptr_t, uint8_t) { return false; }
ShaderProcess::~ShaderProcess() = default;
bool ShaderProcess::start(const std::string&, const ShaderQueue&, const std::vector<std::string>&) { return false; }
ShaderProcess::State ShaderProcess::read(std::vector<uint8_t>&) { return kFailed; }

#endif

}  // namespace beyond
