#include "audio/audio_plugin_host.hpp"

#include "audio/vst3_host.hpp"

#include "core/dynlib.hpp"
#include "core/log.hpp"
#include "core/ws_codec.hpp"

#include <clap/clap.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace nvj::audioplug {

namespace {

std::filesystem::path pathOf(const std::string& utf8) {
#if defined(_WIN32)
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return std::filesystem::path(utf8);
#endif
}

std::string utf8Of(const std::filesystem::path& path) {
#if defined(_WIN32)
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
#else
    return path.string();
#endif
}

const void* hostExtension(const clap_host_t*, const char*) {
    return nullptr;
}

void hostRequestRestart(const clap_host_t*) {
}

void hostRequestProcess(const clap_host_t*) {
}

void hostRequestCallback(const clap_host_t*) {
}

const clap_host_t* sharedHost() {
    static clap_host_t host = [] {
        clap_host_t h{};
        h.clap_version = CLAP_VERSION;
        h.host_data = nullptr;
        h.name = "NyrexVJ";
        h.vendor = "MarlonXDev";
        h.url = "https://github.com/MarlonXDev/NyrexVJ";
        h.version = "0.123.0";
        h.get_extension = hostExtension;
        h.request_restart = hostRequestRestart;
        h.request_process = hostRequestProcess;
        h.request_callback = hostRequestCallback;
        return h;
    }();
    return &host;
}

bool hasFeature(const clap_plugin_descriptor_t* desc, const char* feature) {
    if (desc == nullptr || desc->features == nullptr) {
        return false;
    }
    for (const char* const* f = desc->features; *f != nullptr; ++f) {
        if (std::strcmp(*f, feature) == 0) {
            return true;
        }
    }
    return false;
}

std::string safeText(const char* text, size_t limit) {
    if (text == nullptr) {
        return std::string();
    }
    size_t length = 0;
    while (length < limit && text[length] != '\0') {
        ++length;
    }
    return std::string(text, length);
}

struct ParamEvent {
    std::uint32_t id = 0;
    double value = 0.0;
};

}

std::string makeKey(const std::string& file, const std::string& id) {
    return file + "#" + id;
}

bool splitKey(const std::string& key, std::string& file, std::string& id) {
    const size_t at = key.find('#');
    if (at == std::string::npos || at == 0 || at + 1 >= key.size()) {
        return false;
    }
    file = key.substr(0, at);
    id = key.substr(at + 1);
    return file.find('/') == std::string::npos && file.find('\\') == std::string::npos && file.find("..") == std::string::npos;
}

bool isPluginFileName(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.size() > 5 && lower.compare(lower.size() - 5, 5, ".clap") == 0;
}

std::string encodeState(const std::string& bytes) {
    return ws::base64Encode(bytes);
}

bool decodeState(const std::string& text, std::string& bytes) {
    if (text.size() > kMaxStateBytes * 2) {
        return false;
    }
    return ws::base64Decode(text, bytes) && bytes.size() <= kMaxStateBytes;
}

void deinterleave(const float* stereo, float* left, float* right, size_t frames) {
    for (size_t i = 0; i < frames; ++i) {
        left[i] = stereo[i * 2];
        right[i] = stereo[i * 2 + 1];
    }
}

void interleave(const float* left, const float* right, float* stereo, size_t frames) {
    for (size_t i = 0; i < frames; ++i) {
        const float l = left[i];
        const float r = right[i];
        stereo[i * 2] = std::isfinite(l) ? l : 0.0f;
        stereo[i * 2 + 1] = std::isfinite(r) ? r : 0.0f;
    }
}

struct Instance::Impl {
    const clap_plugin_t* plugin = nullptr;
    const clap_plugin_params_t* params = nullptr;
    const clap_plugin_state_t* state = nullptr;
    bool activated = false;
    bool processing = false;
    std::int64_t steadyTime = 0;
    std::vector<float> inLeft;
    std::vector<float> inRight;
    std::vector<float> outLeft;
    std::vector<float> outRight;
    std::array<ParamEvent, kParamQueueSize> queue{};
    std::atomic<size_t> queueHead{0};
    std::atomic<size_t> queueTail{0};
    std::array<clap_event_param_value_t, kParamQueueSize> blockEvents{};
    size_t blockCount = 0;
    std::unique_ptr<vst3::Plugin> vst3;
    std::array<vst3::ParamChange, kParamQueueSize> vst3Changes{};
};

namespace {

uint32_t eventsSize(const clap_input_events_t* list) {
    const auto* impl = static_cast<const Instance::Impl*>(list->ctx);
    return static_cast<uint32_t>(impl->blockCount);
}

}

}

namespace nvj::audioplug {

namespace {

const clap_event_header_t* eventsGet(const clap_input_events_t* list, uint32_t index) {
    const auto* impl = static_cast<const Instance::Impl*>(list->ctx);
    if (index >= impl->blockCount) {
        return nullptr;
    }
    return &impl->blockEvents[index].header;
}

bool eventsPush(const clap_output_events_t*, const clap_event_header_t*) {
    return true;
}

int64_t streamWrite(const clap_ostream_t* stream, const void* buffer, uint64_t size) {
    auto* out = static_cast<std::string*>(stream->ctx);
    if (out->size() + size > kMaxStateBytes) {
        return -1;
    }
    out->append(static_cast<const char*>(buffer), static_cast<size_t>(size));
    return static_cast<int64_t>(size);
}

struct ReadCursor {
    const std::string* bytes = nullptr;
    size_t at = 0;
};

int64_t streamRead(const clap_istream_t* stream, void* buffer, uint64_t size) {
    auto* cursor = static_cast<ReadCursor*>(stream->ctx);
    const size_t left = cursor->bytes->size() - cursor->at;
    const size_t count = std::min<size_t>(left, static_cast<size_t>(size));
    if (count > 0) {
        std::memcpy(buffer, cursor->bytes->data() + cursor->at, count);
        cursor->at += count;
    }
    return static_cast<int64_t>(count);
}

}

Instance::Instance() : impl_(std::make_unique<Impl>()) {}

Instance::~Instance() {
    if (impl_ && impl_->vst3) {
        impl_->vst3.reset();
    }
    if (impl_ && impl_->plugin) {
        stopProcessing();
        if (impl_->activated) {
            impl_->plugin->deactivate(impl_->plugin);
        }
        impl_->plugin->destroy(impl_->plugin);
        impl_->plugin = nullptr;
    }
}

void Instance::stopProcessing() {
    if (impl_ && impl_->vst3) {
        impl_->vst3->stopProcessing();
    }
    if (impl_ && impl_->plugin && impl_->processing) {
        impl_->plugin->stop_processing(impl_->plugin);
        impl_->processing = false;
    }
}

void Instance::setParam(std::uint32_t id, double value) {
    for (ParamDesc& param : params_) {
        if (param.id == id) {
            param.value = std::clamp(value, std::min(param.low, param.high), std::max(param.low, param.high));
            value = param.value;
        }
    }
    const size_t head = impl_->queueHead.load(std::memory_order_relaxed);
    const size_t next = (head + 1) % kParamQueueSize;
    if (next == impl_->queueTail.load(std::memory_order_acquire)) {
        return;
    }
    impl_->queue[head] = ParamEvent{id, value};
    impl_->queueHead.store(next, std::memory_order_release);
    if (impl_->vst3) {
        impl_->vst3->setControllerValue(id, value);
    }
}

bool Instance::process(float* stereo, size_t frames) {
    Impl& s = *impl_;
    if (s.vst3) {
        if (failed_.load(std::memory_order_relaxed) || frames == 0 || frames > kMaxFramesPerBlock) {
            return false;
        }
        size_t count = 0;
        size_t tail = s.queueTail.load(std::memory_order_relaxed);
        const size_t head = s.queueHead.load(std::memory_order_acquire);
        while (tail != head && count < s.vst3Changes.size()) {
            s.vst3Changes[count++] = vst3::ParamChange{s.queue[tail].id, s.queue[tail].value};
            tail = (tail + 1) % kParamQueueSize;
        }
        s.queueTail.store(tail, std::memory_order_release);
        if (bypass_.load(std::memory_order_relaxed) && count == 0) {
            return true;
        }
        deinterleave(stereo, s.inLeft.data(), s.inRight.data(), frames);
        if (!s.vst3->process(s.inLeft.data(), s.inRight.data(), frames, s.vst3Changes.data(), count)) {
            failed_.store(true, std::memory_order_relaxed);
            return false;
        }
        if (!bypass_.load(std::memory_order_relaxed)) {
            interleave(s.inLeft.data(), s.inRight.data(), stereo, frames);
        }
        return true;
    }
    if (s.plugin == nullptr || failed_.load(std::memory_order_relaxed) || frames == 0 || frames > kMaxFramesPerBlock) {
        return false;
    }
    s.blockCount = 0;
    size_t tail = s.queueTail.load(std::memory_order_relaxed);
    const size_t head = s.queueHead.load(std::memory_order_acquire);
    while (tail != head && s.blockCount < s.blockEvents.size()) {
        clap_event_param_value_t& event = s.blockEvents[s.blockCount++];
        std::memset(&event, 0, sizeof(event));
        event.header.size = sizeof(clap_event_param_value_t);
        event.header.time = 0;
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        event.header.type = CLAP_EVENT_PARAM_VALUE;
        event.header.flags = 0;
        event.param_id = s.queue[tail].id;
        event.cookie = nullptr;
        event.note_id = -1;
        event.port_index = -1;
        event.channel = -1;
        event.key = -1;
        event.value = s.queue[tail].value;
        tail = (tail + 1) % kParamQueueSize;
    }
    s.queueTail.store(tail, std::memory_order_release);
    if (bypass_.load(std::memory_order_relaxed) && s.blockCount == 0) {
        return true;
    }
    if (!s.processing) {
        if (!s.plugin->start_processing(s.plugin)) {
            failed_.store(true, std::memory_order_relaxed);
            return false;
        }
        s.processing = true;
    }
    deinterleave(stereo, s.inLeft.data(), s.inRight.data(), frames);
    float* inputs[2] = {s.inLeft.data(), s.inRight.data()};
    float* outputs[2] = {s.outLeft.data(), s.outRight.data()};
    clap_audio_buffer_t input{};
    input.data32 = inputs;
    input.channel_count = 2;
    clap_audio_buffer_t output{};
    output.data32 = outputs;
    output.channel_count = 2;
    clap_input_events_t inEvents{};
    inEvents.ctx = &s;
    inEvents.size = eventsSize;
    inEvents.get = eventsGet;
    clap_output_events_t outEvents{};
    outEvents.ctx = nullptr;
    outEvents.try_push = eventsPush;
    clap_process_t process{};
    process.steady_time = s.steadyTime;
    process.frames_count = static_cast<uint32_t>(frames);
    process.transport = nullptr;
    process.audio_inputs = &input;
    process.audio_outputs = &output;
    process.audio_inputs_count = 1;
    process.audio_outputs_count = 1;
    process.in_events = &inEvents;
    process.out_events = &outEvents;
    const clap_process_status status = s.plugin->process(s.plugin, &process);
    s.steadyTime += static_cast<std::int64_t>(frames);
    if (status == CLAP_PROCESS_ERROR) {
        failed_.store(true, std::memory_order_relaxed);
        return false;
    }
    if (!bypass_.load(std::memory_order_relaxed)) {
        interleave(s.outLeft.data(), s.outRight.data(), stereo, frames);
    }
    return true;
}

bool Instance::saveState(std::string& encoded) const {
    if (impl_->vst3) {
        std::string bytes;
        if (!impl_->vst3->getState(bytes)) {
            return false;
        }
        encoded = encodeState(bytes);
        return true;
    }
    if (impl_->plugin == nullptr || impl_->state == nullptr) {
        return false;
    }
    std::string bytes;
    clap_ostream_t stream{};
    stream.ctx = &bytes;
    stream.write = streamWrite;
    if (!impl_->state->save(impl_->plugin, &stream)) {
        return false;
    }
    encoded = encodeState(bytes);
    return true;
}

bool Instance::loadState(const std::string& encoded) {
    if (impl_->vst3) {
        std::string bytes;
        if (encoded.empty() || !decodeState(encoded, bytes) || !impl_->vst3->setState(bytes)) {
            return false;
        }
        for (ParamDesc& param : params_) {
            param.value = impl_->vst3->controllerValue(param.id);
        }
        return true;
    }
    if (impl_->plugin == nullptr || impl_->state == nullptr || encoded.empty()) {
        return false;
    }
    std::string bytes;
    if (!decodeState(encoded, bytes)) {
        return false;
    }
    ReadCursor cursor{&bytes, 0};
    clap_istream_t stream{};
    stream.ctx = &cursor;
    stream.read = streamRead;
    if (!impl_->state->load(impl_->plugin, &stream)) {
        return false;
    }
    if (impl_->params != nullptr) {
        for (ParamDesc& param : params_) {
            double value = param.value;
            if (impl_->params->get_value(impl_->plugin, param.id, &value)) {
                param.value = value;
            }
        }
    }
    return true;
}

struct Host::Library {
    DynamicLibrary library;
    std::unique_ptr<vst3::Module> vst3;
    const clap_plugin_entry_t* entry = nullptr;
    const clap_plugin_factory_t* factory = nullptr;
    std::string file;
    bool ready = false;
};

Host::Host() = default;

Host::~Host() = default;

Host& Host::instance() {
    static Host host;
    return host;
}

std::filesystem::path Host::folder() const {
    return pathOf(userDataDir()) / "clap";
}

std::filesystem::path Host::vst3Folder() const {
    return pathOf(userDataDir()) / "vst3";
}

void Host::setEnabled(bool enabled) {
    enabled_ = enabled;
}

int Host::scan(std::string& message) {
    namespace fs = std::filesystem;
    message.clear();
    if (!enabled_) {
        message = "Audio plugins are switched off";
        return 0;
    }
    std::error_code ec;
    fs::create_directories(folder(), ec);
    std::vector<fs::path> files;
    std::vector<fs::path> roots{folder()};
    for (const std::string& extra : extraFolders_) {
        roots.push_back(pathOf(extra));
    }
    for (const fs::path& root : roots) {
        std::vector<fs::path> found;
        std::error_code listError;
        for (fs::directory_iterator it(root, listError), end; !listError && it != end; it.increment(listError)) {
            std::error_code entryError;
            if (it->is_regular_file(entryError) && isPluginFileName(utf8Of(it->path().filename()))) {
                found.push_back(it->path());
            }
        }
        std::sort(found.begin(), found.end());
        files.insert(files.end(), found.begin(), found.end());
    }
    int added = 0;
    for (const fs::path& file : files) {
        const std::string fileName = utf8Of(file.filename());
        bool known = false;
        for (const std::unique_ptr<Library>& library : libraries_) {
            known = known || library->file == fileName;
        }
        if (known) {
            continue;
        }
        if (static_cast<int>(libraries_.size()) >= kMaxPluginFiles) {
            message = "Only the first 64 audio plugin files are loaded";
            break;
        }
        auto library = std::make_unique<Library>();
        library->file = fileName;
        std::string error;
        PluginDesc failure;
        failure.file = fileName;
        failure.name = utf8Of(file.stem());
        if (!library->library.open(file, error)) {
            failure.error = "The file could not be loaded: " + error;
        } else {
            library->entry = static_cast<const clap_plugin_entry_t*>(library->library.symbol("clap_entry"));
            if (library->entry == nullptr) {
                failure.error = "This file is not a CLAP plugin (no clap_entry)";
            } else if (!clap_version_is_compatible(library->entry->clap_version)) {
                failure.error = "This plugin was built for a CLAP version this program does not know";
            } else if (!library->entry->init(utf8Of(file).c_str())) {
                failure.error = "The plugin refused to start";
            } else {
                library->factory = static_cast<const clap_plugin_factory_t*>(library->entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
                if (library->factory == nullptr) {
                    failure.error = "The plugin file offers no plugins";
                } else {
                    library->ready = true;
                }
            }
        }
        if (!library->ready) {
            logLine("CLAP " + fileName + ": " + failure.error);
            plugins_.push_back(failure);
            libraries_.push_back(std::move(library));
            continue;
        }
        const uint32_t count = std::min<uint32_t>(library->factory->get_plugin_count(library->factory), kMaxPluginsPerFile);
        for (uint32_t i = 0; i < count; ++i) {
            const clap_plugin_descriptor_t* desc = library->factory->get_plugin_descriptor(library->factory, i);
            if (desc == nullptr || desc->id == nullptr) {
                continue;
            }
            PluginDesc plugin;
            plugin.file = fileName;
            plugin.id = safeText(desc->id, 256);
            plugin.name = safeText(desc->name, 256);
            plugin.vendor = safeText(desc->vendor, 256);
            plugin.key = makeKey(fileName, plugin.id);
            plugin.effect = hasFeature(desc, CLAP_PLUGIN_FEATURE_AUDIO_EFFECT);
            if (plugin.name.empty()) {
                plugin.name = plugin.id;
            }
            if (!plugin.effect) {
                plugin.error = "This plugin is not an audio effect";
            }
            plugins_.push_back(plugin);
            ++added;
        }
        libraries_.push_back(std::move(library));
    }
    added += scanVst3(message);
    if (message.empty()) {
        message = std::to_string(added) + " audio plugins found";
    }
    return added;
}

std::shared_ptr<Instance> Host::create(const std::string& key, int sampleRate, std::string& error) {
    if (!enabled_) {
        error = "Audio plugins are switched off";
        return nullptr;
    }
    std::string file;
    std::string id;
    if (!splitKey(key, file, id)) {
        error = "The audio plugin name is not valid";
        return nullptr;
    }
    const PluginDesc* desc = nullptr;
    for (const PluginDesc& plugin : plugins_) {
        if (plugin.key == key) {
            desc = &plugin;
        }
    }
    if (desc == nullptr) {
        error = "This audio plugin is not installed";
        return nullptr;
    }
    if (!desc->effect) {
        error = "This plugin is not an audio effect";
        return nullptr;
    }
    Library* library = nullptr;
    for (const std::unique_ptr<Library>& candidate : libraries_) {
        if (candidate->file == file && candidate->ready) {
            library = candidate.get();
        }
    }
    if (library == nullptr) {
        error = "The audio plugin file is not loaded";
        return nullptr;
    }
    std::shared_ptr<Instance> instance(new Instance());
    instance->key_ = key;
    instance->name_ = desc->name;
    Instance::Impl& s = *instance->impl_;
    if (library->vst3) {
        s.vst3 = vst3::Plugin::create(*library->vst3, id, sampleRate, static_cast<int>(kMaxFramesPerBlock), error);
        if (!s.vst3) {
            return nullptr;
        }
        s.inLeft.assign(kMaxFramesPerBlock, 0.0f);
        s.inRight.assign(kMaxFramesPerBlock, 0.0f);
        instance->params_ = s.vst3->params();
        return instance;
    }
    s.plugin = library->factory->create_plugin(library->factory, sharedHost(), id.c_str());
    if (s.plugin == nullptr) {
        error = "The audio plugin could not be created";
        return nullptr;
    }
    if (!s.plugin->init(s.plugin)) {
        s.plugin->destroy(s.plugin);
        s.plugin = nullptr;
        error = "The audio plugin refused to start";
        return nullptr;
    }
    s.inLeft.assign(kMaxFramesPerBlock, 0.0f);
    s.inRight.assign(kMaxFramesPerBlock, 0.0f);
    s.outLeft.assign(kMaxFramesPerBlock, 0.0f);
    s.outRight.assign(kMaxFramesPerBlock, 0.0f);
    if (!s.plugin->activate(s.plugin, static_cast<double>(std::max(sampleRate, 8000)), 1, static_cast<uint32_t>(kMaxFramesPerBlock))) {
        error = "The audio plugin could not be switched on at this sample rate";
        return nullptr;
    }
    s.activated = true;
    s.params = static_cast<const clap_plugin_params_t*>(s.plugin->get_extension(s.plugin, CLAP_EXT_PARAMS));
    s.state = static_cast<const clap_plugin_state_t*>(s.plugin->get_extension(s.plugin, CLAP_EXT_STATE));
    if (s.params != nullptr) {
        const uint32_t count = std::min<uint32_t>(s.params->count(s.plugin), 512u);
        for (uint32_t i = 0; i < count; ++i) {
            clap_param_info_t info{};
            if (!s.params->get_info(s.plugin, i, &info)) {
                continue;
            }
            if ((info.flags & CLAP_PARAM_IS_HIDDEN) != 0 || (info.flags & CLAP_PARAM_IS_READONLY) != 0) {
                continue;
            }
            ParamDesc param;
            param.id = info.id;
            param.name = safeText(info.name, CLAP_NAME_SIZE);
            param.low = std::isfinite(info.min_value) ? info.min_value : 0.0;
            param.high = std::isfinite(info.max_value) ? info.max_value : 1.0;
            param.fallback = std::isfinite(info.default_value) ? info.default_value : param.low;
            param.stepped = (info.flags & CLAP_PARAM_IS_STEPPED) != 0;
            double value = param.fallback;
            if (s.params->get_value(s.plugin, info.id, &value) && std::isfinite(value)) {
                param.value = value;
            } else {
                param.value = param.fallback;
            }
            instance->params_.push_back(param);
        }
    }
    return instance;
}

int Host::scanVst3(std::string& message) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(vst3Folder(), ec);
    std::vector<fs::path> bundles;
    std::vector<fs::path> roots{vst3Folder()};
    for (const std::string& extra : extraFolders_) {
        roots.push_back(pathOf(extra));
    }
    for (const fs::path& root : roots) {
        std::vector<fs::path> found;
        std::error_code listError;
        for (fs::directory_iterator it(root, listError), end; !listError && it != end; it.increment(listError)) {
            if (vst3::isBundleName(utf8Of(it->path().filename()))) {
                found.push_back(it->path());
            }
        }
        std::sort(found.begin(), found.end());
        bundles.insert(bundles.end(), found.begin(), found.end());
    }
    int added = 0;
    for (const fs::path& bundle : bundles) {
        const std::string fileName = utf8Of(bundle.filename());
        bool known = false;
        for (const std::unique_ptr<Library>& library : libraries_) {
            known = known || library->file == fileName;
        }
        if (known) {
            continue;
        }
        if (static_cast<int>(libraries_.size()) >= kMaxPluginFiles) {
            message = "Only the first 64 audio plugin files are loaded";
            break;
        }
        auto library = std::make_unique<Library>();
        library->file = fileName;
        std::string error;
        library->vst3 = vst3::Module::open(bundle, error);
        if (!library->vst3) {
            PluginDesc failure;
            failure.file = fileName;
            failure.name = utf8Of(bundle.stem());
            failure.error = error;
            logLine("VST3 " + fileName + ": " + error);
            plugins_.push_back(failure);
            libraries_.push_back(std::move(library));
            continue;
        }
        library->ready = true;
        const std::vector<vst3::ClassDesc>& classes = library->vst3->classes();
        if (classes.empty()) {
            PluginDesc failure;
            failure.file = fileName;
            failure.name = utf8Of(bundle.stem());
            failure.error = "The plugin file offers no plugins";
            plugins_.push_back(failure);
        }
        for (size_t i = 0; i < classes.size() && i < static_cast<size_t>(kMaxPluginsPerFile); ++i) {
            PluginDesc plugin;
            plugin.file = fileName;
            plugin.id = classes[i].id;
            plugin.name = classes[i].name.empty() ? classes[i].id : classes[i].name;
            plugin.vendor = classes[i].vendor;
            plugin.key = makeKey(fileName, plugin.id);
            plugin.effect = classes[i].effect;
            plugin.format = "VST3";
            if (!plugin.effect) {
                plugin.error = "This plugin is not an audio effect";
            }
            plugins_.push_back(plugin);
            ++added;
        }
        libraries_.push_back(std::move(library));
    }
    return added;
}

}
