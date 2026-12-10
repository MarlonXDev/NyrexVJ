#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#endif

#include "audio/vst3_host.hpp"

#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstattributes.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/vstspeaker.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <variant>

namespace nvj::audioplug::vst3 {

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {

constexpr size_t kMaxQueues = 64;
constexpr size_t kMaxPoints = 16;
constexpr size_t kMaxParams = 512;

std::string hexId(const TUID id) {
    static const char* digits = "0123456789ABCDEF";
    std::string text;
    for (int i = 0; i < 16; ++i) {
        const unsigned char byte = static_cast<unsigned char>(id[i]);
        text.push_back(digits[byte >> 4]);
        text.push_back(digits[byte & 15]);
    }
    return text;
}

bool parseId(const std::string& text, TUID out) {
    if (text.size() != 32) {
        return false;
    }
    for (int i = 0; i < 16; ++i) {
        int value = 0;
        for (int k = 0; k < 2; ++k) {
            const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(text[static_cast<size_t>(i * 2 + k)])));
            int digit = 0;
            if (c >= '0' && c <= '9') {
                digit = c - '0';
            } else if (c >= 'A' && c <= 'F') {
                digit = c - 'A' + 10;
            } else {
                return false;
            }
            value = value * 16 + digit;
        }
        out[i] = static_cast<char>(value);
    }
    return true;
}

std::string fixed(const char* text, size_t limit) {
    size_t length = 0;
    while (length < limit && text[length] != '\0') {
        ++length;
    }
    return std::string(text, length);
}

std::string utf8(const char16* text, size_t limit) {
    std::string out;
    for (size_t i = 0; i < limit && text[i] != 0; ++i) {
        std::uint32_t c = static_cast<std::uint16_t>(text[i]);
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < limit) {
            const std::uint32_t low = static_cast<std::uint16_t>(text[i + 1]);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            }
        }
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (c >> 12)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (c >> 18)));
            out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

bool same(const TUID a, const FUID& b) {
    return FUnknownPrivate::iidEqual(a, b.toTUID());
}

class HostAttributes : public IAttributeList {
public:
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IAttributeList::iid)) {
            addRef();
            *obj = static_cast<IAttributeList*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return ++refs_; }
    uint32 PLUGIN_API release() override {
        const uint32 left = --refs_;
        if (left == 0) {
            delete this;
        }
        return left;
    }
    tresult PLUGIN_API setInt(AttrID id, int64 value) override { return put(id, value); }
    tresult PLUGIN_API getInt(AttrID id, int64& value) override { return get(id, value); }
    tresult PLUGIN_API setFloat(AttrID id, double value) override { return put(id, value); }
    tresult PLUGIN_API getFloat(AttrID id, double& value) override { return get(id, value); }
    tresult PLUGIN_API setString(AttrID id, const TChar* string) override {
        if (id == nullptr || string == nullptr) {
            return kInvalidArgument;
        }
        std::u16string text;
        for (size_t i = 0; string[i] != 0 && i < 65536; ++i) {
            text.push_back(static_cast<char16_t>(string[i]));
        }
        values_[id] = text;
        return kResultOk;
    }
    tresult PLUGIN_API getString(AttrID id, TChar* string, uint32 sizeInBytes) override {
        auto it = id == nullptr ? values_.end() : values_.find(id);
        if (it == values_.end() || !std::holds_alternative<std::u16string>(it->second) || string == nullptr || sizeInBytes < sizeof(TChar)) {
            return kResultFalse;
        }
        const std::u16string& text = std::get<std::u16string>(it->second);
        const size_t room = sizeInBytes / sizeof(TChar) - 1;
        const size_t count = std::min(room, text.size());
        for (size_t i = 0; i < count; ++i) {
            string[i] = static_cast<TChar>(text[i]);
        }
        string[count] = 0;
        return kResultOk;
    }
    tresult PLUGIN_API setBinary(AttrID id, const void* data, uint32 sizeInBytes) override {
        if (id == nullptr || (data == nullptr && sizeInBytes > 0) || sizeInBytes > 16u * 1024u * 1024u) {
            return kInvalidArgument;
        }
        values_[id] = std::string(static_cast<const char*>(data), sizeInBytes);
        return kResultOk;
    }
    tresult PLUGIN_API getBinary(AttrID id, const void*& data, uint32& sizeInBytes) override {
        auto it = id == nullptr ? values_.end() : values_.find(id);
        if (it == values_.end() || !std::holds_alternative<std::string>(it->second)) {
            return kResultFalse;
        }
        const std::string& bytes = std::get<std::string>(it->second);
        data = bytes.data();
        sizeInBytes = static_cast<uint32>(bytes.size());
        return kResultOk;
    }
    virtual ~HostAttributes() = default;

private:
    template <class T>
    tresult put(AttrID id, T value) {
        if (id == nullptr) {
            return kInvalidArgument;
        }
        values_[id] = value;
        return kResultOk;
    }
    template <class T>
    tresult get(AttrID id, T& value) {
        auto it = id == nullptr ? values_.end() : values_.find(id);
        if (it == values_.end() || !std::holds_alternative<T>(it->second)) {
            return kResultFalse;
        }
        value = std::get<T>(it->second);
        return kResultOk;
    }
    std::atomic<uint32> refs_{1};
    std::map<std::string, std::variant<int64, double, std::u16string, std::string>> values_;
};

class HostMessage : public IMessage {
public:
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IMessage::iid)) {
            addRef();
            *obj = static_cast<IMessage*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return ++refs_; }
    uint32 PLUGIN_API release() override {
        const uint32 left = --refs_;
        if (left == 0) {
            delete this;
        }
        return left;
    }
    FIDString PLUGIN_API getMessageID() override { return id_.c_str(); }
    void PLUGIN_API setMessageID(FIDString id) override { id_ = id != nullptr ? fixed(id, 256) : std::string(); }
    IAttributeList* PLUGIN_API getAttributes() override { return attributes_; }
    HostMessage() : attributes_(new HostAttributes()) {}
    virtual ~HostMessage() { attributes_->release(); }

private:
    std::atomic<uint32> refs_{1};
    std::string id_;
    HostAttributes* attributes_;
};

class HostApplication : public IHostApplication {
public:
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IHostApplication::iid)) {
            *obj = static_cast<IHostApplication*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API getName(String128 name) override {
        const char* text = "NyrexVJ";
        size_t i = 0;
        for (; text[i] != '\0' && i < 127; ++i) {
            name[i] = static_cast<TChar>(text[i]);
        }
        name[i] = 0;
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(TUID cid, TUID iid, void** obj) override {
        if (obj == nullptr) {
            return kInvalidArgument;
        }
        if (same(cid, IMessage::iid) && same(iid, IMessage::iid)) {
            *obj = static_cast<IMessage*>(new HostMessage());
            return kResultOk;
        }
        if (same(cid, IAttributeList::iid) && same(iid, IAttributeList::iid)) {
            *obj = static_cast<IAttributeList*>(new HostAttributes());
            return kResultOk;
        }
        *obj = nullptr;
        return kResultFalse;
    }
};

HostApplication& hostApplication() {
    static HostApplication host;
    return host;
}

class ComponentHandler : public IComponentHandler {
public:
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IComponentHandler::iid)) {
            *obj = static_cast<IComponentHandler*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit(ParamID, ParamValue) override { return kResultOk; }
    tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
};

ComponentHandler& componentHandler() {
    static ComponentHandler handler;
    return handler;
}

class Queue : public IParamValueQueue {
public:
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IParamValueQueue::iid)) {
            *obj = static_cast<IParamValueQueue*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return static_cast<int32>(count); }
    tresult PLUGIN_API getPoint(int32 index, int32& sampleOffset, ParamValue& value) override {
        if (index < 0 || static_cast<size_t>(index) >= count) {
            return kResultFalse;
        }
        sampleOffset = offsets[static_cast<size_t>(index)];
        value = values[static_cast<size_t>(index)];
        return kResultOk;
    }
    tresult PLUGIN_API addPoint(int32 sampleOffset, ParamValue value, int32& index) override {
        if (count >= kMaxPoints) {
            return kResultFalse;
        }
        offsets[count] = sampleOffset;
        values[count] = value;
        index = static_cast<int32>(count++);
        return kResultOk;
    }
    ParamID id = 0;
    size_t count = 0;
    std::array<int32, kMaxPoints> offsets{};
    std::array<ParamValue, kMaxPoints> values{};
};

class Changes : public IParameterChanges {
public:
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IParameterChanges::iid)) {
            *obj = static_cast<IParameterChanges*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    int32 PLUGIN_API getParameterCount() override { return static_cast<int32>(used); }
    IParamValueQueue* PLUGIN_API getParameterData(int32 index) override {
        return index >= 0 && static_cast<size_t>(index) < used ? &queues[static_cast<size_t>(index)] : nullptr;
    }
    IParamValueQueue* PLUGIN_API addParameterData(const ParamID& id, int32& index) override {
        for (size_t i = 0; i < used; ++i) {
            if (queues[i].id == id) {
                index = static_cast<int32>(i);
                return &queues[i];
            }
        }
        if (used >= kMaxQueues) {
            return nullptr;
        }
        queues[used].id = id;
        queues[used].count = 0;
        index = static_cast<int32>(used);
        return &queues[used++];
    }
    void clear() { used = 0; }
    std::array<Queue, kMaxQueues> queues{};
    size_t used = 0;
};

class MemoryStream : public IBStream {
public:
    explicit MemoryStream(std::string* bytes) : bytes_(bytes) {}
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        if (same(iid, FUnknown::iid) || same(iid, IBStream::iid)) {
            *obj = static_cast<IBStream*>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API read(void* buffer, int32 numBytes, int32* numBytesRead) override {
        if (buffer == nullptr || numBytes < 0) {
            return kInvalidArgument;
        }
        const size_t left = at_ < bytes_->size() ? bytes_->size() - at_ : 0;
        const size_t count = std::min(left, static_cast<size_t>(numBytes));
        if (count > 0) {
            std::memcpy(buffer, bytes_->data() + at_, count);
        }
        at_ += count;
        if (numBytesRead != nullptr) {
            *numBytesRead = static_cast<int32>(count);
        }
        return kResultOk;
    }
    tresult PLUGIN_API write(void* buffer, int32 numBytes, int32* numBytesWritten) override {
        if ((buffer == nullptr && numBytes > 0) || numBytes < 0 || at_ + static_cast<size_t>(numBytes) > kMaxStateBytes) {
            return kResultFalse;
        }
        if (at_ + static_cast<size_t>(numBytes) > bytes_->size()) {
            bytes_->resize(at_ + static_cast<size_t>(numBytes));
        }
        if (numBytes > 0) {
            std::memcpy(bytes_->data() + at_, buffer, static_cast<size_t>(numBytes));
        }
        at_ += static_cast<size_t>(numBytes);
        if (numBytesWritten != nullptr) {
            *numBytesWritten = numBytes;
        }
        return kResultOk;
    }
    tresult PLUGIN_API seek(int64 pos, int32 mode, int64* result) override {
        int64 base = 0;
        if (mode == kIBSeekCur) {
            base = static_cast<int64>(at_);
        } else if (mode == kIBSeekEnd) {
            base = static_cast<int64>(bytes_->size());
        }
        const int64 next = base + pos;
        if (next < 0 || next > static_cast<int64>(kMaxStateBytes)) {
            return kResultFalse;
        }
        at_ = static_cast<size_t>(next);
        if (result != nullptr) {
            *result = next;
        }
        return kResultOk;
    }
    tresult PLUGIN_API tell(int64* pos) override {
        if (pos == nullptr) {
            return kInvalidArgument;
        }
        *pos = static_cast<int64>(at_);
        return kResultOk;
    }

private:
    std::string* bytes_;
    size_t at_ = 0;
};

void* loadLibrary(const std::filesystem::path& path, std::string& error) {
#if defined(_WIN32)
    HMODULE module = LoadLibraryW(path.wstring().c_str());
    if (module == nullptr) {
        error = "Windows error " + std::to_string(static_cast<unsigned long>(GetLastError()));
    }
    return reinterpret_cast<void*>(module);
#else
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char* text = dlerror();
        error = text != nullptr ? text : "unknown error";
    }
    return handle;
#endif
}

void* findSymbol(void* handle, const char* name) {
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(handle), name));
#else
    return dlsym(handle, name);
#endif
}

void closeLibrary(void* handle) {
#if defined(_WIN32)
    FreeLibrary(reinterpret_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
}

}

bool isBundleName(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.size() > 5 && lower.compare(lower.size() - 5, 5, ".vst3") == 0;
}

std::filesystem::path binaryPath(const std::filesystem::path& bundle) {
    std::error_code ec;
    if (!std::filesystem::is_directory(bundle, ec)) {
        return bundle;
    }
#if defined(_WIN32)
    return bundle / "Contents" / "x86_64-win" / bundle.filename();
#elif defined(__aarch64__)
    return bundle / "Contents" / "aarch64-linux" / (bundle.stem().string() + ".so");
#else
    return bundle / "Contents" / "x86_64-linux" / (bundle.stem().string() + ".so");
#endif
}

std::unique_ptr<Module> Module::open(const std::filesystem::path& bundle, std::string& error) {
    const std::filesystem::path binary = binaryPath(bundle);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(binary, ec)) {
        error = "The VST3 bundle has no library for this system";
        return nullptr;
    }
    std::unique_ptr<Module> module(new Module());
    std::string loadError;
    module->handle_ = loadLibrary(binary, loadError);
    if (module->handle_ == nullptr) {
        error = "The file could not be loaded: " + loadError;
        return nullptr;
    }
#if defined(_WIN32)
    using InitProc = bool (*)();
    if (auto init = reinterpret_cast<InitProc>(findSymbol(module->handle_, "InitDll"))) {
        if (!init()) {
            error = "The plugin refused to start";
            return nullptr;
        }
    }
    module->exit_ = reinterpret_cast<void (*)()>(findSymbol(module->handle_, "ExitDll"));
#else
    using EntryProc = bool (*)(void*);
    auto entry = reinterpret_cast<EntryProc>(findSymbol(module->handle_, "ModuleEntry"));
    if (entry == nullptr) {
        error = "This file is not a VST3 plugin (no ModuleEntry)";
        return nullptr;
    }
    if (!entry(module->handle_)) {
        error = "The plugin refused to start";
        return nullptr;
    }
    module->exit_ = reinterpret_cast<void (*)()>(findSymbol(module->handle_, "ModuleExit"));
#endif
    using FactoryProc = IPluginFactory* (PLUGIN_API*)();
    auto getFactory = reinterpret_cast<FactoryProc>(findSymbol(module->handle_, "GetPluginFactory"));
    IPluginFactory* factory = getFactory != nullptr ? getFactory() : nullptr;
    if (factory == nullptr) {
        error = "This file is not a VST3 plugin (no plugin factory)";
        return nullptr;
    }
    module->factory_ = factory;
    PFactoryInfo info{};
    std::string vendor;
    if (factory->getFactoryInfo(&info) == kResultOk) {
        vendor = fixed(info.vendor, PFactoryInfo::kNameSize);
    }
    IPluginFactory2* factory2 = nullptr;
    if (factory->queryInterface(IPluginFactory2::iid, reinterpret_cast<void**>(&factory2)) != kResultOk) {
        factory2 = nullptr;
    }
    const int32 count = std::min<int32>(factory->countClasses(), 256);
    for (int32 i = 0; i < count; ++i) {
        PClassInfo classInfo{};
        if (factory->getClassInfo(i, &classInfo) != kResultOk) {
            continue;
        }
        if (fixed(classInfo.category, PClassInfo::kCategorySize) != kVstAudioEffectClass) {
            continue;
        }
        ClassDesc desc;
        desc.id = hexId(classInfo.cid);
        desc.name = fixed(classInfo.name, PClassInfo::kNameSize);
        desc.vendor = vendor;
        desc.effect = true;
        if (factory2 != nullptr) {
            PClassInfo2 second{};
            if (factory2->getClassInfo2(i, &second) == kResultOk) {
                const std::string sub = fixed(second.subCategories, PClassInfo2::kSubCategoriesSize);
                if (sub.find("Instrument") != std::string::npos && sub.find("Fx") == std::string::npos) {
                    desc.effect = false;
                }
                const std::string ownVendor = fixed(second.vendor, PClassInfo2::kVendorSize);
                if (!ownVendor.empty()) {
                    desc.vendor = ownVendor;
                }
            }
        }
        module->classes_.push_back(desc);
    }
    if (factory2 != nullptr) {
        factory2->release();
    }
    return module;
}

Module::~Module() {
    if (factory_ != nullptr) {
        static_cast<IPluginFactory*>(factory_)->release();
        factory_ = nullptr;
    }
    if (exit_ != nullptr) {
        exit_();
    }
    if (handle_ != nullptr) {
        closeLibrary(handle_);
    }
}

struct Plugin::Impl {
    IComponent* component = nullptr;
    IAudioProcessor* processor = nullptr;
    IEditController* controller = nullptr;
    bool separateController = false;
    IConnectionPoint* componentPoint = nullptr;
    IConnectionPoint* controllerPoint = nullptr;
    bool active = false;
    bool processing = false;
    int inputChannels = 2;
    int outputChannels = 2;
    std::vector<float> inLeft;
    std::vector<float> inRight;
    std::vector<float> outLeft;
    std::vector<float> outRight;
    Changes changes;
};

Plugin::Plugin() : impl_(std::make_unique<Impl>()) {}

Plugin::~Plugin() {
    Impl& s = *impl_;
    stopProcessing();
    if (s.component != nullptr && s.active) {
        s.component->setActive(false);
    }
    if (s.componentPoint != nullptr && s.controllerPoint != nullptr) {
        s.componentPoint->disconnect(s.controllerPoint);
        s.controllerPoint->disconnect(s.componentPoint);
    }
    if (s.componentPoint != nullptr) {
        s.componentPoint->release();
    }
    if (s.controllerPoint != nullptr) {
        s.controllerPoint->release();
    }
    if (s.controller != nullptr) {
        s.controller->setComponentHandler(nullptr);
        if (s.separateController) {
            s.controller->terminate();
        }
        s.controller->release();
    }
    if (s.processor != nullptr) {
        s.processor->release();
    }
    if (s.component != nullptr) {
        s.component->terminate();
        s.component->release();
    }
}

std::unique_ptr<Plugin> Plugin::create(Module& module, const std::string& id, int sampleRate, int maxBlock, std::string& error) {
    TUID cid{};
    if (!parseId(id, cid) || module.factory() == nullptr) {
        error = "The VST3 plugin id is not valid";
        return nullptr;
    }
    IPluginFactory* factory = static_cast<IPluginFactory*>(module.factory());
    std::unique_ptr<Plugin> plugin(new Plugin());
    Impl& s = *plugin->impl_;
    if (factory->createInstance(cid, IComponent::iid, reinterpret_cast<void**>(&s.component)) != kResultOk || s.component == nullptr) {
        s.component = nullptr;
        error = "The VST3 plugin could not be created";
        return nullptr;
    }
    if (s.component->initialize(&hostApplication()) != kResultOk) {
        s.component->release();
        s.component = nullptr;
        error = "The VST3 plugin refused to start";
        return nullptr;
    }
    if (s.component->queryInterface(IAudioProcessor::iid, reinterpret_cast<void**>(&s.processor)) != kResultOk || s.processor == nullptr) {
        s.processor = nullptr;
        error = "This VST3 plugin does not process audio";
        return nullptr;
    }
    if (s.component->queryInterface(IEditController::iid, reinterpret_cast<void**>(&s.controller)) != kResultOk) {
        s.controller = nullptr;
        TUID controllerId{};
        if (s.component->getControllerClassId(controllerId) == kResultOk && factory->createInstance(controllerId, IEditController::iid, reinterpret_cast<void**>(&s.controller)) == kResultOk && s.controller != nullptr) {
            if (s.controller->initialize(&hostApplication()) == kResultOk) {
                s.separateController = true;
            } else {
                s.controller->release();
                s.controller = nullptr;
            }
        } else {
            s.controller = nullptr;
        }
    }
    if (s.controller != nullptr) {
        s.controller->setComponentHandler(&componentHandler());
        if (s.separateController) {
            if (s.component->queryInterface(IConnectionPoint::iid, reinterpret_cast<void**>(&s.componentPoint)) != kResultOk) {
                s.componentPoint = nullptr;
            }
            if (s.controller->queryInterface(IConnectionPoint::iid, reinterpret_cast<void**>(&s.controllerPoint)) != kResultOk) {
                s.controllerPoint = nullptr;
            }
            if (s.componentPoint != nullptr && s.controllerPoint != nullptr) {
                s.componentPoint->connect(s.controllerPoint);
                s.controllerPoint->connect(s.componentPoint);
            }
            std::string state;
            MemoryStream writer(&state);
            if (s.component->getState(&writer) == kResultOk) {
                MemoryStream reader(&state);
                s.controller->setComponentState(&reader);
            }
        }
    }
    const int32 inputs = s.component->getBusCount(kAudio, kInput);
    const int32 outputs = s.component->getBusCount(kAudio, kOutput);
    if (inputs < 1 || outputs < 1) {
        error = "This VST3 plugin has no audio input or no audio output";
        return nullptr;
    }
    if (inputs == 1 && outputs == 1) {
        SpeakerArrangement in = SpeakerArr::kStereo;
        SpeakerArrangement out = SpeakerArr::kStereo;
        s.processor->setBusArrangements(&in, 1, &out, 1);
    }
    BusInfo inInfo{};
    BusInfo outInfo{};
    if (s.component->getBusInfo(kAudio, kInput, 0, inInfo) != kResultOk || s.component->getBusInfo(kAudio, kOutput, 0, outInfo) != kResultOk) {
        error = "This VST3 plugin has no usable audio bus";
        return nullptr;
    }
    s.inputChannels = inInfo.channelCount;
    s.outputChannels = outInfo.channelCount;
    if (s.inputChannels < 1 || s.inputChannels > 2 || s.outputChannels < 1 || s.outputChannels > 2) {
        error = "This VST3 plugin needs a channel layout other than mono or stereo";
        return nullptr;
    }
    if (s.processor->canProcessSampleSize(kSample32) != kResultTrue) {
        error = "This VST3 plugin cannot process 32 bit audio";
        return nullptr;
    }
    s.component->activateBus(kAudio, kInput, 0, true);
    s.component->activateBus(kAudio, kOutput, 0, true);
    ProcessSetup setup{};
    setup.processMode = kRealtime;
    setup.symbolicSampleSize = kSample32;
    setup.maxSamplesPerBlock = std::max(maxBlock, 64);
    setup.sampleRate = static_cast<double>(std::max(sampleRate, 8000));
    if (s.processor->setupProcessing(setup) != kResultOk) {
        error = "The VST3 plugin could not be set up at this sample rate";
        return nullptr;
    }
    if (s.component->setActive(true) != kResultOk) {
        error = "The VST3 plugin could not be switched on";
        return nullptr;
    }
    s.active = true;
    const size_t frames = static_cast<size_t>(setup.maxSamplesPerBlock);
    s.inLeft.assign(frames, 0.0f);
    s.inRight.assign(frames, 0.0f);
    s.outLeft.assign(frames, 0.0f);
    s.outRight.assign(frames, 0.0f);
    if (s.controller != nullptr) {
        const int32 count = std::min<int32>(s.controller->getParameterCount(), static_cast<int32>(kMaxParams));
        for (int32 i = 0; i < count; ++i) {
            ParameterInfo info{};
            if (s.controller->getParameterInfo(i, info) != kResultOk) {
                continue;
            }
            if ((info.flags & ParameterInfo::kIsReadOnly) != 0 || (info.flags & ParameterInfo::kIsHidden) != 0 || (info.flags & ParameterInfo::kIsProgramChange) != 0) {
                continue;
            }
            ParamDesc param;
            param.id = info.id;
            param.name = utf8(info.title, 128);
            if (param.name.empty()) {
                param.name = utf8(info.shortTitle, 128);
            }
            param.low = 0.0;
            param.high = 1.0;
            param.fallback = std::isfinite(info.defaultNormalizedValue) ? std::clamp(info.defaultNormalizedValue, 0.0, 1.0) : 0.0;
            param.stepped = info.stepCount > 0;
            const double value = s.controller->getParamNormalized(info.id);
            param.value = std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : param.fallback;
            plugin->params_.push_back(param);
        }
    }
    return plugin;
}

void Plugin::setControllerValue(std::uint32_t id, double value) {
    if (impl_->controller != nullptr) {
        impl_->controller->setParamNormalized(id, std::clamp(value, 0.0, 1.0));
    }
}

double Plugin::controllerValue(std::uint32_t id) const {
    return impl_->controller != nullptr ? impl_->controller->getParamNormalized(id) : 0.0;
}

void Plugin::stopProcessing() {
    if (impl_->processor != nullptr && impl_->processing) {
        impl_->processor->setProcessing(false);
        impl_->processing = false;
    }
}

bool Plugin::process(float* left, float* right, size_t frames, const ParamChange* changes, size_t changeCount) {
    Impl& s = *impl_;
    if (s.processor == nullptr || frames == 0 || frames > s.outLeft.size()) {
        return false;
    }
    if (!s.processing) {
        s.processor->setProcessing(true);
        s.processing = true;
    }
    s.changes.clear();
    for (size_t i = 0; i < changeCount; ++i) {
        int32 index = 0;
        IParamValueQueue* queue = s.changes.addParameterData(changes[i].id, index);
        if (queue != nullptr) {
            int32 point = 0;
            queue->addPoint(0, std::clamp(changes[i].value, 0.0, 1.0), point);
        }
    }
    std::memcpy(s.inLeft.data(), left, frames * sizeof(float));
    std::memcpy(s.inRight.data(), right, frames * sizeof(float));
    if (s.inputChannels == 1) {
        for (size_t i = 0; i < frames; ++i) {
            s.inLeft[i] = 0.5f * (left[i] + right[i]);
        }
    }
    Sample32* inputs[2] = {s.inLeft.data(), s.inRight.data()};
    Sample32* outputs[2] = {s.outLeft.data(), s.outRight.data()};
    AudioBusBuffers input{};
    input.numChannels = s.inputChannels;
    input.silenceFlags = 0;
    input.channelBuffers32 = inputs;
    AudioBusBuffers output{};
    output.numChannels = s.outputChannels;
    output.silenceFlags = 0;
    output.channelBuffers32 = outputs;
    ProcessData data{};
    data.processMode = kRealtime;
    data.symbolicSampleSize = kSample32;
    data.numSamples = static_cast<int32>(frames);
    data.numInputs = 1;
    data.numOutputs = 1;
    data.inputs = &input;
    data.outputs = &output;
    data.inputParameterChanges = &s.changes;
    data.outputParameterChanges = nullptr;
    data.inputEvents = nullptr;
    data.outputEvents = nullptr;
    data.processContext = nullptr;
    if (s.processor->process(data) != kResultOk) {
        return false;
    }
    const float* outRight = s.outputChannels == 1 ? s.outLeft.data() : s.outRight.data();
    for (size_t i = 0; i < frames; ++i) {
        left[i] = std::isfinite(s.outLeft[i]) ? s.outLeft[i] : 0.0f;
        right[i] = std::isfinite(outRight[i]) ? outRight[i] : 0.0f;
    }
    return true;
}

bool Plugin::getState(std::string& bytes) {
    Impl& s = *impl_;
    if (s.component == nullptr) {
        return false;
    }
    std::string component;
    MemoryStream componentStream(&component);
    if (s.component->getState(&componentStream) != kResultOk) {
        return false;
    }
    std::string controller;
    if (s.controller != nullptr && s.separateController) {
        MemoryStream controllerStream(&controller);
        if (s.controller->getState(&controllerStream) != kResultOk) {
            controller.clear();
        }
    }
    if (8 + component.size() + controller.size() + 8 > kMaxStateBytes) {
        return false;
    }
    bytes = "NVJ3";
    const auto putLength = [&bytes](std::uint32_t length) {
        for (int i = 0; i < 4; ++i) {
            bytes.push_back(static_cast<char>((length >> (8 * i)) & 0xFF));
        }
    };
    putLength(static_cast<std::uint32_t>(component.size()));
    bytes += component;
    putLength(static_cast<std::uint32_t>(controller.size()));
    bytes += controller;
    return true;
}

bool Plugin::setState(const std::string& bytes) {
    Impl& s = *impl_;
    if (s.component == nullptr || bytes.size() < 12 || bytes.compare(0, 4, "NVJ3") != 0) {
        return false;
    }
    size_t at = 4;
    const auto takeLength = [&bytes, &at](std::uint32_t& length) {
        if (at + 4 > bytes.size()) {
            return false;
        }
        length = 0;
        for (int i = 0; i < 4; ++i) {
            length |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at + static_cast<size_t>(i)])) << (8 * i);
        }
        at += 4;
        return true;
    };
    std::uint32_t componentLength = 0;
    if (!takeLength(componentLength) || at + componentLength > bytes.size()) {
        return false;
    }
    std::string component = bytes.substr(at, componentLength);
    at += componentLength;
    std::uint32_t controllerLength = 0;
    if (!takeLength(controllerLength) || at + controllerLength > bytes.size()) {
        return false;
    }
    std::string controller = bytes.substr(at, controllerLength);
    MemoryStream componentStream(&component);
    if (s.component->setState(&componentStream) != kResultOk) {
        return false;
    }
    if (s.controller != nullptr) {
        if (s.separateController) {
            MemoryStream again(&component);
            s.controller->setComponentState(&again);
            if (!controller.empty()) {
                MemoryStream controllerStream(&controller);
                s.controller->setState(&controllerStream);
            }
        }
        for (ParamDesc& param : params_) {
            const double value = s.controller->getParamNormalized(param.id);
            if (std::isfinite(value)) {
                param.value = std::clamp(value, 0.0, 1.0);
            }
        }
    }
    return true;
}

}
