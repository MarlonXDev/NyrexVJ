#include "app/app.hpp"
#include "core/guarded.hpp"
#include "app/plugin_previews.hpp"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "core/official_plugins.hpp"
#include "core/plugin_params.hpp"
#include "core/sha256.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/effect_library.hpp"
#include "render/ffgl_host.hpp"
#include "app/audio_plugin_sync.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kPluginWarn(1.0f, 0.55f, 0.2f, 1.0f);
const ImVec4 kPluginBad(1.0f, 0.4f, 0.35f, 1.0f);

struct SourceChoice {
    std::string key;
    std::string label;
};

std::string labelFor(const PluginHost& host, const std::string& key) {
    const PluginSourceDesc* source = host.findSource(key);
    if (source == nullptr) {
        return key;
    }
    std::string pluginId;
    std::string sourceId;
    splitPluginSourceKey(key, pluginId, sourceId);
    const PluginInfo* info = host.find(pluginId);
    return (info != nullptr ? info->entry.manifest.name : pluginId) + ": " + source->name;
}

std::vector<SourceChoice> loadedChoices(const PluginHost& host, int kind) {
    std::vector<SourceChoice> choices;
    for (const PluginInfo& info : host.plugins()) {
        if (info.state != PluginState::Loaded) {
            continue;
        }
        for (const PluginSourceDesc& source : info.sources) {
            if (source.kind == kind) {
                choices.push_back({source.key, info.entry.manifest.name + ": " + source.name});
            }
        }
    }
    return choices;
}

bool pickSource(PluginHost& host, const char* id, int kind, const std::string& current, std::string& chosen, float width) {
    std::string preview = tr("None");
    if (!current.empty()) {
        preview = labelFor(host, current);
        if (host.findSource(current) == nullptr) {
            preview += std::string(" (") + tr("not available") + ")";
        }
    }
    bool changed = false;
    ImGui::SetNextItemWidth(std::min(width, ui::rowFieldWidth()));
    if (ui::beginCombo(id, preview.c_str())) {
        if (ImGui::Selectable(tr("None"), current.empty())) {
            chosen.clear();
            changed = true;
        }
        for (const SourceChoice& choice : loadedChoices(host, kind)) {
            if (ImGui::Selectable(choice.label.c_str(), current == choice.key)) {
                chosen = choice.key;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

std::string percentSafe(const std::string& text) {
    std::string out;
    for (char c : text) {
        out += c;
        if (c == '%') {
            out += '%';
        }
    }
    return out;
}

void drawTypedParameters(PluginHost& host, const PluginSourceDesc& source, bool withoutSliders = false) {
    ImGui::PushID(source.key.c_str());
    ImGui::Indent();
    bool anyChange = false;
    const std::vector<int> sliderParams = withoutSliders ? effectSlotParams(source.params) : std::vector<int>();
    const auto onSlider = [&](const PluginParamDesc& param) {
        return std::find(sliderParams.begin(), sliderParams.end(), static_cast<int>(&param - source.params.data())) != sliderParams.end();
    };
    for (const PluginParamDesc& param : source.params) {
        if (withoutSliders && onSlider(param)) {
            continue;
        }
        PluginValue current;
        host.typedParameter(source.key, param.id, current);
        PluginValue next = current;
        bool changed = false;
        bool commit = false;
        ImGui::PushID(param.id.c_str());
        ImGui::SetNextItemWidth(ui::px(220.0f));
        switch (param.type) {
        case PluginParamType::Float: {
            float value = static_cast<float>(current.number);
            const std::string format = std::string("%.2f") + (param.unit.empty() ? std::string() : " " + percentSafe(param.unit));
            if (ui::sliderFloat(param.name.c_str(), &value, static_cast<float>(param.minimum), static_cast<float>(param.maximum), format.c_str())) {
                next.number = value;
                changed = true;
            }
            commit = ui::editCommitted();
            break;
        }
        case PluginParamType::Integer: {
            int value = static_cast<int>(current.number);
            const std::string format = std::string("%d") + (param.unit.empty() ? std::string() : " " + percentSafe(param.unit));
            if (ui::sliderInt(param.name.c_str(), &value, static_cast<int>(param.minimum), static_cast<int>(param.maximum), format.c_str())) {
                next.number = value;
                changed = true;
            }
            commit = ui::editCommitted();
            break;
        }
        case PluginParamType::Boolean: {
            bool value = current.number >= 0.5;
            if (ImGui::Checkbox(param.name.c_str(), &value)) {
                next.number = value ? 1.0 : 0.0;
                changed = true;
                commit = true;
            }
            break;
        }
        case PluginParamType::Enum: {
            const size_t index = static_cast<size_t>(std::clamp(current.number, 0.0, static_cast<double>(param.options.empty() ? 0 : param.options.size() - 1)));
            const char* preview = index < param.options.size() ? param.options[index].c_str() : "";
            if (ui::beginCombo(param.name.c_str(), preview)) {
                for (size_t i = 0; i < param.options.size(); ++i) {
                    if (ImGui::Selectable(param.options[i].c_str(), i == index)) {
                        next.number = static_cast<double>(i);
                        changed = true;
                        commit = true;
                    }
                }
                ImGui::EndCombo();
            }
            break;
        }
        case PluginParamType::String: {
            char buffer[kPluginMaxStringValue + 1];
            utf::copyTo(buffer, current.text);
            if (ImGui::InputText(param.name.c_str(), buffer, sizeof(buffer))) {
                next.text = buffer;
                changed = true;
            }
            commit = ImGui::IsItemDeactivatedAfterEdit();
            break;
        }
        }
        if (!param.description.empty() && ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", param.description.c_str());
        }
        if (changed) {
            host.setTypedParameter(source.key, param.id, next);
        }
        anyChange = anyChange || commit;
        ImGui::PopID();
    }
    if (!source.params.empty() && ImGui::SmallButton(tr("Reset to defaults"))) {
        for (const PluginParamDesc& param : source.params) {
            if (withoutSliders && onSlider(param)) {
                continue;
            }
            host.setTypedParameter(source.key, param.id, defaultParamValue(param));
        }
        anyChange = true;
    }
    if (anyChange) {
        host.saveConfig();
    }
    ImGui::Unindent();
    ImGui::PopID();
}

std::string categoryLabel(const std::string& category) {
    std::string out;
    size_t start = 0;
    while (start <= category.size()) {
        size_t end = category.find(", ", start);
        if (end == std::string::npos) {
            end = category.size();
        }
        const std::string part = category.substr(start, end - start);
        const char* label = part.c_str();
        if (part == "sync.provider") {
            label = tr("Sync provider");
        } else if (part == "source.audio") {
            label = tr("Audio source");
        } else if (part == "source.video") {
            label = tr("Video source");
        } else if (part == "control.input") {
            label = tr("Control input");
        } else if (part == "control.output") {
            label = tr("Control output");
        } else if (part == "effect.video") {
            label = tr("Video effect");
        } else if (part == "effect.audio") {
            label = tr("Audio effect");
        } else if (part == "service.background") {
            label = tr("Background service");
        }
        out += out.empty() ? std::string() : std::string(", ");
        out += label;
        if (end >= category.size()) {
            break;
        }
        start = end + 2;
    }
    return out;
}

const char* sourceKindLabel(int kind) {
    if (kind == kPluginSourceKindFrame) {
        return tr("Image source");
    }
    if (kind == kPluginSourceKindSync) {
        return tr("Sync source");
    }
    if (kind == kPluginSourceKindEffect) {
        return tr("Video effect");
    }
    return tr("Modulation source");
}

void drawParameters(PluginHost& host, const std::string& key) {
    const PluginSourceDesc* source = host.findSource(key);
    if (source != nullptr && source->typed) {
        drawTypedParameters(host, *source);
        return;
    }
    if (source == nullptr || source->parameterCount <= 0) {
        return;
    }
    std::array<float, kPluginParameters> values = host.config().parametersFor(key);
    ImGui::PushID(key.c_str());
    ImGui::Indent();
    for (int p = 0; p < source->parameterCount && p < kPluginParameters; ++p) {
        ImGui::PushID(p);
        float value = values[static_cast<size_t>(p)];
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::sliderFloat(source->parameterNames[static_cast<size_t>(p)].c_str(), &value, 0.0f, 1.0f, "%.2f")) {
            host.setParameter(key, p, value);
        }
        if (ui::editCommitted()) {
            host.saveConfig();
        }
        ImGui::PopID();
    }
    ImGui::Unindent();
    ImGui::PopID();
}

const char* errorKindLabel(PluginErrorKind kind) {
    switch (kind) {
    case PluginErrorKind::Load:
        return tr("Load error");
    case PluginErrorKind::Incompatible:
        return tr("Not compatible");
    case PluginErrorKind::CallFailed:
        return tr("Call failed");
    case PluginErrorKind::Exception:
        return tr("Exception");
    case PluginErrorKind::Timeout:
        return tr("Time budget exceeded");
    case PluginErrorKind::BadOutput:
        return tr("Invalid result");
    case PluginErrorKind::Guard:
        return tr("Memory guard");
    case PluginErrorKind::Limit:
        return tr("Limit reached");
    case PluginErrorKind::Crash:
        return tr("Process stopped");
    default:
        return tr("Failed");
    }
}

const char* stateLabel(PluginState state) {
    switch (state) {
    case PluginState::Loading:
        return tr("Loading");
    case PluginState::Loaded:
        return tr("Loaded");
    case PluginState::Failed:
        return tr("Failed");
    case PluginState::SafeMode:
        return tr("Safe mode: the plugin was running when NyrexVJ crashed.");
    case PluginState::Incompatible:
        return tr("Not compatible");
    default:
        return tr("Not enabled");
    }
}

ImVec4 stateColor(PluginState state) {
    switch (state) {
    case PluginState::Loaded:
        return ui::kAccent;
    case PluginState::Failed:
    case PluginState::SafeMode:
    case PluginState::Incompatible:
        return kPluginBad;
    default:
        return ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
    }
}

struct OfficialPlugins {
    enum class Phase { Idle, Loading, Ready, Failed };
    std::mutex mutex;
    Phase phase = Phase::Idle;
    official::Index index;
    std::string error;
    std::string installing;
    std::string message;
    bool messageGood = false;
    bool rescan = false;
    std::atomic<unsigned long long> received{0};
    std::atomic<unsigned long long> total{0};
    std::atomic<bool> cancel{false};
    std::thread worker;

    ~OfficialPlugins() {
        cancel = true;
        if (worker.joinable()) {
            worker.join();
        }
    }

    bool busy() {
        std::lock_guard<std::mutex> lock(mutex);
        return phase == Phase::Loading || !installing.empty();
    }

    void start(std::function<void()> job) {
        if (worker.joinable()) {
            worker.join();
        }
        worker = std::thread(guarded("Plugin files", std::move(job)));
    }
};

OfficialPlugins& officialPlugins() {
    static OfficialPlugins state;
    return state;
}

void loadOfficialList() {
    OfficialPlugins& state = officialPlugins();
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.phase = OfficialPlugins::Phase::Loading;
        state.error.clear();
        state.message.clear();
    }
    state.start([&state]() {
        platform::HttpResult result;
        official::Index index;
        std::string error;
        bool ok = platform::httpGet(official::kIndexUrl, result) && result.status == 200;
        if (!ok) {
            if (result.status == 404) {
                error = "There are no official plugins yet";
            } else {
                error = "The list of official plugins could not be loaded";
            }
            if (!result.error.empty()) {
                logLine("Official plugins: " + result.error);
            }
        } else {
            ok = official::parseIndex(std::string(result.body.begin(), result.body.end()), pluginPlatformKey(), index, error);
        }
        if (ok) {
            const std::filesystem::path cacheDir = pluginsFolder(userDataDir()).parent_path() / "cache";
            for (const official::Entry& entry : index.plugins) {
                if (!entry.hasPreview || state.cancel.load()) {
                    continue;
                }
                const std::filesystem::path target = pluginpreviews::cachedIndexPreview(cacheDir, entry.id, entry.version);
                std::error_code ec;
                if (target.empty() || std::filesystem::exists(target, ec)) {
                    continue;
                }
                std::filesystem::create_directories(target.parent_path(), ec);
                const std::filesystem::path part = target.parent_path() / (entry.id + ".part");
                platform::DownloadResult image;
                const bool fetched = platform::httpDownload(entry.preview.url, pathToUtf8(part), official::kMaxPreviewBytes, [&state](unsigned long long, unsigned long long) {
                    return !state.cancel.load();
                }, image) && image.status == 200;
                std::string hex;
                if (fetched && std::filesystem::file_size(part, ec) == entry.preview.size && sha256FileHex(part, hex) && hex == entry.preview.sha256) {
                    std::filesystem::rename(part, target, ec);
                }
                std::filesystem::remove(part, ec);
            }
        }
        std::lock_guard<std::mutex> lock(state.mutex);
        state.index = index;
        state.error = error;
        state.phase = ok ? OfficialPlugins::Phase::Ready : OfficialPlugins::Phase::Failed;
    });
}

void installOfficialPlugin(const official::Entry& entry, const std::filesystem::path& pluginsDir) {
    OfficialPlugins& state = officialPlugins();
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.installing = entry.id;
        state.message.clear();
    }
    state.received = 0;
    state.total = entry.download.size;
    state.cancel = false;
    state.start([&state, entry, pluginsDir]() {
        const std::filesystem::path work = pluginsDir.parent_path() / "cache" / "plugin-install";
        std::error_code ec;
        std::filesystem::create_directories(work, ec);
        const std::filesystem::path zip = work / (entry.id + ".zip");
        platform::DownloadResult download;
        const bool fetched = platform::httpDownload(entry.download.url, pathToUtf8(zip), official::kMaxPluginBytes, [&state](unsigned long long received, unsigned long long) {
            state.received = received;
            return !state.cancel.load();
        }, download) && download.status == 200;
        std::string error;
        const bool ok = fetched && official::installFromZip(zip, pluginsDir, entry, error);
        if (!fetched) {
            error = "The plugin could not be downloaded";
            if (!download.error.empty()) {
                logLine("Official plugin " + entry.id + ": " + download.error);
            }
        }
        std::filesystem::remove(zip, ec);
        logLine(ok ? "Official plugin installed: " + entry.id + " " + entry.version : "Official plugin " + entry.id + " not installed: " + error);
        std::lock_guard<std::mutex> lock(state.mutex);
        state.installing.clear();
        state.message = ok ? std::string() : error;
        state.messageGood = ok;
        state.rescan = ok;
    });
}

void drawOfficialPlugins(PluginHost& host) {
    OfficialPlugins& state = officialPlugins();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Plugins made by the NyrexVJ project. The list and the files come from the NyrexVJ-Plugins repository on GitHub and are checked against their checksums before they are installed. Nothing from this computer is sent. A new plugin starts switched off."));
    ImGui::PopTextWrapPos();
    bool rescan = false;
    OfficialPlugins::Phase phase;
    official::Index index;
    std::string error;
    std::string installing;
    std::string message;
    bool messageGood = false;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        rescan = state.rescan;
        state.rescan = false;
        phase = state.phase;
        index = state.index;
        error = state.error;
        installing = state.installing;
        message = state.message;
        messageGood = state.messageGood;
    }
    if (rescan) {
        host.rescan();
    }
    const bool busy = phase == OfficialPlugins::Phase::Loading || !installing.empty();
    ImGui::BeginDisabled(busy);
    if (ImGui::Button(phase == OfficialPlugins::Phase::Idle ? tr("Show the official plugins") : tr("Check again"))) {
        loadOfficialList();
    }
    ImGui::EndDisabled();
    ui::sameLineIfRoom(ui::buttonWidth(tr("Open on GitHub")));
    if (ImGui::Button(tr("Open on GitHub"))) {
        platform::openUrl(official::kRepositoryUrl);
    }
    if (phase == OfficialPlugins::Phase::Loading) {
        ImGui::TextDisabled("%s", tr("Loading the list..."));
        return;
    }
    if (phase == OfficialPlugins::Phase::Failed) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(kPluginWarn, "%s", trMessage(error).c_str());
        ImGui::PopTextWrapPos();
        return;
    }
    if (phase != OfficialPlugins::Phase::Ready) {
        return;
    }
    if (!message.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(messageGood ? ImVec4(0.45f, 0.9f, 0.55f, 1.0f) : kPluginWarn, "%s", trMessage(message).c_str());
        ImGui::PopTextWrapPos();
    }
    if (index.plugins.empty()) {
        ImGui::TextDisabled("%s", tr("There are no official plugins yet."));
        return;
    }
    const std::string language = languageCode(currentLanguage());
    const std::filesystem::path previewCache = pluginsFolder(userDataDir()).parent_path() / "cache";
    for (const official::Entry& entry : index.plugins) {
        ImGui::PushID(entry.id.c_str());
        ImGui::Separator();
        const unsigned int preview = entry.hasPreview ? pluginpreviews::texture(pluginpreviews::cachedIndexPreview(previewCache, entry.id, entry.version)) : 0u;
        if (preview != 0) {
            ImGui::Image(ui::texId(preview), ImVec2(ui::px(128.0f), ui::px(72.0f)), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            ImGui::SameLine();
        }
        ImGui::BeginGroup();
        ImGui::TextUnformatted(entry.name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("%s", entry.version.c_str());
        const std::string text = official::localizedDescription(entry, language);
        if (!text.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", text.c_str());
            ImGui::PopTextWrapPos();
        }
        const PluginInfo* info = host.find(entry.id);
        const std::string have = info != nullptr ? info->entry.manifest.version : std::string();
        if (installing == entry.id) {
            const unsigned long long total = state.total.load();
            const float done = total > 0 ? static_cast<float>(static_cast<double>(state.received.load()) / static_cast<double>(total)) : 0.0f;
            ImGui::ProgressBar(std::clamp(done, 0.0f, 1.0f), ImVec2(ui::px(220.0f), 0.0f), tr("Downloading..."));
        } else if (!entry.available) {
            ImGui::TextDisabled("%s", tr("Not offered for this system"));
        } else if (have.empty()) {
            ImGui::BeginDisabled(busy);
            if (ImGui::Button(tr("Install"))) {
                installOfficialPlugin(entry, pluginsFolder(userDataDir()));
            }
            ImGui::EndDisabled();
        } else if (official::compareVersions(have, entry.version) < 0) {
            const bool running = info != nullptr && info->state != PluginState::NotEnabled && info->state != PluginState::SafeMode && info->state != PluginState::Failed && info->state != PluginState::Incompatible;
            ImGui::BeginDisabled(busy || running);
            const std::string label = std::string(tr("Update to")) + " " + entry.version;
            if (ImGui::Button(label.c_str())) {
                installOfficialPlugin(entry, pluginsFolder(userDataDir()));
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextDisabled("%s %s", tr("Installed:"), have.c_str());
            if (running) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%s", tr("Switch the plugin off below first, then update it."));
                ImGui::PopTextWrapPos();
            }
        } else {
            ImGui::TextColored(ImVec4(0.45f, 0.9f, 0.55f, 1.0f), "%s %s", tr("Installed:"), have.c_str());
        }
        ImGui::EndGroup();
        ImGui::PopID();
    }
}

void drawPluginEntry(PluginHost& host, const PluginInfo& info, const std::function<void(const PluginSourceDesc&)>& effectRow) {
    const std::string id = info.entry.manifest.id;
    const std::string folder = utf::fromPath(info.entry.directory.filename());
    ImGui::PushID(folder.c_str());
    const unsigned int preview = pluginpreviews::texture(pluginpreviews::officialPreview(info.entry.directory, id));
    if (preview != 0) {
        ImGui::Image(ui::texId(preview), ImVec2(ui::px(96.0f), ui::px(54.0f)), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        ImGui::SameLine();
        ImGui::BeginGroup();
    }
    ImGui::TextUnformatted(info.entry.manifest.name.empty() ? folder.c_str() : info.entry.manifest.name.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("%s", info.entry.manifest.version.c_str());
    ImGui::SetItemTooltip("%s\nAPI %u.%u", info.entry.directory.string().c_str(), info.entry.manifest.apiMajor, info.entry.manifest.apiMinor);
    const std::string category = pluginEffectiveCategory(info);
    if (!category.empty()) {
        ImGui::TextDisabled("%s: %s", tr("Category"), categoryLabel(category).c_str());
    }
    if (preview != 0) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Official plugin"));
        ImGui::EndGroup();
    }
    if (!info.entry.manifest.requiredCapabilities.empty()) {
        std::string needs;
        for (const std::string& capability : info.entry.manifest.requiredCapabilities) {
            needs += needs.empty() ? std::string() : std::string(", ");
            needs += capability;
        }
        ImGui::TextDisabled("%s: %s", tr("Needs"), needs.c_str());
    }
    if (info.state == PluginState::Loaded) {
        std::string uses;
        for (const std::string& capability : pluginUsedCapabilities(info)) {
            uses += uses.empty() ? std::string() : std::string(", ");
            uses += capability;
        }
        if (!uses.empty()) {
            ImGui::TextDisabled("%s: %s", tr("Uses"), uses.c_str());
            ImGui::SetItemTooltip("%s", tr("The functions of NyrexVJ that the sources of this plugin rely on. A function that a plugin does not have is not called, and the plugin runs as before."));
        }
    }
    const bool blocked = info.state == PluginState::SafeMode || info.state == PluginState::Incompatible;
    ImGui::BeginDisabled(blocked);
    bool on = host.config().isEnabled(id) && !blocked;
    if (ImGui::Checkbox(tr("Enable"), &on)) {
        host.setEnabled(id, on);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextColored(stateColor(info.state), "%s", stateLabel(info.state));
    bool boxed = host.isolated(id);
    ImGui::BeginDisabled(blocked || (!boxed && !host.isolationAvailable()));
    if (ImGui::Checkbox(tr("Run in its own process"), &boxed)) {
        host.setIsolated(id, boxed);
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", host.isolationAvailable() ? tr("The plugin runs in a separate process. If it crashes or hangs, only that process is stopped and NyrexVJ keeps running. This protects against crashes, it is not a sandbox: the plugin keeps the same rights as NyrexVJ.") : tr("Plugin processes are not available on this system."));
    if (info.state == PluginState::SafeMode) {
        ui::sameLineIfRoom(ui::buttonWidth(tr("Enable again")));
        if (ImGui::SmallButton(tr("Enable again"))) {
            host.clearSafeMode(id);
        }
    }
    if (!info.message.empty() && (info.state == PluginState::Failed || info.state == PluginState::Incompatible)) {
        ImGui::PushStyleColor(ImGuiCol_Text, kPluginWarn);
        ImGui::TextWrapped("[%s] %s", errorKindLabel(info.errorKind), trMessage(info.message).c_str());
        ImGui::PopStyleColor();
    }
    if (info.state == PluginState::Failed) {
        ImGui::TextDisabled("%s", tr("A failed plugin stays switched off until NyrexVJ is restarted."));
    }
    if (info.state == PluginState::Loaded) {
        ImGui::TextDisabled("%s: %s", tr("Mode"), host.isolated(id) && host.isolationAvailable() ? tr("Own process") : tr("In NyrexVJ"));
        const bool usedForSync = !host.config().sync.source.empty();
        for (const PluginSourceDesc& source : info.sources) {
            ImGui::BulletText("%s  (%s)", source.name.c_str(), sourceKindLabel(source.kind));
            if (source.kind == kPluginSourceKindEffect) {
                effectRow(source);
                continue;
            }
            if (source.kind != kPluginSourceKindSync) {
                continue;
            }
            const PluginRunStats stats = host.runnerStats(source.key);
            if (usedForSync && host.config().sync.source == source.key) {
                ImGui::SameLine();
                ImGui::TextColored(ui::kAccent, "%s", tr("Used for the clock"));
            }
            if (stats.failed && !stats.error.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, kPluginWarn);
                ImGui::TextWrapped("[%s] %s", errorKindLabel(stats.errorKind), trMessage(stats.error).c_str());
                ImGui::PopStyleColor();
            } else if (stats.running && stats.restarts > 0) {
                ImGui::TextColored(kPluginWarn, "%s %u", tr("Restarts"), stats.restarts);
            }
            if (source.typed && !source.params.empty()) {
                drawTypedParameters(host, source);
            }
        }
    }
    ImGui::Spacing();
    ImGui::PopID();
}

}

bool officialPluginsContacted() {
    OfficialPlugins& state = officialPlugins();
    std::lock_guard<std::mutex> lock(state.mutex);
    return state.phase != OfficialPlugins::Phase::Idle;
}

void App::drawPluginEffectRow(const PluginSourceDesc& source) {
    if (!plugins_) {
        return;
    }
    ImGui::PushID(source.key.c_str());
    ImGui::Indent();
    const std::string name = pluginEffectName(source.key);
    const int index = effectIndexByName(name);
    const PluginEffectUse use = engine_.pluginEffectUse(source.key);
    ImGui::TextDisabled("%s: %s", tr("Effect name"), name.c_str());
    ImGui::SetItemTooltip("%s", tr("This name is saved in projects. Find the effect in the effect list."));
    if (use.instances > 0) {
        ImGui::TextDisabled("%s: %d", tr("Instances in use"), use.instances);
        if (use.frames > 0) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s %.1f ms", tr("Plugin time"), use.latencyMs);
            ImGui::SetItemTooltip("%s", tr("Time from the picture handed to the plugin to its answer."));
        }
        if (use.isolated) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", tr("Own process"));
        }
        if (use.measured > 0) {
            ImGui::TextDisabled(tr("Delay on screen: %d frames (%.0f ms), at most %d frames"), static_cast<int>(use.delayFrames), use.delayMs, static_cast<int>(use.delayFramesMax));
            ImGui::SetItemTooltip("%s", tr("Measured while the effect runs: the frames from the read back of the picture to the frame that shows the result of the plugin. It includes the read back, the plugin and the upload, and not the display."));
        }
        if (use.reads > 0) {
            ImGui::TextDisabled(tr("Pictures read back %d, handed to the plugin %d, answered %d, frames that repeated an older result %d"), static_cast<int>(use.reads), static_cast<int>(use.handed), static_cast<int>(use.frames), static_cast<int>(use.repeated));
            ImGui::SetItemTooltip("%s", tr("A picture is dropped while the plugin is still busy with the one before, and the effect then repeats its last result."));
        }
    }
    if (use.gpuOffered) {
        if (use.gpuRunning > 0) {
            if (use.gpuTimed) {
                ImGui::TextDisabled(tr("Runs on the graphics card: %.2f ms, at most %.2f ms"), use.gpuMs, use.gpuMsMax);
            } else {
                ImGui::TextDisabled("%s", tr("Runs on the graphics card"));
            }
            ImGui::SetItemTooltip("%s", tr("The plugin described shader passes and NyrexVJ draws them in its own frame, without delay. If the passes take longer than 6 ms three frames in a row, or do not compile, the effect goes back to the processor."));
        } else {
            ImGui::TextDisabled("%s", tr("Can run on the graphics card"));
        }
    }
    if (!use.gpuError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kPluginWarn);
        ImGui::TextWrapped("%s", trMessage(use.gpuError).c_str());
        ImGui::PopStyleColor();
    }
    if (!use.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kPluginWarn);
        ImGui::TextWrapped("%s", trMessage(use.error).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::BeginDisabled(index < 0);
    if (ImGui::SmallButton(tr("Add to the selected layer"))) {
        addEffectToLayer(index, selectedLayer_);
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Add to master")));
    if (ImGui::SmallButton(tr("Add to master"))) {
        addEffectToMaster(index);
    }
    ImGui::EndDisabled();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("The first four number parameters are the sliders of the effect. All other parameters are set here."));
    ImGui::PopTextWrapPos();
    PluginHost& host = *plugins_;
    if (source.typed && !source.params.empty()) {
        drawTypedParameters(host, source, true);
    }
    ImGui::Unindent();
    ImGui::PopID();
}

void App::drawPluginFrameSlot(int slot) {
    if (!plugins_ || slot < 0 || slot >= kPluginFrameSlots) {
        return;
    }
    PluginHost& host = *plugins_;
    const std::string current = host.config().frames[static_cast<size_t>(slot)];
    std::string chosen;
    ImGui::PushID("pluginFrame");
    if (pickSource(host, trId("Plugin source", "pluginFramePick"), kPluginSourceKindFrame, current, chosen, -90.0f)) {
        host.assignFrame(slot, chosen);
    }
    drawParameters(host, host.config().frames[static_cast<size_t>(slot)]);
    ImGui::PopID();
    ImGui::TextDisabled("%s", tr("Plugins are switched on in Settings, Plugins."));
    if (ImGui::SmallButton(tr("Open plugin settings"))) {
        openSettings(SettingsPlugins);
    }
}

void App::drawPluginsPage() {
    if (!plugins_) {
        return;
    }
    PluginHost& host = *plugins_;
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(kPluginWarn, "%s", tr("Plugins are native code and run with the same rights as NyrexVJ. There is no sandbox. Enable only plugins from sources you trust."));
    if (!host.allowLoading()) {
        ImGui::TextDisabled("%s", tr("Plugins are switched off for this session."));
    }
    ImGui::PopTextWrapPos();

    if (ui::section(tr("FFGL plugins (experimental)"))) {
        ffgl::Host& ffglHost = ffgl::Host::instance();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("FFGL 2 video effects from other makers, as Resolume uses them. They draw on the graphics card inside NyrexVJ: a faulty plugin can freeze or crash the program. Try a plugin before a show."));
        ImGui::PopTextWrapPos();
        bool ffglOn = settings_.ffglEnabled;
        if (ImGui::Checkbox(tr("Load FFGL plugins"), &ffglOn)) {
            settings_.ffglEnabled = ffglOn;
            saveSettings(settings_);
            ffglHost.setEnabled(ffglOn && host.allowLoading());
            if (ffglHost.enabled()) {
                ffgl::refreshFfglEffects(ffgl::ffglMessage());
                engine_.syncEffects();
                assetsDirty_ = true;
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Open FFGL folder")));
        if (ImGui::Button(tr("Open FFGL folder"))) {
            std::error_code ec;
            std::filesystem::create_directories(ffglHost.folder(), ec);
            platform::openFolder(pathToUtf8(ffglHost.folder()));
        }
        if (ffglHost.enabled()) {
            ui::sameLineIfRoom(ui::buttonWidth(trId("Rescan", "ffglRescan")));
            if (ImGui::Button(trId("Rescan", "ffglRescan"))) {
                ffgl::refreshFfglEffects(ffgl::ffglMessage());
                engine_.syncEffects();
                assetsDirty_ = true;
            }
            if (!ffgl::ffglMessage().empty()) {
                ImGui::TextDisabled("%s", trMessage(ffgl::ffglMessage()).c_str());
            }
            if (ffglHost.plugins().empty()) {
                ImGui::PushTextWrapPos(0.0f);
#if defined(_WIN32)
                ImGui::TextDisabled("%s", tr("No FFGL plugins found. Put the 64-bit .dll files of FFGL 2 effects into the FFGL folder and press Rescan."));
#else
                ImGui::TextDisabled("%s", tr("No FFGL plugins found. Put FFGL 2 effects built for this system into the FFGL folder and press Rescan."));
#endif
                ImGui::PopTextWrapPos();
            }
            for (const ffgl::PluginInfo& info : ffglHost.plugins()) {
                ImGui::PushID(info.file.c_str());
                ImGui::Bullet();
                ImGui::TextUnformatted(info.name.empty() ? info.file.c_str() : info.name.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("%s", info.file.c_str());
                if (!info.error.empty()) {
                    ImGui::Indent();
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kPluginWarn, "%s", trMessage(info.error).c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::Unindent();
                } else {
                    int shown = 0;
                    for (int index : info.mapped) {
                        shown += index >= 0 ? 1 : 0;
                    }
                    ImGui::SameLine();
                    ImGui::TextDisabled("(%d / %d %s)", shown, static_cast<int>(info.params.size()), tr("controls"));
                }
                ImGui::PopID();
            }
        }
    }

    if (ui::section(tr("Audio plugins, CLAP and VST3 (experimental)"))) {
        audioplug::Host& audioHost = audioplug::Host::instance();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("CLAP and VST3 audio effects from other makers for the clip sound. They run in the sound of NyrexVJ: a faulty plugin can crash the program. Choose a plugin per layer, group or master in the Clip sound window. Plugin windows are not shown; the settings of a plugin appear as sliders."));
        ImGui::PopTextWrapPos();
        bool audioOn = settings_.audioPluginsEnabled;
        if (ImGui::Checkbox(tr("Load audio plugins (CLAP and VST3)"), &audioOn)) {
            settings_.audioPluginsEnabled = audioOn;
            saveSettings(settings_);
            audioHost.setEnabled(audioOn && host.allowLoading());
            if (audioHost.enabled()) {
                audioHost.scan(audioPluginMessage());
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Open CLAP folder")));
        if (ImGui::Button(tr("Open CLAP folder"))) {
            std::error_code ec;
            std::filesystem::create_directories(audioHost.folder(), ec);
            platform::openFolder(pathToUtf8(audioHost.folder()));
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Open VST3 folder")));
        if (ImGui::Button(tr("Open VST3 folder"))) {
            std::error_code ec;
            std::filesystem::create_directories(audioHost.vst3Folder(), ec);
            platform::openFolder(pathToUtf8(audioHost.vst3Folder()));
        }
        ImGui::SetItemTooltip("%s", tr("Copy whole .vst3 bundles (folders) or single .vst3 files into this folder. 64 bit only."));
        if (audioHost.enabled()) {
            ui::sameLineIfRoom(ui::buttonWidth(trId("Rescan", "clapRescan")));
            if (ImGui::Button(trId("Rescan", "clapRescan"))) {
                audioHost.scan(audioPluginMessage());
            }
            if (!audioPluginMessage().empty()) {
                ImGui::TextDisabled("%s", trMessage(audioPluginMessage()).c_str());
            }
            if (audioHost.plugins().empty()) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled("%s", tr("No audio plugins found. Put .clap files into the CLAP folder or .vst3 bundles into the VST3 folder and press Rescan."));
                ImGui::PopTextWrapPos();
            }
            for (const audioplug::PluginDesc& desc : audioHost.plugins()) {
                ImGui::PushID(desc.key.empty() ? desc.file.c_str() : desc.key.c_str());
                ImGui::Bullet();
                ImGui::TextUnformatted(desc.name.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("%s, %s", desc.format.c_str(), desc.file.c_str());
                if (!desc.error.empty()) {
                    ImGui::Indent();
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kPluginWarn, "%s", trMessage(desc.error).c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::Unindent();
                }
                ImGui::PopID();
            }
        }
    }

    if (ui::section(tr("Official plugins"))) {
        drawOfficialPlugins(host);
    }

    if (ui::section(tr("Extra plugin folders"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("More folders that are searched for FFGL, CLAP and VST3 plugins."));
        ImGui::PopTextWrapPos();
        if (drawFolderList("pluginFolders", settings_.pluginFolders, pluginFolderInput_, sizeof(pluginFolderInput_))) {
            saveSettings(settings_);
            audioplug::Host::instance().setExtraFolders(settings_.pluginFolders);
            ffgl::Host::instance().setExtraFolders(settings_.pluginFolders);
            if (ffgl::Host::instance().enabled()) {
                ffgl::refreshFfglEffects(ffgl::ffglMessage());
                engine_.syncEffects();
                assetsDirty_ = true;
            }
            if (audioplug::Host::instance().enabled()) {
                audioplug::Host::instance().scan(audioPluginMessage());
            }
        }
    }

    if (ui::section(tr("Installed plugins"))) {
        if (ImGui::Button(tr("Open plugins folder"))) {
            const std::filesystem::path folder = pluginsFolder(userDataDir());
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            platform::openFolder(folder.string());
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Rescan")));
        if (ImGui::Button(tr("Rescan"))) {
            host.rescan();
        }
        if (host.plugins().empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("No plugins found. Put a plugin folder with a plugin.json file into the plugins folder."));
            ImGui::PopTextWrapPos();
        }
        for (const PluginInfo& info : host.plugins()) {
            drawPluginEntry(host, info, [&](const PluginSourceDesc& source) { drawPluginEffectRow(source); });
        }
    }

    if (ui::section(tr("Modulation sources"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Pick a plugin source for Plugin 1 to Plugin 8. Then choose it as the source of a modulation or an effect reaction."));
        ImGui::PopTextWrapPos();
        for (int slot = 0; slot < kPluginModulationSlots; ++slot) {
            ImGui::PushID(slot);
            const std::string current = host.config().modulation[static_cast<size_t>(slot)];
            std::string chosen;
            ui::fieldLabel(tr(audioBandName(BandPlugin1 + slot)));
            if (pickSource(host, "##modulationSource", kPluginSourceKindModulation, current, chosen, 260.0f)) {
                host.assignModulation(slot, chosen);
            }
            if (!current.empty()) {
                const PluginRunStats stats = host.modulationStats(slot);
                ImGui::SameLine();
                ImGui::ProgressBar(stats.value, ImVec2(70.0f, 0.0f), "");
                ImGui::SameLine();
                if (stats.failed) {
                    ImGui::TextColored(kPluginBad, "%s", tr("Failed"));
                } else if (stats.running) {
                    ImGui::TextDisabled("%s %.2f ms", tr("slowest call"), stats.maxCallMs);
                    if (stats.isolated) {
                        ImGui::SameLine();
                        ImGui::TextDisabled("%s", tr("Own process"));
                        if (stats.restarts > 0) {
                            ImGui::SameLine();
                            ImGui::TextColored(kPluginWarn, "%s %u", tr("Restarts"), stats.restarts);
                        }
                    }
                    if (stats.throttled) {
                        ImGui::SameLine();
                        ImGui::TextColored(kPluginWarn, "%s", tr("Slowed down"));
                    }
                } else {
                    ImGui::TextDisabled("%s", tr("Idle"));
                }
                if (!stats.error.empty() && (stats.failed || stats.errorKind == PluginErrorKind::Limit)) {
                    ImGui::PushStyleColor(ImGuiCol_Text, kPluginWarn);
                    ImGui::TextWrapped("[%s] %s", errorKindLabel(stats.errorKind), trMessage(stats.error).c_str());
                    ImGui::PopStyleColor();
                }
                drawParameters(host, current);
            }
            ImGui::PopID();
        }
    }

    if (ui::section(tr("Image sources"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("These feed the clips Plugin Source 1 to Plugin Source 4."));
        ImGui::PopTextWrapPos();
        for (int slot = 0; slot < kPluginFrameSlots; ++slot) {
            ImGui::PushID(100 + slot);
            const std::string current = host.config().frames[static_cast<size_t>(slot)];
            std::string chosen;
            ui::fieldLabel((std::string(tr("Source")) + " " + std::to_string(slot + 1)).c_str());
            if (pickSource(host, "##frameSource", kPluginSourceKindFrame, current, chosen, 260.0f)) {
                host.assignFrame(slot, chosen);
            }
            if (!current.empty()) {
                const PluginRunStats stats = host.runnerStats(current);
                if (stats.isolated && !stats.failed) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", tr("Own process"));
                    if (stats.restarts > 0) {
                        ImGui::SameLine();
                        ImGui::TextColored(kPluginWarn, "%s %u", tr("Restarts"), stats.restarts);
                    }
                }
                if (stats.throttled && !stats.failed) {
                    ImGui::SameLine();
                    ImGui::TextColored(kPluginWarn, "%s", tr("Slowed down"));
                }
                if (stats.failed && !stats.error.empty()) {
                    ImGui::PushStyleColor(ImGuiCol_Text, kPluginWarn);
                    ImGui::TextWrapped("[%s] %s", errorKindLabel(stats.errorKind), trMessage(stats.error).c_str());
                    ImGui::PopStyleColor();
                }
                drawParameters(host, current);
            }
            ImGui::PopID();
        }
    }
}

}
