#include "core/plugin_table.hpp"

#include "core/log.hpp"
#include "core/beat_clock.hpp"
#include "core/plugin_config.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj::plugintable {

std::string boundedString(const char* text, size_t maxLength) {
    if (text == nullptr) {
        return std::string();
    }
    size_t length = 0;
    while (length < maxLength && text[length] != '\0') {
        ++length;
    }
    return std::string(text, length);
}

bool printable(const std::string& text, size_t maxLength) {
    if (text.empty() || text.size() > maxLength) {
        return false;
    }
    for (unsigned char c : text) {
        if (c < 0x20 || c == 0x7f) {
            return false;
        }
    }
    return true;
}

std::string cleanText(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) == 0x7f) {
            c = ' ';
        }
    }
    return out;
}

ParamBlock::ParamBlock() {
    for (std::atomic<float>& value : values) {
        value.store(0.5f);
    }
}

void TypedParams::init(const std::vector<PluginParamDesc>& list, const PluginConfig& config, const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex);
    descs = list;
    values.clear();
    versions.clear();
    for (const PluginParamDesc& desc : descs) {
        values.push_back(config.valueFor(key, desc));
        versions.push_back(counter++);
    }
}

bool TypedParams::set(const std::string& id, const PluginValue& value) {
    std::lock_guard<std::mutex> lock(mutex);
    for (size_t i = 0; i < descs.size(); ++i) {
        if (descs[i].id != id) {
            continue;
        }
        const PluginValue normal = normalizeParamValue(descs[i], value);
        if (normal == values[i]) {
            return false;
        }
        values[i] = normal;
        versions[i] = counter++;
        return true;
    }
    return false;
}

bool TypedParams::get(const std::string& id, PluginValue& out) {
    std::lock_guard<std::mutex> lock(mutex);
    for (size_t i = 0; i < descs.size(); ++i) {
        if (descs[i].id == id) {
            out = values[i];
            return true;
        }
    }
    return false;
}

void TypedParams::collect(std::vector<uint64_t>& applied, std::vector<Change>& out) {
    out.clear();
    std::lock_guard<std::mutex> lock(mutex);
    if (applied.size() != versions.size()) {
        applied.assign(versions.size(), 0);
    }
    for (size_t i = 0; i < versions.size(); ++i) {
        if (applied[i] != versions[i]) {
            applied[i] = versions[i];
            Change change;
            change.index = i;
            change.value = values[i];
            out.push_back(std::move(change));
        }
    }
}

PluginSyncRequest SyncChannel::buildRequest(double time, double delta, double hostBpm) {
    PluginSyncRequest request;
    request.time = time;
    request.delta = delta;
    request.hostBpm = hostBpm;
    request.quantum = quantum.load();
    if (tempoPending.exchange(false)) {
        request.flags |= NVJ_SYNC_REQUEST_TEMPO;
        request.setBpm = tempoValue.load();
        ++tempoSent;
    }
    if (transportPending.exchange(false)) {
        request.flags |= NVJ_SYNC_REQUEST_TRANSPORT;
        request.setPlaying = transportValue.load() ? 1u : 0u;
        ++transportSent;
    }
    return request;
}

void SyncChannel::restoreRequest(const PluginSyncRequest& request) {
    if ((request.flags & NVJ_SYNC_REQUEST_TEMPO) != 0u) {
        bool expected = false;
        if (tempoPending.compare_exchange_strong(expected, true)) {
            tempoValue.store(request.setBpm);
        }
        --tempoSent;
    }
    if ((request.flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u) {
        bool expected = false;
        if (transportPending.compare_exchange_strong(expected, true)) {
            transportValue.store(request.setPlaying != 0u);
        }
        --transportSent;
    }
}

void SyncChannel::publish(const PluginSyncState& value, double now) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        state = value;
        receivedAt = now;
        have = true;
        ++sequence;
    }
    ++updates;
}

bool SyncChannel::latest(PluginSyncState& out, double& at, unsigned long long& number) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!have) {
        return false;
    }
    out = state;
    at = receivedAt;
    number = sequence;
    return true;
}

bool sanitizeSyncState(PluginSyncState& state, std::string& problem) {
    if (state.status > NVJ_SYNC_ACTIVE) {
        problem = "the sync state has an unknown status " + std::to_string(state.status);
        return false;
    }
    state.flags &= (NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT);
    if ((state.flags & NVJ_SYNC_HAS_TEMPO) != 0 && !(std::isfinite(state.bpm) && state.bpm >= kPeerMinBpm && state.bpm <= kPeerMaxBpm)) {
        state.flags &= ~static_cast<uint32_t>(NVJ_SYNC_HAS_TEMPO);
        state.bpm = 0.0;
    }
    if ((state.flags & NVJ_SYNC_HAS_BEAT) != 0 && !std::isfinite(state.beat)) {
        state.flags &= ~static_cast<uint32_t>(NVJ_SYNC_HAS_BEAT);
        state.beat = 0.0;
    }
    if (!std::isfinite(state.quantum) || state.quantum < 1.0 || state.quantum > 64.0) {
        state.quantum = 0.0;
    }
    if (!std::isfinite(state.age) || state.age < 0.0) {
        state.age = 0.0;
    }
    state.age = std::min(state.age, 5.0);
    state.participants = std::min<uint32_t>(state.participants, 65535u);
    state.playing = state.playing != 0 ? 1u : 0u;
    return true;
}

void toRawSyncRequest(const PluginSyncRequest& request, NvjSyncRequest& out) {
    std::memset(&out, 0, sizeof(out));
    out.size = sizeof(NvjSyncRequest);
    out.flags = request.flags;
    out.time = request.time;
    out.delta = request.delta;
    out.host_bpm = request.hostBpm;
    out.quantum = request.quantum;
    out.set_bpm = request.setBpm;
    out.set_playing = request.setPlaying;
}

PluginSyncState fromRawSyncState(const NvjSyncState& state) {
    PluginSyncState out;
    out.status = state.status;
    out.flags = state.flags;
    out.participants = state.participants;
    out.bpm = state.bpm;
    out.beat = state.beat;
    out.quantum = state.quantum;
    out.age = state.age;
    out.playing = state.playing;
    return out;
}

void HostContext::storeError(const std::string& text) {
    std::lock_guard<std::mutex> lock(errorMutex);
    pluginError = text;
}

std::string HostContext::takeError() {
    std::lock_guard<std::mutex> lock(errorMutex);
    std::string text;
    text.swap(pluginError);
    return text;
}

namespace {

void hostLog(void* context, int32_t level, const char* message) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || message == nullptr) {
        return;
    }
    if (host->logBudget.fetch_sub(1) <= 0) {
        host->logBudget.store(-1);
        return;
    }
    std::string text = boundedString(message, kMaxLogLength);
    for (char& c : text) {
        if (static_cast<unsigned char>(c) < 0x20) {
            c = ' ';
        }
    }
    if (host->logSink != nullptr) {
        host->logSink(host->logSinkContext, static_cast<int>(level), text);
        return;
    }
    const char* label = level == NVJ_LOG_ERROR ? "error" : (level == NVJ_LOG_WARNING ? "warning" : "info");
    logLine("plugin " + host->pluginId + " " + label + ": " + text);
}

PluginHostSnapshot readSnapshot(HostContext* host) {
    PluginHostSnapshot copy;
    if (host != nullptr && host->snapshot) {
        std::lock_guard<std::mutex> lock(host->snapshot->mutex);
        copy = host->snapshot->data;
    }
    return copy;
}

int32_t hostAudio(void* context, NvjAudio* out) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || out == nullptr || out->size < sizeof(uint32_t)) {
        return NVJ_FAILED;
    }
    const PluginHostSnapshot snapshot = readSnapshot(host);
    NvjAudio full{};
    full.size = sizeof(NvjAudio);
    full.bass = snapshot.bass;
    full.mid = snapshot.mid;
    full.high = snapshot.high;
    full.level = snapshot.level;
    full.kick = snapshot.kick;
    const uint32_t given = out->size;
    std::memcpy(out, &full, std::min<size_t>(given, sizeof(full)));
    out->size = given;
    return NVJ_OK;
}

int32_t hostBeat(void* context, NvjBeat* out) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || out == nullptr || out->size < sizeof(uint32_t)) {
        return NVJ_FAILED;
    }
    const PluginHostSnapshot snapshot = readSnapshot(host);
    NvjBeat full{};
    full.size = sizeof(NvjBeat);
    full.beat = std::isfinite(snapshot.beat) ? snapshot.beat : 0.0;
    full.bpm = snapshot.bpm;
    full.beats_per_bar = snapshot.beatsPerBar;
    const uint32_t given = out->size;
    std::memcpy(out, &full, std::min<size_t>(given, sizeof(full)));
    out->size = given;
    return NVJ_OK;
}

float hostParameter(void* context, uint32_t index) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || !host->params || index >= static_cast<uint32_t>(kPluginParameters)) {
        return 0.5f;
    }
    return host->params->values[index].load();
}

int32_t hostHasCapability(void* context, const char* name) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || name == nullptr) {
        return 0;
    }
    const std::string text = boundedString(name, kMaxCapabilityLength + 1);
    if (host->isolated && text == kCapabilityIsolationProcess) {
        return 1;
    }
    if (host->isolated && text == NYREXVJ_CAP_EFFECT_GPU_PASSES) {
        return 0;
    }
    return pluginHostHasCapability(text) ? 1 : 0;
}

int32_t hostLimits(void* context, NvjLimits* out) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || out == nullptr || out->size < sizeof(uint32_t)) {
        return NVJ_FAILED;
    }
    NvjLimits full{};
    full.size = sizeof(NvjLimits);
    full.max_sources = NYREXVJ_PLUGIN_MAX_SOURCES;
    full.max_parameters = NYREXVJ_PLUGIN_MAX_PARAMETERS;
    full.frame_width = static_cast<uint32_t>(kPluginFrameWidth);
    full.frame_height = static_cast<uint32_t>(kPluginFrameHeight);
    full.frame_rate = static_cast<uint32_t>(kPluginFrameFps);
    full.modulation_rate = static_cast<uint32_t>(kModulationRate);
    full.modulation_budget_ms = static_cast<uint32_t>(kPluginModulationBudget * 1000.0);
    full.frame_budget_ms = static_cast<uint32_t>(kPluginFrameBudget * 1000.0);
    full.create_budget_ms = static_cast<uint32_t>(kPluginCreateBudget * 1000.0);
    full.load_budget_ms = static_cast<uint32_t>(kPluginLoadBudget * 1000.0);
    full.max_instances = static_cast<uint32_t>(std::max(0, host->maxInstances));
    full.log_lines_per_second = static_cast<uint32_t>(kPluginLogsPerSecond);
    full.log_line_length = static_cast<uint32_t>(kMaxLogLength);
    const uint32_t given = out->size;
    std::memcpy(out, &full, std::min<size_t>(given, sizeof(full)));
    out->size = given;
    return NVJ_OK;
}

void hostSetError(void* context, const char* message) {
    HostContext* host = static_cast<HostContext*>(context);
    if (host == nullptr || message == nullptr) {
        return;
    }
    host->storeError(cleanText(boundedString(message, kPluginMaxErrorText)));
}

}

size_t effectPictureBytes(int width, int height) {
    return static_cast<size_t>(std::max(width, 0)) * static_cast<size_t>(std::max(height, 0)) * 4u;
}

bool effectPictureSizeValid(int width, int height) {
    return width >= 1 && height >= 1 && width <= kPluginEffectMaxWidth && height <= kPluginEffectMaxHeight;
}

void pictureToPlugin(const uint8_t* source, int width, int height, uint8_t* destination) {
    const size_t row = static_cast<size_t>(width) * 4u;
    for (int y = 0; y < height; ++y) {
        const uint8_t* in = source + static_cast<size_t>(height - 1 - y) * row;
        uint8_t* out = destination + static_cast<size_t>(y) * row;
        for (size_t x = 0; x < row; x += 4) {
            const uint32_t alpha = in[x + 3];
            if (alpha == 255u) {
                out[x] = in[x];
                out[x + 1] = in[x + 1];
                out[x + 2] = in[x + 2];
                out[x + 3] = 255;
            } else if (alpha == 0u) {
                out[x] = 0;
                out[x + 1] = 0;
                out[x + 2] = 0;
                out[x + 3] = 0;
            } else {
                for (size_t c = 0; c < 3; ++c) {
                    const uint32_t value = (static_cast<uint32_t>(in[x + c]) * 255u + alpha / 2u) / alpha;
                    out[x + c] = static_cast<uint8_t>(value > 255u ? 255u : value);
                }
                out[x + 3] = static_cast<uint8_t>(alpha);
            }
        }
    }
}

void pictureFromPlugin(const uint8_t* source, int width, int height, uint8_t* destination) {
    const size_t row = static_cast<size_t>(width) * 4u;
    for (int y = 0; y < height; ++y) {
        const uint8_t* in = source + static_cast<size_t>(y) * row;
        uint8_t* out = destination + static_cast<size_t>(height - 1 - y) * row;
        for (size_t x = 0; x < row; x += 4) {
            const uint32_t alpha = in[x + 3];
            if (alpha == 255u) {
                out[x] = in[x];
                out[x + 1] = in[x + 1];
                out[x + 2] = in[x + 2];
                out[x + 3] = 255;
            } else {
                for (size_t c = 0; c < 3; ++c) {
                    out[x + c] = static_cast<uint8_t>((static_cast<uint32_t>(in[x + c]) * alpha + 127u) / 255u);
                }
                out[x + 3] = static_cast<uint8_t>(alpha);
            }
        }
    }
}

NvjHost makeHostTable(HostContext* context) {
    NvjHost table{};
    table.size = sizeof(NvjHost);
    table.api_major = NYREXVJ_PLUGIN_API_MAJOR;
    table.api_minor = NYREXVJ_PLUGIN_API_MINOR;
    table.context = context;
    table.log = hostLog;
    table.get_audio = hostAudio;
    table.get_beat = hostBeat;
    table.get_parameter = hostParameter;
    table.has_capability = hostHasCapability;
    table.get_limits = hostLimits;
    table.set_error = hostSetError;
    return table;
}

bool matchesManifest(uint32_t apiMajor, uint32_t apiMinor, const std::string& id, const PluginManifest& manifest, std::string& error, PluginErrorKind& kind) {
    if (apiMajor != manifest.apiMajor || apiMinor != manifest.apiMinor) {
        error = "the library reports API " + std::to_string(apiMajor) + "." + std::to_string(apiMinor) + " but plugin.json says " + std::to_string(manifest.apiMajor) + "." + std::to_string(manifest.apiMinor);
        kind = PluginErrorKind::Incompatible;
        return false;
    }
    if (id != manifest.id) {
        error = "the library id differs from plugin.json";
        kind = PluginErrorKind::Incompatible;
        return false;
    }
    return true;
}

bool openPlugin(const std::filesystem::path& path, NvjHost& table, DynamicLibrary& library, Guarded<NvjPlugin>& raw, std::string& error, PluginErrorKind& kind) {
    kind = PluginErrorKind::Load;
    if (!library.open(path, error)) {
        error = "the library could not be loaded: " + error;
        return false;
    }
    void* symbol = library.symbol(NYREXVJ_PLUGIN_ENTRY_NAME);
    if (symbol == nullptr) {
        error = std::string("the library has no ") + NYREXVJ_PLUGIN_ENTRY_NAME + " function";
        return false;
    }
    NvjEntryFn entry = reinterpret_cast<NvjEntryFn>(symbol);
    raw.value.size = sizeof(NvjPlugin);
    if (entry(&table, &raw.value) != NVJ_OK) {
        error = "the entry function returned an error";
        return false;
    }
    if (!raw.intact()) {
        error = "the entry function wrote behind the plugin table";
        kind = PluginErrorKind::Guard;
        return false;
    }
    if (raw.value.size > sizeof(NvjPlugin)) {
        error = "the plugin reports a table of " + std::to_string(raw.value.size) + " bytes but the host offered " + std::to_string(sizeof(NvjPlugin));
        kind = PluginErrorKind::Guard;
        return false;
    }
    return true;
}

namespace {

bool readParameterInfo(const NvjPlugin& api, uint32_t sourceIndex, uint32_t parameterIndex, PluginParamDesc& out, std::string& error, PluginErrorKind& kind) {
    Guarded<NvjParameterInfo> infoBox;
    NvjParameterInfo& info = infoBox.value;
    info.size = sizeof(NvjParameterInfo);
    if (api.get_parameter_info(sourceIndex, parameterIndex, &info) != NVJ_OK) {
        error = "get_parameter_info failed for parameter " + std::to_string(parameterIndex) + " of source " + std::to_string(sourceIndex);
        return false;
    }
    if (!infoBox.intact()) {
        error = "get_parameter_info wrote behind the parameter description";
        kind = PluginErrorKind::Guard;
        return false;
    }
    out = PluginParamDesc();
    out.id = boundedString(info.id, kPluginMaxParamId + 1);
    out.name = boundedString(info.name, kPluginMaxParamName + 1);
    out.type = static_cast<PluginParamType>(info.type);
    out.minimum = info.minimum;
    out.maximum = info.maximum;
    out.defaultNumber = info.default_number;
    out.defaultText = boundedString(info.default_text, kPluginMaxStringValue + 1);
    out.unit = boundedString(info.unit, kPluginMaxParamUnit + 1);
    out.description = boundedString(info.description, kPluginMaxParamDescription + 1);
    if (info.enum_count > kPluginMaxEnumOptions) {
        error = "parameter " + out.id + " has more than " + std::to_string(kPluginMaxEnumOptions) + " options";
        return false;
    }
    for (uint32_t i = 0; i < info.enum_count; ++i) {
        out.options.push_back(boundedString(info.enum_names[i], kPluginMaxOptionName + 1));
    }
    return true;
}

}

void fillValue(const PluginParamDesc& desc, const PluginValue& value, NvjValue& out) {
    std::memset(&out, 0, sizeof(out));
    out.size = sizeof(NvjValue);
    out.type = static_cast<uint32_t>(desc.type);
    out.number = value.number;
    const size_t length = std::min(value.text.size(), static_cast<size_t>(NYREXVJ_PLUGIN_MAX_STRING - 1));
    std::memcpy(out.text, value.text.data(), length);
    out.text[length] = '\0';
}

bool readValue(const NvjValue& value, PluginValue& out) {
    if (value.size < sizeof(uint32_t)) {
        return false;
    }
    out.number = value.number;
    out.text = boundedString(value.text, kPluginMaxStringValue);
    return true;
}

bool readGpuEffect(const NvjPlugin& api, uint32_t sourceIndex, RawSource& source) {
    Guarded<NvjGpuEffect> box;
    NvjGpuEffect& effect = box.value;
    effect.size = sizeof(NvjGpuEffect);
    for (NvjGpuPass& pass : effect.passes) {
        pass.size = sizeof(NvjGpuPass);
        pass.scale = 1.0f;
    }
    const int32_t answer = api.describe_gpu_effect(sourceIndex, &effect);
    if (!box.intact()) {
        source.gpuNote = "describe_gpu_effect wrote behind the description, the effect runs on the processor";
        return false;
    }
    if (answer != NVJ_OK) {
        source.gpuNote = "the plugin offers no graphics card passes for this effect, it runs on the processor";
        return false;
    }
    if (effect.pass_count == 0 || effect.pass_count > NYREXVJ_PLUGIN_MAX_GPU_PASSES) {
        source.gpuNote = "describe_gpu_effect gave " + std::to_string(effect.pass_count) + " passes (1 to " + std::to_string(NYREXVJ_PLUGIN_MAX_GPU_PASSES) + " are allowed), the effect runs on the processor";
        return false;
    }
    std::vector<PluginGpuPass> passes;
    for (uint32_t p = 0; p < effect.pass_count; ++p) {
        const NvjGpuPass& raw = effect.passes[p];
        PluginGpuPass pass;
        const std::string text = boundedString(raw.fragment, NYREXVJ_PLUGIN_MAX_GPU_SOURCE + 1);
        pass.fragment = text;
        pass.scale = raw.scale;
        pass.feedback = (raw.flags & NVJ_GPU_PASS_FEEDBACK) != 0;
        if ((raw.flags & ~NVJ_GPU_PASS_FEEDBACK) != 0) {
            source.gpuNote = "pass " + std::to_string(p + 1) + " uses flags this NyrexVJ does not know, the effect runs on the processor";
            return false;
        }
        passes.push_back(std::move(pass));
    }
    std::string problem;
    if (!validateGpuPasses(passes, problem)) {
        source.gpuNote = problem + ", the effect runs on the processor";
        return false;
    }
    source.gpuPasses = std::move(passes);
    return true;
}

bool readPluginTable(const NvjPlugin& api, RawDescription& out, std::string& error, PluginErrorKind& kind, const PluginManifest* manifest, bool readGpu) {
    kind = PluginErrorKind::Load;
    if (api.size < offsetof(NvjPlugin, source_count) + sizeof(uint32_t)) {
        error = "the plugin table is too small";
        return false;
    }
    if (api.api_major != NYREXVJ_PLUGIN_API_MAJOR || api.api_minor > NYREXVJ_PLUGIN_API_MINOR) {
        error = "the library reports API " + std::to_string(api.api_major) + "." + std::to_string(api.api_minor);
        kind = PluginErrorKind::Incompatible;
        return false;
    }
    out.apiMajor = api.api_major;
    out.apiMinor = api.api_minor;
    out.id = boundedString(api.id, kMaxPluginIdLength + 1);
    if (manifest != nullptr && !matchesManifest(out.apiMajor, out.apiMinor, out.id, *manifest, error, kind)) {
        return false;
    }
    out.name = boundedString(api.name, kMaxPluginNameLength + 1);
    out.version = boundedString(api.version, 32);
    if (!NYREXVJ_HAS_FIELD(&api, NvjPlugin, get_source) || !NYREXVJ_HAS_FIELD(&api, NvjPlugin, create) || !NYREXVJ_HAS_FIELD(&api, NvjPlugin, destroy) || api.get_source == nullptr || api.create == nullptr || api.destroy == nullptr) {
        error = "the plugin does not provide get_source, create and destroy";
        return false;
    }
    const bool extended = api.api_minor >= 2;
    const bool effectKinds = api.api_minor >= 3;
    const uint32_t sourceLimit = extended ? NYREXVJ_PLUGIN_MAX_SOURCES_V12 : NYREXVJ_PLUGIN_MAX_SOURCES;
    if (api.source_count == 0 || api.source_count > sourceLimit) {
        error = "the plugin reports " + std::to_string(api.source_count) + " sources (1 to " + std::to_string(sourceLimit) + " are allowed)";
        return false;
    }
    const bool hasInfo = extended && NYREXVJ_HAS_FIELD(&api, NvjPlugin, get_parameter_info) && api.get_parameter_info != nullptr;
    const bool hasSetter = extended && NYREXVJ_HAS_FIELD(&api, NvjPlugin, set_parameter) && api.set_parameter != nullptr;
    const bool hasSync = extended && NYREXVJ_HAS_FIELD(&api, NvjPlugin, sync_update) && api.sync_update != nullptr;
    const bool hasProcess = effectKinds && NYREXVJ_HAS_FIELD(&api, NvjPlugin, process_frame) && api.process_frame != nullptr;
    const bool hasGpu = api.api_minor >= 4 && NYREXVJ_HAS_FIELD(&api, NvjPlugin, describe_gpu_effect) && api.describe_gpu_effect != nullptr;
    for (uint32_t i = 0; i < api.source_count; ++i) {
        Guarded<NvjSourceInfo> infoBox;
        NvjSourceInfo& info = infoBox.value;
        info.size = sizeof(NvjSourceInfo);
        if (api.get_source(i, &info) != NVJ_OK) {
            error = "get_source failed for source " + std::to_string(i);
            return false;
        }
        if (!infoBox.intact()) {
            error = "get_source wrote behind the source description of source " + std::to_string(i);
            kind = PluginErrorKind::Guard;
            return false;
        }
        RawSource source;
        source.id = boundedString(info.id, kMaxPluginIdLength + 1);
        source.name = boundedString(info.name, kMaxPluginNameLength + 1);
        source.kind = info.kind;
        source.parameterCount = info.parameter_count;
        if (!validPluginId(source.id) || !printable(source.name, kMaxPluginNameLength)) {
            error = "source " + std::to_string(i) + " has an invalid id or name";
            return false;
        }
        if (source.kind == kPluginSourceKindModulation) {
            if (!NYREXVJ_HAS_FIELD(&api, NvjPlugin, modulation) || api.modulation == nullptr) {
                error = "source " + source.id + " is a modulation source but the plugin has no modulation function";
                return false;
            }
        } else if (source.kind == kPluginSourceKindFrame) {
            if (!NYREXVJ_HAS_FIELD(&api, NvjPlugin, frame) || api.frame == nullptr) {
                error = "source " + source.id + " is a frame source but the plugin has no frame function";
                return false;
            }
        } else if (source.kind == kPluginSourceKindSync && extended) {
            if (!hasSync) {
                error = "source " + source.id + " is a sync source but the plugin has no sync_update function";
                return false;
            }
        } else if (source.kind == kPluginSourceKindEffect && effectKinds) {
            if (!hasProcess) {
                error = "source " + source.id + " is a video effect but the plugin has no process_frame function";
                return false;
            }
            if (hasGpu && readGpu) {
                readGpuEffect(api, i, source);
            } else if (hasGpu) {
                source.gpuNote = "the plugin runs in a process of its own, graphics card passes are only used for plugins in the program; the effect runs on the processor";
            }
        } else {
            error = "source " + source.id + " has an unknown kind";
            return false;
        }
        const bool typed = hasInfo && source.parameterCount > 0;
        if (source.kind == kPluginSourceKindEffect && source.parameterCount > 0 && !typed) {
            error = "the video effect " + source.id + " has parameters, so the plugin must describe them with get_parameter_info";
            return false;
        }
        const uint32_t parameterLimit = typed ? NYREXVJ_PLUGIN_MAX_PARAMETERS_V12 : NYREXVJ_PLUGIN_MAX_PARAMETERS;
        if (info.parameter_count > parameterLimit) {
            error = "source " + source.id + " has more than " + std::to_string(parameterLimit) + " parameters";
            return false;
        }
        if (typed) {
            if (!hasSetter) {
                error = "source " + source.id + " has typed parameters but the plugin has no set_parameter function";
                return false;
            }
            source.typed = true;
            for (uint32_t p = 0; p < source.parameterCount; ++p) {
                PluginParamDesc desc;
                if (!readParameterInfo(api, i, p, desc, error, kind)) {
                    return false;
                }
                source.params.push_back(std::move(desc));
            }
        } else {
            for (int p = 0; p < kPluginParameters; ++p) {
                source.parameterNames[static_cast<size_t>(p)] = static_cast<uint32_t>(p) < source.parameterCount ? boundedString(info.parameter_names[p], 25) : std::string();
            }
        }
        out.sources.push_back(std::move(source));
    }
    return true;
}

bool checkDescription(const RawDescription& description, const PluginManifest& manifest, std::vector<PluginSourceDesc>& sources, std::string& error, PluginErrorKind& kind) {
    kind = PluginErrorKind::Load;
    sources.clear();
    if (!matchesManifest(description.apiMajor, description.apiMinor, description.id, manifest, error, kind)) {
        return false;
    }
    const bool extended = description.apiMinor >= 2;
    const size_t sourceLimit = extended ? kPluginMaxSourcesTyped : kPluginMaxSourcesLegacy;
    if (description.sources.empty() || description.sources.size() > sourceLimit) {
        error = "the plugin reports " + std::to_string(description.sources.size()) + " sources (1 to " + std::to_string(sourceLimit) + " are allowed)";
        return false;
    }
    const PluginCategory* category = manifest.category.empty() ? nullptr : findPluginCategory(manifest.category);
    if (!manifest.category.empty() && category == nullptr) {
        error = "the category in plugin.json is not known";
        kind = PluginErrorKind::Incompatible;
        return false;
    }
    for (size_t i = 0; i < description.sources.size(); ++i) {
        const RawSource& raw = description.sources[i];
        PluginSourceDesc desc;
        desc.id = raw.id;
        desc.name = raw.name;
        desc.kind = static_cast<int>(raw.kind);
        if (!validPluginId(desc.id) || !printable(desc.name, kMaxPluginNameLength)) {
            error = "source " + std::to_string(i) + " has an invalid id or name";
            return false;
        }
        if (desc.kind != kPluginSourceKindModulation && desc.kind != kPluginSourceKindFrame && !(desc.kind == kPluginSourceKindSync && extended) && !(desc.kind == kPluginSourceKindEffect && description.apiMinor >= 3)) {
            error = "source " + desc.id + " has an unknown kind";
            return false;
        }
        if (category != nullptr && category->sourceKind != kSourceKindNone && desc.kind != category->sourceKind) {
            error = "source " + desc.id + " does not fit the category " + manifest.category + " in plugin.json";
            kind = PluginErrorKind::Incompatible;
            return false;
        }
        if (category == nullptr && desc.kind == kPluginSourceKindSync) {
            error = "source " + desc.id + " is a sync source, plugin.json must say \"category\": \"sync.provider\"";
            kind = PluginErrorKind::Incompatible;
            return false;
        }
        if (category == nullptr && desc.kind == kPluginSourceKindEffect) {
            error = "source " + desc.id + " is a video effect, plugin.json must say \"category\": \"effect.video\"";
            kind = PluginErrorKind::Incompatible;
            return false;
        }
        const size_t parameterLimit = raw.typed ? kPluginMaxParametersTyped : static_cast<size_t>(kPluginParameters);
        if (raw.parameterCount > parameterLimit || (raw.typed && raw.params.size() != raw.parameterCount)) {
            error = "source " + desc.id + " has more than " + std::to_string(parameterLimit) + " parameters";
            return false;
        }
        desc.parameterCount = static_cast<int>(raw.parameterCount);
        desc.typed = raw.typed;
        if (desc.kind == kPluginSourceKindEffect && description.apiMinor >= 4) {
            std::string problem;
            if (raw.gpuPasses.empty() || validateGpuPasses(raw.gpuPasses, problem)) {
                desc.gpuPasses = raw.gpuPasses;
                desc.gpuNote = raw.gpuNote;
            } else {
                desc.gpuNote = problem + ", the effect runs on the processor";
            }
        }
        if (raw.typed) {
            for (const PluginParamDesc& param : raw.params) {
                std::string problem;
                if (!validateParamDesc(param, problem)) {
                    error = "source " + desc.id + ": " + problem;
                    return false;
                }
                for (const PluginParamDesc& other : desc.params) {
                    if (other.id == param.id) {
                        error = "source " + desc.id + " has two parameters with the id " + param.id;
                        return false;
                    }
                }
                desc.params.push_back(param);
            }
        } else {
            for (int p = 0; p < kPluginParameters; ++p) {
                std::string name = raw.parameterNames[static_cast<size_t>(p)];
                if (p < desc.parameterCount && !printable(name, 24)) {
                    name = "Parameter " + std::to_string(p + 1);
                }
                if (p >= desc.parameterCount) {
                    name.clear();
                }
                desc.parameterNames[static_cast<size_t>(p)] = name;
                if (p < desc.parameterCount) {
                    desc.params.push_back(legacyParamDesc(p, name));
                }
            }
        }
        for (const PluginSourceDesc& other : sources) {
            if (other.id == desc.id) {
                error = "two sources use the id " + desc.id;
                return false;
            }
        }
        desc.key = pluginSourceKey(manifest.id, desc.id);
        sources.push_back(std::move(desc));
    }
    return true;
}

}
