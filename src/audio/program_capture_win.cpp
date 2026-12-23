#include "audio/program_capture_win.hpp"

#include "core/log.hpp"

#include <audiopolicy.h>
#include <objidl.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <utility>

namespace nvj {

namespace {

using wasapi::ComPtr;
using wasapi::ComScope;
using wasapi::Handle;

constexpr DWORD kFirstBuild = 19041;
constexpr DWORD kActivationTimeout = 4000;
constexpr DWORD kLookEvery = 1500;
constexpr DWORD kSilentBeforeSwitch = 2000;
constexpr REFERENCE_TIME kBufferTime = 2000000;
constexpr int kFailuresBeforeGivingUp = 5;
constexpr ULONGLONG kSteadyRun = 10000;
constexpr size_t kMaxBuffered = static_cast<size_t>(WindowsProgramCapture::kSampleRate) * 2 * 2;
constexpr float kAudible = 0.0001f;
constexpr const wchar_t* kProcessLoopbackDevice = L"VAD\\Process_Loopback";
const GUID kFloatSamples = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

const GUID kSoundMeterId = {0xC02216F6, 0x8C67, 0x4B5B, {0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64}};

struct SoundMeter : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float* peak) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT* count) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT32 count, float* peaks) = 0;
    virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD* mask) = 0;
};

struct LoopbackTarget {
    DWORD processId;
    int mode;
};

struct LoopbackActivation {
    int type;
    LoopbackTarget target;
};

constexpr int kActivateProcessLoopback = 1;
constexpr int kOnlyProcessTree = 0;
constexpr int kAllButProcessTree = 1;

struct FormatChoice {
    bool floating;
    DWORD flags;
};

constexpr FormatChoice kFormats[] = {
    {true, 0},
    {false, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY},
    {false, 0},
};

using ApartmentFn = HRESULT(WINAPI*)(void**);
using ActivateFn = HRESULT(WINAPI*)(LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*, IActivateAudioInterfaceAsyncOperation**);
using VersionFn = LONG(WINAPI*)(OSVERSIONINFOEXW*);
using VersionSizeFn = DWORD(WINAPI*)(LPCWSTR, LPDWORD);
using VersionInfoFn = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID);
using VersionQueryFn = BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT);

template <class Function>
Function procedure(HMODULE module, const char* name) {
    return module != nullptr ? reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(module, name))) : nullptr;
}

ActivateFn activateFunction() {
    static const ActivateFn function = procedure<ActivateFn>(LoadLibraryExW(L"mmdevapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "ActivateAudioInterfaceAsync");
    return function;
}

void keepApartmentAlive() {
    static const bool kept = [] {
        void* cookie = nullptr;
        const ApartmentFn increment = procedure<ApartmentFn>(GetModuleHandleW(L"ole32.dll"), "CoIncrementMTAUsage");
        return increment != nullptr && SUCCEEDED(increment(&cookie));
    }();
    static_cast<void>(kept);
}

DWORD windowsBuild() {
    static const DWORD build = [] {
        OSVERSIONINFOEXW info{};
        info.dwOSVersionInfoSize = sizeof(info);
        const VersionFn version = procedure<VersionFn>(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        return version != nullptr && version(&info) == 0 ? info.dwBuildNumber : 0;
    }();
    return build;
}

std::string hresultText(HRESULT result) {
    char text[16];
    std::snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(result));
    return text;
}

class ActivationHandler final : public IActivateAudioInterfaceCompletionHandler, public IAgileObject {
public:
    ActivationHandler(DWORD process, int mode) : done_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
        activation_.type = kActivateProcessLoopback;
        activation_.target.processId = process;
        activation_.target.mode = mode;
        PropVariantInit(&parameters_);
        parameters_.vt = VT_BLOB;
        parameters_.blob.cbSize = sizeof(activation_);
        parameters_.blob.pBlobData = reinterpret_cast<BYTE*>(&activation_);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (object == nullptr) {
            return E_POINTER;
        }
        *object = nullptr;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IActivateAudioInterfaceCompletionHandler)) {
            *object = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
        } else if (iid == __uuidof(IAgileObject)) {
            *object = static_cast<IAgileObject*>(this);
        } else {
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++references_); }

    ULONG STDMETHODCALLTYPE Release() override {
        const long left = --references_;
        if (left == 0) {
            delete this;
        }
        return static_cast<ULONG>(left);
    }

    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation) override {
        HRESULT activated = E_FAIL;
        ComPtr<IUnknown> unknown;
        HRESULT result = operation != nullptr ? operation->GetActivateResult(&activated, unknown.put()) : E_POINTER;
        if (SUCCEEDED(result)) {
            result = activated;
        }
        if (SUCCEEDED(result)) {
            result = unknown ? unknown->QueryInterface(__uuidof(IAudioClient), client_.putVoid()) : E_NOINTERFACE;
        }
        ComPtr<IActivateAudioInterfaceAsyncOperation> finished;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            completed_ = true;
            finished.swap(pending_);
        }
        result_ = result;
        SetEvent(done_.get());
        return S_OK;
    }

    void finishAlone(ComPtr<IActivateAudioInterfaceAsyncOperation>& operation) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!completed_) {
            pending_.swap(operation);
        }
    }

    bool ready() const { return done_.valid(); }
    HANDLE done() const { return done_.get(); }
    PROPVARIANT* parameters() { return &parameters_; }
    HRESULT result() const { return result_; }

    void take(ComPtr<IAudioClient>& client) {
        client.reset(client_.get());
        if (client) {
            client->AddRef();
        }
        client_.reset();
    }

private:
    ~ActivationHandler() = default;

    std::atomic<long> references_{1};
    std::mutex mutex_;
    bool completed_ = false;
    ComPtr<IActivateAudioInterfaceAsyncOperation> pending_;
    Handle done_;
    LoopbackActivation activation_{};
    PROPVARIANT parameters_{};
    ComPtr<IAudioClient> client_;
    HRESULT result_ = E_PENDING;
};

HRESULT activateLoopback(DWORD process, int mode, HANDLE stopEvent, ComPtr<IAudioClient>& client) {
    const ActivateFn activate = activateFunction();
    if (activate == nullptr) {
        return E_NOTIMPL;
    }
    ComPtr<ActivationHandler> handler;
    handler.reset(new ActivationHandler(process, mode));
    if (!handler->ready()) {
        return E_OUTOFMEMORY;
    }
    ComPtr<IActivateAudioInterfaceAsyncOperation> operation;
    const HRESULT started = activate(kProcessLoopbackDevice, __uuidof(IAudioClient), handler->parameters(), handler.get(), operation.put());
    if (FAILED(started)) {
        return started;
    }
    const HANDLE events[2] = {handler->done(), stopEvent};
    if (WaitForMultipleObjects(2, events, FALSE, kActivationTimeout) != WAIT_OBJECT_0) {
        handler->finishAlone(operation);
        return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    }
    if (FAILED(handler->result())) {
        return handler->result();
    }
    handler->take(client);
    return client ? S_OK : E_NOINTERFACE;
}

WAVEFORMATEXTENSIBLE wantedFormat(bool floating) {
    WAVEFORMATEXTENSIBLE format{};
    format.Format.nChannels = 2;
    format.Format.nSamplesPerSec = WindowsProgramCapture::kSampleRate;
    format.Format.wBitsPerSample = floating ? 32 : 16;
    format.Format.nBlockAlign = static_cast<WORD>(format.Format.nChannels * format.Format.wBitsPerSample / 8);
    format.Format.nAvgBytesPerSec = format.Format.nSamplesPerSec * format.Format.nBlockAlign;
    if (floating) {
        format.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        format.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
        format.Samples.wValidBitsPerSample = 32;
        format.dwChannelMask = 0x3;
        format.SubFormat = kFloatSamples;
    } else {
        format.Format.wFormatTag = WAVE_FORMAT_PCM;
        format.Format.cbSize = 0;
    }
    return format;
}

struct ProcessEntry {
    DWORD id = 0;
    DWORD parent = 0;
    std::wstring exe;
};

std::vector<ProcessEntry> runningProcesses() {
    std::vector<ProcessEntry> list;
    const Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot.valid()) {
        return list;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot.get(), &entry); more; more = Process32NextW(snapshot.get(), &entry)) {
        list.push_back({entry.th32ProcessID, entry.th32ParentProcessID, entry.szExeFile});
    }
    return list;
}

const ProcessEntry* findProcess(const std::vector<ProcessEntry>& processes, DWORD id) {
    const auto found = std::find_if(processes.begin(), processes.end(), [&](const ProcessEntry& entry) { return entry.id == id; });
    return found != processes.end() ? &*found : nullptr;
}

bool startedAt(DWORD id, ULONGLONG& time) {
    const Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id));
    FILETIME created{};
    FILETIME ended{};
    FILETIME kernel{};
    FILETIME user{};
    if (!process.valid() || !GetProcessTimes(process.get(), &created, &ended, &kernel, &user)) {
        return false;
    }
    time = (static_cast<ULONGLONG>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
    return true;
}

bool realParent(DWORD parent, DWORD child) {
    ULONGLONG parentTime = 0;
    ULONGLONG childTime = 0;
    return !startedAt(parent, parentTime) || !startedAt(child, childTime) || parentTime <= childTime;
}

DWORD topmostOf(const std::vector<ProcessEntry>& processes, DWORD id) {
    const ProcessEntry* entry = findProcess(processes, id);
    for (int level = 0; entry != nullptr && level < 32; ++level) {
        const ProcessEntry* parent = entry->parent != 0 && entry->parent != entry->id ? findProcess(processes, entry->parent) : nullptr;
        if (parent == nullptr || _wcsicmp(parent->exe.c_str(), entry->exe.c_str()) != 0 || !realParent(parent->id, entry->id)) {
            break;
        }
        entry = parent;
    }
    return entry != nullptr ? entry->id : id;
}

struct SoundSession {
    DWORD process = 0;
    bool playing = false;
};

void collectSessions(IMMDevice* device, std::vector<SoundSession>& sessions) {
    ComPtr<IAudioSessionManager2> manager;
    if (FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, manager.putVoid())) || !manager) {
        return;
    }
    ComPtr<IAudioSessionEnumerator> enumerator;
    int count = 0;
    if (FAILED(manager->GetSessionEnumerator(enumerator.put())) || !enumerator || FAILED(enumerator->GetCount(&count))) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        ComPtr<IAudioSessionControl> control;
        ComPtr<IAudioSessionControl2> details;
        if (FAILED(enumerator->GetSession(i, control.put())) || !control || FAILED(control->QueryInterface(__uuidof(IAudioSessionControl2), details.putVoid())) || !details) {
            continue;
        }
        AudioSessionState state = AudioSessionStateExpired;
        DWORD process = 0;
        if (details->IsSystemSoundsSession() == S_OK || FAILED(details->GetState(&state)) || state == AudioSessionStateExpired || FAILED(details->GetProcessId(&process)) || process == 0) {
            continue;
        }
        SoundSession session;
        session.process = process;
        session.playing = state == AudioSessionStateActive;
        ComPtr<SoundMeter> meter;
        float peak = 0.0f;
        if (session.playing && SUCCEEDED(control->QueryInterface(kSoundMeterId, meter.putVoid())) && meter && SUCCEEDED(meter->GetPeakValue(&peak))) {
            session.playing = peak > kAudible;
        }
        sessions.push_back(session);
    }
}

std::vector<SoundSession> soundSessions(IMMDeviceEnumerator* enumerator) {
    std::vector<SoundSession> sessions;
    ComPtr<IMMDeviceCollection> collection;
    UINT count = 0;
    if (enumerator == nullptr || FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, collection.put())) || !collection || FAILED(collection->GetCount(&count))) {
        return sessions;
    }
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (SUCCEEDED(collection->Item(i, device.put())) && device) {
            collectSessions(device.get(), sessions);
        }
    }
    return sessions;
}

std::wstring processPath(DWORD id) {
    const Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id));
    if (!process.valid()) {
        return {};
    }
    std::wstring path(32768, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process.get(), 0, path.data(), &size)) {
        return {};
    }
    path.resize(size);
    return path;
}

std::wstring fileDescription(const std::wstring& path) {
    static const HMODULE module = LoadLibraryExW(L"version.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static const VersionSizeFn sizeOf = procedure<VersionSizeFn>(module, "GetFileVersionInfoSizeW");
    static const VersionInfoFn load = procedure<VersionInfoFn>(module, "GetFileVersionInfoW");
    static const VersionQueryFn query = procedure<VersionQueryFn>(module, "VerQueryValueW");
    if (path.empty() || sizeOf == nullptr || load == nullptr || query == nullptr) {
        return {};
    }
    DWORD ignored = 0;
    const DWORD size = sizeOf(path.c_str(), &ignored);
    if (size == 0 || size > 1024u * 1024u) {
        return {};
    }
    std::vector<BYTE> block(size);
    if (!load(path.c_str(), 0, size, block.data())) {
        return {};
    }
    WORD language = 0x0409;
    WORD codepage = 0x04B0;
    void* value = nullptr;
    UINT length = 0;
    if (query(block.data(), L"\\VarFileInfo\\Translation", &value, &length) && value != nullptr && length >= 4) {
        std::memcpy(&language, value, 2);
        std::memcpy(&codepage, static_cast<const BYTE*>(value) + 2, 2);
    }
    wchar_t key[64];
    std::swprintf(key, 64, L"\\StringFileInfo\\%04x%04x\\FileDescription", language, codepage);
    if (!query(block.data(), key, &value, &length) || value == nullptr || length < 2) {
        return {};
    }
    const wchar_t* text = static_cast<const wchar_t*>(value);
    size_t used = 0;
    while (used < length && text[used] != L'\0') {
        ++used;
    }
    return std::wstring(text, used);
}

std::wstring withoutExtension(const std::wstring& exe) {
    return exe.size() > 4 && _wcsicmp(exe.c_str() + exe.size() - 4, L".exe") == 0 ? exe.substr(0, exe.size() - 4) : exe;
}

bool createEnumerator(ComPtr<IMMDeviceEnumerator>& enumerator) {
    return SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), enumerator.putVoid())) && enumerator;
}

}

ProgramSoundSupport windowsProgramSupport() {
    return windowsBuild() >= kFirstBuild && activateFunction() != nullptr ? ProgramSoundSupport::Available : ProgramSoundSupport::OldWindows;
}

void appendWindowsPrograms(IMMDeviceEnumerator* enumerator, std::vector<AudioDevice>& devices) {
    if (windowsProgramSupport() != ProgramSoundSupport::Available) {
        return;
    }
    const std::vector<SoundSession> sessions = soundSessions(enumerator);
    const std::vector<ProcessEntry> processes = runningProcesses();
    const size_t first = devices.size();
    for (const SoundSession& session : sessions) {
        const ProcessEntry* entry = findProcess(processes, session.process);
        if (entry == nullptr || entry->exe.empty() || session.process == GetCurrentProcessId()) {
            continue;
        }
        const std::string program = wasapi::narrow(entry->exe);
        const auto known = std::find_if(devices.begin() + static_cast<std::ptrdiff_t>(first), devices.end(), [&](const AudioDevice& device) { return sameProgram(device.program, program); });
        if (known != devices.end()) {
            known->playing = known->playing || session.playing;
            continue;
        }
        std::wstring name = fileDescription(processPath(topmostOf(processes, session.process)));
        if (name.empty()) {
            name = withoutExtension(entry->exe);
        }
        AudioDevice device;
        device.id = programSourceId(program, false);
        device.name = wasapi::narrow(name);
        device.loopback = true;
        device.kind = AudioDeviceKind::Program;
        device.program = program;
        device.playing = session.playing;
        devices.push_back(std::move(device));
    }
}

bool WindowsProgramCapture::start(const ProgramSource& source, std::string& error) {
    stop();
    if (windowsProgramSupport() != ProgramSoundSupport::Available) {
        error = programSoundNote(ProgramSoundSupport::OldWindows);
        return false;
    }
    stopEvent_.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!stopEvent_.valid()) {
        error = "Could not open the audio system";
        return false;
    }
    source_ = source;
    waiting_.store(false);
    auto ready = std::make_shared<std::promise<std::string>>();
    std::future<std::string> result = ready->get_future();
    thread_ = std::thread([this, ready]() { run(ready); });
    const std::string message = result.get();
    if (!message.empty()) {
        thread_.join();
        error = message;
        return false;
    }
    return true;
}

void WindowsProgramCapture::stop() {
    if (stopEvent_.valid()) {
        SetEvent(stopEvent_.get());
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    running_.store(false);
    waiting_.store(false);
    stopEvent_.reset();
    std::lock_guard<std::mutex> lock(mutex_);
    samples_.clear();
}

void WindowsProgramCapture::drain(std::vector<float>& stereo) {
    stereo.clear();
    std::lock_guard<std::mutex> lock(mutex_);
    stereo.swap(samples_);
}

void WindowsProgramCapture::store(const std::vector<float>& stereo) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (samples_.size() + stereo.size() > kMaxBuffered) {
        samples_.clear();
    }
    samples_.insert(samples_.end(), stereo.begin(), stereo.end());
}

bool WindowsProgramCapture::pause(DWORD milliseconds) const {
    return WaitForSingleObject(stopEvent_.get(), milliseconds) == WAIT_OBJECT_0;
}

DWORD WindowsProgramCapture::pickTarget(DWORD current, bool currentSilent) const {
    const std::vector<ProcessEntry> processes = runningProcesses();
    std::vector<DWORD> roots;
    for (const ProcessEntry& entry : processes) {
        if (entry.id != 0 && sameProgram(wasapi::narrow(entry.exe), source_.program) && topmostOf(processes, entry.id) == entry.id) {
            roots.push_back(entry.id);
        }
    }
    if (roots.empty()) {
        return 0;
    }
    const bool still = current != 0 && std::find(roots.begin(), roots.end(), current) != roots.end();
    if (roots.size() == 1 || (still && !currentSilent)) {
        return still ? current : roots.front();
    }
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (createEnumerator(enumerator)) {
        for (const SoundSession& session : soundSessions(enumerator.get())) {
            const DWORD root = session.playing ? topmostOf(processes, session.process) : 0;
            if (root != 0 && std::find(roots.begin(), roots.end(), root) != roots.end()) {
                return root;
            }
        }
    }
    return still ? current : roots.front();
}

void WindowsProgramCapture::run(std::shared_ptr<std::promise<std::string>> ready) {
    bool announced = false;
    running_.store(true);
    try {
        const ComScope com;
        keepApartmentAlive();
        follow(ready, announced);
    } catch (...) {
        logLine("Program sound stopped after an error");
    }
    running_.store(false);
    if (!announced) {
        ready->set_value("Could not listen to this program");
    }
}

void WindowsProgramCapture::follow(const std::shared_ptr<std::promise<std::string>>& ready, bool& announced) {
    int failures = 0;
    DWORD target = 0;
    while (WaitForSingleObject(stopEvent_.get(), 0) != WAIT_OBJECT_0) {
        target = pickTarget(target, true);
        waiting_.store(target == 0 && !source_.everythingElse);
        if (target == 0 && !source_.everythingElse) {
            if (!announced) {
                announced = true;
                ready->set_value(std::string());
            }
            if (pause(700)) {
                break;
            }
            continue;
        }
        const ULONGLONG began = GetTickCount64();
        const Ending ending = capture(target != 0 ? target : GetCurrentProcessId(), target != 0, ready, announced);
        if (ending == Ending::Stopped) {
            break;
        }
        if (ending == Ending::ProgramChanged) {
            failures = 0;
            if (pause(150)) {
                break;
            }
            continue;
        }
        failures = GetTickCount64() - began > kSteadyRun ? 1 : failures + 1;
        if (!announced || failures >= kFailuresBeforeGivingUp || pause(1000)) {
            break;
        }
    }
}

WindowsProgramCapture::Ending WindowsProgramCapture::capture(DWORD target, bool programFound, const std::shared_ptr<std::promise<std::string>>& ready, bool& announced) {
    const Handle dataEvent(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    if (!dataEvent.valid()) {
        return Ending::Failed;
    }
    const Handle process(programFound ? OpenProcess(SYNCHRONIZE, FALSE, target) : nullptr);
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> source;
    wasapi::WaveLayout layout;
    HRESULT opened = E_FAIL;
    for (const FormatChoice& choice : kFormats) {
        source.reset();
        client.reset();
        opened = activateLoopback(target, source_.everythingElse ? kAllButProcessTree : kOnlyProcessTree, stopEvent_.get(), client);
        if (FAILED(opened)) {
            break;
        }
        const WAVEFORMATEXTENSIBLE format = wantedFormat(choice.floating);
        layout = wasapi::layoutOf(format.Format);
        opened = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK | choice.flags, kBufferTime, 0, &format.Format, nullptr);
        if (SUCCEEDED(opened)) {
            break;
        }
    }
    if (SUCCEEDED(opened)) {
        opened = client->SetEventHandle(dataEvent.get());
    }
    if (SUCCEEDED(opened)) {
        opened = client->GetService(__uuidof(IAudioCaptureClient), source.putVoid());
    }
    if (SUCCEEDED(opened)) {
        opened = client->Start();
    }
    if (FAILED(opened)) {
        if (WaitForSingleObject(stopEvent_.get(), 0) == WAIT_OBJECT_0) {
            return Ending::Stopped;
        }
        logLine("Program sound could not be opened: " + hresultText(opened));
        return Ending::Failed;
    }
    if (!announced) {
        announced = true;
        ready->set_value(std::string());
    }

    std::vector<float> interleaved;
    std::vector<float> stereo;
    ULONGLONG lastSound = GetTickCount64();
    ULONGLONG lastLook = lastSound;
    Ending ending = Ending::Stopped;
    const HANDLE events[3] = {stopEvent_.get(), dataEvent.get(), process.get()};
    const DWORD eventCount = process.valid() ? 3 : 2;
    for (;;) {
        const DWORD woken = WaitForMultipleObjects(eventCount, events, FALSE, 200);
        if (woken == WAIT_OBJECT_0) {
            break;
        }
        if (woken == WAIT_OBJECT_0 + 2) {
            ending = Ending::ProgramChanged;
            break;
        }
        if (woken == WAIT_FAILED) {
            ending = Ending::Failed;
            break;
        }
        UINT32 packet = 0;
        HRESULT status = source->GetNextPacketSize(&packet);
        while (SUCCEEDED(status) && packet > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            status = source->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
            if (FAILED(status) || status == AUDCLNT_S_BUFFER_EMPTY) {
                break;
            }
            wasapi::readSamples(data, frames, (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0, layout, interleaved);
            status = source->ReleaseBuffer(frames);
            if (std::any_of(interleaved.begin(), interleaved.end(), [](float value) { return value > kAudible || value < -kAudible; })) {
                lastSound = GetTickCount64();
            }
            stereo.clear();
            appendStereo(interleaved.data(), frames, layout.channels, true, stereo);
            store(stereo);
            if (SUCCEEDED(status)) {
                status = source->GetNextPacketSize(&packet);
            }
        }
        if (FAILED(status)) {
            logLine("Program sound stopped: " + hresultText(status));
            ending = Ending::Failed;
            break;
        }
        const ULONGLONG now = GetTickCount64();
        if (now - lastLook >= kLookEvery) {
            lastLook = now;
            const DWORD wanted = pickTarget(programFound ? target : 0, now - lastSound >= kSilentBeforeSwitch);
            if (wanted != (programFound ? target : 0)) {
                ending = Ending::ProgramChanged;
                break;
            }
        }
    }
    client->Stop();
    return ending;
}

}
