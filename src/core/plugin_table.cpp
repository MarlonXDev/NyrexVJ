#include "core/plugin_table.hpp"

#include "core/log.hpp"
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

bool readPluginTable(const NvjPlugin& api, RawDescription& out, std::string& error, PluginErrorKind& kind, const PluginManifest* manifest) {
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
    if (api.source_count == 0 || api.source_count > NYREXVJ_PLUGIN_MAX_SOURCES) {
        error = "the plugin reports " + std::to_string(api.source_count) + " sources (1 to " + std::to_string(NYREXVJ_PLUGIN_MAX_SOURCES) + " are allowed)";
        return false;
    }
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
        if (info.parameter_count > NYREXVJ_PLUGIN_MAX_PARAMETERS) {
            error = "source " + source.id + " has more than " + std::to_string(NYREXVJ_PLUGIN_MAX_PARAMETERS) + " parameters";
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
        } else {
            error = "source " + source.id + " has an unknown kind";
            return false;
        }
        for (int p = 0; p < kPluginParameters; ++p) {
            source.parameterNames[static_cast<size_t>(p)] = static_cast<uint32_t>(p) < source.parameterCount ? boundedString(info.parameter_names[p], 25) : std::string();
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
    if (description.sources.empty() || description.sources.size() > NYREXVJ_PLUGIN_MAX_SOURCES) {
        error = "the plugin reports " + std::to_string(description.sources.size()) + " sources (1 to " + std::to_string(NYREXVJ_PLUGIN_MAX_SOURCES) + " are allowed)";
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
        if (raw.parameterCount > NYREXVJ_PLUGIN_MAX_PARAMETERS) {
            error = "source " + desc.id + " has more than " + std::to_string(NYREXVJ_PLUGIN_MAX_PARAMETERS) + " parameters";
            return false;
        }
        if (desc.kind != kPluginSourceKindModulation && desc.kind != kPluginSourceKindFrame) {
            error = "source " + desc.id + " has an unknown kind";
            return false;
        }
        desc.parameterCount = static_cast<int>(raw.parameterCount);
        for (int p = 0; p < kPluginParameters; ++p) {
            std::string name = raw.parameterNames[static_cast<size_t>(p)];
            if (p < desc.parameterCount && !printable(name, 24)) {
                name = "Parameter " + std::to_string(p + 1);
            }
            if (p >= desc.parameterCount) {
                name.clear();
            }
            desc.parameterNames[static_cast<size_t>(p)] = name;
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
