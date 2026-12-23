#include "core/settings.hpp"
#include "nyrexvj_build_info.h"

#include "core/playhead.hpp"
#include "core/clip_transport.hpp"
#include "core/composition.hpp"
#include "core/color_lut.hpp"
#include "core/linear_compose.hpp"
#include "core/optical_flow.hpp"
#include "core/person_mask.hpp"
#include "core/frame_pacer.hpp"
#include "core/log.hpp"
#include "core/output_map_json.hpp"
#include "core/record_plan.hpp"
#include "core/render_policy.hpp"
#include "core/routing.hpp"
#include "core/settings_saver.hpp"
#include "core/recovery.hpp"
#include "core/stream_output_json.hpp"
#include "core/stream_secrets.hpp"
#include "core/stream_url.hpp"
#include "core/stage_json.hpp"
#include "core/utf.hpp"
#include "core/window_geometry.hpp"
#include "media/video_types.hpp"
#include "scene3d/scene_look.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <tuple>

#ifndef NYREXVJ_VERSION
#define NYREXVJ_VERSION "0.0.0-dev"
#endif

namespace nvj {

namespace {

std::filesystem::path settingsPath() {
    return std::filesystem::path(userDataDir()) / "settings.json";
}

bool listensOnAllAddresses(const std::string& address) {
    const stream::ParseResult parsed = stream::parseUrl(address);
    return parsed.ok && stream::listenerScope(parsed.url) == stream::ListenScope::Wildcard;
}

std::string releaseNumbers(const Version& version) {
    return std::to_string(version.major) + "." + std::to_string(version.minor) + "." + std::to_string(version.patch);
}

}

SettingsFileNote inspectSettingsFile(const std::filesystem::path& file, const std::string& currentVersion) {
    SettingsFileNote note;
    std::string text;
    if (!readWholeFile(file, text)) {
        return note;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return note;
    }
    const auto saved = doc.find("savedBy");
    if (saved == doc.end() || !saved->is_string()) {
        return note;
    }
    note.savedBy = utf::cut(saved->get<std::string>(), 40);
    const Version theirs = parseVersion(note.savedBy);
    const Version ours = parseVersion(currentVersion);
    if (!theirs.valid || !ours.valid) {
        return note;
    }
    if (std::tie(theirs.major, theirs.minor, theirs.patch) <= std::tie(ours.major, ours.minor, ours.patch)) {
        return note;
    }
    note.newer = true;
    std::filesystem::path backup = file;
    backup += ".from-" + releaseNumbers(theirs);
    note.backup = utf::fromPath(backup.filename());
    std::string existing;
    if (readWholeFile(backup, existing) && existing == text) {
        note.backedUp = true;
        return note;
    }
    note.backedUp = writeFileAtomic(backup, text);
    return note;
}

bool settingsFileExists() {
    std::error_code ec;
    return std::filesystem::exists(settingsPath(), ec);
}

bool backupSettingsForVersion(const std::string& version, std::string& backupName) {
    std::string label;
    for (const char c : version) {
        if ((c >= '0' && c <= '9') || c == '.') {
            label.push_back(c);
        }
    }
    if (label.empty()) {
        label = "other";
    }
    std::error_code ec;
    if (!std::filesystem::exists(settingsPath(), ec)) {
        backupName.clear();
        return true;
    }
    std::filesystem::path backup = std::filesystem::path(userDataDir()) / ("settings.before-" + label + ".json");
    std::filesystem::copy_file(settingsPath(), backup, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        backupName.clear();
        return false;
    }
    backupName = utf::fromPath(backup.filename());
    return true;
}

void applyNewInstallDefaults(Settings& settings) {
    settings.hdrToSdr = true;
}

bool loadSettings(Settings& settings) {
    settingsSaver().flush();
    std::ifstream file(settingsPath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    nlohmann::json doc = nlohmann::json::parse(buffer.str(), nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    Settings result;
    auto check = doc.find("checkUpdates");
    if (check != doc.end() && check->is_boolean()) {
        result.checkUpdates = check->get<bool>();
    }
    auto restore = doc.find("restoreSession");
    if (restore != doc.end() && restore->is_boolean()) {
        result.restoreSession = restore->get<bool>();
    }
    auto boolean = [&doc](const char* key, bool fallback) {
        auto it = doc.find(key);
        return (it != doc.end() && it->is_boolean()) ? it->get<bool>() : fallback;
    };
    result.autoInstall = boolean("autoInstall", true);
    result.vsync = boolean("vsync", true);
    auto fpsLimit = doc.find("fpsLimit");
    if (fpsLimit != doc.end() && fpsLimit->is_number_integer()) {
        result.fpsLimit = clampFpsLimit(fpsLimit->get<int>());
    }
    auto videoDecoder = doc.find("videoDecoder");
    if (videoDecoder != doc.end() && videoDecoder->is_string()) {
        result.videoDecoder = videoDecodeModeName(videoDecodeModeFromName(videoDecoder->get<std::string>()));
    }
    auto videoGpu = doc.find("videoGpu");
    if (videoGpu != doc.end() && videoGpu->is_string() && !videoGpu->get<std::string>().empty() && videoGpu->get<std::string>().size() <= 200) {
        result.videoGpu = videoGpu->get<std::string>();
    }
    result.hapDirect = boolean("hapDirect", true);
    result.videoZeroCopy = boolean("videoZeroCopy", false);
    result.videoGpuConvert = boolean("videoGpuConvert", true);
    result.prewarmNext = boolean("prewarmNext", true);
    result.generatorClips = boolean("generatorClips", true);
    result.useProxies = boolean("useProxies", false);
    {
        auto proxy = doc.find("proxyWidth");
        if (proxy != doc.end() && proxy->is_number_integer()) {
            result.proxyWidth = std::clamp(proxy->get<int>(), 320, 1920);
        }
    }
    result.gpuParticles = boolean("gpuParticles", false);
    auto gpuBudget = doc.find("gpuParticleBudgetMb");
    if (gpuBudget != doc.end() && gpuBudget->is_number_integer()) {
        result.gpuParticleBudgetMb = std::clamp(gpuBudget->get<int>(), 8, 512);
    }
    auto particleLimit = doc.find("particleLimit");
    if (particleLimit != doc.end() && particleLimit->is_number_integer()) {
        result.particleLimit = std::clamp(particleLimit->get<int>(), 64, 16384);
    }
    auto convertMode = doc.find("convertMode");
    if (convertMode != doc.end() && convertMode->is_string()) {
        const std::string value = convertMode->get<std::string>();
        result.convertMode = (value == "off" || value == "ask" || value == "automatic") ? value : "ask";
    }
    auto convertFormat = doc.find("convertFormat");
    if (convertFormat != doc.end() && convertFormat->is_string()) {
        const std::string value = convertFormat->get<std::string>();
        result.convertFormat = (value == "auto" || value == "hap" || value == "hap_alpha" || value == "hap_q") ? value : "auto";
    }
    auto convertCache = doc.find("convertCacheMb");
    if (convertCache != doc.end() && convertCache->is_number_integer()) {
        result.convertCacheMb = std::clamp(convertCache->get<int>(), 256, 204800);
    }
    result.ffmpegHintDismissed = boolean("ffmpegHintDismissed", false);
    result.openOutputOnStart = boolean("openOutputOnStart", false);
    result.showStatusBar = boolean("showStatusBar", true);
    result.showTimings = boolean("showTimings", true);
    result.showHardware = boolean("showHardware", false);
    result.ndiReceive16 = boolean("ndiReceive16", false);
    auto perfBudget = doc.find("perfBudgetFps");
    if (perfBudget != doc.end() && perfBudget->is_number_integer()) {
        result.perfBudgetFps = std::clamp(perfBudget->get<int>(), 24, 360);
    }
    auto memoryBudget = doc.find("gpuMemoryBudgetMb");
    if (memoryBudget != doc.end() && memoryBudget->is_number_integer()) {
        const int value = memoryBudget->get<int>();
        result.gpuMemoryBudgetMb = value <= 0 ? 0 : std::clamp(value, 256, 65536);
    }
    auto memoryReserve = doc.find("gpuMemoryReserveMb");
    if (memoryReserve != doc.end() && memoryReserve->is_number_integer()) {
        result.gpuMemoryReserveMb = std::clamp(memoryReserve->get<int>(), 0, 16384);
    }
    result.gpuMemoryTrim = boolean("gpuMemoryTrim", true);
    result.gpuMemoryLowerQuality = boolean("gpuMemoryLowerQuality", false);
    auto feedbackBudget = doc.find("feedbackBudgetMb");
    if (feedbackBudget != doc.end() && feedbackBudget->is_number_integer()) {
        const int value = feedbackBudget->get<int>();
        result.feedbackBudgetMb = value <= 0 ? 0 : std::clamp(value, 64, 8192);
    }
    result.feedbackReuse = boolean("feedbackReuse", true);
    result.feedbackRateIndependent = boolean("feedbackRateIndependent", false);
    result.feedbackExactFade = boolean("feedbackExactFade", false);
    result.graphOptimizer = boolean("graphOptimizer", true);
    result.sceneMaterialBindings = boolean("sceneMaterialBindings", true);
    result.sceneCameraMoves = boolean("sceneCameraMoves", true);
    result.sceneWorlds = boolean("sceneWorlds", true);
    auto sceneEffects = doc.find("sceneEffects");
    SceneEffects effects = SceneEffects::Automatic;
    if (sceneEffects != doc.end() && sceneEffects->is_string() && sceneEffectsFromKey(sceneEffects->get<std::string>().c_str(), effects)) {
        result.sceneEffects = sceneEffectsKey(effects);
    }
    auto sceneAntialias = doc.find("sceneAntialias");
    if (sceneAntialias != doc.end() && sceneAntialias->is_number_integer()) {
        const int samples = sceneAntialias->get<int>();
        result.sceneAntialias = samples < 0 ? -1 : clampSamples(samples);
    }
    result.sceneGeometryGraphs = boolean("sceneGeometryGraphs", true);
    result.diagWarnings = boolean("diagWarnings", true);
    auto diagP99 = doc.find("diagP99Percent");
    if (diagP99 != doc.end() && diagP99->is_number_integer()) {
        result.diagP99Percent = std::clamp(diagP99->get<int>(), 110, 600);
    }
    auto diagDropped = doc.find("diagDroppedPerMinute");
    if (diagDropped != doc.end() && diagDropped->is_number_integer()) {
        result.diagDroppedPerMinute = std::clamp(diagDropped->get<int>(), 1, 600);
    }
    auto diagMemory = doc.find("diagMemoryPercent");
    if (diagMemory != doc.end() && diagMemory->is_number_integer()) {
        result.diagMemoryPercent = std::clamp(diagMemory->get<int>(), 50, 99);
    }
    auto renderQuality = doc.find("renderQuality");
    if (renderQuality != doc.end() && renderQuality->is_number_integer()) {
        result.renderQuality = clampQualityMode(renderQuality->get<int>());
    }
    auto channel = doc.find("channel");
    if (channel != doc.end() && channel->is_string()) {
        result.channel = channelFromName(channel->get<std::string>());
    }
    int legacyMonitor = 0;
    auto monitor = doc.find("outputMonitor");
    if (monitor != doc.end() && monitor->is_number_integer()) {
        legacyMonitor = std::max(0, monitor->get<int>());
    }
    auto language = doc.find("language");
    if (language != doc.end() && language->is_string()) {
        result.language = language->get<std::string>();
    }
    auto theme = doc.find("theme");
    if (theme != doc.end() && theme->is_string()) {
        result.theme = theme->get<std::string>();
    }
    auto design = doc.find("design");
    result.design = design != doc.end() && design->is_number_integer() ? design->get<int>() : 0;
    auto seen = doc.find("lastSeenVersion");
    if (seen != doc.end() && seen->is_string()) {
        result.lastSeenVersion = seen->get<std::string>();
    }
    auto device = doc.find("audioDevice");
    if (device != doc.end() && device->is_string()) {
        result.audioDevice = device->get<std::string>();
    }
    auto number = [&doc](const char* key, float fallback, float low, float high) {
        auto it = doc.find(key);
        if (it == doc.end() || !it->is_number()) {
            return fallback;
        }
        return std::clamp(it->get<float>(), low, high);
    };
    result.uiScale = number("uiScale", 1.0f, 0.7f, 2.5f);
    result.uiAutoScale = boolean("uiAutoScale", true);
    result.uiKeyboardNav = boolean("uiKeyboardNav", false);
    result.uiRememberWindowPosition = boolean("uiRememberWindowPosition", false);
    result.windowMaximized = boolean("windowMaximized", false);
    {
        auto width = doc.find("windowWidth");
        auto height = doc.find("windowHeight");
        if (width != doc.end() && height != doc.end() && width->is_number_integer() && height->is_number_integer() && windowgeo::validSize(width->get<int>(), height->get<int>())) {
            result.windowWidth = width->get<int>();
            result.windowHeight = height->get<int>();
        }
        auto left = doc.find("windowX");
        auto top = doc.find("windowY");
        if (left != doc.end() && top != doc.end() && left->is_number_integer() && top->is_number_integer() && windowgeo::validPosition(left->get<int>(), top->get<int>())) {
            result.windowPlaced = true;
            result.windowX = left->get<int>();
            result.windowY = top->get<int>();
        }
    }
    auto contrast = doc.find("uiContrast");
    if (contrast != doc.end() && contrast->is_string()) {
        const std::string value = contrast->get<std::string>();
        result.uiContrast = value == "high" ? "high" : "standard";
    }
    auto flowMode = doc.find("flowMode");
    if (flowMode != doc.end() && flowMode->is_string()) {
        result.flowMode = flow::modeName(flow::modeFromName(flowMode->get<std::string>(), flow::Mode::Off));
    }
    auto flowQuality = doc.find("flowQuality");
    if (flowQuality != doc.end() && flowQuality->is_string()) {
        result.flowQuality = flow::tierName(flow::tierFromName(flowQuality->get<std::string>(), flow::Tier::Balanced));
    }
    auto flowBudget = doc.find("flowBudgetMb");
    if (flowBudget != doc.end() && flowBudget->is_number_integer()) {
        result.flowBudgetMb = flow::clampBudgetMb(flowBudget->get<int>());
    }
    auto flowShutter = doc.find("flowShutterPercent");
    if (flowShutter != doc.end() && flowShutter->is_number_integer()) {
        result.flowShutterPercent = std::clamp(flowShutter->get<int>(), 0, 100);
    }
    auto flowSafeCuts = doc.find("flowBrightnessSafeCuts");
    if (flowSafeCuts != doc.end() && flowSafeCuts->is_boolean()) {
        result.flowBrightnessSafeCuts = flowSafeCuts->get<bool>();
    }
    auto ffglEnabled = doc.find("ffglEnabled");
    if (ffglEnabled != doc.end() && ffglEnabled->is_boolean()) {
        result.ffglEnabled = ffglEnabled->get<bool>();
    }
    auto audioPlugins = doc.find("audioPluginsEnabled");
    if (audioPlugins != doc.end() && audioPlugins->is_boolean()) {
        result.audioPluginsEnabled = audioPlugins->get<bool>();
    }
    auto depthMode = doc.find("depthMode");
    if (depthMode != doc.end() && depthMode->is_string()) {
        const std::string mode = depthMode->get<std::string>();
        result.depthMode = mode == "model" ? "model" : "off";
    }
    auto depthRate = doc.find("depthRate");
    if (depthRate != doc.end() && depthRate->is_number_integer()) {
        result.depthRate = std::clamp(depthRate->get<int>(), 1, 30);
    }
    auto personMode = doc.find("personMode");
    if (personMode != doc.end() && personMode->is_string()) {
        result.personMode = person::modeName(person::modeFromName(personMode->get<std::string>(), person::Mode::Off));
    }
    auto personInput = doc.find("personInput");
    if (personInput != doc.end() && personInput->is_string()) {
        person::Input input = person::Input::Camera;
        int slot = 0;
        if (person::parseInput(personInput->get<std::string>(), input, slot)) {
            result.personInput = person::inputText(input, slot);
        }
    }
    auto personQuality = doc.find("personQuality");
    if (personQuality != doc.end() && personQuality->is_string()) {
        result.personQuality = person::tierName(person::tierFromName(personQuality->get<std::string>(), person::Tier::Balanced));
    }
    auto personRate = doc.find("personRate");
    if (personRate != doc.end() && personRate->is_number_integer()) {
        result.personRate = person::clampRate(personRate->get<int>());
    }
    auto personSensitivity = doc.find("personSensitivity");
    if (personSensitivity != doc.end() && personSensitivity->is_number_integer()) {
        result.personSensitivity = person::clampPercent(personSensitivity->get<int>());
    }
    auto personSoftness = doc.find("personSoftness");
    if (personSoftness != doc.end() && personSoftness->is_number_integer()) {
        result.personSoftness = person::clampPercent(personSoftness->get<int>());
    }
    auto personRobust = doc.find("personRobustBackground");
    if (personRobust != doc.end() && personRobust->is_boolean()) {
        result.personRobustBackground = personRobust->get<bool>();
    }
    auto personStability = doc.find("personStability");
    if (personStability != doc.end() && personStability->is_number_integer()) {
        result.personStability = person::clampPercent(personStability->get<int>());
    }
    result.colorStage = boolean("colorStage", false);
    auto colorLut = doc.find("colorLut");
    if (colorLut != doc.end() && colorLut->is_string() && safeCubeName(colorLut->get<std::string>())) {
        result.colorLut = colorLut->get<std::string>();
    }
    result.colorLutStrength = number("colorLutStrength", 1.0f, 0.0f, 1.0f);
    result.colorDither = boolean("colorDither", false);
    result.hdrToSdr = boolean("hdrToSdr", false);
    auto hdrWhite = doc.find("hdrWhiteNits");
    if (hdrWhite != doc.end() && hdrWhite->is_number_integer()) {
        result.hdrWhiteNits = std::clamp(hdrWhite->get<int>(), 80, 400);
    }
    auto hdrPeak = doc.find("hdrPeakNits");
    if (hdrPeak != doc.end() && hdrPeak->is_number_integer()) {
        result.hdrPeakNits = std::clamp(hdrPeak->get<int>(), 400, 10000);
    }
    result.hdrPeakAuto = boolean("hdrPeakAuto", false);
    auto hdrTone = doc.find("hdrTone");
    if (hdrTone != doc.end() && hdrTone->is_string()) {
        result.hdrTone = toneMapperName(toneMapperFromName(hdrTone->get<std::string>(), ToneMapper::Shoulder));
    }
    result.linearCompose = boolean("linearCompose", false);
    result.deepCompose = boolean("deepCompose", false);
    auto linearTone = doc.find("linearTone");
    if (linearTone != doc.end() && linearTone->is_string()) {
        result.linearTone = linearToneName(linearToneFromName(linearTone->get<std::string>(), LinearTone::Clip));
    }
    result.linearPeak = number("linearPeak", static_cast<float>(kLinearPeakDefault), static_cast<float>(kLinearPeakMin), static_cast<float>(kLinearPeakMax));
    result.gpuResetDetection = boolean("gpuResetDetection", false);
    result.outputWatch = boolean("outputWatch", false);
    result.memoryWatch = boolean("memoryWatch", false);
    result.audioGain = number("audioGain", 1.0f, 0.1f, 8.0f);
    result.audioSmoothing = number("audioSmoothing", 0.5f, 0.0f, 1.0f);
    result.audioBeatSensitivity = number("audioBeatSensitivity", 0.5f, 0.0f, 1.0f);
    result.audioEventSensitivity = number("audioEventSensitivity", 0.5f, 0.0f, 1.0f);
    auto sync = doc.find("audioSyncBpm");
    if (sync != doc.end() && sync->is_boolean()) {
        result.audioSyncBpm = sync->get<bool>();
    }
    auto spout = doc.find("spoutEnabled");
    if (spout != doc.end() && spout->is_boolean()) {
        result.spoutEnabled = spout->get<bool>();
    }
    result.ndiEnabled = boolean("ndiEnabled", false);
    auto ndiName = doc.find("ndiName");
    if (ndiName != doc.end() && ndiName->is_string() && !ndiName->get<std::string>().empty()) {
        result.ndiName = utf::cut(ndiName->get<std::string>(), 60);
    }
    result.omtEnabled = boolean("omtEnabled", false);
    {
        auto entry = doc.find("laser");
        if (entry != doc.end() && entry->is_object()) {
            laser::Settings l;
            const auto num = [&](const char* key, float fallback) {
                auto it = entry->find(key);
                return it != entry->end() && it->is_number() ? static_cast<float>(it->get<double>()) : fallback;
            };
            const auto flag = [&](const char* key, bool fallback) {
                auto it = entry->find(key);
                return it != entry->end() && it->is_boolean() ? it->get<bool>() : fallback;
            };
            const auto text = [&](const char* key) {
                auto it = entry->find(key);
                return it != entry->end() && it->is_string() ? utf::cut(it->get<std::string>(), 256) : std::string();
            };
            l.source = text("source") == "shape" ? laser::Source::Shape : laser::Source::Picture;
            l.shape = laser::shapeFromName(text("shape"));
            l.threshold = num("threshold", l.threshold);
            l.pictureWidth = static_cast<int>(num("pictureWidth", static_cast<float>(l.pictureWidth)));
            l.simplify = num("simplify", l.simplify);
            l.minLength = num("minLength", l.minLength);
            l.pps = static_cast<int>(num("pps", static_cast<float>(l.pps)));
            l.fps = static_cast<int>(num("fps", static_cast<float>(l.fps)));
            l.size = num("size", l.size);
            l.offsetX = num("offsetX", l.offsetX);
            l.offsetY = num("offsetY", l.offsetY);
            l.rotation = num("rotation", l.rotation);
            l.flipX = flag("flipX", l.flipX);
            l.flipY = flag("flipY", l.flipY);
            l.brightness = num("brightness", l.brightness);
            l.blankPoints = static_cast<int>(num("blankPoints", static_cast<float>(l.blankPoints)));
            l.dwellPoints = static_cast<int>(num("dwellPoints", static_cast<float>(l.dwellPoints)));
            l.cornerDwell = static_cast<int>(num("cornerDwell", static_cast<float>(l.cornerDwell)));
            l.maxStep = num("maxStep", l.maxStep);
            l.pictureColour = flag("pictureColour", l.pictureColour);
            l.colour = {num("red", l.colour[0]), num("green", l.colour[1]), num("blue", l.colour[2])};
            l.speed = num("speed", l.speed);
            result.laser = laser::sanitised(l);
            result.laserDac = text("dac");
            result.laserDacId = text("dacId");
        }
    }
    {
        auto entry = doc.find("streamDeck");
        if (entry != doc.end() && entry->is_object()) {
            StreamDeckSettings deck;
            const auto text = [](const nlohmann::json& object, const char* key) {
                auto it = object.find(key);
                return it != object.end() && it->is_string() ? utf::cut(it->get<std::string>(), 256) : std::string();
            };
            const auto num = [](const nlohmann::json& object, const char* key, double fallback) {
                auto it = object.find(key);
                return it != object.end() && it->is_number() ? it->get<double>() : fallback;
            };
            auto enabled = entry->find("enabled");
            deck.enabled = enabled != entry->end() && enabled->is_boolean() && enabled->get<bool>();
            deck.serial = text(*entry, "serial");
            deck.brightness = static_cast<int>(num(*entry, "brightness", deck.brightness));
            deck.mode = streamDeckModeFromName(text(*entry, "mode"));
            deck.firstLayer = static_cast<int>(num(*entry, "firstLayer", 1.0)) - 1;
            auto keys = entry->find("keys");
            if (keys != entry->end() && keys->is_array()) {
                for (const auto& item : *keys) {
                    if (!item.is_object() || deck.keys.size() >= static_cast<size_t>(kStreamDeckMaxKeys)) {
                        continue;
                    }
                    StreamDeckKey key;
                    key.label = text(item, "label");
                    key.target = text(item, "target");
                    key.value = static_cast<float>(num(item, "value", 1.0));
                    deck.keys.push_back(key);
                }
            }
            auto dials = entry->find("dials");
            if (dials != entry->end() && dials->is_array()) {
                for (const auto& item : *dials) {
                    if (!item.is_object() || deck.dials.size() >= static_cast<size_t>(kStreamDeckMaxDials)) {
                        continue;
                    }
                    StreamDeckDial dial;
                    dial.target = text(item, "target");
                    dial.press = text(item, "press");
                    dial.step = static_cast<float>(num(item, "step", dial.step));
                    deck.dials.push_back(dial);
                }
            }
            result.streamDeck = sanitisedStreamDeck(deck);
        }
    }
    {
        auto omtName = doc.find("omtName");
        if (omtName != doc.end() && omtName->is_string()) {
            result.omtName = utf::cut(omtName->get<std::string>(), 60);
        }
    }
    auto spoutName = doc.find("spoutName");
    if (spoutName != doc.end() && spoutName->is_string() && !spoutName->get<std::string>().empty()) {
        result.spoutName = utf::cut(spoutName->get<std::string>(), 60);
    }
    result.oscEnabled = boolean("oscEnabled", false);
    result.oscAllowRemote = boolean("oscAllowRemote", false);
    result.oscZeroconf = boolean("oscZeroconf", false);
    const auto remoteInputs = doc.find("remoteInputs");
    if (remoteInputs != doc.end()) {
        remoteInputsFromJson(*remoteInputs, result.remoteInputs);
    }
    auto oscPort = doc.find("oscPort");
    if (oscPort != doc.end() && oscPort->is_number_integer()) {
        result.oscPort = std::clamp(oscPort->get<int>(), 1, 65535);
    }
    result.dmxInEnabled = boolean("dmxInEnabled", false);
    result.dmxInAllowRemote = boolean("dmxInAllowRemote", false);
    auto dmxInPort = doc.find("dmxInPort");
    if (dmxInPort != doc.end() && dmxInPort->is_number_integer()) {
        result.dmxInPort = std::clamp(dmxInPort->get<int>(), 1, 65535);
    }
    result.apiEnabled = boolean("apiEnabled", false);
    result.apiAllowRemote = boolean("apiAllowRemote", false);
    result.apiWebSocket = boolean("apiWebSocket", false);
    result.apiWebSocketWrite = boolean("apiWebSocketWrite", false);
    auto apiOrigins = doc.find("apiAllowedOrigins");
    if (apiOrigins != doc.end() && apiOrigins->is_string()) {
        result.apiAllowedOrigins = utf::cut(apiOrigins->get<std::string>(), 1024);
    }
    auto apiPort = doc.find("apiPort");
    if (apiPort != doc.end() && apiPort->is_number_integer()) {
        result.apiPort = std::clamp(apiPort->get<int>(), 1024, 65535);
    }
    auto midiDevice = doc.find("midiDevice");
    if (midiDevice != doc.end() && midiDevice->is_string()) {
        result.midiDevice = midiDevice->get<std::string>();
    }
    result.oscOutEnabled = boolean("oscOutEnabled", false);
    result.oscOutSpectrum = boolean("oscOutSpectrum", true);
    result.oscOutBundles = boolean("oscOutBundles", true);
    result.oscOutClips = boolean("oscOutClips", false);
    result.oscOutLive = boolean("oscOutLive", false);
    result.oscOutAllChanges = boolean("oscOutAllChanges", false);
    result.outputShowFps = boolean("outputShowFps", false);
    result.deckZoom = number("deckZoom", 1.0f, 0.5f, 2.5f);
    result.gamepadInput = boolean("gamepadInput", false);
    result.autoRestart = boolean("autoRestart", false);
    result.presetsNewestFirst = boolean("presetsNewestFirst", false);
    result.browserSingleClick = boolean("browserSingleClick", false);
    result.twitchEnabled = boolean("twitchEnabled", false);
    result.oscQueryEnabled = boolean("oscQueryEnabled", false);
    result.hoverPreview = boolean("hoverPreview", true);
    {
        const auto queryPort = doc.find("oscQueryPort");
        result.oscQueryPort = queryPort != doc.end() && queryPort->is_number_integer() ? std::clamp(queryPort->get<int>(), 1024, 65535) : 9012;
    }
    {
        const auto channel = doc.find("twitchChannel");
        result.twitchChannel = channel != doc.end() && channel->is_string() ? utf::cut(channel->get<std::string>(), 25) : std::string();
    }
    result.twitchCooldown = number("twitchCooldown", 3.0f, 0.0f, 120.0f);
    {
        const auto commands = doc.find("twitchCommands");
        if (commands != doc.end() && commands->is_array()) {
            for (const nlohmann::json& entry : *commands) {
                if (result.twitchCommands.size() >= 32 || !entry.is_object()) {
                    continue;
                }
                const auto command = entry.find("command");
                const auto target = entry.find("target");
                if (command != entry.end() && command->is_string() && target != entry.end() && target->is_string()) {
                    result.twitchCommands.push_back({utf::cut(command->get<std::string>(), 32), utf::cut(target->get<std::string>(), 80)});
                }
            }
        }
    }
    result.autoRestartDelay = static_cast<int>(number("autoRestartDelay", 5.0f, 0.0f, 60.0f));
    result.watchMediaFolders = boolean("watchMediaFolders", false);
    const auto text = [&doc](const char* key, const std::string& fallback) {
        auto it = doc.find(key);
        return (it != doc.end() && it->is_string() && it->get<std::string>().size() < 64) ? it->get<std::string>() : fallback;
    };
    result.defaultLoop = loopModeName(loopModeFromName(text("defaultLoop", "loop")));
    result.defaultStart = startModeName(startModeFromName(text("defaultStart", "restart")));
    result.defaultTrigger = triggerModeName(triggerModeFromName(text("defaultTrigger", "normal")));
    result.defaultTarget = clipTargetName(clipTargetFromName(text("defaultTarget", "own")));
    result.defaultLayerBlend = blendName(blendFromName(text("defaultLayerBlend", "Normal")));
    result.nudgePercent = number("nudgePercent", 8.0f, 1.0f, 25.0f);
    {
        auto keys = doc.find("keyBindings");
        if (keys != doc.end()) {
            result.keyBindings = keyBindingsFromJson(keys->dump());
        }
        auto monitors = doc.find("monitors");
        if (monitors != doc.end() && monitors->is_array()) {
            for (size_t i = 0; i < monitors->size() && i < result.monitors.size(); ++i) {
                const nlohmann::json& item = (*monitors)[i];
                result.monitors[i] = item.is_number_integer() ? std::clamp(item.get<int>(), -1, 63) : -1;
            }
        }
    }
    auto oscOutHost = doc.find("oscOutHost");
    if (oscOutHost != doc.end() && oscOutHost->is_string() && !oscOutHost->get<std::string>().empty()) {
        result.oscOutHost = utf::cut(oscOutHost->get<std::string>(), 64);
    }
    auto oscOutPort = doc.find("oscOutPort");
    if (oscOutPort != doc.end() && oscOutPort->is_number_integer()) {
        result.oscOutPort = std::clamp(oscOutPort->get<int>(), 1, 65535);
    }
    auto oscOutRate = doc.find("oscOutRate");
    if (oscOutRate != doc.end() && oscOutRate->is_number_integer()) {
        result.oscOutRate = std::clamp(oscOutRate->get<int>(), 10, 120);
    }
    auto oscOutParams = doc.find("oscOutParams");
    if (oscOutParams != doc.end() && oscOutParams->is_array()) {
        for (const nlohmann::json& entry : *oscOutParams) {
            if (result.oscOutParams.size() >= 16 || !entry.is_object()) {
                continue;
            }
            auto name = entry.find("name");
            auto target = entry.find("target");
            if (name != entry.end() && name->is_string() && target != entry.end() && target->is_string()) {
                result.oscOutParams.push_back({utf::cut(name->get<std::string>(), 32), utf::cut(target->get<std::string>(), 80)});
            }
        }
    }
    auto spoutInputs = doc.find("spoutInputs");
    if (spoutInputs != doc.end() && spoutInputs->is_array()) {
        for (size_t i = 0; i < spoutInputs->size() && i < result.spoutInputs.size(); ++i) {
            if ((*spoutInputs)[i].is_string()) {
                result.spoutInputs[i] = utf::cut((*spoutInputs)[i].get<std::string>(), 256);
            }
        }
    }
    result.spoutInputFlip = boolean("spoutInputFlip", false);
    const auto textArray = [&doc](const char* key, auto& target) {
        auto it = doc.find(key);
        if (it != doc.end() && it->is_array()) {
            for (size_t i = 0; i < it->size() && i < target.size(); ++i) {
                if ((*it)[i].is_string()) {
                    target[i] = utf::cut((*it)[i].get<std::string>(), 256);
                }
            }
        }
    };
    textArray("ndiInputs", result.ndiInputs);
    textArray("cameraInputs", result.cameraInputs);
    {
        auto it = doc.find("cameraPicture");
        if (it != doc.end() && it->is_array()) {
            for (size_t i = 0; i < it->size() && i < result.cameraPicture.size(); ++i) {
                if ((*it)[i].is_number_integer()) {
                    result.cameraPicture[i] = std::clamp((*it)[i].get<int>(), 0, 63);
                }
            }
        }
    }
    result.streamInputEnabled = boolean("streamInputEnabled", false);
    const streamsecrets::Store secretStore = streamsecrets::loadStore();
    {
        auto streams = doc.find("streamInputs");
        if (streams != doc.end() && streams->is_array()) {
            for (size_t i = 0; i < streams->size() && i < result.streamInputs.size(); ++i) {
                if ((*streams)[i].is_string()) {
                    const std::string text = (*streams)[i].get<std::string>();
                    if (text.size() <= 1024) {
                        result.streamInputs[i] = streamsecrets::restore(secretStore, streamsecrets::inputSlot(static_cast<int>(i)), text);
                    }
                }
            }
        }
        auto anyAddress = doc.find("streamListenAnyAddress");
        if (anyAddress != doc.end() && anyAddress->is_boolean()) {
            result.streamListenAnyAddress = anyAddress->get<bool>();
        } else {
            for (const std::string& address : result.streamInputs) {
                result.streamListenAnyAddress = result.streamListenAnyAddress || listensOnAllAddresses(address);
            }
        }
        auto profile = doc.find("streamProfile");
        if (profile != doc.end() && profile->is_number_integer()) {
            const int value = profile->get<int>();
            result.streamProfile = value >= 0 && value <= 2 ? value : 1;
        }
    }
    const auto cameraValue = [&doc](const char* key, int fallback, int low, int high) {
        auto it = doc.find(key);
        if (it == doc.end() || !it->is_number_integer()) {
            return fallback;
        }
        const int value = it->get<int>();
        return value == 0 ? 0 : std::clamp(value, low, high);
    };
    result.cameraWidth = cameraValue("cameraWidth", 1280, 160, 7680);
    result.cameraHeight = cameraValue("cameraHeight", 720, 120, 4320);
    result.cameraFps = cameraValue("cameraFps", 30, 1, 240);
    auto syncMode = doc.find("syncMode");
    if (syncMode != doc.end() && syncMode->is_string()) {
        const std::string mode = syncMode->get<std::string>();
        if (mode == "auto" || mode == "manual" || mode == "audio" || mode == "midiclock" || mode == "timecode" || mode == "djlink" || mode == "network" || mode == "link" || mode == "mixxx") {
            result.syncMode = mode;
        }
    }
    result.syncLatencyMs = number("syncLatencyMs", 0.0f, -500.0f, 500.0f);
    result.syncBarAlign = boolean("syncBarAlign", true);
    auto tempoFold = doc.find("syncTempoFold");
    if (tempoFold != doc.end() && tempoFold->is_string()) {
        const std::string fold = tempoFold->get<std::string>();
        if (fold == "auto" || fold == "off" || fold == "half" || fold == "double") {
            result.syncTempoFold = fold;
        }
    }
    result.djLinkEnabled = boolean("djLinkEnabled", false);
    auto djPlayer = doc.find("djLinkPlayer");
    if (djPlayer != doc.end() && djPlayer->is_number_integer()) {
        result.djLinkPlayer = std::clamp(djPlayer->get<int>(), 0, 6);
    }
    result.linkEnabled = boolean("linkEnabled", false);
    auto linkQuantum = doc.find("linkQuantum");
    if (linkQuantum != doc.end() && linkQuantum->is_number_integer()) {
        result.linkQuantum = std::clamp(linkQuantum->get<int>(), 1, 16);
    }
    result.linkSendTempo = boolean("linkSendTempo", false);
    result.linkStartStop = boolean("linkStartStop", false);
    result.linkBridgeEnabled = boolean("linkBridgeEnabled", false);
    auto linkBridgeConsent = doc.find("linkBridgeConsent");
    if (linkBridgeConsent != doc.end() && linkBridgeConsent->is_string() && linkBridgeConsent->get<std::string>().size() <= 200) {
        result.linkBridgeConsent = linkBridgeConsent->get<std::string>();
    }
    result.stageLinqEnabled = boolean("stageLinqEnabled", false);
    result.mixxxEnabled = boolean("mixxxEnabled", false);
    auto mixxxDevice = doc.find("mixxxDevice");
    if (mixxxDevice != doc.end() && mixxxDevice->is_string()) {
        result.mixxxDevice = utf::cut(mixxxDevice->get<std::string>(), 256);
    }
    auto mixxxDeck = doc.find("mixxxDeck");
    if (mixxxDeck != doc.end() && mixxxDeck->is_number_integer()) {
        result.mixxxDeck = std::clamp(mixxxDeck->get<int>(), 0, 4);
    }
    auto netRole = doc.find("netSyncRole");
    if (netRole != doc.end() && netRole->is_string()) {
        const std::string role = netRole->get<std::string>();
        if (role == "off" || role == "master" || role == "follower") {
            result.netSyncRole = role;
        }
    }
    auto netPort = doc.find("netSyncPort");
    if (netPort != doc.end() && netPort->is_number_integer()) {
        result.netSyncPort = std::clamp(netPort->get<int>(), 1024, 65535);
    }
    result.netSyncAllowRemote = boolean("netSyncAllowRemote", false);
    auto netHost = doc.find("netSyncHost");
    if (netHost != doc.end() && netHost->is_string() && !netHost->get<std::string>().empty()) {
        result.netSyncHost = utf::cut(netHost->get<std::string>(), 64);
    }
    auto netName = doc.find("netSyncName");
    if (netName != doc.end() && netName->is_string()) {
        result.netSyncName = utf::cut(netName->get<std::string>(), 60);
    }
    result.netSyncFollowControls = boolean("netSyncFollowControls", true);
    result.netSyncFollowClips = boolean("netSyncFollowClips", true);
    result.netSyncFollowClock = boolean("netSyncFollowClock", true);
    result.failoverEnabled = boolean("failoverEnabled", false);
    result.failoverAutoTakeover = boolean("failoverAutoTakeover", false);
    result.failoverLostAfter = number("failoverLostAfter", 5.0f, 3.0f, 60.0f);
    result.failoverHoldOutputs = boolean("failoverHoldOutputs", true);
    auto leaderPort = doc.find("failoverLeaderPort");
    if (leaderPort != doc.end() && leaderPort->is_number_integer()) {
        const int value = leaderPort->get<int>();
        result.failoverLeaderPort = value >= 1024 && value <= 65535 ? value : 0;
    }
    auto ltcDevice = doc.find("ltcDevice");
    if (ltcDevice != doc.end() && ltcDevice->is_string()) {
        result.ltcDevice = utf::cut(ltcDevice->get<std::string>(), 256);
    }
    auto ltcDevice2 = doc.find("ltcDevice2");
    if (ltcDevice2 != doc.end() && ltcDevice2->is_string()) {
        result.ltcDevice2 = utf::cut(ltcDevice2->get<std::string>(), 256);
    }
    result.cuesEnabled = boolean("cuesEnabled", true);
    result.timelineEnabled = boolean("timelineEnabled", false);
    result.confirmQuit = boolean("confirmQuit", true);
    const auto startDelay = doc.find("clipStartDelayMs");
    if (startDelay != doc.end() && startDelay->is_number_integer()) {
        result.clipStartDelayMs = std::clamp(startDelay->get<int>(), 0, 1000);
    }
    result.midiFeedback = boolean("midiFeedback", false);
    result.midiPickup = boolean("midiPickup", false);
    result.midiMiddleC4 = boolean("midiMiddleC4", false);
    auto midiOut = doc.find("midiOutDevice");
    if (midiOut != doc.end() && midiOut->is_string()) {
        result.midiOutDevice = utf::cut(midiOut->get<std::string>(), 256);
    }
    const auto choice = [&doc](const char* key, std::initializer_list<const char*> allowed, const char* fallback) {
        auto it = doc.find(key);
        if (it == doc.end() || !it->is_string()) {
            return std::string(fallback);
        }
        const std::string value = it->get<std::string>();
        for (const char* name : allowed) {
            if (value == name) {
                return value;
            }
        }
        return std::string(fallback);
    };
    result.launchQuantize = choice("launchQuantize", {"off", "beat", "bar", "2bars", "4bars", "8bars", "16bars", "32bars"}, "off");
    result.audioMain = choice("audioMain", {"1", "2", "3", "4", "5", "6", "7", "8", "mix", "clips"}, "1");
    result.audioRecorder = choice("audioRecorder", {"1", "2", "3", "4", "5", "6", "7", "8", "mix", "clips"}, "1");
    result.audioInput1Mix = boolean("audioInput1Mix", true);
    result.audioReconnect = boolean("audioReconnect", true);
    {
        const auto inputs = doc.find("audioInputs");
        if (inputs != doc.end() && inputs->is_array()) {
            for (size_t i = 0; i < inputs->size() && i < result.audioExtra.size(); ++i) {
                const nlohmann::json& entry = (*inputs)[i];
                if (!entry.is_object()) {
                    continue;
                }
                AudioExtraInput& target = result.audioExtra[i];
                const auto device = entry.find("device");
                if (device != entry.end() && device->is_string()) {
                    target.device = utf::cut(device->get<std::string>(), 256);
                }
                const auto gain = entry.find("gain");
                if (gain != entry.end() && gain->is_number()) {
                    target.gain = std::clamp(gain->get<float>(), 0.1f, 8.0f);
                }
                const auto mix = entry.find("mix");
                if (mix != entry.end() && mix->is_boolean()) {
                    target.mix = mix->get<bool>();
                }
            }
        }
    }
    result.audioAutoGain = boolean("audioAutoGain", false);
    result.audioTracking = choice("audioTracking", {"classic", "improved"}, "classic");
    result.audioTempoRange = choice("audioTempoRange", {"auto", "slow", "fast"}, "auto");
    result.audioTempoFold = choice("audioTempoFold", {"off", "half", "double"}, "off");
    result.audioSpectrum = choice("audioSpectrum", {"log", "linear", "mel"}, "log");
    result.audioChannel = choice("audioChannel", {"mix", "left", "right"}, "mix");
    result.audioLatencyMs = number("audioLatencyMs", 0.0f, -250.0f, 250.0f);
    result.audioDelaySeconds = number("audioDelaySeconds", 0.0f, 0.0f, 30.0f);
    result.audioDelayMusicData = boolean("audioDelayMusicData", true);
    result.clipAudio = boolean("clipAudio", false);
    {
        const auto clipDevice = doc.find("clipAudioDevice");
        if (clipDevice != doc.end() && clipDevice->is_string() && clipDevice->get<std::string>().size() <= 512) {
            result.clipAudioDevice = clipDevice->get<std::string>();
        }
    }
    {
        const auto cueDevice = doc.find("cueAudioDevice");
        if (cueDevice != doc.end() && cueDevice->is_string() && cueDevice->get<std::string>().size() <= 512) {
            result.cueAudioDevice = cueDevice->get<std::string>();
        }
    }
    result.clipAudioChannel = normalizedOutputChannel(static_cast<int>(number("clipAudioChannel", 1.0f, 1.0f, static_cast<float>(kMaxOutputChannels - 1))));
    {
        const auto outputs = doc.find("clipAudioOutputs");
        if (outputs != doc.end() && outputs->is_array()) {
            for (size_t i = 0; i < outputs->size() && i < result.clipAudioOutputs.size(); ++i) {
                const nlohmann::json& entry = (*outputs)[i];
                if (!entry.is_object()) {
                    continue;
                }
                ExtraAudioOutputConfig config;
                const auto device = entry.find("device");
                if (device != entry.end() && device->is_string()) {
                    config.device = device->get<std::string>();
                }
                const auto channel = entry.find("channel");
                if (channel != entry.end() && channel->is_number()) {
                    config.channel = static_cast<int>(std::clamp(channel->get<double>(), 1.0, static_cast<double>(kMaxOutputChannels)));
                }
                const auto level = entry.find("levelDb");
                if (level != entry.end() && level->is_number()) {
                    config.levelDb = static_cast<float>(level->get<double>());
                }
                const auto mute = entry.find("mute");
                if (mute != entry.end() && mute->is_boolean()) {
                    config.mute = mute->get<bool>();
                }
                result.clipAudioOutputs[i] = sanitisedExtraOutput(config);
            }
        }
    }
    result.clipAudioBufferMs = static_cast<int>(number("clipAudioBufferMs", 0.0f, 0.0f, 200.0f));
    result.clipAudioRate = static_cast<int>(number("clipAudioRate", 48000.0f, 44100.0f, 48000.0f)) == 44100 ? 44100 : 48000;
    result.clipAudioOffsetMs = number("clipAudioOffsetMs", 0.0f, -500.0f, 500.0f);
    result.metronome = boolean("metronome", false);
    result.metronomeVolume = number("metronomeVolume", 0.5f, 0.0f, 1.0f);
    {
        const auto palette = doc.find("colorPalette");
        if (palette != doc.end() && palette->is_array()) {
            for (const nlohmann::json& entry : *palette) {
                if (result.colorPalette.size() >= 32) {
                    break;
                }
                if (!entry.is_string()) {
                    continue;
                }
                const std::string hex = entry.get<std::string>();
                const bool valid = hex.size() == 7 && hex[0] == '#' && std::all_of(hex.begin() + 1, hex.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
                if (valid) {
                    result.colorPalette.push_back(hex);
                }
            }
        }
    }
    {
        const auto folders = doc.find("mediaFolders");
        if (folders != doc.end() && folders->is_array()) {
            for (const nlohmann::json& entry : *folders) {
                if (result.mediaFolders.size() >= 8) {
                    break;
                }
                if (!entry.is_string()) {
                    continue;
                }
                const std::string folder = entry.get<std::string>();
                bool control = false;
                for (unsigned char c : folder) {
                    control = control || c < 0x20 || c == 0x7f;
                }
                if (folder.empty() || folder.size() > 1024 || control || std::find(result.mediaFolders.begin(), result.mediaFolders.end(), folder) != result.mediaFolders.end()) {
                    continue;
                }
                result.mediaFolders.push_back(folder);
            }
        }
    }
    const auto folderList = [&](const char* key, std::vector<std::string>& out) {
        const auto folders = doc.find(key);
        if (folders == doc.end() || !folders->is_array()) {
            return;
        }
        for (const nlohmann::json& entry : *folders) {
            if (out.size() >= 8) {
                break;
            }
            if (!entry.is_string()) {
                continue;
            }
            const std::string folder = entry.get<std::string>();
            bool control = false;
            for (unsigned char c : folder) {
                control = control || c < 0x20 || c == 0x7f;
            }
            if (!folder.empty() && folder.size() <= 1024 && !control && std::find(out.begin(), out.end(), folder) == out.end()) {
                out.push_back(folder);
            }
        }
    };
    folderList("pluginFolders", result.pluginFolders);
    folderList("favoriteFolders", result.favoriteFolders);
    {
        const auto monitors = doc.find("monitorWindows");
        if (monitors != doc.end() && monitors->is_array()) {
            for (const nlohmann::json& entry : *monitors) {
                if (result.monitorWindows.size() >= 4) {
                    break;
                }
                if (entry.is_string() && entry.get<std::string>().size() <= 64) {
                    result.monitorWindows.push_back(entry.get<std::string>());
                }
            }
        }
    }
    {
        const auto sets = doc.find("paletteSets");
        if (sets != doc.end() && sets->is_array()) {
            for (const nlohmann::json& entry : *sets) {
                if (result.paletteSets.size() >= 16) {
                    break;
                }
                if (entry.is_string() && entry.get<std::string>().size() <= 400 && entry.get<std::string>().find('=') != std::string::npos) {
                    result.paletteSets.push_back(entry.get<std::string>());
                }
            }
        }
    }
    result.audioCrossLow = number("audioCrossLow", 150.0f, 60.0f, 400.0f);
    result.audioCrossHigh = number("audioCrossHigh", 2000.0f, 800.0f, 6000.0f);
    result.timelineSource = choice("timelineSource", {"auto", "timecode", "transport"}, "auto");
    result.timelineLost = choice("timelineLost", {"hold", "continue"}, "hold");
    result.timelineOverride = choice("timelineOverride", {"segment", "released"}, "segment");
    result.eventMode = choice("eventMode", {"off", "dry", "live"}, "off");
    result.scheduleMode = choice("scheduleMode", {"off", "ask", "auto"}, "off");
    result.lineUpMode = choice("lineUpMode", {"off", "ask", "auto"}, "off");
    result.planWarnSeconds = static_cast<int>(number("planWarnSeconds", 60.0f, 0.0f, 600.0f));
    result.planGraceSeconds = static_cast<int>(number("planGraceSeconds", 120.0f, 5.0f, 1800.0f));
    if (doc.contains("cover")) {
        result.cover = coverSettingsFromText(doc["cover"].dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    }
    result.softShowLoad = boolean("softShowLoad", true);
    result.djShowMode = choice("djShowMode", {"off", "dry", "live"}, "off");
    result.offlineEnabled = boolean("offlineEnabled", false);
    const auto offlineTick = doc.find("offlineTickMs");
    if (offlineTick != doc.end() && offlineTick->is_number()) {
        result.offlineTickMs = std::clamp(static_cast<int>(offlineTick->get<double>()), 4, 200);
    }
    const auto offlineMemory = doc.find("offlineMemoryMb");
    if (offlineMemory != doc.end() && offlineMemory->is_number()) {
        result.offlineMemoryMb = std::clamp(static_cast<int>(offlineMemory->get<double>()), 512, 65536);
    }
    const auto offlineFolder = doc.find("offlineFolder");
    if (offlineFolder != doc.end() && offlineFolder->is_string()) {
        result.offlineFolder = utf::cut(offlineFolder->get<std::string>(), 1024);
    }
    result.collabEnabled = boolean("collabEnabled", false);
    const auto collabPort = doc.find("collabPort");
    if (collabPort != doc.end() && collabPort->is_number()) {
        result.collabPort = std::clamp(static_cast<int>(collabPort->get<double>()), 1024, 65535);
    }
    result.collabAllowRemote = boolean("collabAllowRemote", false);
    const auto collabHost = doc.find("collabHost");
    if (collabHost != doc.end() && collabHost->is_string()) {
        result.collabHost = utf::cut(collabHost->get<std::string>(), 64);
    }
    const auto collabName = doc.find("collabName");
    if (collabName != doc.end() && collabName->is_string()) {
        result.collabName = utf::cut(collabName->get<std::string>(), 40);
    }
    result.collabAutoShare = boolean("collabAutoShare", false);
    result.collabProtectLive = boolean("collabProtectLive", true);
    result.collabTls = boolean("collabTls", true);
    const auto collabTlsCert = doc.find("collabTlsCert");
    if (collabTlsCert != doc.end() && collabTlsCert->is_string()) {
        result.collabTlsCert = utf::cut(collabTlsCert->get<std::string>(), 1024);
    }
    const auto collabTlsKey = doc.find("collabTlsKey");
    if (collabTlsKey != doc.end() && collabTlsKey->is_string()) {
        result.collabTlsKey = utf::cut(collabTlsKey->get<std::string>(), 1024);
    }
    result.collabJoinTls = boolean("collabJoinTls", false);
    auto djTitleFile = doc.find("djTitleFile");
    if (djTitleFile != doc.end() && djTitleFile->is_string() && djTitleFile->get<std::string>().size() <= 1024) {
        result.djTitleFile = djTitleFile->get<std::string>();
    }
    auto djShowSet = doc.find("djShowSet");
    if (djShowSet != doc.end() && djShowSet->is_string()) {
        result.djShowSet = utf::cut(djShowSet->get<std::string>(), 48);
    }
    result.pixelMapMode = choice("pixelMapMode", {"off", "offline", "live"}, "off");
    result.outputFrameLock = boolean("outputFrameLock", true);
    result.hardwareSwapGroup = boolean("hardwareSwapGroup", false);
    result.swapGroupBarrier = boolean("swapGroupBarrier", false);
    const auto senderChoice = [&doc](const char* key) {
        auto it = doc.find(key);
        routing::Source parsed;
        if (it != doc.end() && it->is_string() && routing::parseSenderKey(it->get<std::string>(), parsed)) {
            return routing::senderKey(parsed);
        }
        return std::string("master");
    };
    result.senderSpout = senderChoice("senderSpout");
    result.senderNdi = senderChoice("senderNdi");
    result.senderRecord = senderChoice("senderRecord");
    auto recordProfile = doc.find("recordProfile");
    if (recordProfile != doc.end() && recordProfile->is_string() && findRecordProfile(recordProfile->get<std::string>()) != nullptr) {
        result.recordProfile = recordProfile->get<std::string>();
    }
    auto recordInt = [&doc](const char* key, int fallback, int low, int high) {
        auto it = doc.find(key);
        if (it == doc.end() || !it->is_number_integer()) {
            return fallback;
        }
        return std::clamp(it->get<int>(), low, high);
    };
    result.recordWidth = recordInt("recordWidth", 0, 0, kMaxRecordDimension);
    result.recordHeight = recordInt("recordHeight", 0, 0, kMaxRecordDimension);
    if (result.recordWidth == 0 || result.recordHeight == 0) {
        result.recordWidth = 0;
        result.recordHeight = 0;
    }
    result.recordFps = recordInt("recordFps", 60, 24, 120);
    result.recordQuality = recordInt("recordQuality", 70, 0, 100);
    result.recordAudio = boolean("recordAudio", true);
    result.recordCrashSafe = boolean("recordCrashSafe", true);
    result.recordStartAt = static_cast<int>(number("recordStartAt", 0.0f, 0.0f, 3.0f));
    {
        auto from = doc.find("recordFrom");
        if (from != doc.end() && from->is_string()) {
            const std::string value = from->get<std::string>();
            if (streamout::pictureSourceValid(value)) {
                result.recordFrom = value;
            }
        }
    }
    result.recordLengthKind = static_cast<int>(number("recordLengthKind", 0.0f, 0.0f, 3.0f));
    result.recordLength = number("recordLength", 8.0f, 0.25f, 36000.0f);
    result.recordIntoCell = boolean("recordIntoCell", false);
    auto snapshotFolder = doc.find("snapshotFolder");
    if (snapshotFolder != doc.end() && snapshotFolder->is_string()) {
        result.snapshotFolder = utf::cut(snapshotFolder->get<std::string>(), 1024);
    }
    auto recordFolder = doc.find("recordFolder");
    if (recordFolder != doc.end() && recordFolder->is_string()) {
        result.recordFolder = utf::cut(recordFolder->get<std::string>(), 1024);
    }
    const auto recordName = doc.find("recordName");
    if (recordName != doc.end() && recordName->is_string() && !recordName->get<std::string>().empty()) {
        result.recordName = utf::cut(recordName->get<std::string>(), kMaxRecordNamePattern);
    }
    result.recordPerDj = boolean("recordPerDj", false);
    {
        const auto out = doc.find("streamOut");
        if (out != doc.end()) {
            result.streamOut = streamout::settingsFromJson(*out, secretStore);
        }
        const auto from = [&doc](const char* key) {
            const auto it = doc.find(key);
            const std::string value = it != doc.end() && it->is_string() ? it->get<std::string>() : std::string();
            return streamout::pictureSourceValid(value) ? value : std::string();
        };
        result.sdiFrom = from("sdiFrom");
        result.webcamFrom = from("webcamFrom");
    }
    result.outputs = defaultOutputs();
    result.outputs[0].monitor = legacyMonitor;
    auto outputs = doc.find("outputs");
    if (outputs != doc.end() && outputs->is_array()) {
        for (size_t i = 0; i < outputs->size() && i < result.outputs.size(); ++i) {
            outputFromJson((*outputs)[i], result.outputs[i]);
        }
    }
    result.outputs[0].enabled = true;
    auto dmx = doc.find("dmx");
    if (dmx != doc.end()) {
        dmxFromJson(*dmx, result.dmx);
    }
    auto vrchat = doc.find("vrchat");
    if (vrchat != doc.end()) {
        vrchatFromJson(*vrchat, result.vrchat);
    }
    settings = result;
    return true;
}

namespace {

bool writeSettings(const Settings& settings, std::string* problem) {
    nlohmann::json doc;
    doc["savedBy"] = NYREXVJ_VERSION;
    std::map<std::string, std::string> secretAddresses;
    for (size_t i = 0; i < settings.streamInputs.size(); ++i) {
        secretAddresses[streamsecrets::inputSlot(static_cast<int>(i))] = settings.streamInputs[i];
    }
    const streamout::Settings streamOut = streamout::normalize(settings.streamOut);
    std::map<int, std::string> streamKeys;
    streamout::collectSecrets(streamOut, secretAddresses, streamKeys);
    const streamsecrets::SaveResult secretResult = streamsecrets::save(secretAddresses, streamKeys);
    std::array<std::string, kLiveInputSlots> savedStreams = settings.streamInputs;
    for (size_t i = 0; i < savedStreams.size(); ++i) {
        savedStreams[i] = secretAddresses[streamsecrets::inputSlot(static_cast<int>(i))];
    }
    doc["checkUpdates"] = settings.checkUpdates;
    doc["restoreSession"] = settings.restoreSession;
    doc["autoInstall"] = settings.autoInstall;
    doc["vsync"] = settings.vsync;
    doc["fpsLimit"] = settings.fpsLimit;
    doc["videoDecoder"] = settings.videoDecoder;
    doc["videoGpu"] = settings.videoGpu.empty() ? std::string("auto") : settings.videoGpu;
    doc["hapDirect"] = settings.hapDirect;
    doc["videoZeroCopy"] = settings.videoZeroCopy;
    doc["videoGpuConvert"] = settings.videoGpuConvert;
    doc["prewarmNext"] = settings.prewarmNext;
    doc["generatorClips"] = settings.generatorClips;
    if (settings.useProxies) {
        doc["useProxies"] = true;
    }
    if (settings.proxyWidth != 640) {
        doc["proxyWidth"] = settings.proxyWidth;
    }
    doc["particleLimit"] = std::clamp(settings.particleLimit, 64, 16384);
    doc["gpuParticles"] = settings.gpuParticles;
    doc["gpuParticleBudgetMb"] = std::clamp(settings.gpuParticleBudgetMb, 8, 512);
    doc["convertMode"] = settings.convertMode;
    doc["convertFormat"] = settings.convertFormat;
    doc["convertCacheMb"] = settings.convertCacheMb;
    doc["ffmpegHintDismissed"] = settings.ffmpegHintDismissed;
    doc["openOutputOnStart"] = settings.openOutputOnStart;
    doc["showStatusBar"] = settings.showStatusBar;
    doc["showTimings"] = settings.showTimings;
    if (settings.showHardware) {
        doc["showHardware"] = true;
    }
    if (settings.ndiReceive16) {
        doc["ndiReceive16"] = true;
    }
    doc["perfBudgetFps"] = settings.perfBudgetFps;
    doc["gpuMemoryBudgetMb"] = settings.gpuMemoryBudgetMb <= 0 ? 0 : std::clamp(settings.gpuMemoryBudgetMb, 256, 65536);
    if (settings.gpuMemoryReserveMb > 0) {
        doc["gpuMemoryReserveMb"] = std::clamp(settings.gpuMemoryReserveMb, 0, 16384);
    }
    doc["gpuMemoryTrim"] = settings.gpuMemoryTrim;
    doc["gpuMemoryLowerQuality"] = settings.gpuMemoryLowerQuality;
    if (settings.feedbackBudgetMb != 256) {
        doc["feedbackBudgetMb"] = settings.feedbackBudgetMb <= 0 ? 0 : std::clamp(settings.feedbackBudgetMb, 64, 8192);
    }
    if (settings.feedbackRateIndependent) {
        doc["feedbackRateIndependent"] = true;
    }
    if (settings.feedbackExactFade) {
        doc["feedbackExactFade"] = true;
    }
    if (!settings.feedbackReuse) {
        doc["feedbackReuse"] = false;
    }
    if (!settings.graphOptimizer) {
        doc["graphOptimizer"] = false;
    }
    if (!settings.sceneMaterialBindings) {
        doc["sceneMaterialBindings"] = false;
    }
    if (!settings.sceneCameraMoves) {
        doc["sceneCameraMoves"] = false;
    }
    if (!settings.sceneWorlds) {
        doc["sceneWorlds"] = false;
    }
    if (settings.sceneEffects != sceneEffectsKey(SceneEffects::Automatic)) {
        doc["sceneEffects"] = settings.sceneEffects;
    }
    if (settings.sceneAntialias >= 0) {
        doc["sceneAntialias"] = clampSamples(settings.sceneAntialias);
    }
    if (!settings.sceneGeometryGraphs) {
        doc["sceneGeometryGraphs"] = false;
    }
    doc["diagWarnings"] = settings.diagWarnings;
    doc["diagP99Percent"] = std::clamp(settings.diagP99Percent, 110, 600);
    doc["diagDroppedPerMinute"] = std::clamp(settings.diagDroppedPerMinute, 1, 600);
    doc["diagMemoryPercent"] = std::clamp(settings.diagMemoryPercent, 50, 99);
    doc["renderQuality"] = settings.renderQuality;
    doc["uiScale"] = std::clamp(settings.uiScale, 0.7f, 2.5f);
    if (!settings.uiAutoScale) {
        doc["uiAutoScale"] = false;
    }
    if (settings.uiContrast == "high") {
        doc["uiContrast"] = "high";
    }
    if (settings.uiKeyboardNav) {
        doc["uiKeyboardNav"] = true;
    }
    if (settings.uiRememberWindowPosition) {
        doc["uiRememberWindowPosition"] = true;
    }
    if (windowgeo::validSize(settings.windowWidth, settings.windowHeight) && (settings.windowWidth != windowgeo::kDefaultWidth || settings.windowHeight != windowgeo::kDefaultHeight)) {
        doc["windowWidth"] = settings.windowWidth;
        doc["windowHeight"] = settings.windowHeight;
    }
    if (settings.uiRememberWindowPosition && settings.windowPlaced && windowgeo::validPosition(settings.windowX, settings.windowY)) {
        doc["windowX"] = settings.windowX;
        doc["windowY"] = settings.windowY;
    }
    if (settings.windowMaximized) {
        doc["windowMaximized"] = true;
    }
    if (flow::modeFromName(settings.flowMode, flow::Mode::Off) != flow::Mode::Off) {
        doc["flowMode"] = flow::modeName(flow::modeFromName(settings.flowMode, flow::Mode::Off));
    }
    if (flow::tierFromName(settings.flowQuality, flow::Tier::Balanced) != flow::Tier::Balanced) {
        doc["flowQuality"] = flow::tierName(flow::tierFromName(settings.flowQuality, flow::Tier::Balanced));
    }
    if (settings.flowBudgetMb != flow::kDefaultBudgetMb) {
        doc["flowBudgetMb"] = flow::clampBudgetMb(settings.flowBudgetMb);
    }
    if (settings.flowShutterPercent != 50) {
        doc["flowShutterPercent"] = std::clamp(settings.flowShutterPercent, 0, 100);
    }
    if (settings.flowBrightnessSafeCuts) {
        doc["flowBrightnessSafeCuts"] = true;
    }
    if (settings.ffglEnabled) {
        doc["ffglEnabled"] = true;
    }
    if (settings.audioPluginsEnabled) {
        doc["audioPluginsEnabled"] = true;
    }
    if (settings.depthMode == "model") {
        doc["depthMode"] = "model";
    }
    if (settings.depthRate != 5) {
        doc["depthRate"] = std::clamp(settings.depthRate, 1, 30);
    }
    if (person::modeFromName(settings.personMode, person::Mode::Off) != person::Mode::Off) {
        doc["personMode"] = person::modeName(person::modeFromName(settings.personMode, person::Mode::Off));
    }
    {
        person::Input input = person::Input::Camera;
        int slot = 0;
        if (person::parseInput(settings.personInput, input, slot) && (input != person::Input::Camera || slot != 0)) {
            doc["personInput"] = person::inputText(input, slot);
        }
    }
    if (person::tierFromName(settings.personQuality, person::Tier::Balanced) != person::Tier::Balanced) {
        doc["personQuality"] = person::tierName(person::tierFromName(settings.personQuality, person::Tier::Balanced));
    }
    if (settings.personRate != person::kDefaultRate) {
        doc["personRate"] = person::clampRate(settings.personRate);
    }
    if (settings.personSensitivity != 50) {
        doc["personSensitivity"] = person::clampPercent(settings.personSensitivity);
    }
    if (settings.personSoftness != 50) {
        doc["personSoftness"] = person::clampPercent(settings.personSoftness);
    }
    if (settings.personRobustBackground) {
        doc["personRobustBackground"] = true;
    }
    if (settings.personStability != 50) {
        doc["personStability"] = person::clampPercent(settings.personStability);
    }
    if (settings.colorStage) {
        doc["colorStage"] = true;
    }
    if (!settings.colorLut.empty() && safeCubeName(settings.colorLut)) {
        doc["colorLut"] = settings.colorLut;
    }
    if (settings.colorLutStrength < 0.9999f) {
        doc["colorLutStrength"] = std::clamp(settings.colorLutStrength, 0.0f, 1.0f);
    }
    if (settings.colorDither) {
        doc["colorDither"] = true;
    }
    if (settings.hdrToSdr) {
        doc["hdrToSdr"] = true;
    }
    if (settings.hdrWhiteNits != 203) {
        doc["hdrWhiteNits"] = std::clamp(settings.hdrWhiteNits, 80, 400);
    }
    if (settings.hdrPeakNits != 1000) {
        doc["hdrPeakNits"] = std::clamp(settings.hdrPeakNits, 400, 10000);
    }
    if (settings.hdrPeakAuto) {
        doc["hdrPeakAuto"] = true;
    }
    if (settings.hdrTone != "shoulder") {
        doc["hdrTone"] = toneMapperName(toneMapperFromName(settings.hdrTone, ToneMapper::Shoulder));
    }
    if (settings.deepCompose) {
        doc["deepCompose"] = true;
    }
    if (settings.linearCompose) {
        doc["linearCompose"] = true;
    }
    if (settings.linearTone != "clip") {
        doc["linearTone"] = linearToneName(linearToneFromName(settings.linearTone, LinearTone::Clip));
    }
    if (std::fabs(settings.linearPeak - static_cast<float>(kLinearPeakDefault)) > 1e-6f) {
        doc["linearPeak"] = std::clamp(settings.linearPeak, static_cast<float>(kLinearPeakMin), static_cast<float>(kLinearPeakMax));
    }
    if (settings.gpuResetDetection) {
        doc["gpuResetDetection"] = true;
    }
    if (settings.outputWatch) {
        doc["outputWatch"] = true;
    }
    if (settings.memoryWatch) {
        doc["memoryWatch"] = true;
    }
    doc["theme"] = settings.theme;
    doc["design"] = settings.design;
    doc["channel"] = channelName(settings.channel);
    doc["outputMonitor"] = settings.outputs[0].monitor;
    doc["language"] = settings.language;
    doc["lastSeenVersion"] = settings.lastSeenVersion;
    doc["audioDevice"] = settings.audioDevice;
    doc["audioGain"] = settings.audioGain;
    doc["audioSmoothing"] = settings.audioSmoothing;
    doc["audioBeatSensitivity"] = settings.audioBeatSensitivity;
    doc["audioSyncBpm"] = settings.audioSyncBpm;
    doc["spoutEnabled"] = settings.spoutEnabled;
    doc["spoutName"] = settings.spoutName;
    doc["ndiEnabled"] = settings.ndiEnabled;
    if (settings.omtEnabled) {
        doc["omtEnabled"] = true;
    }
    if (!(settings.laser == laser::Settings{}) || !settings.laserDac.empty() || !settings.laserDacId.empty()) {
        const laser::Settings l = laser::sanitised(settings.laser);
        doc["laser"] = {
            {"source", l.source == laser::Source::Shape ? "shape" : "picture"},
            {"shape", laser::shapeName(l.shape)},
            {"threshold", l.threshold},
            {"pictureWidth", l.pictureWidth},
            {"simplify", l.simplify},
            {"minLength", l.minLength},
            {"pps", l.pps},
            {"fps", l.fps},
            {"size", l.size},
            {"offsetX", l.offsetX},
            {"offsetY", l.offsetY},
            {"rotation", l.rotation},
            {"flipX", l.flipX},
            {"flipY", l.flipY},
            {"brightness", l.brightness},
            {"blankPoints", l.blankPoints},
            {"dwellPoints", l.dwellPoints},
            {"cornerDwell", l.cornerDwell},
            {"maxStep", l.maxStep},
            {"pictureColour", l.pictureColour},
            {"red", l.colour[0]},
            {"green", l.colour[1]},
            {"blue", l.colour[2]},
            {"speed", l.speed},
            {"dac", settings.laserDac},
            {"dacId", settings.laserDacId},
        };
    }
    if (!defaultStreamDeck(settings.streamDeck)) {
        const StreamDeckSettings deck = sanitisedStreamDeck(settings.streamDeck);
        nlohmann::json keys = nlohmann::json::array();
        for (const StreamDeckKey& key : deck.keys) {
            keys.push_back({{"label", key.label}, {"target", key.target}, {"value", key.value}});
        }
        nlohmann::json dials = nlohmann::json::array();
        for (const StreamDeckDial& dial : deck.dials) {
            dials.push_back({{"target", dial.target}, {"press", dial.press}, {"step", dial.step}});
        }
        doc["streamDeck"] = {
            {"enabled", deck.enabled},
            {"serial", deck.serial},
            {"brightness", deck.brightness},
            {"mode", streamDeckModeName(deck.mode)},
            {"firstLayer", deck.firstLayer + 1},
            {"keys", keys},
            {"dials", dials},
        };
    }
    if (!settings.omtName.empty()) {
        doc["omtName"] = settings.omtName;
    }
    doc["ndiName"] = settings.ndiName;
    doc["oscEnabled"] = settings.oscEnabled;
    doc["oscPort"] = settings.oscPort;
    doc["oscAllowRemote"] = settings.oscAllowRemote;
    doc["oscZeroconf"] = settings.oscZeroconf;
    if (settings.remoteInputs != RemoteInputConfig{}) {
        doc["remoteInputs"] = remoteInputsToJson(settings.remoteInputs);
    }
    if (settings.dmxInEnabled) {
        doc["dmxInEnabled"] = true;
    }
    if (settings.dmxInPort != 6454) {
        doc["dmxInPort"] = settings.dmxInPort;
    }
    if (settings.dmxInAllowRemote) {
        doc["dmxInAllowRemote"] = true;
    }
    doc["apiEnabled"] = settings.apiEnabled;
    doc["apiPort"] = settings.apiPort;
    doc["apiAllowRemote"] = settings.apiAllowRemote;
    if (settings.apiWebSocket) {
        doc["apiWebSocket"] = true;
    }
    if (settings.apiWebSocketWrite) {
        doc["apiWebSocketWrite"] = true;
    }
    if (!settings.apiAllowedOrigins.empty()) {
        doc["apiAllowedOrigins"] = settings.apiAllowedOrigins;
    }
    doc["midiDevice"] = settings.midiDevice;
    doc["launchQuantize"] = settings.launchQuantize;
    if (settings.audioAutoGain) {
        doc["audioAutoGain"] = true;
    }
    if (settings.audioEventSensitivity != 0.5f) {
        doc["audioEventSensitivity"] = settings.audioEventSensitivity;
    }
    doc["audioTracking"] = settings.audioTracking;
    if (settings.audioTempoRange != "auto") {
        doc["audioTempoRange"] = settings.audioTempoRange;
    }
    if (settings.audioTempoFold != "off") {
        doc["audioTempoFold"] = settings.audioTempoFold;
    }
    if (settings.audioSpectrum != "log") {
        doc["audioSpectrum"] = settings.audioSpectrum;
    }
    doc["audioMain"] = settings.audioMain;
    doc["audioRecorder"] = settings.audioRecorder;
    doc["audioInput1Mix"] = settings.audioInput1Mix;
    doc["audioReconnect"] = settings.audioReconnect;
    {
        nlohmann::json inputs = nlohmann::json::array();
        for (const AudioExtraInput& extra : settings.audioExtra) {
            inputs.push_back(nlohmann::json{{"device", extra.device}, {"gain", extra.gain}, {"mix", extra.mix}});
        }
        doc["audioInputs"] = inputs;
    }
    doc["audioChannel"] = settings.audioChannel;
    doc["audioLatencyMs"] = settings.audioLatencyMs;
    if (settings.audioDelaySeconds != 0.0f) {
        doc["audioDelaySeconds"] = settings.audioDelaySeconds;
    }
    if (!settings.audioDelayMusicData) {
        doc["audioDelayMusicData"] = false;
    }
    doc["clipAudio"] = settings.clipAudio;
    doc["clipAudioDevice"] = settings.clipAudioDevice;
    if (!settings.cueAudioDevice.empty()) {
        doc["cueAudioDevice"] = settings.cueAudioDevice;
    }
    if (normalizedOutputChannel(settings.clipAudioChannel) != 1) {
        doc["clipAudioChannel"] = normalizedOutputChannel(settings.clipAudioChannel);
    }
    {
        bool any = false;
        for (const ExtraAudioOutputConfig& output : settings.clipAudioOutputs) {
            any = any || !output.isDefault();
        }
        if (any) {
            nlohmann::json outputs = nlohmann::json::array();
            for (const ExtraAudioOutputConfig& raw : settings.clipAudioOutputs) {
                const ExtraAudioOutputConfig output = sanitisedExtraOutput(raw);
                outputs.push_back({{"device", output.device}, {"channel", output.channel}, {"levelDb", output.levelDb}, {"mute", output.mute}});
            }
            doc["clipAudioOutputs"] = outputs;
        }
    }
    if (settings.clipAudioRate == 44100) {
        doc["clipAudioRate"] = 44100;
    }
    if (settings.clipAudioBufferMs != 0) {
        doc["clipAudioBufferMs"] = settings.clipAudioBufferMs;
    }
    doc["clipAudioOffsetMs"] = settings.clipAudioOffsetMs;
    doc["metronome"] = settings.metronome;
    doc["metronomeVolume"] = settings.metronomeVolume;
    if (!settings.colorPalette.empty()) {
        doc["colorPalette"] = settings.colorPalette;
    }
    if (!settings.mediaFolders.empty()) {
        doc["mediaFolders"] = settings.mediaFolders;
    }
    if (!settings.pluginFolders.empty()) {
        doc["pluginFolders"] = settings.pluginFolders;
    }
    if (!settings.favoriteFolders.empty()) {
        doc["favoriteFolders"] = settings.favoriteFolders;
    }
    if (!settings.monitorWindows.empty()) {
        doc["monitorWindows"] = settings.monitorWindows;
    }
    if (!settings.paletteSets.empty()) {
        doc["paletteSets"] = settings.paletteSets;
    }
    doc["audioCrossLow"] = settings.audioCrossLow;
    doc["audioCrossHigh"] = settings.audioCrossHigh;
    doc["midiFeedback"] = settings.midiFeedback;
    if (settings.midiPickup) {
        doc["midiPickup"] = true;
    }
    if (settings.midiMiddleC4) {
        doc["midiMiddleC4"] = true;
    }
    doc["midiOutDevice"] = settings.midiOutDevice;
    doc["syncMode"] = settings.syncMode;
    doc["syncLatencyMs"] = settings.syncLatencyMs;
    doc["syncBarAlign"] = settings.syncBarAlign;
    doc["syncTempoFold"] = settings.syncTempoFold;
    doc["djLinkEnabled"] = settings.djLinkEnabled;
    doc["djLinkPlayer"] = settings.djLinkPlayer;
    doc["linkEnabled"] = settings.linkEnabled;
    doc["linkQuantum"] = settings.linkQuantum;
    doc["linkSendTempo"] = settings.linkSendTempo;
    doc["linkStartStop"] = settings.linkStartStop;
    doc["linkBridgeEnabled"] = settings.linkBridgeEnabled;
    doc["linkBridgeConsent"] = settings.linkBridgeConsent;
    doc["stageLinqEnabled"] = settings.stageLinqEnabled;
    doc["mixxxEnabled"] = settings.mixxxEnabled;
    doc["mixxxDevice"] = settings.mixxxDevice;
    doc["mixxxDeck"] = settings.mixxxDeck;
    doc["ltcDevice"] = settings.ltcDevice;
    doc["ltcDevice2"] = settings.ltcDevice2;
    doc["netSyncRole"] = settings.netSyncRole;
    doc["netSyncPort"] = settings.netSyncPort;
    doc["netSyncAllowRemote"] = settings.netSyncAllowRemote;
    doc["netSyncHost"] = settings.netSyncHost;
    doc["netSyncName"] = settings.netSyncName;
    doc["netSyncFollowControls"] = settings.netSyncFollowControls;
    doc["netSyncFollowClips"] = settings.netSyncFollowClips;
    doc["netSyncFollowClock"] = settings.netSyncFollowClock;
    doc["failoverEnabled"] = settings.failoverEnabled;
    doc["failoverAutoTakeover"] = settings.failoverAutoTakeover;
    doc["failoverLostAfter"] = settings.failoverLostAfter;
    doc["failoverHoldOutputs"] = settings.failoverHoldOutputs;
    doc["failoverLeaderPort"] = settings.failoverLeaderPort;
    doc["cuesEnabled"] = settings.cuesEnabled;
    doc["timelineEnabled"] = settings.timelineEnabled;
    doc["confirmQuit"] = settings.confirmQuit;
    doc["clipStartDelayMs"] = settings.clipStartDelayMs;
    doc["timelineSource"] = settings.timelineSource;
    doc["timelineLost"] = settings.timelineLost;
    doc["timelineOverride"] = settings.timelineOverride;
    if (settings.eventMode != "off") {
        doc["eventMode"] = settings.eventMode;
    }
    if (settings.scheduleMode != "off") {
        doc["scheduleMode"] = settings.scheduleMode;
    }
    if (settings.lineUpMode != "off") {
        doc["lineUpMode"] = settings.lineUpMode;
    }
    if (settings.planWarnSeconds != Settings{}.planWarnSeconds) {
        doc["planWarnSeconds"] = settings.planWarnSeconds;
    }
    if (settings.planGraceSeconds != Settings{}.planGraceSeconds) {
        doc["planGraceSeconds"] = settings.planGraceSeconds;
    }
    if (!(settings.cover == CoverSettings{})) {
        doc["cover"] = nlohmann::json::parse(coverSettingsToText(settings.cover), nullptr, false);
    }
    if (!settings.softShowLoad) {
        doc["softShowLoad"] = false;
    }
    if (settings.djShowMode != "off") {
        doc["djShowMode"] = settings.djShowMode;
    }
    if (settings.offlineEnabled) {
        doc["offlineEnabled"] = true;
    }
    if (settings.offlineTickMs != 24) {
        doc["offlineTickMs"] = std::clamp(settings.offlineTickMs, 4, 200);
    }
    if (settings.offlineMemoryMb != 3072) {
        doc["offlineMemoryMb"] = std::clamp(settings.offlineMemoryMb, 512, 65536);
    }
    if (!settings.offlineFolder.empty()) {
        doc["offlineFolder"] = settings.offlineFolder;
    }
    if (settings.collabEnabled) {
        doc["collabEnabled"] = true;
    }
    if (settings.collabPort != 9040) {
        doc["collabPort"] = std::clamp(settings.collabPort, 1024, 65535);
    }
    if (settings.collabAllowRemote) {
        doc["collabAllowRemote"] = true;
    }
    if (settings.collabHost != "127.0.0.1") {
        doc["collabHost"] = settings.collabHost;
    }
    if (!settings.collabName.empty()) {
        doc["collabName"] = settings.collabName;
    }
    if (settings.collabAutoShare) {
        doc["collabAutoShare"] = true;
    }
    if (!settings.collabProtectLive) {
        doc["collabProtectLive"] = false;
    }
    if (!settings.collabTls) {
        doc["collabTls"] = false;
    }
    if (!settings.collabTlsCert.empty()) {
        doc["collabTlsCert"] = settings.collabTlsCert;
    }
    if (!settings.collabTlsKey.empty()) {
        doc["collabTlsKey"] = settings.collabTlsKey;
    }
    if (settings.collabJoinTls) {
        doc["collabJoinTls"] = true;
    }
    if (!settings.djTitleFile.empty()) {
        doc["djTitleFile"] = settings.djTitleFile;
    }
    if (!settings.djShowSet.empty()) {
        doc["djShowSet"] = settings.djShowSet;
    }
    if (settings.pixelMapMode != "off") {
        doc["pixelMapMode"] = settings.pixelMapMode;
    }
    doc["outputFrameLock"] = settings.outputFrameLock;
    doc["hardwareSwapGroup"] = settings.hardwareSwapGroup;
    doc["swapGroupBarrier"] = settings.swapGroupBarrier;
    if (settings.senderSpout != "master") {
        doc["senderSpout"] = settings.senderSpout;
    }
    if (settings.senderNdi != "master") {
        doc["senderNdi"] = settings.senderNdi;
    }
    if (settings.senderRecord != "master") {
        doc["senderRecord"] = settings.senderRecord;
    }
    doc["recordProfile"] = settings.recordProfile;
    doc["recordWidth"] = settings.recordWidth;
    doc["recordHeight"] = settings.recordHeight;
    doc["recordFps"] = settings.recordFps;
    doc["recordQuality"] = settings.recordQuality;
    doc["recordAudio"] = settings.recordAudio;
    doc["recordCrashSafe"] = settings.recordCrashSafe;
    doc["recordStartAt"] = settings.recordStartAt;
    if (!settings.recordFrom.empty()) {
        doc["recordFrom"] = settings.recordFrom;
    }
    doc["recordLengthKind"] = settings.recordLengthKind;
    doc["recordLength"] = settings.recordLength;
    doc["recordIntoCell"] = settings.recordIntoCell;
    doc["recordFolder"] = settings.recordFolder;
    if (settings.recordName != kDefaultRecordName) {
        doc["recordName"] = settings.recordName;
    }
    if (settings.recordPerDj) {
        doc["recordPerDj"] = true;
    }
    if (!settings.snapshotFolder.empty()) {
        doc["snapshotFolder"] = settings.snapshotFolder;
    }
    if (!streamout::untouched(streamOut)) {
        doc["streamOut"] = streamout::settingsToJson(streamOut, secretAddresses);
    }
    if (!settings.sdiFrom.empty()) {
        doc["sdiFrom"] = settings.sdiFrom;
    }
    if (!settings.webcamFrom.empty()) {
        doc["webcamFrom"] = settings.webcamFrom;
    }
    doc["oscOutEnabled"] = settings.oscOutEnabled;
    doc["oscOutHost"] = settings.oscOutHost;
    doc["oscOutPort"] = settings.oscOutPort;
    doc["oscOutRate"] = settings.oscOutRate;
    doc["oscOutSpectrum"] = settings.oscOutSpectrum;
    doc["oscOutBundles"] = settings.oscOutBundles;
    doc["oscOutClips"] = settings.oscOutClips;
    doc["oscOutLive"] = settings.oscOutLive;
    doc["oscOutAllChanges"] = settings.oscOutAllChanges;
    doc["outputShowFps"] = settings.outputShowFps;
    doc["deckZoom"] = settings.deckZoom;
    doc["gamepadInput"] = settings.gamepadInput;
    doc["autoRestart"] = settings.autoRestart;
    doc["presetsNewestFirst"] = settings.presetsNewestFirst;
    if (settings.browserSingleClick) {
        doc["browserSingleClick"] = true;
    }
    doc["twitchEnabled"] = settings.twitchEnabled;
    doc["oscQueryEnabled"] = settings.oscQueryEnabled;
    doc["hoverPreview"] = settings.hoverPreview;
    doc["oscQueryPort"] = settings.oscQueryPort;
    doc["twitchChannel"] = settings.twitchChannel;
    doc["twitchCooldown"] = settings.twitchCooldown;
    {
        nlohmann::json commands = nlohmann::json::array();
        for (const ChatCommand& command : settings.twitchCommands) {
            commands.push_back({{"command", command.command}, {"target", command.target}});
        }
        doc["twitchCommands"] = commands;
    }
    doc["autoRestartDelay"] = settings.autoRestartDelay;
    doc["watchMediaFolders"] = settings.watchMediaFolders;
    doc["defaultLoop"] = settings.defaultLoop;
    doc["defaultStart"] = settings.defaultStart;
    doc["defaultTrigger"] = settings.defaultTrigger;
    doc["defaultTarget"] = settings.defaultTarget;
    doc["defaultLayerBlend"] = settings.defaultLayerBlend;
    doc["nudgePercent"] = settings.nudgePercent;
    doc["monitors"] = settings.monitors;
    doc["keyBindings"] = nlohmann::json::parse(keyBindingsToJson(settings.keyBindings), nullptr, false);
    nlohmann::json params = nlohmann::json::array();
    for (const OscOutParam& param : settings.oscOutParams) {
        params.push_back({{"name", param.name}, {"target", param.target}});
    }
    doc["oscOutParams"] = params;
    doc["spoutInputs"] = nlohmann::json(settings.spoutInputs);
    doc["spoutInputFlip"] = settings.spoutInputFlip;
    doc["ndiInputs"] = nlohmann::json(settings.ndiInputs);
    doc["cameraInputs"] = nlohmann::json(settings.cameraInputs);
    if (std::any_of(settings.cameraPicture.begin(), settings.cameraPicture.end(), [](int v) { return v != 0; })) {
        doc["cameraPicture"] = nlohmann::json(settings.cameraPicture);
    }
    if (settings.streamInputEnabled) {
        doc["streamInputEnabled"] = true;
    }
    for (const std::string& stream : savedStreams) {
        if (!stream.empty()) {
            doc["streamInputs"] = nlohmann::json(savedStreams);
            break;
        }
    }
    if (settings.streamProfile != 1) {
        doc["streamProfile"] = settings.streamProfile;
    }
    {
        bool wildcardAddress = false;
        for (const std::string& stream : settings.streamInputs) {
            wildcardAddress = wildcardAddress || listensOnAllAddresses(stream);
        }
        if (settings.streamListenAnyAddress || wildcardAddress) {
            doc["streamListenAnyAddress"] = settings.streamListenAnyAddress;
        }
    }
    doc["cameraWidth"] = settings.cameraWidth;
    doc["cameraHeight"] = settings.cameraHeight;
    doc["cameraFps"] = settings.cameraFps;
    nlohmann::json outputs = nlohmann::json::array();
    for (const OutputSpec& spec : settings.outputs) {
        outputs.push_back(outputToJson(spec));
    }
    doc["outputs"] = outputs;
    doc["dmx"] = dmxToJson(settings.dmx);
    doc["vrchat"] = vrchatToJson(settings.vrchat);
    const std::string settingsText = doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    bool written = problem == nullptr ? writeFileDurable(settingsPath(), settingsText) : writeFileAtomic(settingsPath(), settingsText);
    if (!written) {
        std::filesystem::path backup = settingsPath();
        backup += ".bak";
        std::error_code copyError;
        std::filesystem::copy_file(settingsPath(), backup, std::filesystem::copy_options::overwrite_existing, copyError);
        std::ofstream inPlace(settingsPath(), std::ios::binary | std::ios::trunc);
        if (inPlace) {
            inPlace << settingsText;
            written = static_cast<bool>(inPlace);
        }
        if (written) {
            logLine(copyError ? "settings.json could not be replaced through a temporary file and was written in place" : "settings.json could not be replaced through a temporary file and was written in place. The previous file was kept as settings.json.bak");
        }
    }
    if (!secretResult.ok) {
        if (problem != nullptr) {
            *problem = secretResult.error;
        }
        return false;
    }
    return written;
}

}

SettingsSaver& settingsSaver() {
    static SettingsSaver saver([](const Settings& settings) {
        const bool written = writeSettings(settings, nullptr);
        if (!written) {
            logLine("The settings could not be saved completely");
        }
        return written;
    });
    return saver;
}

bool saveSettings(const Settings& settings) {
    return settingsSaver().accept(settings) || saveSettings(settings, nullptr);
}

bool saveSettings(const Settings& settings, std::string* problem) {
    const std::unique_lock<std::mutex> writing = settingsSaver().beginDirectWrite();
    return writeSettings(settings, problem);
}

}
