#include "core/crash_handler.hpp"

#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>

#ifdef _WIN32
#include <windows.h>

#include <psapi.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define NYREXVJ_CRASH_FRAMES 1
#endif
#endif

#ifndef _WIN32
#include <spawn.h>

extern char** environ;
#endif

namespace nvj {

namespace {

char gReportPath[1024] = {};
char gVersion[64] = {};
char gRestartExe[1024] = {};
char gRestartDelay[16] = {};
char gRestartCount[16] = {};
volatile std::sig_atomic_t gRestart = 0;

constexpr int kMaxFrames = 48;
constexpr int kReportNone = 0;
constexpr int kReportWriting = 1;
constexpr int kReportDone = 2;

std::atomic<int> gReport{kReportNone};

constexpr int kMarkerFree = 0;
constexpr int kMarkerClaiming = 1;
constexpr int kMarkerIdle = 2;
constexpr int kMarkerInCall = 3;

struct Marker {
    std::atomic<int> state{kMarkerFree};
    char id[kCrashMarkerIdLength] = {};
};

Marker gMarkers[kCrashMarkerSlots];

bool validSlot(int slot) {
    return slot >= 0 && slot < kCrashMarkerSlots;
}

const char* fileNameOf(const char* path) {
    const char* name = path;
    for (const char* letter = path; *letter != '\0'; ++letter) {
        if (*letter == '\\' || *letter == '/') {
            name = letter + 1;
        }
    }
    return name;
}

#ifndef _WIN32
using ReportFile = int;
using CrashPlace = void;

bool openReport(ReportFile& file) {
    file = ::open(gReportPath, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    return file >= 0;
}

void closeReport(ReportFile file) {
    ::close(file);
}

void putText(ReportFile file, const char* text) {
    size_t left = std::strlen(text);
    while (left > 0) {
        const ssize_t written = ::write(file, text, left);
        if (written <= 0) {
            return;
        }
        text += written;
        left -= static_cast<size_t>(written);
    }
}

void waitShortly() {
    ::poll(nullptr, 0, 50);
}
#else
using ReportFile = HANDLE;
using CrashPlace = EXCEPTION_POINTERS;

bool openReport(ReportFile& file) {
    file = CreateFileA(gReportPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    return file != INVALID_HANDLE_VALUE;
}

void closeReport(ReportFile file) {
    CloseHandle(file);
}

void putText(ReportFile file, const char* text) {
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
}

void waitShortly() {
    Sleep(50);
}
#endif

void putNumber(ReportFile file, unsigned long long value, unsigned base = 10) {
    char text[32] = {};
    size_t first = sizeof(text) - 1;
    do {
        text[--first] = "0123456789abcdef"[value % base];
        value /= base;
    } while (value != 0 && first > 0);
    putText(file, text + first);
}

void writeSummary(ReportFile file, const char* reason, unsigned long code) {
    putText(file, "NyrexVJ ");
    putText(file, gVersion);
    putText(file, "\nreason: ");
    putText(file, reason);
    putText(file, "\ncode: ");
    putNumber(file, code);
    putText(file, "\ntime: ");
    putNumber(file, static_cast<unsigned long long>(std::time(nullptr)));
    putText(file, "\n");
    for (int i = 0; i < kCrashMarkerSlots; ++i) {
        if (gMarkers[i].state.load() == kMarkerInCall) {
            putText(file, "plugin: ");
            putText(file, gMarkers[i].id);
            putText(file, "\n");
        }
    }
}

void writeFrame(ReportFile file, const char* module, unsigned long long place) {
    putText(file, "frame: ");
    if (module != nullptr) {
        putText(file, fileNameOf(module));
        putText(file, "+");
    }
    putText(file, "0x");
    putNumber(file, place, 16);
    putText(file, "\n");
}

#ifdef _WIN32
bool readable(DWORD64 address) {
    MEMORY_BASIC_INFORMATION block{};
    return VirtualQuery(reinterpret_cast<const void*>(address), &block, sizeof(block)) != 0 && block.State == MEM_COMMIT && (block.Protect & (PAGE_NOACCESS | PAGE_GUARD)) == 0;
}

void writeAddress(ReportFile file, DWORD64 address) {
    MEMORY_BASIC_INFORMATION block{};
    char path[MAX_PATH] = {};
    void* place = reinterpret_cast<void*>(address);
    const bool known = VirtualQuery(place, &block, sizeof(block)) != 0 && block.AllocationBase != nullptr && GetMappedFileNameA(GetCurrentProcess(), place, path, MAX_PATH) != 0;
    writeFrame(file, known ? path : nullptr, known ? address - reinterpret_cast<DWORD64>(block.AllocationBase) : address);
}

void writeAccess(ReportFile file, const EXCEPTION_RECORD& record) {
    if (record.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || record.NumberParameters < 2) {
        return;
    }
    putText(file, "access: ");
    putText(file, record.ExceptionInformation[0] == 0 ? "read 0x" : (record.ExceptionInformation[0] == 1 ? "write 0x" : "run 0x"));
    putNumber(file, record.ExceptionInformation[1], 16);
    putText(file, "\n");
}

void writePlace(ReportFile file, CrashPlace* place) {
    if (place != nullptr && place->ExceptionRecord != nullptr) {
        writeAccess(file, *place->ExceptionRecord);
    }
#if defined(_M_X64) || defined(__x86_64__)
    CONTEXT context{};
    if (place != nullptr && place->ContextRecord != nullptr) {
        context = *place->ContextRecord;
    } else {
        RtlCaptureContext(&context);
    }
    for (int i = 0; i < kMaxFrames; ++i) {
        writeAddress(file, context.Rip);
        DWORD64 base = 0;
        PRUNTIME_FUNCTION entry = RtlLookupFunctionEntry(context.Rip, &base, nullptr);
        if (entry != nullptr) {
            void* handlerData = nullptr;
            DWORD64 establisher = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, entry, &context, &handlerData, &establisher, nullptr);
        } else if (readable(context.Rsp)) {
            context.Rip = *reinterpret_cast<const DWORD64*>(context.Rsp);
            context.Rsp += 8;
        }
        if (context.Rip == 0 || !readable(context.Rsp)) {
            break;
        }
    }
#endif
}
#elif defined(NYREXVJ_CRASH_FRAMES)
void writePlace(ReportFile file, CrashPlace*) {
    void* frames[kMaxFrames];
    const int count = ::backtrace(frames, kMaxFrames);
    for (int i = 0; i < count; ++i) {
        const auto address = reinterpret_cast<std::uintptr_t>(frames[i]);
        Dl_info module{};
        const bool known = ::dladdr(frames[i], &module) != 0 && module.dli_fname != nullptr && module.dli_fbase != nullptr;
        writeFrame(file, known ? module.dli_fname : nullptr, known ? address - reinterpret_cast<std::uintptr_t>(module.dli_fbase) : address);
    }
}
#else
void writePlace(ReportFile, CrashPlace*) {}
#endif

const char* signalName(int signal) {
    switch (signal) {
    case SIGSEGV:
        return "invalid memory access (SIGSEGV)";
    case SIGABRT:
        return "program aborted (SIGABRT)";
    case SIGFPE:
        return "arithmetic error (SIGFPE)";
    case SIGILL:
        return "illegal instruction (SIGILL)";
    default:
        return "fatal signal";
    }
}

#ifndef _WIN32
posix_spawnattr_t gRestartAttributes;
bool gRestartPrepared = false;

void prepareRestart() {
    if (gRestartPrepared || ::posix_spawnattr_init(&gRestartAttributes) != 0) {
        return;
    }
    sigset_t none;
    sigemptyset(&none);
    ::posix_spawnattr_setsigmask(&gRestartAttributes, &none);
    ::posix_spawnattr_setflags(&gRestartAttributes, POSIX_SPAWN_SETSIGMASK);
    gRestartPrepared = true;
}

void restartAfterCrash() {
    if (gRestart == 0 || gRestartExe[0] == '\0') {
        return;
    }
    gRestart = 0;
    char afterCrash[] = "--after-crash";
    char delay[] = "--restart-delay";
    char count[] = "--restart-count";
    char* arguments[] = {gRestartExe, afterCrash, delay, gRestartDelay, count, gRestartCount, nullptr};
    pid_t child = 0;
    ::posix_spawn(&child, gRestartExe, nullptr, gRestartPrepared ? &gRestartAttributes : nullptr, arguments, environ);
}
#else
void prepareRestart() {}

void restartAfterCrash() {
    if (gRestart == 0 || gRestartExe[0] == '\0') {
        return;
    }
    gRestart = 0;
    char command[1400];
    std::snprintf(command, sizeof(command), "\"%s\" --after-crash --restart-delay %s --restart-count %s", gRestartExe, gRestartDelay, gRestartCount);
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (CreateProcessA(nullptr, command, nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &startup, &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}
#endif

void handleCrash(const char* reason, unsigned long code, CrashPlace* place) {
    int expected = kReportNone;
    if (!gReport.compare_exchange_strong(expected, kReportWriting)) {
        for (int i = 0; i < 10 && gReport.load() == kReportWriting; ++i) {
            waitShortly();
        }
        return;
    }
    ReportFile file{};
    const bool writing = gReportPath[0] != '\0' && openReport(file);
    if (writing) {
        writeSummary(file, reason, code);
    }
    restartAfterCrash();
    if (writing) {
        writePlace(file, place);
        closeReport(file);
    }
    gReport.store(kReportDone);
}

CrashPlace* placeOf(int signal) {
#ifdef _WIN32
    return signal == SIGSEGV || signal == SIGFPE || signal == SIGILL ? static_cast<CrashPlace*>(_pxcptinfoptrs) : nullptr;
#else
    static_cast<void>(signal);
    return nullptr;
#endif
}

void onSignal(int signal) {
    std::signal(signal, SIG_DFL);
    handleCrash(signalName(signal), static_cast<unsigned long>(signal), placeOf(signal));
    std::raise(signal);
}

void onTerminate() {
    handleCrash("uncaught C++ exception", 0, nullptr);
    std::abort();
}

#ifdef _WIN32
LONG WINAPI onException(EXCEPTION_POINTERS* info) {
    const unsigned long code = info != nullptr && info->ExceptionRecord != nullptr ? info->ExceptionRecord->ExceptionCode : 0;
    handleCrash("unhandled exception", code, info);
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

}

void installCrashHandler(const std::string& reportPath, const std::string& version) {
    std::snprintf(gReportPath, sizeof(gReportPath), "%s", reportPath.c_str());
    std::snprintf(gVersion, sizeof(gVersion), "%s", version.c_str());
    gReport.store(kReportNone);
#ifdef NYREXVJ_CRASH_FRAMES
    void* firstUse[2];
    ::backtrace(firstUse, 2);
#endif
    std::signal(SIGSEGV, onSignal);
    std::signal(SIGABRT, onSignal);
    std::signal(SIGFPE, onSignal);
    std::signal(SIGILL, onSignal);
    std::set_terminate(onTerminate);
#ifdef _WIN32
    ULONG reserve = 64 * 1024;
    SetThreadStackGuarantee(&reserve);
    SetUnhandledExceptionFilter(onException);
#endif
}

void setCrashRestart(const std::string& exePath, int delaySeconds, int restartCount, bool enabled) {
    std::snprintf(gRestartExe, sizeof(gRestartExe), "%s", exePath.c_str());
    std::snprintf(gRestartDelay, sizeof(gRestartDelay), "%d", std::clamp(delaySeconds, 0, 120));
    std::snprintf(gRestartCount, sizeof(gRestartCount), "%d", std::clamp(restartCount, 0, 1000));
    prepareRestart();
    gRestart = enabled && !exePath.empty() && exePath.size() < sizeof(gRestartExe) ? 1 : 0;
}

bool crashRestartArmed() {
    return gRestart != 0;
}

int crashMarkerAcquire(const std::string& id) {
    for (int i = 0; i < kCrashMarkerSlots; ++i) {
        int expected = kMarkerFree;
        if (gMarkers[i].state.compare_exchange_strong(expected, kMarkerClaiming)) {
            std::snprintf(gMarkers[i].id, sizeof(gMarkers[i].id), "%s", id.c_str());
            gMarkers[i].state.store(kMarkerIdle);
            return i;
        }
    }
    return -1;
}

void crashMarkerEnter(int slot) {
    if (validSlot(slot)) {
        gMarkers[slot].state.store(kMarkerInCall);
    }
}

void crashMarkerLeave(int slot) {
    if (validSlot(slot)) {
        int expected = kMarkerInCall;
        gMarkers[slot].state.compare_exchange_strong(expected, kMarkerIdle);
    }
}

void crashMarkerRelease(int slot) {
    if (validSlot(slot)) {
        gMarkers[slot].state.store(kMarkerFree);
    }
}

std::vector<std::string> crashMarkerActive() {
    std::vector<std::string> ids;
    for (int i = 0; i < kCrashMarkerSlots; ++i) {
        if (gMarkers[i].state.load() == kMarkerInCall) {
            ids.emplace_back(gMarkers[i].id);
        }
    }
    return ids;
}

std::vector<std::string> pluginsInCrashReport(const std::string& report) {
    std::vector<std::string> ids;
    size_t position = 0;
    while (position < report.size()) {
        size_t end = report.find('\n', position);
        if (end == std::string::npos) {
            end = report.size();
        }
        std::string line = report.substr(position, end - position);
        position = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        const std::string prefix = "plugin: ";
        if (line.compare(0, prefix.size(), prefix) == 0 && line.size() > prefix.size()) {
            const std::string id = line.substr(prefix.size());
            if (std::find(ids.begin(), ids.end(), id) == ids.end()) {
                ids.push_back(id);
            }
        }
    }
    return ids;
}

}
