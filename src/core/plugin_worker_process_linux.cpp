#include "core/plugin_worker_process.hpp"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#include <fcntl.h>
#include <spawn.h>
#include <sys/mman.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <sys/param.h>
#endif
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace nvj::worker {

namespace {

#ifdef __APPLE__
constexpr int kSendFlags = 0;
#else
constexpr int kSendFlags = MSG_NOSIGNAL;
#endif

constexpr int kChannelFd = 3;
constexpr int kSharedFd = 4;
constexpr int kFirstFreeFd = 5;
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
constexpr bool kLimitsAddressSpace = false;
#else
constexpr bool kLimitsAddressSpace = true;
#endif
#ifdef __APPLE__
constexpr int kMemoryLimitExit = 86;
#endif
constexpr int kParkedFdBase = 10;

bool sendAll(int fd, const uint8_t* data, size_t size) {
    size_t done = 0;
    while (done < size) {
        const ssize_t sent = ::send(fd, data + done, size - done, kSendFlags);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (sent == 0) {
            return false;
        }
        done += static_cast<size_t>(sent);
    }
    return true;
}

long receiveSome(int fd, uint8_t* data, size_t size) {
    while (true) {
        const ssize_t got = ::recv(fd, data, size, 0);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        return static_cast<long>(got);
    }
}

std::string describeStatus(int status) {
    if (WIFEXITED(status)) {
#ifdef __APPLE__
        if (WEXITSTATUS(status) == kMemoryLimitExit) {
            return "was ended because it went over its memory limit";
        }
#endif
        return "ended with exit code " + std::to_string(WEXITSTATUS(status));
    }
    if (WIFSIGNALED(status)) {
        const int number = WTERMSIG(status);
        const char* name = ::strsignal(number);
        return "was stopped by signal " + std::to_string(number) + (name != nullptr ? std::string(" (") + name + ")" : std::string());
    }
    return "ended";
}

class LinuxProcess : public NativeProcess {
public:
    ~LinuxProcess() override {
        terminate();
        reap(true, 5.0);
        if (map_ != nullptr) {
            ::munmap(map_, mapBytes_);
        }
        if (socket_ >= 0) {
            ::close(socket_);
        }
    }

    bool write(const uint8_t* data, size_t size) override { return sendAll(socket_, data, size); }

    long read(uint8_t* data, size_t size) override { return receiveSome(socket_, data, size); }

    void terminate() override {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!reaped_ && child_ > 0) {
                ::kill(child_, SIGKILL);
            }
        }
        if (socket_ >= 0) {
            ::shutdown(socket_, SHUT_RDWR);
        }
    }

    bool waitExit(double seconds, std::string& text) override {
        if (!reap(false, seconds)) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        text = describeStatus(status_);
        return true;
    }

    uint8_t* shared() override { return map_; }
    size_t sharedBytes() const override { return mapBytes_; }
    uint32_t pid() const override { return static_cast<uint32_t>(child_); }

    int socket_ = -1;
    uint8_t* map_ = nullptr;
    size_t mapBytes_ = 0;
    pid_t child_ = -1;

private:
    bool reap(bool force, double seconds) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds));
        while (true) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (reaped_ || child_ <= 0) {
                    return true;
                }
                int status = 0;
                const pid_t result = ::waitpid(child_, &status, WNOHANG);
                if (result == child_) {
                    reaped_ = true;
                    status_ = status;
                    return true;
                }
                if (result < 0 && errno != EINTR) {
                    reaped_ = true;
                    status_ = 0;
                    return true;
                }
                if (force) {
                    ::kill(child_, SIGKILL);
                }
            }
            if (std::chrono::steady_clock::now() >= end) {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    std::mutex mutex_;
    bool reaped_ = false;
    int status_ = 0;
};

int parkFd(int fd) {
    return ::fcntl(fd, F_DUPFD_CLOEXEC, kParkedFdBase);
}

class LinuxEndpoint : public Endpoint {
public:
    ~LinuxEndpoint() override {
        if (map_ != nullptr) {
            ::munmap(map_, mapBytes_);
        }
    }

    long read(uint8_t* data, size_t size) override { return receiveSome(kChannelFd, data, size); }
    bool write(const uint8_t* data, size_t size) override { return sendAll(kChannelFd, data, size); }
    uint8_t* shared() override { return map_; }
    size_t sharedBytes() const override { return mapBytes_; }

    uint8_t* map_ = nullptr;
    size_t mapBytes_ = 0;
};

bool numberArgument(const char* text, unsigned long long& out) {
    if (text == nullptr || *text == '\0') {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const unsigned long long value = std::strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') {
        return false;
    }
    out = value;
    return true;
}

}

bool workerSupported() {
    return true;
}

std::filesystem::path currentExecutablePath() {
#ifdef __APPLE__
    char buffer[MAXPATHLEN];
    uint32_t size = sizeof(buffer);
    if (_NSGetExecutablePath(buffer, &size) != 0) {
        return std::filesystem::path();
    }
    char resolved[MAXPATHLEN];
    if (::realpath(buffer, resolved) == nullptr) {
        return std::filesystem::path(buffer);
    }
    return std::filesystem::path(resolved);
#else
    std::error_code error;
    const std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", error);
    return error ? std::filesystem::path() : path;
#endif
}

namespace {

char** processEnvironment() {
#ifdef __APPLE__
    return *_NSGetEnviron();
#else
    return environ;
#endif
}

bool markCloseOnExec(int fd) {
    const int flags = ::fcntl(fd, F_GETFD);
    return flags >= 0 && ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) == 0;
}

int makeSocketPair(int pair[2]) {
#ifdef __APPLE__
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0) {
        return -1;
    }
    const int on = 1;
    for (int i = 0; i < 2; ++i) {
        markCloseOnExec(pair[i]);
        ::setsockopt(pair[i], SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
    }
    return 0;
#else
    return ::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair);
#endif
}

int makeSharedMemory() {
#ifdef __APPLE__
    for (int attempt = 0; attempt < 16; ++attempt) {
        const std::string name = "/nvj-w" + std::to_string(::getpid()) + "-" + std::to_string(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count() & 0xffffff)) + "-" + std::to_string(attempt);
        const int fd = ::shm_open(name.c_str(), O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd >= 0) {
            ::shm_unlink(name.c_str());
            markCloseOnExec(fd);
            return fd;
        }
        if (errno != EEXIST) {
            return -1;
        }
    }
    return -1;
#else
    return ::memfd_create("nyrexvj-plugin-worker", MFD_CLOEXEC);
#endif
}

}

std::unique_ptr<NativeProcess> spawnNative(const SpawnOptions& options, std::string& error) {
    if (options.executable.empty()) {
        error = "the program path for the plugin process is not known";
        return nullptr;
    }
    std::error_code fileError;
    if (!std::filesystem::exists(options.executable, fileError)) {
        error = "the program for the plugin process was not found";
        return nullptr;
    }

    int pair[2] = {-1, -1};
    if (makeSocketPair(pair) != 0) {
        error = std::string("the channel to the plugin process could not be created: ") + std::strerror(errno);
        return nullptr;
    }
    int shm = makeSharedMemory();
    if (shm < 0) {
        error = std::string("the shared memory could not be created: ") + std::strerror(errno);
        ::close(pair[0]);
        ::close(pair[1]);
        return nullptr;
    }
    if (options.sharedBytes > 0 && ::ftruncate(shm, static_cast<off_t>(options.sharedBytes)) != 0) {
        error = std::string("the shared memory could not be sized: ") + std::strerror(errno);
        ::close(pair[0]);
        ::close(pair[1]);
        ::close(shm);
        return nullptr;
    }
    void* mapped = nullptr;
    if (options.sharedBytes > 0) {
        mapped = ::mmap(nullptr, options.sharedBytes, PROT_READ | PROT_WRITE, MAP_SHARED, shm, 0);
        if (mapped == MAP_FAILED) {
            error = std::string("the shared memory could not be mapped: ") + std::strerror(errno);
            ::close(pair[0]);
            ::close(pair[1]);
            ::close(shm);
            return nullptr;
        }
    }
    const int parkedChannel = parkFd(pair[1]);
    const int parkedShared = parkFd(shm);
    auto cleanup = [&]() {
        if (parkedChannel >= 0) {
            ::close(parkedChannel);
        }
        if (parkedShared >= 0) {
            ::close(parkedShared);
        }
        ::close(pair[1]);
        ::close(shm);
    };
    if (parkedChannel < 0 || parkedShared < 0) {
        error = "the plugin process could not be prepared";
        cleanup();
        ::close(pair[0]);
        if (mapped != nullptr) {
            ::munmap(mapped, options.sharedBytes);
        }
        return nullptr;
    }

    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;
    ::posix_spawn_file_actions_init(&actions);
    ::posix_spawnattr_init(&attributes);
    ::posix_spawn_file_actions_adddup2(&actions, parkedChannel, kChannelFd);
    ::posix_spawn_file_actions_adddup2(&actions, parkedShared, kSharedFd);
    ::posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    ::posix_spawn_file_actions_adddup2(&actions, 2, 1);
    sigset_t empty;
    sigemptyset(&empty);
    ::posix_spawnattr_setsigmask(&attributes, &empty);
#ifdef __APPLE__
    ::posix_spawn_file_actions_addinherit_np(&actions, 2);
    ::posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_CLOEXEC_DEFAULT);
#else
    ::posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
#endif

    const std::string program = options.executable.string();
    const std::string protocol = std::to_string(options.protocol);
    const std::string memory = std::to_string(options.memoryMiB);
    const std::string shared = std::to_string(options.sharedBytes);
    std::vector<char*> arguments;
    arguments.push_back(const_cast<char*>(program.c_str()));
    arguments.push_back(const_cast<char*>("--plugin-worker"));
    arguments.push_back(const_cast<char*>("--protocol"));
    arguments.push_back(const_cast<char*>(protocol.c_str()));
    arguments.push_back(const_cast<char*>("--memory"));
    arguments.push_back(const_cast<char*>(memory.c_str()));
    arguments.push_back(const_cast<char*>("--shared"));
    arguments.push_back(const_cast<char*>(shared.c_str()));
    arguments.push_back(nullptr);

    pid_t child = -1;
    const int result = ::posix_spawn(&child, program.c_str(), &actions, &attributes, arguments.data(), processEnvironment());
    ::posix_spawn_file_actions_destroy(&actions);
    ::posix_spawnattr_destroy(&attributes);
    cleanup();
    if (result != 0) {
        error = std::string("the plugin process could not be started: ") + std::strerror(result);
        ::close(pair[0]);
        if (mapped != nullptr) {
            ::munmap(mapped, options.sharedBytes);
        }
        return nullptr;
    }

    std::unique_ptr<LinuxProcess> process(new LinuxProcess());
    process->socket_ = pair[0];
    process->map_ = static_cast<uint8_t*>(mapped);
    process->mapBytes_ = options.sharedBytes;
    process->child_ = child;
    return process;
}

std::unique_ptr<Endpoint> openEndpoint(int argc, char** argv, WorkerArguments& arguments) {
    arguments = WorkerArguments();
    unsigned long long protocol = 0;
    unsigned long long memory = 0;
    unsigned long long shared = 0;
    bool haveProtocol = false;
    bool haveMemory = false;
    bool haveShared = false;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string name = argv[i];
        if (name == "--protocol") {
            haveProtocol = numberArgument(argv[i + 1], protocol);
        } else if (name == "--memory") {
            haveMemory = numberArgument(argv[i + 1], memory);
        } else if (name == "--shared") {
            haveShared = numberArgument(argv[i + 1], shared);
        }
    }
    if (!haveProtocol || !haveMemory || !haveShared || protocol > 0xFFFFu || memory > 65536u || shared > (256ull << 20)) {
        return nullptr;
    }
    struct stat channelInfo;
    if (::fstat(kChannelFd, &channelInfo) != 0 || !S_ISSOCK(channelInfo.st_mode)) {
        return nullptr;
    }
    std::unique_ptr<LinuxEndpoint> endpoint(new LinuxEndpoint());
    if (shared > 0) {
        struct stat sharedInfo;
        if (::fstat(kSharedFd, &sharedInfo) != 0 || static_cast<unsigned long long>(sharedInfo.st_size) < shared) {
            return nullptr;
        }
        void* mapped = ::mmap(nullptr, static_cast<size_t>(shared), PROT_READ | PROT_WRITE, MAP_SHARED, kSharedFd, 0);
        if (mapped == MAP_FAILED) {
            return nullptr;
        }
        endpoint->map_ = static_cast<uint8_t*>(mapped);
        endpoint->mapBytes_ = static_cast<size_t>(shared);
    }
    arguments.valid = true;
    arguments.protocol = static_cast<uint16_t>(protocol);
    arguments.memoryMiB = static_cast<uint32_t>(memory);
    arguments.sharedBytes = static_cast<size_t>(shared);
    return endpoint;
}

void prepareWorkerProcess(const WorkerArguments& arguments) {
#ifdef __linux__
    ::prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
    ::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
#endif
    struct rlimit core;
    core.rlim_cur = 0;
    core.rlim_max = 0;
    ::setrlimit(RLIMIT_CORE, &core);
    if (kLimitsAddressSpace && arguments.memoryMiB > 0) {
        struct rlimit space;
        space.rlim_cur = static_cast<rlim_t>(arguments.memoryMiB) * 1024u * 1024u;
        space.rlim_max = space.rlim_cur;
        ::setrlimit(RLIMIT_AS, &space);
#ifdef __APPLE__
        const uint64_t allowed = space.rlim_cur;
        std::thread([allowed]() {
            while (true) {
                task_vm_info_data_t info{};
                mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
                if (::task_info(::mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS && info.phys_footprint > allowed) {
                    ::_exit(kMemoryLimitExit);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }).detach();
#endif
    }
    ::signal(SIGPIPE, SIG_IGN);
    long limit = ::sysconf(_SC_OPEN_MAX);
    if (limit < 0 || limit > 65536) {
        limit = 65536;
    }
    for (int fd = kFirstFreeFd; fd < limit; ++fd) {
        ::close(fd);
    }
    const pid_t parent = ::getppid();
    std::thread([parent]() {
        while (true) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            if (::getppid() != parent) {
                ::_exit(3);
            }
        }
    }).detach();
}

}
