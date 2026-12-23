#include "check.hpp"

#include "core/crash_handler.hpp"

#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

namespace fs = std::filesystem;

namespace {

constexpr const char* kFolderVariable = "NYREXVJ_CRASH_RESTART_TEST";
constexpr auto kPatience = std::chrono::seconds(15);

using Clock = std::chrono::steady_clock;

fs::path reportPath(const fs::path& folder, int run) {
    return folder / ("report " + std::to_string(run) + ".txt");
}

std::string readAll(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

void breakAccess() {
    volatile int* volatile nowhere = nullptr;
    *nowhere = 1;
}

void breakHeap() {
    std::thread([]() {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }).detach();
    void* first = std::malloc(4000);
    void* const behind = std::malloc(4000);
    void* volatile again = first;
    std::free(first);
    std::free(again);
    std::free(behind);
}

int crash(const std::string& self, const std::string& kind, int run) {
    const rlimit none{0, 0};
    setrlimit(RLIMIT_CORE, &none);
    const char* folder = std::getenv(kFolderVariable);
    if (folder == nullptr) {
        return 1;
    }
    nvj::installCrashHandler(reportPath(folder, run).string(), "1.2.3");
    nvj::setCrashRestart(self, 0, run + 1, run == 0);
    if (kind == "heap") {
        breakHeap();
    } else {
        breakAccess();
    }
    return 0;
}

bool endsInTime(const std::string& self, const std::string& kind) {
    const pid_t child = ::fork();
    if (child == 0) {
        ::execl(self.c_str(), self.c_str(), "--crash", kind.c_str(), static_cast<char*>(nullptr));
        ::_exit(127);
    }
    const Clock::time_point deadline = Clock::now() + kPatience;
    int status = 0;
    while (Clock::now() < deadline) {
        if (::waitpid(child, &status, WNOHANG) == child) {
            return WIFSIGNALED(status);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    ::kill(child, SIGKILL);
    ::waitpid(child, &status, 0);
    return false;
}

void testRestart(const std::string& self, const fs::path& folder, const std::string& kind) {
    fs::remove_all(folder);
    fs::create_directories(folder);
    ::setenv(kFolderVariable, folder.c_str(), 1);
    CHECK(endsInTime(self, kind));
    CHECK(readAll(reportPath(folder, 0)).find(kind == "heap" ? "reason: program aborted (SIGABRT)\n" : "reason: invalid memory access (SIGSEGV)\n") != std::string::npos);
    const Clock::time_point deadline = Clock::now() + kPatience;
    std::string second;
    while (second.find("time: ") == std::string::npos && Clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        second = readAll(reportPath(folder, 1));
    }
    CHECK(second.find("reason: invalid memory access (SIGSEGV)\n") != std::string::npos);
}

}

int main(int argc, char** argv) {
    const std::string self = fs::absolute(argv[0]).string();
    if (argc == 3 && std::string(argv[1]) == "--crash") {
        return crash(self, argv[2], 0);
    }
    if (argc > 1 && std::string(argv[1]) == "--after-crash") {
        return crash(self, "access", 1);
    }
    const fs::path folder = fs::temp_directory_path() / ("nyrexvj crash restart test " + std::to_string(::getpid()));
    testRestart(self, folder, "access");
#ifdef __GLIBC__
    testRestart(self, folder, "heap");
#endif
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return testing::finish();
}
