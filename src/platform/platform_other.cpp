#include "platform/platform.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <chrono>
#include <csignal>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <thread>
#include <sys/resource.h>
#include <sys/utsname.h>
#include <sys/types.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/syscall.h>
#endif

#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <sys/sysctl.h>
#endif

namespace nvj::platform {

#ifndef __APPLE__
unsigned long clipboardChangeCount() {
    return 0;
}

bool clipboardHasText() {
    return true;
}
#endif

#if !defined(__linux__) && !defined(__APPLE__)
bool updatesSupported() {
    return false;
}

bool httpGet(const std::string&, HttpResult& result, const ProgressFn&) {
    result = HttpResult{};
    result.error = "Updates are only available on Windows";
    return false;
}

bool httpDownload(const std::string&, const std::string&, unsigned long long, const DownloadProgressFn&, DownloadResult& result) {
    result = DownloadResult{};
    result.error = "Downloads are only available on Windows and Linux";
    return false;
}

std::string currentExePath() {
    std::error_code ec;
    std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", ec);
    return ec ? std::string() : path.string();
}

bool replaceExecutable(const std::string&, const std::vector<unsigned char>&, ReplaceMode& mode, std::string& error) {
    mode = ReplaceMode::InPlace;
    error = "Updates are only available on Windows";
    return false;
}

bool startDeferredUpdate(const std::string&, unsigned long, std::string& error) {
    error = "Updates are only available on Windows";
    return false;
}

void removeStaleFiles(const std::string&) {
}

bool handleUpdateHelper(int, char**, int&) {
    return false;
}

bool replaceSelf(const std::vector<unsigned char>&, std::string& error) {
    error = "Updates are only available on Windows";
    return false;
}

bool relaunchSelf() {
    return false;
}

void cleanupOldBinary() {
}

bool openUrl(const std::string&) {
    return false;
}

bool openFolder(const std::string&) {
    return false;
}

bool revealFile(const std::string&) {
    return false;
}

bool copyImageToClipboard(const std::vector<unsigned char>&, int, int, const std::string&) {
    return false;
}

bool readClipboardImage(ClipboardImage&) {
    return false;
}
#endif

#ifdef __APPLE__

namespace {

std::string sysctlText(const char* name) {
    size_t size = 0;
    if (sysctlbyname(name, nullptr, &size, nullptr, 0) != 0 || size == 0) {
        return std::string();
    }
    std::string text(size, '\0');
    if (sysctlbyname(name, text.data(), &size, nullptr, 0) != 0) {
        return std::string();
    }
    while (!text.empty() && text.back() == '\0') {
        text.pop_back();
    }
    return text;
}

}

size_t processMemoryBytes() {
    mach_task_basic_info_data_t info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS) {
        return 0;
    }
    return static_cast<size_t>(info.resident_size);
}

unsigned long long availableMemoryBytes() {
    vm_statistics64_data_t stats{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&stats), &count) != KERN_SUCCESS) {
        return 0;
    }
    vm_size_t pageSize = 0;
    if (host_page_size(mach_host_self(), &pageSize) != KERN_SUCCESS) {
        pageSize = static_cast<vm_size_t>(sysconf(_SC_PAGESIZE));
    }
    const unsigned long long pages = static_cast<unsigned long long>(stats.free_count) + stats.inactive_count + stats.purgeable_count;
    return pages * static_cast<unsigned long long>(pageSize);
}

#else

std::string pickPath(PickKind kind, const std::string& title, const std::string&, const std::string& patterns, const std::string&) {
    if (std::system("command -v zenity > /dev/null 2>&1") != 0) {
        return std::string();
    }
    std::string command = "zenity --file-selection";
    if (kind == PickKind::Folder) {
        command += " --directory";
    } else if (kind == PickKind::SaveFile) {
        command += " --save --confirm-overwrite";
    }
    std::string safeTitle;
    for (const char c : title) {
        if (c != '\'' && c != '\\') {
            safeTitle += c;
        }
    }
    command += " --title='" + safeTitle + "'";
    if (!patterns.empty() && kind != PickKind::Folder) {
        std::string safePatterns;
        for (const char c : patterns) {
            if (c == ';') {
                safePatterns += ' ';
            } else if (c != '\'' && c != '\\') {
                safePatterns += c;
            }
        }
        command += " --file-filter='" + safePatterns + "'";
    }
    command += " 2>/dev/null";
    FILE* pipe = popen(command.c_str(), "r");
    if (pipe == nullptr) {
        return std::string();
    }
    std::string chosen;
    char buffer[4096];
    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        chosen += buffer;
    }
    pclose(pipe);
    while (!chosen.empty() && (chosen.back() == '\n' || chosen.back() == '\r')) {
        chosen.pop_back();
    }
    return chosen;
}

#endif

bool gpuPreferenceSupported() {
    return false;
}

bool gpuPreferenceHigh() {
    return false;
}

bool setGpuPreferenceHigh(bool) {
    return false;
}

#ifndef __APPLE__
size_t processMemoryBytes() {
    std::ifstream in("/proc/self/statm");
    unsigned long long total = 0;
    unsigned long long resident = 0;
    if (!(in >> total >> resident)) {
        return 0;
    }
    return static_cast<size_t>(resident) * static_cast<size_t>(sysconf(_SC_PAGESIZE));
}

unsigned long long availableMemoryBytes() {
    std::ifstream in("/proc/meminfo");
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("MemAvailable:", 0) == 0) {
            unsigned long long kilobytes = 0;
            std::istringstream fields(line.substr(13));
            if (fields >> kilobytes) {
                return kilobytes * 1024ull;
            }
            return 0;
        }
    }
    return 0;
}
#endif

double processCpuSeconds() {
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        return 0.0;
    }
    const auto seconds = [](const timeval& value) { return static_cast<double>(value.tv_sec) + static_cast<double>(value.tv_usec) * 1.0e-6; };
    return seconds(usage.ru_utime) + seconds(usage.ru_stime);
}

SystemInfo systemInfo() {
    SystemInfo info;
    struct utsname name{};
    if (uname(&name) == 0) {
        info.os = name.sysname;
        info.osVersion = name.release;
        info.architecture = name.machine;
    }
    info.logicalCores = static_cast<int>(std::thread::hardware_concurrency());
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageSize = sysconf(_SC_PAGESIZE);
    if (pages > 0 && pageSize > 0) {
        info.memoryBytes = static_cast<unsigned long long>(pages) * static_cast<unsigned long long>(pageSize);
    }
#ifdef __APPLE__
    info.os = "macOS";
    const std::string product = sysctlText("kern.osproductversion");
    if (!product.empty()) {
        info.osVersion = product;
    }
    info.cpuName = sysctlText("machdep.cpu.brand_string");
    unsigned long long memory = 0;
    size_t memorySize = sizeof(memory);
    if (sysctlbyname("hw.memsize", &memory, &memorySize, nullptr, 0) == 0) {
        info.memoryBytes = memory;
    }
#endif
#ifdef __linux__
    std::ifstream cpu("/proc/cpuinfo");
    std::string line;
    while (std::getline(cpu, line)) {
        if (line.rfind("model name", 0) == 0) {
            const size_t colon = line.find(':');
            if (colon != std::string::npos) {
                size_t begin = colon + 1;
                while (begin < line.size() && (line[begin] == ' ' || line[begin] == '\t')) {
                    ++begin;
                }
                info.cpuName = line.substr(begin);
            }
            break;
        }
    }
#endif
    return info;
}

int processThreadCount() {
#ifdef __linux__
    std::error_code error;
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator("/proc/self/task", error)) {
        (void)entry;
        ++count;
    }
    return error ? 0 : count;
#elif defined(__APPLE__)
    thread_act_array_t threads = nullptr;
    mach_msg_type_number_t count = 0;
    if (task_threads(mach_task_self(), &threads, &count) != KERN_SUCCESS) {
        return 0;
    }
    for (mach_msg_type_number_t i = 0; i < count; ++i) {
        mach_port_deallocate(mach_task_self(), threads[i]);
    }
    vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(threads), sizeof(thread_act_t) * count);
    return static_cast<int>(count);
#else
    return 0;
#endif
}

int processHandleCount() {
#ifdef __linux__
    std::error_code error;
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator("/proc/self/fd", error)) {
        (void)entry;
        ++count;
    }
    return error ? 0 : count;
#else
    return 0;
#endif
}

void sleepPrecise(double seconds) {
    if (seconds <= 0.0) {
        return;
    }
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds));
#ifdef __APPLE__
    constexpr double kSpin = 0.001;
    if (seconds > kSpin) {
        static const mach_timebase_info_data_t timebase = [] {
            mach_timebase_info_data_t info{};
            mach_timebase_info(&info);
            return info;
        }();
        const double nanos = (seconds - kSpin) * 1.0e9;
        const uint64_t ticks = static_cast<uint64_t>(nanos * static_cast<double>(timebase.denom) / static_cast<double>(timebase.numer));
        mach_wait_until(mach_absolute_time() + ticks);
    }
#else
    constexpr double kSpin = 0.0001;
    if (seconds > kSpin) {
        std::this_thread::sleep_for(std::chrono::duration<double>(seconds - kSpin));
    }
#endif
    while (std::chrono::steady_clock::now() < end) {
        std::this_thread::yield();
    }
}

void watchModalLoop(void*, bool) {}

void setModalLoopTick(void*, const std::function<void()>&) {
}

void setCurrentThreadBackground(bool background) {
#ifdef __linux__
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), background ? 5 : 0);
#elif defined(__APPLE__)
    pthread_set_qos_class_self_np(background ? QOS_CLASS_UTILITY : QOS_CLASS_DEFAULT, 0);
#else
    (void)background;
#endif
}

bool flushToDisk(const std::filesystem::path& file) {
    const int descriptor = open(file.c_str(), O_WRONLY | O_CLOEXEC);
    if (descriptor < 0) {
        return false;
    }
    const bool done = fsync(descriptor) == 0;
    close(descriptor);
    return done;
}

unsigned long currentProcessId() {
    return static_cast<unsigned long>(getpid());
}

bool processAlive(unsigned long pid) {
    if (pid == 0) {
        return false;
    }
    return kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM;
}

bool setEnvironmentVariable(const char* name, const char* value) {
    if (name == nullptr || name[0] == '\0') {
        return false;
    }
    if (value == nullptr) {
        return ::unsetenv(name) == 0;
    }
    return ::setenv(name, value, 1) == 0;
}

bool secureRandomBytes(unsigned char* out, size_t size) {
    if (out == nullptr || size == 0) {
        return false;
    }
    const int descriptor = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) {
        return false;
    }
    size_t done = 0;
    while (done < size) {
        const ssize_t got = ::read(descriptor, out + done, size - done);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            ::close(descriptor);
            return false;
        }
        done += static_cast<size_t>(got);
    }
    ::close(descriptor);
    return true;
}

}
