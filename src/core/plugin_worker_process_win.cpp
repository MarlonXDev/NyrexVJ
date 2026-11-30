#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include "core/plugin_worker_process.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace nvj::worker {

namespace {

std::string describeExit(DWORD code) {
    char buffer[96];
    switch (code) {
    case 0xC0000005u:
        return "was stopped by an access violation";
    case 0xC00000FDu:
        return "was stopped by a stack overflow";
    case 0xC0000094u:
        return "was stopped by a division by zero";
    case 0xC000001Du:
        return "was stopped by an illegal instruction";
    case 0xC0000409u:
        return "was stopped by a failed safety check";
    case 0xC0000017u:
        return "was stopped because it ran out of memory";
    default:
        break;
    }
    if ((code & 0xF0000000u) == 0xC0000000u) {
        std::snprintf(buffer, sizeof(buffer), "was stopped by the system error 0x%08lX", static_cast<unsigned long>(code));
    } else {
        std::snprintf(buffer, sizeof(buffer), "ended with exit code %lu", static_cast<unsigned long>(code));
    }
    return buffer;
}

class WinProcess : public NativeProcess {
public:
    ~WinProcess() override {
        terminate();
        if (process_ != nullptr) {
            WaitForSingleObject(process_, 5000);
            CloseHandle(process_);
        }
        if (view_ != nullptr) {
            UnmapViewOfFile(view_);
        }
        if (readPipe_ != nullptr) {
            CloseHandle(readPipe_);
        }
        if (writePipe_ != nullptr) {
            CloseHandle(writePipe_);
        }
        if (job_ != nullptr) {
            CloseHandle(job_);
        }
    }

    bool write(const uint8_t* data, size_t size) override {
        size_t done = 0;
        while (done < size) {
            DWORD wrote = 0;
            const DWORD chunk = static_cast<DWORD>(size - done > 65536 ? 65536 : size - done);
            if (!WriteFile(writePipe_, data + done, chunk, &wrote, nullptr) || wrote == 0) {
                return false;
            }
            done += wrote;
        }
        return true;
    }

    long read(uint8_t* data, size_t size) override {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(size > 65536 ? 65536 : size);
        if (!ReadFile(readPipe_, data, want, &got, nullptr)) {
            return 0;
        }
        return static_cast<long>(got);
    }

    void terminate() override {
        if (job_ != nullptr) {
            TerminateJobObject(job_, 1);
        } else if (process_ != nullptr) {
            TerminateProcess(process_, 1);
        }
        if (readPipe_ != nullptr) {
            CancelIoEx(readPipe_, nullptr);
        }
    }

    bool waitExit(double seconds, std::string& text) override {
        const DWORD wait = static_cast<DWORD>(seconds <= 0.0 ? 0.0 : seconds * 1000.0);
        if (WaitForSingleObject(process_, wait) != WAIT_OBJECT_0) {
            return false;
        }
        DWORD code = 0;
        if (!GetExitCodeProcess(process_, &code)) {
            return false;
        }
        text = describeExit(code);
        return true;
    }

    uint8_t* shared() override { return static_cast<uint8_t*>(view_); }
    size_t sharedBytes() const override { return viewBytes_; }
    uint32_t pid() const override { return pid_; }

    HANDLE process_ = nullptr;
    HANDLE job_ = nullptr;
    HANDLE readPipe_ = nullptr;
    HANDLE writePipe_ = nullptr;
    void* view_ = nullptr;
    size_t viewBytes_ = 0;
    uint32_t pid_ = 0;
};

class WinEndpoint : public Endpoint {
public:
    ~WinEndpoint() override {
        if (view_ != nullptr) {
            UnmapViewOfFile(view_);
        }
    }

    long read(uint8_t* data, size_t size) override {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(size > 65536 ? 65536 : size);
        if (!ReadFile(in_, data, want, &got, nullptr)) {
            return 0;
        }
        return static_cast<long>(got);
    }

    bool write(const uint8_t* data, size_t size) override {
        size_t done = 0;
        while (done < size) {
            DWORD wrote = 0;
            const DWORD chunk = static_cast<DWORD>(size - done > 65536 ? 65536 : size - done);
            if (!WriteFile(out_, data + done, chunk, &wrote, nullptr) || wrote == 0) {
                return false;
            }
            done += wrote;
        }
        return true;
    }

    uint8_t* shared() override { return static_cast<uint8_t*>(view_); }
    size_t sharedBytes() const override { return viewBytes_; }

    HANDLE in_ = nullptr;
    HANDLE out_ = nullptr;
    void* view_ = nullptr;
    size_t viewBytes_ = 0;
};

bool numberArgument(const char* text, unsigned long long& out) {
    if (text == nullptr || *text == '\0') {
        return false;
    }
    char* end = nullptr;
    const unsigned long long value = std::strtoull(text, &end, 10);
    if (end == text || *end != '\0') {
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
    std::wstring buffer(512, L'\0');
    while (true) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return std::filesystem::path();
        }
        if (length < buffer.size()) {
            buffer.resize(length);
            return std::filesystem::path(buffer);
        }
        if (buffer.size() >= 32768) {
            return std::filesystem::path();
        }
        buffer.resize(buffer.size() * 2);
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

    SECURITY_ATTRIBUTES inherit;
    inherit.nLength = sizeof(inherit);
    inherit.lpSecurityDescriptor = nullptr;
    inherit.bInheritHandle = TRUE;

    HANDLE toWorkerRead = nullptr;
    HANDLE toWorkerWrite = nullptr;
    HANDLE fromWorkerRead = nullptr;
    HANDLE fromWorkerWrite = nullptr;
    HANDLE mapping = nullptr;
    HANDLE job = nullptr;
    void* view = nullptr;
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = nullptr;
    std::vector<char> attributeBuffer;

    auto closeHandle = [](HANDLE& handle) {
        if (handle != nullptr) {
            CloseHandle(handle);
            handle = nullptr;
        }
    };
    auto release = [&]() {
        if (attributes != nullptr) {
            DeleteProcThreadAttributeList(attributes);
            attributes = nullptr;
        }
        closeHandle(toWorkerRead);
        closeHandle(toWorkerWrite);
        closeHandle(fromWorkerRead);
        closeHandle(fromWorkerWrite);
        closeHandle(mapping);
        closeHandle(job);
        if (view != nullptr) {
            UnmapViewOfFile(view);
            view = nullptr;
        }
    };

    if (!CreatePipe(&toWorkerRead, &toWorkerWrite, &inherit, 65536) || !CreatePipe(&fromWorkerRead, &fromWorkerWrite, &inherit, 65536)) {
        error = "the channel to the plugin process could not be created";
        release();
        return nullptr;
    }
    SetHandleInformation(toWorkerWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(fromWorkerRead, HANDLE_FLAG_INHERIT, 0);

    const unsigned long long bytes = options.sharedBytes;
    mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &inherit, PAGE_READWRITE, static_cast<DWORD>(bytes >> 32), static_cast<DWORD>(bytes & 0xFFFFFFFFull), nullptr);
    if (mapping == nullptr) {
        error = "the shared memory could not be created";
        release();
        return nullptr;
    }
    view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, options.sharedBytes);
    if (view == nullptr) {
        error = "the shared memory could not be mapped";
        release();
        return nullptr;
    }

    job = CreateJobObjectW(nullptr, nullptr);
    if (job == nullptr) {
        error = "the job for the plugin process could not be created";
        release();
        return nullptr;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    std::memset(&limits, 0, sizeof(limits));
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
    if (options.memoryMiB > 0) {
        limits.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_PROCESS_MEMORY;
        limits.ProcessMemoryLimit = static_cast<SIZE_T>(options.memoryMiB) * 1024u * 1024u;
    }
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        error = "the limits for the plugin process could not be set";
        release();
        return nullptr;
    }

    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
    attributeBuffer.assign(attributeSize, 0);
    attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeBuffer.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize)) {
        attributes = nullptr;
        error = "the plugin process could not be prepared";
        release();
        return nullptr;
    }
    HANDLE inherited[3] = {toWorkerRead, fromWorkerWrite, mapping};
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof(inherited), nullptr, nullptr)) {
        error = "the plugin process could not be prepared";
        release();
        return nullptr;
    }

    std::wstring command = L"\"" + options.executable.wstring() + L"\" --plugin-worker --protocol " + std::to_wstring(options.protocol) + L" --memory " + std::to_wstring(options.memoryMiB) + L" --shared " + std::to_wstring(options.sharedBytes) + L" --in " + std::to_wstring(reinterpret_cast<unsigned long long>(toWorkerRead)) + L" --out " + std::to_wstring(reinterpret_cast<unsigned long long>(fromWorkerWrite)) + L" --map " + std::to_wstring(reinterpret_cast<unsigned long long>(mapping));

    STARTUPINFOEXW startup;
    std::memset(&startup, 0, sizeof(startup));
    startup.StartupInfo.cb = sizeof(startup);
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION info;
    std::memset(&info, 0, sizeof(info));
    const std::wstring program = options.executable.wstring();
    const BOOL created = CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup.StartupInfo, &info);
    if (!created) {
        error = "the plugin process could not be started (error " + std::to_string(GetLastError()) + ")";
        release();
        return nullptr;
    }
    if (!AssignProcessToJobObject(job, info.hProcess)) {
        TerminateProcess(info.hProcess, 1);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        error = "the plugin process could not be tied to its job (error " + std::to_string(GetLastError()) + ")";
        release();
        return nullptr;
    }
    ResumeThread(info.hThread);
    CloseHandle(info.hThread);

    DeleteProcThreadAttributeList(attributes);
    attributes = nullptr;
    closeHandle(toWorkerRead);
    closeHandle(fromWorkerWrite);
    closeHandle(mapping);

    std::unique_ptr<WinProcess> process(new WinProcess());
    process->process_ = info.hProcess;
    process->job_ = job;
    process->readPipe_ = fromWorkerRead;
    process->writePipe_ = toWorkerWrite;
    process->view_ = view;
    process->viewBytes_ = options.sharedBytes;
    process->pid_ = static_cast<uint32_t>(info.dwProcessId);
    job = nullptr;
    fromWorkerRead = nullptr;
    toWorkerWrite = nullptr;
    view = nullptr;
    return process;
}

std::unique_ptr<Endpoint> openEndpoint(int argc, char** argv, WorkerArguments& arguments) {
    arguments = WorkerArguments();
    unsigned long long protocol = 0;
    unsigned long long memory = 0;
    unsigned long long shared = 0;
    unsigned long long in = 0;
    unsigned long long out = 0;
    unsigned long long map = 0;
    int found = 0;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string name = argv[i];
        if (name == "--protocol" && numberArgument(argv[i + 1], protocol)) {
            found |= 1;
        } else if (name == "--memory" && numberArgument(argv[i + 1], memory)) {
            found |= 2;
        } else if (name == "--shared" && numberArgument(argv[i + 1], shared)) {
            found |= 4;
        } else if (name == "--in" && numberArgument(argv[i + 1], in)) {
            found |= 8;
        } else if (name == "--out" && numberArgument(argv[i + 1], out)) {
            found |= 16;
        } else if (name == "--map" && numberArgument(argv[i + 1], map)) {
            found |= 32;
        }
    }
    if (found != 63 || protocol > 0xFFFFu || memory > 65536u || shared > (256ull << 20)) {
        return nullptr;
    }
    std::unique_ptr<WinEndpoint> endpoint(new WinEndpoint());
    endpoint->in_ = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(in));
    endpoint->out_ = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(out));
    if (shared > 0) {
        void* view = MapViewOfFile(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(map)), FILE_MAP_ALL_ACCESS, 0, 0, static_cast<SIZE_T>(shared));
        if (view == nullptr) {
            return nullptr;
        }
        endpoint->view_ = view;
        endpoint->viewBytes_ = static_cast<size_t>(shared);
    }
    arguments.valid = true;
    arguments.protocol = static_cast<uint16_t>(protocol);
    arguments.memoryMiB = static_cast<uint32_t>(memory);
    arguments.sharedBytes = static_cast<size_t>(shared);
    return endpoint;
}

void prepareWorkerProcess(const WorkerArguments&) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
}

}
