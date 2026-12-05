#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include "core/child_process.hpp"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

namespace nvj {

namespace {

std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return std::wstring();
    }
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) {
        return std::wstring();
    }
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

std::wstring quoteArgument(const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        return argument;
    }
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : argument) {
        if (c == L'\\') {
            ++backslashes;
            continue;
        }
        if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(backslashes, L'\\');
            out.push_back(c);
        }
        backslashes = 0;
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

class WinChild : public ChildProcess {
public:
    WinChild(HANDLE process, HANDLE job, HANDLE pipe, DWORD pid) : process_(process), job_(job), pipe_(pipe), pid_(pid) {}

    ~WinChild() override {
        terminate();
        if (process_ != nullptr) {
            WaitForSingleObject(process_, 5000);
            CloseHandle(process_);
        }
        if (pipe_ != nullptr) {
            CloseHandle(pipe_);
        }
        if (job_ != nullptr) {
            CloseHandle(job_);
        }
    }

    long read(char* data, size_t size) override {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(size > 65536 ? 65536 : size);
        if (!ReadFile(pipe_, data, want, &got, nullptr)) {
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
    }

    bool waitExit(double seconds, std::string& text) override {
        const DWORD wait = static_cast<DWORD>(seconds <= 0.0 ? 0.0 : seconds * 1000.0);
        if (WaitForSingleObject(process_, wait) != WAIT_OBJECT_0) {
            return false;
        }
        DWORD code = 0;
        if (!GetExitCodeProcess(process_, &code)) {
            text = "ended";
            return true;
        }
        text = "ended with exit code " + std::to_string(static_cast<unsigned long>(code));
        return true;
    }

    unsigned long pid() const override { return static_cast<unsigned long>(pid_); }

private:
    HANDLE process_ = nullptr;
    HANDLE job_ = nullptr;
    HANDLE pipe_ = nullptr;
    DWORD pid_ = 0;
};

}

std::unique_ptr<ChildProcess> startChildProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, std::string& error) {
    std::error_code fileError;
    if (executable.empty() || !std::filesystem::exists(executable, fileError)) {
        error = "the program was not found or cannot be run";
        return nullptr;
    }

    SECURITY_ATTRIBUTES inherit;
    inherit.nLength = sizeof(inherit);
    inherit.lpSecurityDescriptor = nullptr;
    inherit.bInheritHandle = TRUE;

    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    HANDLE quiet = INVALID_HANDLE_VALUE;
    HANDLE job = nullptr;
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = nullptr;
    std::vector<char> attributeBuffer;

    auto closeHandle = [](HANDLE& handle) {
        if (handle != nullptr && handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
        handle = nullptr;
    };
    auto release = [&]() {
        if (attributes != nullptr) {
            DeleteProcThreadAttributeList(attributes);
            attributes = nullptr;
        }
        closeHandle(readEnd);
        closeHandle(writeEnd);
        closeHandle(quiet);
        closeHandle(job);
    };

    if (!CreatePipe(&readEnd, &writeEnd, &inherit, 65536)) {
        error = "the channel to the program could not be created";
        release();
        return nullptr;
    }
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
    quiet = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (quiet == INVALID_HANDLE_VALUE) {
        error = "the input of the program could not be closed";
        release();
        return nullptr;
    }

    job = CreateJobObjectW(nullptr, nullptr);
    if (job == nullptr) {
        error = "the job for the program could not be created";
        release();
        return nullptr;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    std::memset(&limits, 0, sizeof(limits));
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        error = "the limits for the program could not be set";
        release();
        return nullptr;
    }

    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
    attributeBuffer.assign(attributeSize, 0);
    attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeBuffer.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize)) {
        attributes = nullptr;
        error = "the program could not be prepared";
        release();
        return nullptr;
    }
    HANDLE inherited[2] = {quiet, writeEnd};
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof(inherited), nullptr, nullptr)) {
        error = "the program could not be prepared";
        release();
        return nullptr;
    }

    const std::wstring program = executable.wstring();
    std::wstring command = quoteArgument(program);
    for (const std::string& argument : arguments) {
        command += L" ";
        command += quoteArgument(widen(argument));
    }

    STARTUPINFOEXW startup;
    std::memset(&startup, 0, sizeof(startup));
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = quiet;
    startup.StartupInfo.hStdOutput = writeEnd;
    startup.StartupInfo.hStdError = writeEnd;
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION info;
    std::memset(&info, 0, sizeof(info));
    const BOOL created = CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup.StartupInfo, &info);
    if (!created) {
        error = "the program could not be started (error " + std::to_string(GetLastError()) + ")";
        release();
        return nullptr;
    }
    if (!AssignProcessToJobObject(job, info.hProcess)) {
        TerminateProcess(info.hProcess, 1);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        error = "the program could not be put into its job";
        release();
        return nullptr;
    }
    ResumeThread(info.hThread);
    CloseHandle(info.hThread);
    DeleteProcThreadAttributeList(attributes);
    attributes = nullptr;
    closeHandle(writeEnd);
    closeHandle(quiet);
    HANDLE pipe = readEnd;
    readEnd = nullptr;
    HANDLE keepJob = job;
    job = nullptr;
    return std::make_unique<WinChild>(info.hProcess, keepJob, pipe, info.dwProcessId);
}

}
