#include "check.hpp"

#include "core/crash_handler.hpp"
#include "core/redact.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/resource.h>
#endif

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

namespace fs = std::filesystem;

namespace {

volatile int gZero = 0;

using Call = int (*)(int);

int deeper(int depth, const std::string& kind) {
    if (depth > 0) {
        return deeper(depth - 1, kind) + gZero + 1;
    }
    if (kind == "access") {
        volatile int* volatile nowhere = nullptr;
        *nowhere = 1;
    } else if (kind == "call") {
        Call volatile nothing = nullptr;
        return nothing(gZero);
    } else if (kind == "abort") {
        std::abort();
    } else {
        throw std::runtime_error("crash report test");
    }
    return gZero;
}

int crash(const std::string& kind, const std::string& report) {
#ifdef _WIN32
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
#ifdef _MSC_VER
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
#else
    const rlimit none{0, 0};
    setrlimit(RLIMIT_CORE, &none);
#endif
    nvj::installCrashHandler(report, "1.2.3");
    nvj::crashMarkerEnter(nvj::crashMarkerAcquire("test.plugin"));
    if (kind == "thread") {
        std::thread([]() { deeper(3, "throw"); }).join();
        return 0;
    }
    return deeper(3, kind);
}

std::string readAll(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

std::vector<std::string> linesWith(const std::string& text, const std::string& prefix) {
    std::vector<std::string> found;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.rfind(prefix, 0) == 0) {
            found.push_back(line.substr(prefix.size()));
        }
    }
    return found;
}

void testKind(const fs::path& self, const fs::path& folder, const std::string& kind) {
    const fs::path report = folder / ("crash report " + kind + ".txt");
    std::string command = "\"" + self.string() + "\" --crash " + kind + " \"" + report.string() + "\"";
#ifdef _WIN32
    command = "\"" + command + "\"";
#else
    command += " 2>/dev/null";
#endif
    std::fflush(stdout);
    CHECK(std::system(command.c_str()) != 0);
    const std::string text = readAll(report);
    std::printf("--- %s\n%s", kind.c_str(), text.c_str());
    CHECK(text.rfind("NyrexVJ 1.2.3\n", 0) == 0);
    CHECK(linesWith(text, "reason: ").size() == 1);
    CHECK(linesWith(text, "code: ").size() == 1);
    CHECK(linesWith(text, "time: ").size() == 1);
    CHECK(nvj::pluginsInCrashReport(text) == std::vector<std::string>{"test.plugin"});
    const std::vector<std::string> frames = linesWith(text, "frame: ");
#if defined(_WIN32) || defined(__GLIBC__) || defined(__APPLE__)
    const std::string own = self.filename().string() + "+0x";
    const auto ownFrames = std::count_if(frames.begin(), frames.end(), [&](const std::string& frame) { return frame.rfind(own, 0) == 0; });
    CHECK(frames.size() <= 48);
#ifdef _WIN32
    CHECK(ownFrames >= 4);
#else
    CHECK(ownFrames >= (kind == "call" ? 1 : 4));
#endif
#endif
    CHECK(std::none_of(frames.begin(), frames.end(), [](const std::string& frame) { return frame.find('/') != std::string::npos || frame.find('\\') != std::string::npos; }));
#ifdef _WIN32
    if (kind == "access") {
        CHECK(linesWith(text, "access: ") == std::vector<std::string>{"write 0x0"});
    }
#endif
    CHECK(nvj::redact::redactSecrets(text) == text);
}

}

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--crash") {
        return crash(argv[2], argv[3]);
    }
    const fs::path self = fs::absolute(argv[0]);
    const fs::path folder = fs::temp_directory_path() / ("nyrexvj crash report test " + std::to_string(std::hash<std::string>{}(self.string()) % 100000));
    fs::remove_all(folder);
    fs::create_directories(folder);
    for (const char* kind : {"access", "call", "abort", "throw", "thread"}) {
        testKind(self, folder, kind);
    }
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return testing::finish();
}
