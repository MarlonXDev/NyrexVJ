#include "app/app.hpp"
#include "core/ndi_receiver.hpp"
#include "core/routing.hpp"
#include "core/color_lut.hpp"
#include "app/color_tools.hpp"
#include "nyrexvj_build_info.h"
#include "app/ui_targets.hpp"

#include <cstring>
#include <cstdarg>

extern bool (*GImNyrexHelpHook)(const char* fmt, va_list args);
#include "render/ffgl_host.hpp"
#include "app/audio_plugin_sync.hpp"
#include "media/depth_model.hpp"
#include "render/shader_source.hpp"
#include "scene3d/scene_doc.hpp"
#include "audio/clip_audio_source.hpp"
#include "media/media_image.hpp"
#include "app/shortcut_keys.hpp"
#include "control/plugin_sync_session.hpp"

#include "app/fonts.hpp"
#include "app/theme.hpp"
#include "app/ui_common.hpp"
#include "core/crash_handler.hpp"
#include "core/library_kind.hpp"
#include "core/modulation.hpp"
#include "core/log.hpp"
#include "core/node_files.hpp"
#include "core/preset.hpp"
#include "core/venue_setup.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/geometry_graph.hpp"
#include "scene3d/scene_pack.hpp"
#include "update/changelog.hpp"

#include <memory>
#include <GLFW/glfw3.h>

#include <imgui_internal.h>

#include <stb_image_write.h>

#include <algorithm>
#include <cfloat>
#include <unordered_map>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <ctime>
#include <filesystem>

namespace nvj {

namespace {

Composition emptyComposition() {
    Composition comp;
    comp.name = "Empty";
    return comp;
}

}

void App::applyCellDefaults() {
    CellDefaults& defaults = cellDefaults();
    defaults.playback = ClipPlayback{};
    defaults.playback.loop = loopModeFromName(settings_.defaultLoop);
    defaults.transport = ClipTransport{};
    defaults.transport.start = startModeFromName(settings_.defaultStart);
    defaults.transport.mode = triggerModeFromName(settings_.defaultTrigger);
    defaults.transport.target = clipTargetFromName(settings_.defaultTarget);
}

bool App::init(GLFWwindow* window, const StartOptions& options) {
    window_ = window;
    static App* dropTarget = nullptr;
    dropTarget = this;
    glfwSetDropCallback(window, [](GLFWwindow*, int count, const char** paths) {
        if (dropTarget == nullptr || count <= 0 || paths == nullptr) {
            return;
        }
        std::vector<std::string> list;
        for (int i = 0; i < count; ++i) {
            if (paths[i] != nullptr) {
                list.emplace_back(paths[i]);
            }
        }
        dropTarget->queueDroppedFiles(list);
    });
    glfwSetWindowCloseCallback(window, [](GLFWwindow* closing) {
        if (dropTarget != nullptr && dropTarget->holdQuit()) {
            glfwSetWindowShouldClose(closing, GLFW_FALSE);
        }
    });
    ImGuiIO& io = ImGui::GetIO();
    iniPath_ = (std::filesystem::path(userDataDir()) / workspace::kLayoutFile).string();
    io.IniFilename = iniPath_.c_str();
    registerLayerStripSettings();
    registerWindowVisibilitySettings();
    const bool freshSettings = !settingsFileExists();
    recoverInterfaceFiles(options);

    loadSettings(settings_);
    colortools::setPaletteStorage(&settings_.colorPalette);
    colortools::setPaletteSetStorage(&settings_.paletteSets);
    api_.setThumbnailSource([this](int clip) { return clipThumbnailPng(clip); });
    api_.setMonitorSource([this](bool preview, bool jpeg) { return monitorImage(preview, jpeg); });
    api_.setImporter([this](const std::vector<std::string>& paths) {
        std::vector<std::string> accepted;
        for (const std::string& path : paths) {
            std::error_code ec;
            const std::filesystem::path file = std::filesystem::u8path(path);
            if (file.is_absolute() && std::filesystem::is_regular_file(file, ec) && (isImageFileName(pathToUtf8(file.filename())) || isVideoFileName(pathToUtf8(file.filename())) || isAudioFileName(path) || isModelAssetName(pathToUtf8(file.filename())) || isShaderFileName(pathToUtf8(file.filename())))) {
                accepted.push_back(path);
            }
        }
        if (!accepted.empty()) {
            queueDroppedFiles(accepted);
        }
        return static_cast<int>(accepted.size());
    });
    applyCellDefaults();
    controlHost_.watchSelectedLayer(&selectedLayer_);
    controlHost_.watchSelectedColumn(&selectedColumn_);
    OutputWindow::setSliceResolver([this](const std::string& name) -> GLuint {
        if (name == kPreviewSliceSource) {
            const GLuint preview = engine_.previewTexture();
            return preview != 0 ? preview : engine_.outputTexture();
        }
        if (name.rfind(kOutputSliceSourcePrefix, 0) == 0) {
            const int index = std::atoi(name.c_str() + std::strlen(kOutputSliceSourcePrefix)) - 1;
            const GLuint frame = outputs_.frameTexture(index);
            return frame != 0 ? frame : engine_.outputTexture();
        }
        routing::Source source;
        if (!routing::parseSourceName(name, source)) {
            return engine_.outputTexture();
        }
        return engine_.sliceSourceTexture(source);
    });
    installBuiltinLuts(lutDirectory());
    if (freshSettings) {
        applyNewInstallDefaults(settings_);
    }
    if (options.resetInterface) {
        settings_.uiAutoScale = true;
        settings_.uiScale = recommendedInterfaceScale();
        settings_.uiContrast = "standard";
        settings_.uiKeyboardNav = false;
        settings_.uiRememberWindowPosition = false;
        settings_.windowWidth = windowgeo::kDefaultWidth;
        settings_.windowHeight = windowgeo::kDefaultHeight;
        settings_.windowPlaced = false;
        settings_.windowMaximized = false;
        saveSettings(settings_);
    }
    loadShortcuts();
    if (settings_.design < 1) {
        settings_.design = 1;
        if (settings_.theme == "orange") {
            settings_.theme = "studio";
        }
        saveSettings(settings_);
    }
    if (settings_.design < 2) {
        settings_.design = 2;
        if (settings_.theme == "studio") {
            settings_.theme = "arena";
        }
        saveSettings(settings_);
    }
    if (settings_.design < 5) {
        const int from = settings_.design;
        settings_.design = 5;
        if (!options.keepInterfaceScale) {
            const float recommended = recommendedInterfaceScale();
            if (from >= 3 || settings_.uiScale < recommended - 0.001f) {
                settings_.uiScale = recommended;
            }
        }
        saveSettings(settings_);
    }
    applyTheme(themeIndex(settings_.theme));
    outputs_.attach(&settings_.outputs);
    OutputManager::watchDisplays();
    {
        const GLubyte* renderer = glGetString(GL_RENDERER);
        gpuHealth_.start(settings_.gpuResetDetection, renderer != nullptr ? reinterpret_cast<const char*>(renderer) : std::string());
    }
    savedOutputs_ = settings_.outputs;
    uiScaleEdit_ = settings_.uiScale;
    appliedVsync_ = settings_.vsync ? 1 : 0;
    oscOverridePort_ = options.oscPort;
    control_.setHistory(&history_);
    oscOut_.setMonitor(&control_.monitor());
    control_.setOscNamedHandler([this](const std::string& path, const std::vector<OscArgument>& arguments) { return handleOscNamed(path, arguments); });
    control_.loadBindings();
    control_.loadDmxBindings();
    loadLibraryMeta();
    sync_.loadCues();
    timeline_.load();
    events_.load();
    djShow_.load();
    offline_.setBlocker([this]() { return recorder_.active() ? std::string(tr("Stop the recording first.")) : std::string(); });
    offline_.setPrepare([this]() { applySenderSources(); });
    configureOffline();
    offline_.load();
    configureCollab();
    collab_.load();
    std::snprintf(collabAddress_, sizeof(collabAddress_), "%s", settings_.collabHost.c_str());
    pixels_.load();
    stageStore_.load();
    stageEdit_ = stageStore_.config();
    stageOrbit_ = stageDefaultOrbit(stageEdit_);
    control_.refreshMidiDevices();
    loadUserLanguages(userLanguageDirectory());
    setLanguage(languageFromCode(options.language.empty() ? settings_.language : options.language));
    fontCheckPending_ = true;

    {
        const std::filesystem::path dataDir = userDataDir();
        processId_ = platform::currentProcessId();
        previous_ = inspectPreviousSession(dataDir, processId_, platform::processAlive);
        if (!previous_.otherInstance) {
            ownsSession_ = beginSession(dataDir, processId_, NYREXVJ_VERSION, static_cast<long long>(std::time(nullptr)));
            installCrashHandler(crashReportPath(dataDir).string(), NYREXVJ_VERSION);
            restartCount_ = options.afterCrash ? options.restartCount : 0;
            armCrashRestart();
        }
        if (options.crashTest) {
            crashTestAt_ = 1.0;
        }
        recordPluginCrashes(dataDir, previous_.crashReport, static_cast<long long>(std::time(nullptr)));
        if (!options.noPlugins && !settings_.linkBridgeConsent.empty() && !linkbridge::locate(linkbridge::installFolder(dataDir), linkBridgeVersion_).empty()) {
            std::string adapterError;
            if (!installLinkBridgeAdapter(adapterError)) {
                linkBridgeError_ = adapterError;
            }
        }
        plugins_ = std::make_unique<PluginHost>(dataDir, !options.noPlugins);
        engine_.setPluginHost(plugins_.get());
    }

    setGeneratorClipsEnabled(settings_.generatorClips);
    engine_.setParticleLimit(settings_.particleLimit);
    engine_.setGpuParticles(settings_.gpuParticles, settings_.gpuParticleBudgetMb);
    initConversion();
    refreshNodeEffects();
    refreshIsfEffects();
    depth::Estimator::instance().setEnabled(settings_.depthMode == "model", settings_.depthRate);
    audioplug::Host::instance().setExtraFolders(settings_.pluginFolders);
    ffgl::Host::instance().setExtraFolders(settings_.pluginFolders);
    audioplug::Host::instance().setEnabled(settings_.audioPluginsEnabled && !options.noPlugins);
    if (audioplug::Host::instance().enabled()) {
        audioplug::Host::instance().scan(audioPluginMessage());
    }
    ffgl::Host::instance().setEnabled(settings_.ffglEnabled && !options.noPlugins);
    if (ffgl::Host::instance().enabled()) {
        ffgl::refreshFfglEffects(ffgl::ffglMessage());
    }
    refreshCustomTransitions();
    if (!engine_.init()) {
        logLine("Engine initialisation failed");
        return false;
    }

    if (options.quality >= 0) {
        settings_.renderQuality = clampQualityMode(options.quality);
    }
    engine_.setQuality(settings_.renderQuality, budgetMilliseconds(settings_.perfBudgetFps));

    auto startStore = std::make_unique<Composition>(defaultComposition());
    Composition& start = *startStore;
    bool chosen = false;
    if (!options.preset.empty()) {
        int factory = factoryPresetIndex(options.preset);
        std::string error;
        if (factory >= 0) {
            start = factoryPresets()[static_cast<size_t>(factory)];
            chosen = true;
        } else if (loadUserPreset(options.preset, start, error)) {
            chosen = true;
        } else {
            logLine("Preset '" + options.preset + "' not found");
        }
    }
    const bool recoverInstead = previous_.crashed && !options.fresh;
    if (!chosen && settings_.restoreSession && !options.fresh && options.clip.empty() && !recoverInstead) {
        auto sessionStore = std::make_unique<Composition>();
        Composition& session = *sessionStore;
        if (loadSession(session)) {
            start = session;
        }
    }
    if (!options.clip.empty()) {
        int clip = clipIndexByName(options.clip);
        if (clip >= 0) {
            start = emptyComposition();
            start.name = options.clip;
            start.layers[0].cells[0] = clip;
            start.layers[0].activeColumn = 0;
        } else {
            logLine("Clip '" + options.clip + "' not found");
        }
    }
    if (!options.effect.empty()) {
        int effect = effectIndexByName(options.effect);
        if (effect >= 0) {
            setEffect(start.master.fx[0], effect);
        } else {
            logLine("Effect '" + options.effect + "' not found");
        }
    }
    if (options.resolution >= 0 && options.resolution < kResolutionCount) {
        start.resolution = options.resolution;
    }
    if (!options.decks.empty()) {
        std::string list = options.decks;
        size_t slot = 0;
        while (!list.empty() && slot < static_cast<size_t>(kDeckCount)) {
            const size_t comma = list.find(',');
            const std::string name = list.substr(0, comma);
            list = comma == std::string::npos ? std::string() : list.substr(comma + 1);
            const int factory = factoryPresetIndex(name);
            if (factory < 0) {
                logLine("Deck preset '" + name + "' not found");
                continue;
            }
            const Composition& look = factoryPresets()[static_cast<size_t>(factory)];
            if (slot == 0) {
                start.layers = look.layers;
                start.master = look.master;
                start.deckNames[0] = look.name;
            } else {
                start.decks[slot] = captureDeck(look);
                start.deckUsed[slot] = true;
                start.deckNames[slot] = look.name;
            }
            ++slot;
        }
    }
    if (options.transition.rfind("Transition: ", 0) == 0) {
        start.deckSettings.customTransition = options.transition;
    } else if (!options.transition.empty()) {
        start.deckSettings.transition = transitionFromName(options.transition);
    }
    if (options.transitionSeconds >= 0.0f) {
        start.deckSettings.syncBeats = false;
        start.deckSettings.seconds = options.transitionSeconds;
    }
    engine_.applyComposition(start);
    engine_.startFirstClips();
    std::snprintf(presetName_, sizeof(presetName_), "%s", engine_.comp.name.c_str());

    if (recoverInstead) {
        const std::filesystem::path dataDir = userDataDir();
        recoveryEntries_ = listAutosaves(dataDir);
        recoveryCreator_ = hasCreatorRecovery(dataDir);
        recoveryRequested_ = true;
        if (options.afterCrash && !recoveryEntries_.empty()) {
            logLine("Started again after a crash, the newest autosave is loaded without asking");
            restoreAutosave(recoveryEntries_.front());
            recoveryRequested_ = false;
            toast(tr("NyrexVJ was started again after a crash and loaded the last autosave"));
        }
    }

    if (options.column >= 0) {
        engine_.triggerColumn(options.column);
    }
    startFocusTrigger_ = options.triggerTab;
    if (options.selectLayer >= 0 && options.selectLayer < kLayerCount) {
        selectedLayer_ = options.selectLayer;
    }
    focusTab_ = options.tab;
    if (options.libraryMode >= 0) {
        libraryMode_ = std::clamp(options.libraryMode, 0, 2);
    }
    if (options.libraryKind >= 0) {
        libraryKind_ = std::clamp(options.libraryKind, 0, kLibraryKindCount - 1);
        logLine("Library starts on kind " + std::to_string(libraryKind_));
    }

    refreshUserPresets();

    audioHub_.setReconnect(settings_.audioReconnect);
    audioHub_.refreshDevices();
    if (options.audioDemo) {
        audio_.select(AudioSystem::demoId());
    } else if (!settings_.audioDevice.empty()) {
        if (!audio_.select(settings_.audioDevice)) {
            logLine("Audio device could not be restored: " + audio_.error());
        }
    }
    for (int i = 0; i < kExtraAudioInputs; ++i) {
        const std::string& device = settings_.audioExtra[static_cast<size_t>(i)].device;
        if (!device.empty() && !audioHub_.input(i + 1).select(device)) {
            logLine("Audio input " + std::to_string(i + 2) + " could not be restored: " + audioHub_.input(i + 1).error());
        }
    }

    std::snprintf(spoutName_, sizeof(spoutName_), "%s", settings_.spoutName.c_str());
    if (settings_.spoutEnabled && SpoutOutput::supported()) {
        spout_.start(spoutName_);
    }

    std::snprintf(recordFolder_, sizeof(recordFolder_), "%s", settings_.recordFolder.c_str());
    std::snprintf(streamOutUrl_, sizeof(streamOutUrl_), "%s", settings_.streamOutUrl.c_str());
    recordSplit_ = AudioSplit(&recorder_, &soundRecorder_);
    audioHub_.setRecorder(&recordSplit_);

    std::snprintf(ndiName_, sizeof(ndiName_), "%s", settings_.ndiName.c_str());
    if (!options.ndiName.empty()) {
        std::snprintf(ndiName_, sizeof(ndiName_), "%s", options.ndiName.c_str());
        if (!ndi_.start(ndiName_)) {
            logLine("NDI could not be started: " + ndi_.error());
        }
    } else if (settings_.ndiEnabled && NdiSender::available()) {
        ndi_.start(ndiName_);
    }
    std::snprintf(omtName_, sizeof(omtName_), "%s", settings_.omtName.c_str());
    if (settings_.omtEnabled && OmtSender::available()) {
        omt_.start(omtName_[0] != '\0' ? std::string(omtName_) : std::string("NyrexVJ"));
    }

    updater_.setChannel(settings_.channel);
    if (settings_.checkUpdates && !options.skipUpdateCheck) {
        updater_.checkAsync();
    }

    if (!options.demoUpdate.empty()) {
        UpdateStatus demo;
        demo.release.tag = "nightly";
        demo.release.name = "NyrexVJ 0.4.0";
        demo.release.version = parseVersion("0.4.0");
        demo.release.buildNumber = 57;
        autoInstallKey_ = demo.release.tag + "#" + std::to_string(demo.release.buildNumber);
        if (options.demoUpdate == "ready") {
            demo.state = UpdateState::ReadyToRestart;
        } else if (options.demoUpdate == "downloading") {
            demo.state = UpdateState::Downloading;
            demo.progress = 0.55f;
        } else {
            demo.state = UpdateState::Available;
        }
        updater_.debugSetStatus(demo);
        VersionList demoVersions;
        demoVersions.state = VersionListState::Ready;
        const char* demoTags[] = {"nightly", "v0.114.0", "v0.113.0", "v0.112.0", "v0.87.0"};
        for (const char* tag : demoTags) {
            ReleaseInfo entry;
            entry.tag = tag;
            entry.version = parseVersion(tag);
            if (entry.tag == "nightly") {
                entry.name = "Nightly build 275 (7cd8872)";
                entry.buildNumber = 275;
            } else {
                entry.name = "NyrexVJ " + versionToString(entry.version);
                entry.notes = "- New: a line that says what is new in this version.\n- Fix: a line that says what was fixed.\n";
            }
            demoVersions.releases.push_back(entry);
        }
        updater_.debugSetVersions(demoVersions);
        if (options.demoUpdate == "later") {
            demo.state = UpdateState::ReadyToRestart;
            updater_.debugSetStatus(demo);
            updateCardCollapsed_ = true;
        }
    }

    if (!options.venue.empty()) {
        std::array<OutputSpec, kMaxOutputs> set;
        std::string name;
        std::string error;
        std::error_code ec;
        const std::filesystem::path asPath = pathFromUtf8(options.venue);
        const bool loaded = std::filesystem::is_regular_file(asPath, ec) ? loadVenueFile(asPath, name, set, error) : loadVenue(venuesDirectory(), options.venue, set, error);
        if (loaded) {
            applyVenue(set);
            logLine("Venue setup loaded: " + options.venue);
        } else {
            logLine("Venue setup could not be loaded: " + error);
        }
    }
    if (options.selectOutput >= 0 && options.selectOutput < kMaxOutputs) {
        selectedOutput_ = options.selectOutput;
        outputTabForce_ = 4;
    }
    if (options.openOutput || (settings_.openOutputOnStart && options.skipUpdateCheck == false)) {
        openOutputWindow(false);
    }
    if (options.outputPattern) {
        for (int i = 0; i < kMaxOutputs; ++i) {
            outputs_.setTestPattern(i, true);
        }
    }
    if (options.settingsPage >= 0) {
        openSettings(options.settingsPage);
    }
    if (options.openNodes) {
        openNodeEditor(options.nodeEffect);
    }
    if (options.openTimeline) {
        timelineOpen_ = true;
        timelineFocus_ = true;
    }
    if (options.openManual) {
        openManual(options.manualChapter);
    }
    if (options.showPackageTab >= 0) {
        openShowPackages(options.showPackageTab);
    }
    if (options.gpuParticles >= 0) {
        settings_.gpuParticles = options.gpuParticles != 0;
        engine_.setGpuParticles(settings_.gpuParticles, settings_.gpuParticleBudgetMb);
    }
    if (options.generatorTab >= 0) {
        openGeneratorStudio(options.generatorTab, options.generatorSelect);
    }
    if (options.shaderEditor) {
        openShaderEditor(options.shaderEditorFile);
    }
    if (options.chainTarget >= 0) {
        openChainLibrary(options.chainTarget);
        chainDialog_.selected = options.chainSelect;
    }
    if (options.packageTab >= 0) {
        openCommunityPackages(options.packageTab);
        if (!options.packageFile.empty()) {
            importCommunityPackage(options.packageFile);
        }
    }
    if (!options.resoPortFile.empty()) {
        openResoPort(options.resoPortFile);
    }
    if (options.openCreator) {
        if (options.creator.empty()) {
            openCreator();
        } else {
            openCreatorWith(options.creator);
        }
    }

    const std::string current = baseVersionString(NYREXVJ_VERSION);
    welcomeSince_ = settings_.lastSeenVersion;
    if (options.forceWelcome) {
        openWelcome(settings_.lastSeenVersion.empty());
    } else if (!options.skipWelcome) {
        const WelcomeKind kind = welcomeKind(settings_.lastSeenVersion, current);
        if (kind != WelcomeKind::None) {
            openWelcome(kind == WelcomeKind::FirstRun);
        }
    }
    return true;
}

void App::openWelcome(bool firstRun) {
    welcomeRequested_ = true;
    welcomeFirstRun_ = firstRun;
}

void App::updatePlugins() {
    if (!plugins_) {
        return;
    }
    const AudioFeatures& audio = engine_.audio();
    PluginHostSnapshot snapshot;
    snapshot.bass = audio.bass;
    snapshot.mid = audio.mid;
    snapshot.high = audio.high;
    snapshot.level = audio.level;
    snapshot.kick = audio.kick;
    snapshot.beat = engine_.beat();
    snapshot.bpm = engine_.comp.bpm;
    snapshot.beatsPerBar = static_cast<unsigned>(clampBeatsPerBar(engine_.comp.beatsPerBar));
    plugins_->publish(snapshot);
    plugins_->update();
    const double clock = steadyNowSeconds();
    if (clock - pluginEffectsAt_ >= 0.25) {
        pluginEffectsAt_ = clock;
        std::string signature;
        for (const PluginInfo& info : plugins_->plugins()) {
            signature += info.entry.manifest.id;
            signature += static_cast<char>('0' + static_cast<int>(info.state));
            for (const PluginSourceDesc& source : info.sources) {
                if (source.kind == kPluginSourceKindEffect) {
                    signature += source.key;
                    signature += ';';
                }
            }
            signature += '|';
        }
        if (signature != pluginEffectsSignature_) {
            pluginEffectsSignature_ = signature;
            const PluginEffectScan scan = refreshPluginEffects(plugins_.get());
            if (scan.added > 0) {
                engine_.syncEffects();
                assetsDirty_ = true;
            }
            if (!scan.changed.empty()) {
                engine_.reloadNodeEffects(scan.changed);
                assetsDirty_ = true;
            }
        }
    }
}

void App::shutdown() {
    if (shutDown_) {
        return;
    }
    shutDown_ = true;
    bindShortcutTable(nullptr, nullptr);
    frameGuard_.stop();
    offline_.shutdown();
    tunnel_.close();
    shutdownLinkBridge();
    collab_.shutdown(steadyNowSeconds());
    failover_.shutdown();
    netSync_.shutdown(steadyNowSeconds());
    api_.shutdown();
    if (!recoveryPending()) {
        saveSession(engine_.comp);
    }
    settings_.audioDevice = audio_.selected() == AudioSystem::demoId() ? std::string() : audio_.selected();
    for (int i = 0; i < kExtraAudioInputs; ++i) {
        settings_.audioExtra[static_cast<size_t>(i)].device = audioHub_.input(i + 1).selected();
    }
    settings_.spoutEnabled = spout_.active();
    settings_.spoutName = spoutName_;
    settings_.ndiEnabled = ndi_.active();
    settings_.ndiName = ndiName_;
    settings_.omtEnabled = omt_.active();
    settings_.omtName = omtName_;
    settings_.recordFolder = recordFolder_;
    settings_.streamOutUrl = streamOutUrl_;
    saveSettings(settings_);
    clipAudio_.shutdown();
    mediaManager_.shutdown();
    audioHub_.setRecorder(nullptr);
    soundRecorder_.stop();
    streamOut_.shutdown(5.0);
    recorder_.shutdown(10.0);
    if (recordProbe_.valid()) {
        recordProbe_.wait();
    }
    spout_.stop();
    ndi_.stop();
    omt_.stop();
    laserArmed_ = false;
    laserOut_.stop();
    streamDeck_.stop();
    laserFinder_.stop();
    laserSampler_.release();
    sdi_.stop();
    webcam_.stop();
    stopMediaSync();
    oscOut_.stop();
    stage_.stop();
    pixels_.stop();
    pixelSampler_.release();
    stageView_.release();
    for (int i = 0; i < kAudioInputMax; ++i) {
        audioHub_.input(i).select("");
    }
    outputs_.closeAll();
    OutputManager::stopWatchingDisplays();
    shutdownCreator();
    engine_.shutdown();
    shutdownConversion();
    if (plugins_) {
        plugins_->stopAll();
        plugins_->waitForThreads(plugins_->abandonedInstances() > 0 ? 0.1 : 1.0);
    }
    if (ownsSession_) {
        if (!recoveryPending()) {
            clearCreatorRecovery(userDataDir());
        }
        endSession(userDataDir(), processId_);
    }
}

void App::autosaveTick(double dt) {
    if (recoveryPending() || !ownsSession_ || offline_.active()) {
        return;
    }
    autosaveTimer_ += dt;
    rotatingTimer_ += dt;
    if (autosaveTimer_ > 30.0) {
        autosaveTimer_ = 0.0;
        const std::string text = compositionToJson(engine_.comp);
        if (text != lastSessionText_ && saveSession(engine_.comp)) {
            lastSessionText_ = text;
            snapshotAt_ = steadyNowSeconds();
        } else if (text == lastSessionText_) {
            snapshotAt_ = steadyNowSeconds();
        }
        const std::filesystem::path dataDir = userDataDir();
        if (creatorUnsaved()) {
            writeCreatorRecovery(dataDir, creatorDocJson());
        } else {
            clearCreatorRecovery(dataDir);
        }
        if (rotatingTimer_ > 120.0 && text != lastRotatingText_) {
            rotatingTimer_ = 0.0;
            if (writeRotatingAutosave(dataDir, text, static_cast<long long>(std::time(nullptr)))) {
                lastRotatingText_ = text;
            }
        }
    }
}

void App::syncNodeEffects(const std::string& forceName) {
    syncMixers(!forceName.empty());
    NodeScan scan = refreshNodeEffects(forceName);
    const TransitionScan transitions = refreshCustomTransitions();
    if (!transitions.changed.empty()) {
        assetsDirty_ = true;
    }
    const IsfScan isf = refreshIsfEffects();
    scan.added += isf.added;
    scan.changed.insert(scan.changed.end(), isf.changed.begin(), isf.changed.end());
    if (scan.added > 0) {
        engine_.syncEffects();
        assetsDirty_ = true;
    }
    if (!scan.changed.empty()) {
        engine_.reloadNodeEffects(scan.changed);
        assetsDirty_ = true;
    }
}

void App::queueDroppedFiles(const std::vector<std::string>& paths) {
    for (const std::string& path : paths) {
        std::string extension = pathFromUtf8(path).extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (extension == ".nyxshow") {
            importShowPackage(path);
        } else if (extension == ".nyxpack") {
            importCommunityPackage(path);
        } else if (extension == ".json") {
            importDroppedVenue(path);
        } else if (extension == ".nyxfx" || extension == ".nyxtr") {
            importNodeGraph(path);
        } else if (extension == ".avc") {
            openResoPort(path);
        } else if (const resoport_pack::Extension kind = resoport_pack::classifyExtension(pathFromUtf8(path)); kind == resoport_pack::Extension::Archive || kind == resoport_pack::Extension::Unverified) {
            openResoPort(path);
        } else if (extension == ".nyxlayout") {
            importWorkspaceFile(path);
        } else {
            Composition& comp = engine_.comp;
            const size_t active = static_cast<size_t>(std::clamp(comp.activeDeck, 0, kDeckCount - 1));
            bool emptyDeck = comp.deckNames[active].empty();
            for (const Layer& layer : comp.layers) {
                for (const int cell : layer.cells) {
                    emptyDeck = emptyDeck && cell < 0;
                }
            }
            if (emptyDeck && pendingImports_.empty()) {
                const std::string folder = pathToUtf8(pathFromUtf8(path).parent_path().filename());
                if (!folder.empty()) {
                    comp.deckNames[active] = folder.substr(0, 40);
                }
            }
            pendingImports_.push_back(path);
        }
    }
}

void App::serviceImports() {
    if (importJob_.valid() && importJob_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const std::vector<ImportResult> results = importJob_.get();
        int added = 0;
        int existing = 0;
        int rejected = 0;
        std::string firstName;
        for (const ImportResult& result : results) {
            if (result.kind == ImportKind::Media || result.kind == ImportKind::Model || result.kind == ImportKind::Shader) {
                if (result.added) {
                    ++added;
                    if (firstName.empty()) {
                        firstName = result.name;
                    }
                } else {
                    ++existing;
                }
            } else {
                ++rejected;
            }
        }
        if (added > 0 || !snapshotName_.empty()) {
            rescanLibrary();
            engine_.syncLibrary();
            assetsDirty_ = true;
            convertScanPending_ = true;
            placeSnapshot();
        }
        std::string message;
        if (added == 1) {
            message = std::string(tr("Added: ")) + firstName;
        } else if (added > 1) {
            message = std::to_string(added) + " " + tr("files added");
        } else if (existing > 0) {
            message = tr("Already in the library");
        }
        if (rejected > 0) {
            if (!message.empty()) {
                message += "  |  ";
            }
            message += std::to_string(rejected) + " " + tr("files skipped (images, videos, 3D models up to 256 MiB and shader files up to 256 KiB only)");
        }
        if (!message.empty()) {
            toast(message);
        }
    }
    if (!importJob_.valid() && !pendingImports_.empty()) {
        std::vector<std::string> paths;
        paths.swap(pendingImports_);
        importJob_ = std::async(std::launch::async, [paths]() {
            std::vector<ImportResult> out;
            for (const std::string& path : paths) {
                out.push_back(importAsset(path));
            }
            return out;
        });
        toast(tr("Importing files..."));
    }
}

void App::toast(const std::string& message) {
    toastText_ = message;
    toastUntil_ = ImGui::GetTime() + 4.0;
}

void App::openOutputWindow(bool fullscreen) {
    if (outputs_.openEnabled(window_, fullscreen) == 0) {
        toast(tr("Could not open the output window"));
    }
}

void App::openOutputWindowsNormally() {
    if (outputs_.openEnabledWindowed(window_) == 0) {
        toast(tr("Could not open the output window"));
    }
}

int App::dumpOutputs(const std::string& prefix) {
    int written = 0;
    for (int i = 0; i < kMaxOutputs; ++i) {
        OutputCapture capture;
        if (!captureOutput(i, capture)) {
            continue;
        }
        stbi_flip_vertically_on_write(1);
        const std::string path = prefix + std::to_string(i + 1) + ".png";
        if (stbi_write_png(path.c_str(), capture.width, capture.height, 3, capture.rgb.data(), capture.width * 3) != 0) {
            logLine("Output " + std::to_string(i + 1) + " saved to " + path);
            ++written;
        }
    }
    return written;
}

bool App::captureOutput(int index, OutputCapture& out) {
    return outputs_.capture(index, engine_.outputTexture(), engine_.width(), engine_.height(), out);
}

void App::refreshUserPresets() {
    userPresets_ = settings_.presetsNewestFirst ? listUserPresetsNewestFirst() : listUserPresets();
}

void App::loadComposition(const Composition& comp, const std::string& message) {
    history_.checkpoint(engine_.comp);
    engine_.applyComposition(comp);
    engine_.startFirstClips();
    std::snprintf(presetName_, sizeof(presetName_), "%s", engine_.comp.name.c_str());
    toast(message);
}

void App::loadFromApi(const Composition& comp, const std::string& name) {
    loadComposition(comp, std::string(tr("Loaded ")) + name);
}

void App::saveCurrentPreset() {
    std::string error;
    std::string name = sanitizePresetName(presetName_);
    if (!saveUserPreset(engine_.comp, name, error)) {
        toast(trMessage(error));
        return;
    }
    engine_.comp.name = name;
    selectedUserPreset_ = name;
    refreshUserPresets();
    toast(std::string(tr("Saved preset: ")) + name);
}

bool App::wantsSansFont() const {
    return settings_.uiContrast != "high" || languageScript(currentLanguage()) == FontScript::Extended;
}

void App::applyPendingFonts() {
    if (!fontCheckPending_) {
        return;
    }
    fontCheckPending_ = false;
    useSansFont(wantsSansFont());
    const Language language = currentLanguage();
    if (!languageNeedsCjkFont(language)) {
        return;
    }
    const FontScript script = languageScript(language);
    bool& tried = scriptTried_[static_cast<int>(script)];
    if (tried) {
        return;
    }
    tried = true;
    const FontFile font = findCjkFont(script);
    if (!font.path.empty() && mergeCjkFont(font)) {
        setScriptAvailable(script, true);
        logLine(std::string("Font merged for ") + languageCode(language) + ": " + font.path);
    } else {
        logLine(std::string("No system font found for ") + languageCode(language));
    }
}

void App::setLanguageAndSave(Language language) {
    setLanguage(language);
    fontCheckPending_ = true;
    settings_.language = languageCode(language);
    saveSettings(settings_);
}

void App::drawLanguageChoices() {
    if (ImGui::IsWindowAppearing()) {
        languageSearch_[0] = '\0';
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(std::max(ui::px(220.0f), ImGui::GetContentRegionAvail().x));
    const bool pickFirst = ImGui::InputTextWithHint("##languageSearch", tr("Search languages"), languageSearch_, sizeof(languageSearch_), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::Separator();
    bool any = false;
    const float listHeight = std::min(ui::px(360.0f), ImGui::GetTextLineHeightWithSpacing() * static_cast<float>(languageCount()) + ui::px(4.0f));
    ImGui::BeginChild("##languageList", ImVec2(std::max(ui::px(220.0f), ImGui::GetContentRegionAvail().x), listHeight), ImGuiChildFlags_None);
    for (int i = 0; i < languageCount(); ++i) {
        const Language language = static_cast<Language>(i);
        if (!languageMatches(language, languageSearch_)) {
            continue;
        }
        const bool current = currentLanguage() == language;
        ImGui::PushID(i);
        bool chosen = ImGui::Selectable(languageLabel(language), current, ImGuiSelectableFlags_DontClosePopups);
        if (current && ImGui::IsWindowAppearing()) {
            ImGui::SetScrollHereY(0.5f);
        }
        if (isPartialLanguage(language)) {
            const char* note = tr("partly translated");
            const float noteWidth = ImGui::CalcTextSize(note).x;
            ImGui::SameLine(std::max(ImGui::GetContentRegionMax().x - noteWidth, ImGui::CalcTextSize(languageLabel(language)).x + ui::px(16.0f)));
            ImGui::TextDisabled("%s", note);
        }
        chosen = chosen || (pickFirst && !any);
        any = true;
        if (chosen) {
            setLanguageAndSave(language);
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopID();
    }
    if (!any) {
        ImGui::TextDisabled("%s", tr("No language matches the search"));
    }
    ImGui::EndChild();
}

void App::updateAudio(double dt) {
    audioHub_.setReconnect(settings_.audioReconnect);
    audioHub_.setInputGain(0, settings_.audioGain);
    audioHub_.setInMix(0, settings_.audioInput1Mix);
    for (int i = 0; i < kExtraAudioInputs; ++i) {
        const AudioExtraInput& extra = settings_.audioExtra[static_cast<size_t>(i)];
        audioHub_.setInputGain(i + 1, extra.gain);
        audioHub_.setInMix(i + 1, extra.mix);
    }
    audioHub_.setSmoothing(settings_.audioSmoothing);
    audioHub_.setBeatSensitivity(settings_.audioBeatSensitivity);
    audioHub_.setImprovedTracking(settings_.audioTracking == "improved");
    const int spectrumScale = settings_.audioSpectrum == "linear" ? 1 : (settings_.audioSpectrum == "mel" ? 2 : 0);
    audioHub_.setSpectrumScale(spectrumScale);
    audioHub_.setCrossovers(settings_.audioCrossLow, settings_.audioCrossHigh);
    audioHub_.setLatency(static_cast<double>(settings_.audioLatencyMs) * 0.001);
    audioHub_.setChannel(audioChannelFromName(settings_.audioChannel.c_str()));
    const bool clipsDrive = settings_.audioMain == "clips";
    audioHub_.setMainRoute(audioRouteFromName(clipsDrive ? std::string("1") : settings_.audioMain));
    audioHub_.lockRecorderRoute(recorder_.active());
    const bool clipsRecord = settings_.audioRecorder == "clips";
    audioHub_.setRecorderRoute(audioRouteFromName(clipsRecord ? std::string("1") : settings_.audioRecorder));
    audioHub_.detachRecorder(clipsRecord);
    audioHub_.update(dt, engine_.comp.bpm);
    const bool tapRecorder = clipsRecord && audioHub_.recorderDetached();
    clipAudio_.driver().mixer().setTap(clipsDrive || tapRecorder);
    if (clipsDrive || tapRecorder) {
        const int rate = clipAudio_.driver().mixer().rate();
        if (rate != clipAnalyzerRate_) {
            clipAnalyzer_.configure(rate);
            clipAnalyzerRate_ = rate;
        }
        clipAnalyzer_.setSmoothing(settings_.audioSmoothing);
        clipAnalyzer_.setBeatSensitivity(settings_.audioBeatSensitivity);
        clipAnalyzer_.setImproved(settings_.audioTracking == "improved");
        clipAnalyzer_.setScale(spectrumScale);
        clipAnalyzer_.setCrossovers(settings_.audioCrossLow, settings_.audioCrossHigh);
        clipTap_.resize(16384);
        size_t total = 0;
        for (int round = 0; round < 4; ++round) {
            const size_t got = clipAudio_.driver().mixer().readTap(clipTap_.data(), clipTap_.size());
            if (got == 0) {
                break;
            }
            if (clipsDrive) {
                clipAnalyzer_.push(clipTap_.data(), got);
            }
            if (tapRecorder) {
                recordSplit_.pushSamples(clipTap_.data(), got, clipAudio_.driver().mixer().rate());
            }
            total += got;
        }
        clipTapQuiet_ = total > 0 ? 0.0 : clipTapQuiet_ + dt;
        if (clipsDrive) {
            clipAnalyzer_.setActive(clipAudio_.outputOpen() && clipTapQuiet_ < 0.5);
            clipAnalyzer_.advance(dt);
        }
    }
    const AudioFeatures& features = clipsDrive ? clipAnalyzer_.features() : audioHub_.mainFeatures();
    engine_.setAudio(features);
    engine_.setAudioInputs(audioHub_.bands());
    const SyncMode syncMode = netSync_.effectiveSyncMode(syncModeFromName(settings_.syncMode.c_str()));
    const bool audioFollow = settings_.audioSyncBpm || syncMode == SyncMode::Audio;
    if (audioFollow && features.active) {
        SyncObservation presence;
        presence.source = SyncSource::Audio;
        engine_.beatClock().report(presence);
    }
    const SyncSource activeSource = engine_.beatClock().active();
    const bool audioDrives = syncMode == SyncMode::Manual || activeSource == SyncSource::Audio || activeSource == SyncSource::Manual;
    if (audioFollow && features.active && audioDrives) {
        if (features.bpm > 40.0f && features.bpmConfidence > 0.55f) {
            float blended = engine_.comp.bpm + (features.bpm - engine_.comp.bpm) * 0.08f;
            engine_.comp.bpm = std::clamp(blended, 40.0f, 240.0f);
        }
        if (features.beatNow) {
            engine_.nudgeBeat(0.35f);
        }
    }
}

void App::updateClipAudio() {
    ClipAudioConfig config;
    config.enabled = settings_.clipAudio;
    config.device = settings_.clipAudioDevice;
    config.channel = settings_.clipAudioChannel;
    config.outputs = settings_.clipAudioOutputs;
    config.cueDevice = settings_.cueAudioDevice;
    setClipAudioBufferMs(settings_.clipAudioBufferMs);
    setClipAudioDeviceRate(settings_.clipAudioRate);
    config.offsetMs = settings_.clipAudioOffsetMs;
    config.metronome = settings_.metronome;
    config.metronomeVolume = settings_.metronomeVolume;
    clipAudio_.update(engine_, engine_.comp, config, steadyNowSeconds());
}

void App::updateSync(double dt) {
    engine_.setQuantizeGrid(quantizeGridFromName(settings_.launchQuantize.c_str()));
    SyncConfig config;
    config.mode = netSync_.effectiveSyncMode(syncModeFromName(settings_.syncMode.c_str()));
    config.latencyMs = settings_.syncLatencyMs;
    config.barAlign = settings_.syncBarAlign;
    config.tempoFold = tempoFoldFromName(settings_.syncTempoFold.c_str());
    config.djLink = settings_.djLinkEnabled;
    config.djPlayer = settings_.djLinkPlayer;
    config.stageLinq = settings_.stageLinqEnabled;
    config.link = settings_.linkEnabled;
    config.linkQuantum = settings_.linkQuantum;
    config.linkSendTempo = settings_.linkSendTempo;
    config.linkStartStop = settings_.linkStartStop;
    config.linkBpm = engine_.beatClock().bpm();
    config.mixxx = settings_.mixxxEnabled;
    config.mixxxDevice = settings_.mixxxDevice;
    config.mixxxDeck = settings_.mixxxDeck;
    config.ltcDevice = settings_.ltcDevice;
    config.ltcDevice2 = settings_.ltcDevice2;
    config.cues = settings_.cuesEnabled && !netSync_.suppressesAutomation();
    updateLinkBridge(steadyNowSeconds());
    updatePluginSync(config, steadyNowSeconds());
    sync_.configure(config);
    std::vector<MidiMessage> midi;
    control_.takeSyncMessages(midi);
    sync_.update(dt, midi, engine_.beatClock());
    bool linkPlaying = !engine_.paused;
    if (sync_.syncTransport(linkPlaying)) {
        engine_.paused = !linkPlaying;
    }
    engine_.setMixxx(sync_.mixxx().signals());
    engine_.setTimecode(sync_.timecodeActive(), sync_.timecodeSeconds());
    engine_.setClipTimecode(0, sync_.timecodeActive(), sync_.timecodeSeconds(), exactFps(sync_.timecode().rate));
    engine_.setClipTimecode(1, sync_.ltc2Tracker().running(), sync_.ltc2Tracker().position(), exactFps(sync_.ltc2Tracker().rate()));
    {
        const WriteScope scope(control_, WriteSource::Timeline);
        for (const Cue& cue : sync_.firedCues()) {
            control_.fireTarget(cue.target, cue.value);
        }
    }
    netSync_.noteCues(sync_.firedCues().size());
}

void App::updatePluginSync(SyncConfig& config, double now) {
    if (!plugins_) {
        return;
    }
    const PluginSyncConfig choice = plugins_->config().sync;
    config.plugin = !choice.source.empty();
    config.pluginQuantum = choice.quantum;
    config.pluginSendTempo = choice.sendTempo;
    config.pluginStartStop = choice.transport;
    if (choice.source.empty()) {
        if (pluginSyncProvider_ || sync_.pluginSessionPresent()) {
            sync_.setPluginSession(nullptr);
            pluginSyncProvider_.reset();
        }
        pluginSyncOpenKey_.clear();
        pluginSyncFailedKey_.clear();
        pluginSyncMessage_.clear();
        return;
    }
    if (pluginSyncProvider_) {
        const unsigned long long updates = pluginSyncProvider_->updates();
        if (updates != pluginSyncUpdates_) {
            pluginSyncUpdates_ = updates;
            pluginSyncChangedAt_ = now;
        }
        const bool changedChoice = pluginSyncOpenKey_ != choice.source;
        const bool failed = pluginSyncProvider_->failed();
        if (changedChoice || failed || !pluginSyncProvider_->running()) {
            if (failed && !changedChoice) {
                pluginSyncFailedKey_ = choice.source;
                pluginSyncMessage_ = pluginSyncProvider_->error();
            } else if (!changedChoice) {
                pluginSyncMessage_ = "the plugin was switched off";
            }
            sync_.setPluginSession(nullptr);
            pluginSyncProvider_.reset();
            pluginSyncOpenKey_.clear();
            pluginSyncRetryAt_ = now + 1.0;
        } else {
            return;
        }
    }
    if (pluginSyncFailedKey_ == choice.source || now < pluginSyncRetryAt_) {
        return;
    }
    pluginSyncFailedKey_.clear();
    std::string error;
    std::shared_ptr<SyncProvider> provider = plugins_->openSyncProvider(choice.source, error);
    pluginSyncRetryAt_ = now + 2.0;
    if (!provider) {
        pluginSyncMessage_ = error;
        return;
    }
    pluginSyncMessage_.clear();
    pluginSyncProvider_ = provider;
    pluginSyncOpenKey_ = choice.source;
    pluginSyncUpdates_ = provider->updates();
    pluginSyncChangedAt_ = now;
    sync_.setPluginSession(std::make_unique<PluginSyncSession>(provider));
}

void App::applyPaletteCycles() {
    std::vector<std::array<float, 3>> colors;
    for (const std::string& hex : settings_.colorPalette) {
        std::array<float, 3> rgb{};
        if (colortools::parseHex(hex, rgb.data())) {
            colors.push_back(rgb);
        }
    }
    engine_.setPaletteColors(colors);
}

void App::frame(double dt, bool drawUi) {
    const auto frameStart = std::chrono::steady_clock::now();
    const int vsync = settings_.vsync ? 1 : 0;
    if (vsync != appliedVsync_) {
        glfwSwapInterval(vsync);
        appliedVsync_ = vsync;
    }
    applyPendingWorkspace();
    updateInterfaceStyle();
    applyPaletteCycles();
    engine_.selectedRouteLayer = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    {
        const MixerStats mixStats = clipAudio_.driver().mixer().stats();
        const float keep = std::exp(-static_cast<float>(std::clamp(dt, 0.0, 0.25)) / 0.12f);
        for (size_t g = 0; g < groupSoundLevels_.size(); ++g) {
            const float now = std::clamp(mixStats.groupPeak[g], 0.0f, 1.0f);
            groupSoundLevels_[g] = now > groupSoundLevels_[g] ? now : groupSoundLevels_[g] * keep;
        }
        engine_.setGroupSound(groupSoundLevels_);
    }
    {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f && ImGui::IsMousePosValid(&io.MousePos)) {
            engine_.mouseX = std::clamp(io.MousePos.x / io.DisplaySize.x, 0.0f, 1.0f);
            engine_.mouseY = std::clamp(1.0f - io.MousePos.y / io.DisplaySize.y, 0.0f, 1.0f);
        }
    }
    const bool offlineBusy = offline_.active();
    ControlConfig control;
    control.oscEnabled = settings_.oscEnabled || oscOverridePort_ > 0;
    control.oscPort = oscOverridePort_ > 0 ? oscOverridePort_ : settings_.oscPort;
    control.oscAllowRemote = settings_.oscAllowRemote;
    control.midiDevice = settings_.midiDevice;
    control.midiFeedback = settings_.midiFeedback;
    setMidiMiddleC4(settings_.midiMiddleC4);
    control.midiOutDevice = settings_.midiOutDevice;
    control.dmxEnabled = settings_.dmxInEnabled;
    control.dmxPort = settings_.dmxInPort;
    control.dmxAllowRemote = settings_.dmxInAllowRemote;
    control.dmxSenders.push_back({"Art-Net output in Settings, Stage", settings_.dmx.artnetEnabled, settings_.dmx.artnetHost, settings_.dmx.artnetPort});
    control.dmxSenders.push_back({"LED pixel mapping", pixelModeFromName(settings_.pixelMapMode) == PixelMode::Live, pixels_.config().host, pixels_.config().port});
    control_.configure(control);
    if (!offlineBusy) {
        control_.setSelectedLayer(selectedLayer_);
        control_.update(dt);
    }
    updateOscAnnounce(dt);
    updateOscQuery(dt);
    ApiConfig api;
    api.enabled = settings_.apiEnabled;
    api.port = settings_.apiPort;
    api.allowRemote = settings_.apiAllowRemote;
    api.webSocket = settings_.apiWebSocket;
    api.webSocketWrite = settings_.apiWebSocketWrite;
    api.allowedOrigins = settings_.apiAllowedOrigins;
    api_.configure(api);
    if (!offlineBusy) {
        api_.update(dt, ImGui::GetIO().Framerate);
    }
    NetSyncSettings netSync;
    netSync.role = netsync::roleFromName(settings_.netSyncRole);
    netSync.port = settings_.netSyncPort;
    netSync.allowRemote = settings_.netSyncAllowRemote;
    netSync.host = settings_.netSyncHost;
    netSync.name = settings_.netSyncName;
    netSync.follow.controls = settings_.netSyncFollowControls;
    netSync.follow.clips = settings_.netSyncFollowClips;
    netSync.follow.clock = settings_.netSyncFollowClock;
    netSync_.configure(netSync);
    FailoverSettings failoverSettings;
    failoverSettings.enabled = settings_.failoverEnabled;
    failoverSettings.autoTakeover = settings_.failoverAutoTakeover;
    failoverSettings.lostAfter = settings_.failoverLostAfter;
    failoverSettings.holdOutputs = settings_.failoverHoldOutputs;
    failoverSettings.leaderPort = settings_.failoverLeaderPort;
    failover_.configure(failoverSettings);
    FailoverEnv failoverEnv;
    for (const OutputSpec& spec : outputs_.specs()) {
        failoverEnv.outputsWanted += spec.enabled ? 1 : 0;
    }
    failoverEnv.outputsOpen = outputs_.openCount();
    failoverEnv.snapshotAge = snapshotAt_ >= 0.0 ? std::max(steadyNowSeconds() - snapshotAt_, 0.0) : -1.0;
    failover_.update(steadyNowSeconds(), dt, failoverEnv);
    collab_.update(steadyNowSeconds(), offlineBusy);
    updateTunnel(steadyNowSeconds());
    if (!offlineBusy) {
        netSync_.update(dt, steadyNowSeconds());
    }
    if (offlineBusy) {
        offline_.service();
        outputs_.setFrameLock(settings_.outputFrameLock);
        outputs_.setSwapGroup(settings_.hardwareSwapGroup, settings_.swapGroupBarrier);
        outputs_.render(engine_.outputTexture(), engine_.width(), engine_.height());
        serviceFrameWatch(dt, false);
    } else {
        updateSync(dt);
        updateTimeline(dt);
        updateEvents(dt);
        updateDjShow(dt);
        updateAudio(dt);
        updateKnobs(dt);
        serviceLiveBrowse();
        engine_.setVideoSettings(videoDecodeModeFromName(settings_.videoDecoder), settings_.hapDirect, settings_.videoGpuConvert, settings_.videoGpu);
        engine_.setVideoZeroCopy(settings_.videoZeroCopy);
        applyColorSettings();
        {
            flow::Settings flowSettings;
            flowSettings.mode = flow::modeFromName(settings_.flowMode, flow::Mode::Off);
            flowSettings.tier = flow::tierFromName(settings_.flowQuality, flow::Tier::Balanced);
            flowSettings.budgetMb = settings_.flowBudgetMb;
            flowSettings.shutter = static_cast<float>(settings_.flowShutterPercent) / 100.0f;
            flowSettings.brightnessSafeCuts = settings_.flowBrightnessSafeCuts;
            engine_.setFlowSettings(flowSettings);
        }
        {
            person::Settings personSettings;
            personSettings.mode = person::modeFromName(settings_.personMode, person::Mode::Off);
            person::parseInput(settings_.personInput, personSettings.input, personSettings.slot);
            personSettings.tier = person::tierFromName(settings_.personQuality, person::Tier::Balanced);
            personSettings.rate = settings_.personRate;
            personSettings.sensitivity = settings_.personSensitivity;
            personSettings.softness = settings_.personSoftness;
            personSettings.stability = settings_.personStability;
            personSettings.robustBackground = settings_.personRobustBackground;
            engine_.setPersonSettings(personSettings);
        }
        engine_.prewarmNext = settings_.prewarmNext;
        engine_.setQuality(settings_.renderQuality, budgetMilliseconds(settings_.perfBudgetFps));
        MemoryPolicy memoryPolicy;
        memoryPolicy.budgetBytes = static_cast<std::uint64_t>(std::max(settings_.gpuMemoryBudgetMb, 0)) * gpudiag::kMiB;
        memoryPolicy.trim = settings_.gpuMemoryTrim;
        memoryPolicy.lowerQuality = settings_.gpuMemoryLowerQuality;
        engine_.setMemoryPolicy(memoryPolicy);
        const unsigned long long feedbackBudget = static_cast<unsigned long long>(std::max(settings_.feedbackBudgetMb, 0)) * 1024ull * 1024ull;
        if (engine_.feedbackBudget() != feedbackBudget) {
            engine_.setFeedbackBudget(feedbackBudget);
        }
        engine_.setClipStartDelay(static_cast<double>(settings_.clipStartDelayMs) / 1000.0);
        engine_.setFeedbackReuse(settings_.feedbackReuse);
        engine_.setFeedbackRateIndependent(settings_.feedbackRateIndependent);
        engine_.setFeedbackExactFade(settings_.feedbackExactFade);
        engine_.setGraphOptimizer(settings_.graphOptimizer);
        engine_.setSceneMaterialBindings(settings_.sceneMaterialBindings);
        engine_.setSceneCameraMoves(settings_.sceneCameraMoves);
        engine_.setSceneWorlds(settings_.sceneWorlds);
        setGeometryGraphsEnabled(settings_.sceneGeometryGraphs);
        engine_.autopilotSuspended = netSync_.suppressesClipAutopilot();
        engine_.selectedLayer = selectedLayer_;
        applyTargetAnimations();
        engine_.setNodeExternal(control_.nodeMidi(), control_.nodeOsc());
        engine_.update(dt);
        updateClipAudio();
        netSync_.afterEngineUpdate(steadyNowSeconds(), dt);
        updatePlugins();
        engine_.configureSpout(settings_.spoutInputs, spout_.active() ? std::string(spoutName_) : std::string(), settings_.spoutInputFlip);
        CameraMode cameraMode;
        cameraMode.width = settings_.cameraWidth;
        cameraMode.height = settings_.cameraHeight;
        cameraMode.fps = settings_.cameraFps;
        std::array<std::string, kLiveInputSlots> streams;
        if (settings_.streamInputEnabled) {
            streams = settings_.streamInputs;
        }
        engine_.streamListenAnyAddress = settings_.streamListenAnyAddress;
        NdiReceiver::setHighBitDepth(settings_.ndiReceive16);
        engine_.configureLive(settings_.ndiInputs, settings_.cameraInputs, settings_.ndiEnabled ? settings_.ndiName : std::string(), cameraMode, streams, stream::profileFromInt(settings_.streamProfile));
        engine_.setLivePicture(settings_.cameraPicture);
        OscOutConfig oscOut;
        oscOut.enabled = settings_.oscOutEnabled;
        oscOut.host = settings_.oscOutHost;
        oscOut.port = settings_.oscOutPort;
        oscOut.rate = settings_.oscOutRate;
        oscOut.spectrum = settings_.oscOutSpectrum;
        oscOut.bundles = settings_.oscOutBundles;
        oscOut.clips = settings_.oscOutClips;
        oscOut.allChanges = settings_.oscOutAllChanges;
        oscOut.live = settings_.oscOutLive;
        oscOut.inputPort = control.oscEnabled ? control.oscPort : 0;
        oscOut.version = NYREXVJ_VERSION;
        oscOut.params = settings_.oscOutParams;
        oscOut_.configure(oscOut);
        OscOutFrame oscFrame;
        oscFrame.audio = engine_.audio();
        oscFrame.bpm = engine_.comp.bpm;
        oscFrame.beat = engine_.beat();
        if (settings_.oscOutClips) {
            for (int l = 0; l < kLayerCount; ++l) {
                const Layer& oscLayer = engine_.comp.layers[static_cast<size_t>(l)];
                const int column = oscLayer.activeColumn;
                oscFrame.clips[static_cast<size_t>(l)] = column >= 0 && column < kColumnCount && oscLayer.cells[static_cast<size_t>(column)] >= 0 ? column : -1;
                if (oscFrame.clips[static_cast<size_t>(l)] >= 0) {
                    MediaPlayer* player = engine_.mediaPlayer(oscLayer.cells[static_cast<size_t>(column)]);
                    if (player != nullptr && player->controllable() && player->videoInfo().duration > 0.0) {
                        oscFrame.positions[static_cast<size_t>(l)] = static_cast<float>(std::clamp(player->position() / player->videoInfo().duration, 0.0, 1.0));
                    }
                }
            }
        }
        if (settings_.oscOutLive) {
            for (int l = 0; l < kLayerCount; ++l) {
                const Layer& oscLayer = engine_.comp.layers[static_cast<size_t>(l)];
                if (oscLayer.activeColumn >= 0) {
                    oscFrame.live[static_cast<size_t>(l)] = engine_.liveLayerValues(l);
                }
            }
        }
        std::vector<std::int32_t> pings;
        control_.takePings(pings);
        for (const std::int32_t id : pings) {
            oscOut_.queuePong(id);
        }
        oscOut_.update(dt, oscFrame, control_.router());
        stage_.configure(settings_.dmx, settings_.vrchat);
        stage_.update(dt, [this](int id) { return engine_.sourceValue(id); });
        if (stageTool_.active) {
            stageTool_.probe.update(dt);
            stageTool_.profiles.update(dt);
        }
        engine_.setDmxStrip(settings_.dmx.stripEnabled, settings_.dmx.stripAtTop, stage_.vrslGrid());
        followLayerReorder();
        applySenderSources();
        syncSlices();
        engine_.wantBusCapture(recorder_.recording() && (settings_.recordFrom == "bus:a" || settings_.recordFrom == "bus:b"));
        for (int o = 0; o < kMaxOutputs; ++o) {
            const std::string name = std::string(kOutputSliceSourcePrefix) + std::to_string(o + 1);
            bool keep = recorder_.recording() && settings_.recordFrom == name;
            for (const OutputSpec& spec : outputs_.specs()) {
                for (int s = 0; s < sliceCount(spec) && !keep; ++s) {
                    keep = sliceMapping(spec, s).source == name;
                }
            }
            outputs_.setKeepFrame(o, keep);
        }
        engine_.render();
        if (spout_.active()) {
            spout_.send(engine_.routedTexture(routing::SenderKind::Spout), engine_.width(), engine_.height());
        }
        if (ndi_.active()) {
            ndi_.send(engine_.routedTexture(routing::SenderKind::Ndi), engine_.width(), engine_.height());
        }
        if (omt_.active()) {
            omt_.send(engine_.routedTexture(routing::SenderKind::Ndi), engine_.width(), engine_.height());
        }
        updateLaser(ImGui::GetTime());
        updateStreamDeck(ImGui::GetTime());
        if (recorder_.recording()) {
            if (settings_.recordFrom.rfind("output:", 0) == 0) {
                const int index = std::atoi(settings_.recordFrom.c_str() + 7) - 1;
                const GLuint frame = outputs_.frameTexture(index);
                if (frame != 0) {
                    recorder_.capture(frame, outputs_.frameWidth(index), outputs_.frameHeight(index), steadyNowSeconds());
                }
            } else if (settings_.recordFrom == "bus:a" || settings_.recordFrom == "bus:b") {
                const GLuint bus = engine_.busTexture(settings_.recordFrom == "bus:a" ? 0 : 1);
                recorder_.capture(bus != 0 ? bus : engine_.outputTexture(), engine_.width(), engine_.height(), steadyNowSeconds());
            } else {
                recorder_.capture(engine_.routedTexture(routing::SenderKind::Recording), engine_.width(), engine_.height(), steadyNowSeconds());
            }
        }
        if (streamOut_.recording()) {
            streamOut_.capture(engine_.outputTexture(), engine_.width(), engine_.height(), steadyNowSeconds());
        }
        if (sdi_.active()) {
            sdi_.send(engine_.outputTexture(), engine_.width(), engine_.height());
        }
        if (webcam_.active()) {
            webcam_.send(engine_.outputTexture(), engine_.width(), engine_.height());
        }
        serviceRecording();
        serviceStreamOut();
        outputs_.setFrameLock(settings_.outputFrameLock);
        outputs_.setSwapGroup(settings_.hardwareSwapGroup, settings_.swapGroupBarrier);
        {
            const bool identify = ImGui::GetTime() < identifyOutputsUntil_;
            const int fps = settings_.outputShowFps ? static_cast<int>(std::lround(ImGui::GetIO().Framerate)) : -1;
            for (int o = 0; o < kMaxOutputs; ++o) {
                outputs_.setOverlay(o, identify ? o + 1 : 0, fps);
            }
        }
        outputs_.render(engine_.outputTexture(), engine_.width(), engine_.height());
        serviceFrameWatch(dt, true);
    }
    if (!offlineBusy) {
        offline_.service();
    }
    serviceDisplayChanges();
    updatePixelMap(dt);
    stageStore_.update(dt);

    if (settings_.watchMediaFolders) {
        mediaWatchTimer_ += dt;
        if (mediaWatchTimer_ >= 4.0) {
            mediaWatchTimer_ = 0.0;
            const std::uint64_t signature = mediaFolderSignature();
            if (mediaWatchSignature_ != 0 && signature != mediaWatchSignature_ && !rescanModels_) {
                rescanModels_ = true;
                rescanQuiet_ = true;
            }
            mediaWatchSignature_ = signature;
        }
    }
    if (rescanModels_) {
        rescanModels_ = false;
        const int added = rescanLibrary();
        engine_.syncLibrary();
        assetsDirty_ = true;
        convertScanPending_ = true;
        if (!rescanQuiet_ || added > 0) {
            toast(added > 0 ? std::string(tr("New files found: ")) + std::to_string(added) : std::string(tr("No new files found")));
        }
        rescanQuiet_ = false;
    }
    serviceImports();
    serviceMediaManager(dt);
    serviceConversion();
    shaderPoll_ += dt;
    if (shaderPoll_ >= 1.0) {
        shaderPoll_ = 0.0;
        const ShaderScan scan = refreshShaderClips();
        const ShaderScan generatorScan = refreshGeneratorClips();
        if (scan.added > 0 || generatorScan.added > 0) {
            engine_.syncLibrary();
            assetsDirty_ = true;
        }
        if (!scan.changed.empty()) {
            engine_.reloadShaderClips(scan.changed);
        }
        if (!generatorScan.changed.empty()) {
            engine_.reloadGeneratorClips(generatorScan.changed);
            assetsDirty_ = true;
        }
        syncNodeEffects();
    }

    if (!drawUi) {
        autosaveTick(dt);
        return;
    }

    drawMenuBar();
    drawStatusBar();
    ImGuiID dock = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
    rootDock_ = dock;
    if (needsLayout_) {
        buildLayout(dock);
        needsLayout_ = false;
    }
    if (!offline_.active()) {
        handleShortcuts();
    }
    if (windowShown("deck")) {
        drawDeck();
    }
    if (windowShown("output")) {
        drawOutput();
    }
    if (windowShown("preview")) {
        drawPreview();
    }
    drawMonitors();
    drawAnimationsWindow();
    if (windowShown("clip")) {
        drawClipPanel();
    }
    if (windowShown("master")) {
        drawMaster();
    }
    if (windowShown("layer")) {
        drawLayer();
    }
    if (windowShown("audio")) {
        drawAudioWindow();
    }
    if (windowShown("browser")) {
        drawBrowser();
    }
    if (windowShown("trigger")) {
        drawTrigger();
    }
    if (windowShown("status")) {
        drawStatusWindow();
    }
    creatorHasFocus_ = false;
    drawCreator();
    drawQuitConfirm();
    drawControlMonitor();
    drawMonitorWindows();
    drawHoverHelp();
    drawBatchConverter();
    drawNodeEditor();
    drawTimeline();
    drawManual();
    drawShowPackages();
    drawResoPort();
    drawCommunityPackages();
    drawGeneratorStudio();
    drawShaderEditor();
    drawRoutingWindow();
    drawFailoverWindow();
    drawEventWindow();
    drawDashboardWindow();
    drawNotesWindow();
    drawClipClockWindow();
    drawRound4Windows();
    drawClipAudioWindow();
    drawMediaManagerWindow();
    drawDjShowWindow();
    drawOfflineWindow();
    drawCollabWindow();
    drawPixelMapWindow();
    drawStageSimWindow();
    drawStageToolWindow();
    drawChainLibrary();
    drawSettingsWindow();
    drawUpdateCard();
    drawConversionCards();
    drawWelcome();
    drawRecovery();
    colortools::drawOverlay();

    if (tabFocusFrames_ > 0 && --tabFocusFrames_ == 0) {
        ImGui::SetWindowFocus("###clip");
        ImGui::SetWindowFocus("###layer");
        ImGui::SetWindowFocus("###browser");
        if (startFocusTrigger_) {
            ImGui::SetWindowFocus("###trigger");
        }
    }

    history_.observe(engine_.comp, dt, ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsAnyItemActive());

    autosaveTick(dt);
    if (crashTestAt_ > 0.0) {
        crashTestAt_ -= dt;
        if (crashTestAt_ <= 0.0) {
            std::raise(SIGSEGV);
        }
    }

    perfCpu_.add(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - frameStart).count());
    perfFrame_.add(dt * 1000.0);
    diagMonitor_->addFrame(dt * 1000.0);
    if (engine_.gpuTimingAvailable()) {
        perfGpu_.add(engine_.gpuFrameMs());
    }
    perfRefresh_ += dt;
    if (perfRefresh_ >= 0.25) {
        gpudiag::Thresholds thresholds;
        thresholds.p99Factor = static_cast<double>(settings_.diagP99Percent) / 100.0;
        thresholds.droppedPerMinute = settings_.diagDroppedPerMinute;
        thresholds.memoryFraction = static_cast<double>(settings_.diagMemoryPercent) / 100.0;
        diagMonitor_->setThresholds(thresholds);
        const Diagnostics& diagnostics = engine_.diagnostics();
        gpudiag::Sample sample;
        sample.budgetMs = budgetMilliseconds(settings_.perfBudgetFps);
        sample.estimateBytes = diagnostics.estimateBytes;
        sample.budgetBytes = diagnostics.budgetBytes;
        sample.residentBytes = diagnostics.residentBytes;
        sample.driver = diagnostics.driver;
        sample.uploadBytesPerSecond = diagnostics.uploadBytesPerSecond;
        diagMonitor_->update(perfRefresh_, sample);
        perfRefresh_ = 0.0;
        perfFrameSummary_ = perfFrame_.summary();
        perfCpuSummary_ = perfCpu_.summary();
        perfGpuSummary_ = perfGpu_.summary();
    }
}

void App::buildLayout(ImGuiID dock) {
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, static_cast<ImGuiViewportP*>(ImGui::GetMainViewport())->GetBuildWorkRect().GetSize());
    ImGuiID lower = 0;
    ImGuiID upper = ImGui::DockBuilderSplitNode(dock, ImGuiDir_Up, 0.49f, nullptr, &lower);
    ImGuiID rest = 0;
    ImGuiID monitors = ImGui::DockBuilderSplitNode(lower, ImGuiDir_Left, 0.31f, nullptr, &rest);
    ImGuiID preview = 0;
    ImGuiID output = ImGui::DockBuilderSplitNode(monitors, ImGuiDir_Up, 0.58f, nullptr, &preview);
    ImGuiID rest2 = 0;
    ImGuiID layer = ImGui::DockBuilderSplitNode(rest, ImGuiDir_Left, 0.35f, nullptr, &rest2);
    ImGuiID browser = 0;
    ImGuiID clip = ImGui::DockBuilderSplitNode(rest2, ImGuiDir_Left, 0.51f, nullptr, &browser);

    ImGui::DockBuilderDockWindow("###deck", upper);
    if (ImGuiDockNode* deckNode = ImGui::DockBuilderGetNode(upper)) {
        deckNode->LocalFlags |= ImGuiDockNodeFlags_NoTabBar;
    }
    ImGui::DockBuilderDockWindow("###output", output);
    ImGui::DockBuilderDockWindow("###preview", preview);
    ImGui::DockBuilderDockWindow("###master", layer);
    ImGui::DockBuilderDockWindow("###layer", layer);
    ImGui::DockBuilderDockWindow("###clip", clip);
    ImGui::DockBuilderDockWindow("###trigger", clip);
    ImGui::DockBuilderDockWindow("###browser", browser);
    ImGui::DockBuilderDockWindow("###audio", browser);
    ImGui::DockBuilderDockWindow("###status", browser);
    tabFocusFrames_ = 3;
    ImGui::DockBuilderFinish(dock);
}

namespace {

void scaleDockSizeRef(ImGuiDockNode* node, int axis, float factor) {
    if (node == nullptr) {
        return;
    }
    node->SizeRef[axis] *= factor;
    scaleDockSizeRef(node->ChildNodes[0], axis, factor);
    scaleDockSizeRef(node->ChildNodes[1], axis, factor);
}

void releaseDockedWindow(const ImGuiWindow* window) {
    ImGuiDockNode* node = window ? window->DockNode : nullptr;
    if (node == nullptr || !node->IsLeafNode() || node->Windows.Size != 1 || node->ParentNode == nullptr) {
        return;
    }
    ImGuiDockNode* parent = node->ParentNode;
    ImGuiDockNode* sibling = parent->ChildNodes[0] == node ? parent->ChildNodes[1] : parent->ChildNodes[0];
    const int axis = parent->SplitAxis;
    if (sibling == nullptr || (axis != 0 && axis != 1) || sibling->Size[axis] < 1.0f || parent->Size[axis] < 1.0f) {
        return;
    }
    scaleDockSizeRef(sibling, axis, parent->Size[axis] / sibling->Size[axis]);
}

}

void App::applyTimelineDock() {
    const ImGuiWindow* existing = ImGui::FindWindowByName("###timeline");
    const bool wasActive = existing != nullptr && existing->LastFrameActive + 1 >= ImGui::GetFrameCount();
    if (!timelineOpen_) {
        if (wasActive) {
            releaseDockedWindow(existing);
        }
        timelineDockRequest_ = 0;
        return;
    }
    const int request = timelineDockRequest_;
    if (request == 0 || rootDock_ == 0) {
        timelineDockRequest_ = 0;
        return;
    }
    if (request != 3 && !wasActive) {
        return;
    }
    timelineDockRequest_ = 0;
    releaseDockedWindow(existing);
    if (request == 3) {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowDockID(0, ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(std::min(1180.0f, viewport->WorkSize.x * 0.9f), std::min(560.0f, viewport->WorkSize.y * 0.7f)), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.62f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        return;
    }
    const int axis = request == 1 ? 1 : 0;
    const ImGuiDockNode* rootNode = ImGui::DockBuilderGetNode(rootDock_);
    const float before = rootNode ? rootNode->Size[axis] : 0.0f;
    ImGuiID rest = 0;
    ImGuiID target = ImGui::DockBuilderSplitNode(rootDock_, request == 1 ? ImGuiDir_Down : ImGuiDir_Right, 0.34f, nullptr, &rest);
    ImGuiDockNode* restNode = ImGui::DockBuilderGetNode(rest);
    if (restNode && before > 1.0f && restNode->Size[axis] > 1.0f) {
        const float factor = restNode->Size[axis] / before;
        restNode->SizeRef[axis] = restNode->Size[axis];
        scaleDockSizeRef(restNode->ChildNodes[0], axis, factor);
        scaleDockSizeRef(restNode->ChildNodes[1], axis, factor);
    }
    ImGui::DockBuilderFinish(rootDock_);
    ImGui::SetNextWindowDockID(target, ImGuiCond_Always);
}

void App::applyTargetAnimations() {
    const auto& targets = controlTargets();
    for (const TargetAnimation& item : engine_.comp.animations) {
        if (!item.anim.active()) {
            continue;
        }
        const int index = controlTargetIndex(item.target);
        if (index < 0 || targets[static_cast<size_t>(index)].kind == ControlKind::Trigger) {
            continue;
        }
        const int layer = targets[static_cast<size_t>(index)].layer;
        const int resolved = layer == kSelectedLayerTarget ? selectedLayer_ : layer;
        const float value = evaluateAnimation(item.anim, engine_.targetAnimInput(item.anim, resolved));
        control_.router().set(index, value, false);
    }
}

void App::applyKeyBindings() {
    const std::vector<KeyBinding>& bindings = settings_.keyBindings;
    if (bindings.empty() || keyLearn_ >= 0) {
        return;
    }
    static std::unordered_map<std::string, int> names;
    if (names.empty()) {
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k) {
            names.emplace(ImGui::GetKeyName(static_cast<ImGuiKey>(k)), k);
        }
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float width = std::max(io.DisplaySize.x, 1.0f);
    const float height = std::max(io.DisplaySize.y, 1.0f);
    std::vector<KeyEvent> events(bindings.size());
    for (size_t i = 0; i < bindings.size(); ++i) {
        const KeyBinding& binding = bindings[i];
        const auto found = names.find(binding.key);
        if (found == names.end() || !(binding.page <= 0 || binding.page == control_.router().page(true))) {
            continue;
        }
        const ImGuiKey key = static_cast<ImGuiKey>(found->second);
        const bool mods = io.KeyCtrl == binding.ctrl && io.KeyShift == binding.shift && io.KeyAlt == binding.alt;
        KeyEvent& event = events[i];
        event.pressed = mods && ImGui::IsKeyPressed(key, false);
        event.released = ImGui::IsKeyReleased(key);
        event.held = mods && ImGui::IsKeyDown(key);
        event.axisX = std::clamp(io.MousePos.x / width, 0.0f, 1.0f);
        event.axisY = std::clamp(1.0f - io.MousePos.y / height, 0.0f, 1.0f);
    }
    keyMapper_.apply(bindings, events, control_.router());
}

void App::handleShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || shortcutCapture_ >= 0) {
        return;
    }
    applyKeyBindings();
    for (int i = 0; i < 8; ++i) {
        if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_1 + i), false)) {
            if (io.KeyCtrl) {
                switchDeckTo(i + (io.KeyShift ? 8 : 0));
            } else {
                engine_.requestTriggerColumn(i);
            }
        }
    }
    using shortcuts::Action;
    if (shortcutAvailable(Action::Undo) && !(outputEditorFocused_ && outputFocusFrame_ >= ImGui::GetFrameCount() - 1)) {
        if (shortcutPressed(Action::Undo)) {
            undoEdit();
        } else if (shortcutPressed(Action::Redo)) {
            redoEdit();
        } else if (io.KeyCtrl && io.KeyShift && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            redoEdit();
        } else if (shortcutPressed(Action::Copy)) {
            copySelection();
        } else if (shortcutPressed(Action::Paste)) {
            pasteSelection();
        }
    }
    if (shortcutPressed(Action::Settings)) {
        openSettings(-1);
    }
    if (shortcutPressed(Action::Record)) {
        if (recorder_.active()) {
            stopRecording();
        } else {
            requestRecording();
        }
    }
    if (shortcutPressed(Action::NextDeck)) {
        switchDeckTo(nextUsedDeck(engine_.comp, engine_.comp.activeDeck, 1));
    }
    if (shortcutPressed(Action::PreviousDeck)) {
        switchDeckTo(nextUsedDeck(engine_.comp, engine_.comp.activeDeck, -1));
    }
    if (shortcutAvailable(Action::Tap) && shortcutPressed(Action::Tap)) {
        engine_.tap();
    }
    if (shortcutPressed(Action::Blackout)) {
        engine_.blackout = !engine_.blackout;
    }
    if (shortcutPressed(Action::Fullscreen)) {
        outputs_.toggleFullscreen(window_);
    }
    if (shortcutPressed(Action::Manual)) {
        if (manualOpen_) {
            manualOpen_ = false;
        } else {
            openManual(std::string());
        }
    }
    if (shortcutPressed(Action::NextColumn) || shortcutPressed(Action::PreviousColumn)) {
        int current = -1;
        for (const Layer& layer : engine_.comp.layers) {
            current = std::max(current, layer.activeColumn);
        }
        const int step = shortcutPressed(Action::NextColumn) ? 1 : -1;
        const int columns = std::clamp(engine_.comp.columnCount, 1, kColumnCount);
        const int column = current < 0 ? (step > 0 ? 0 : columns - 1) : (current + step + columns) % columns;
        engine_.requestTriggerColumn(column);
    }
    if (shortcutPressed(Action::ClearLayer)) {
        engine_.clearLayer(selectedLayer_);
    }
    if (shortcutPressed(Action::ClearAllLayers)) {
        for (int layer = 0; layer < kLayerCount; ++layer) {
            engine_.clearLayer(layer);
        }
    }
    if (shortcutPressed(Action::CrossfaderA)) {
        crossfaderJump(0.0f);
    } else if (shortcutPressed(Action::CrossfaderB)) {
        crossfaderJump(1.0f);
    } else if (shortcutPressed(Action::CrossfaderCenter)) {
        crossfaderJump(0.5f);
    }
    if (shortcutPressed(Action::ResyncBeat)) {
        engine_.resync();
    }
    if (shortcutPressed(Action::OpenCreator)) {
        openCreator();
    }
    if (shortcutPressed(Action::OpenShaderEditor)) {
        if (shaderEditor_.open) {
            shaderEditor_.open = false;
        } else {
            openShaderEditor(std::string());
        }
    }
    if (shortcutPressed(Action::ToggleTimeline)) {
        timelineOpen_ = !timelineOpen_;
        timelineFocus_ = timelineOpen_;
    }
    if (shortcutPressed(Action::OpenMediaManager)) {
        mediaManagerOpen_ = !mediaManagerOpen_;
    }
    if (shortcutPressed(Action::CloseOutputs) && outputs_.anyOpen()) {
        outputs_.closeAll();
        toast(tr("All output windows closed"));
    }
    if (shortcutPressed(Action::IdentifyOutputs)) {
        identifyOutputsUntil_ = ImGui::GetTime() + 5.0;
    }
    if (shortcutPressed(Action::ToggleNodeEditor)) {
        if (nodesOpen_) {
            nodesOpen_ = false;
        } else {
            openNodeEditorNew();
        }
    }
    if (shortcutPressed(Action::OpenOutputs)) {
        if (outputs_.anyOpen()) {
            outputs_.closeAll();
        } else {
            openOutputWindowsNormally();
        }
    }
    if (shortcutPressed(Action::ToggleMultiview)) {
        multiviewOpen_ = !multiviewOpen_;
    }
    if (shortcutPressed(Action::MuteMasterAudio)) {
        engine_.comp.audioMix.master.mute = !engine_.comp.audioMix.master.mute;
        toast(engine_.comp.audioMix.master.mute ? tr("Clip sound muted") : tr("Clip sound on"));
    }
    if (shortcutPressed(Action::InterfaceLarger)) {
        changeInterfaceScale(1);
    } else if (shortcutPressed(Action::InterfaceSmaller)) {
        changeInterfaceScale(-1);
    } else if (shortcutPressed(Action::InterfaceReset)) {
        changeInterfaceScale(0);
    }
}

void App::reportHistory(bool done, const char* doneText, const char* emptyText) {
    const EditHistory::Result& result = history_.lastResult();
    if (!done) {
        if (result.skipped > 0) {
            toast(std::string(tr("Nothing could be changed, later edits are kept: ")) + std::to_string(result.skipped));
        } else {
            toast(emptyText);
        }
        return;
    }
    if (result.skipped > 0) {
        toast(std::string(doneText) + ". " + tr("Parts edited later were kept: ") + std::to_string(result.skipped));
    } else {
        toast(doneText);
    }
}

std::string App::showHistoryChange(const Composition& before) {
    const Composition& after = engine_.comp;
    for (int i = 0; i < kLayerCount; ++i) {
        const Layer& a = before.layers[static_cast<size_t>(i)];
        const Layer& b = after.layers[static_cast<size_t>(i)];
        if (a == b) {
            continue;
        }
        selectedLayer_ = i;
        std::string where = std::string(tr("layer")) + " " + std::to_string(i + 1);
        for (int c = 0; c < kColumnCount; ++c) {
            if (a.cells[static_cast<size_t>(c)] != b.cells[static_cast<size_t>(c)]) {
                selectedColumn_ = c;
                where += ", " + std::string(tr("column")) + " " + std::to_string(c + 1);
                break;
            }
        }
        return where;
    }
    if (before.activeDeck != after.activeDeck) {
        return std::string(tr("deck")) + " " + std::to_string(after.activeDeck + 1);
    }
    if (!(before.master == after.master)) {
        return tr("master");
    }
    for (int g = 0; g < kGroupCount; ++g) {
        if (!(before.groups[static_cast<size_t>(g)] == after.groups[static_cast<size_t>(g)])) {
            return std::string(tr("group")) + " " + std::to_string(g + 1);
        }
    }
    if (!(before.crossfader == after.crossfader)) {
        return tr("crossfader");
    }
    if (before.bpm != after.bpm) {
        return tr("tempo");
    }
    if (before.deckNames != after.deckNames) {
        return tr("deck names");
    }
    return std::string();
}

void App::undoEdit() {
    const Composition before = engine_.comp;
    const bool done = history_.undo(engine_.comp, static_cast<int>(clipLibrary().size()));
    if (history_.lastResult().size >= 0) {
        engine_.setResolutionIndex(history_.lastResult().size);
    }
    const std::string where = done ? showHistoryChange(before) : std::string();
    const std::string text = where.empty() ? std::string(tr("Undone")) : std::string(tr("Undone")) + ": " + where;
    reportHistory(done, text.c_str(), tr("Nothing to undo"));
}

void App::redoEdit() {
    const Composition before = engine_.comp;
    const bool done = history_.redo(engine_.comp, static_cast<int>(clipLibrary().size()));
    if (history_.lastResult().size >= 0) {
        engine_.setResolutionIndex(history_.lastResult().size);
    }
    const std::string where = done ? showHistoryChange(before) : std::string();
    const std::string text = where.empty() ? std::string(tr("Redone")) : std::string(tr("Redone")) + ": " + where;
    reportHistory(done, text.c_str(), tr("Nothing to redo"));
}

editclip::Kind App::clipboardKind() const {
    const double now = ImGui::GetTime();
    if (clipboardKindTime_ < 0.0 || now - clipboardKindTime_ >= 0.5) {
        const bool first = clipboardKindTime_ < 0.0;
        clipboardKindTime_ = now;
        const unsigned long change = platform::clipboardChangeCount();
        if (first || change == 0 || change != clipboardChange_) {
            clipboardChange_ = change;
            clipboardKindCached_ = editclip::Kind::None;
            if (platform::clipboardHasText()) {
                const char* text = ImGui::GetClipboardText();
                clipboardKindCached_ = text ? editclip::kindOf(text) : editclip::Kind::None;
            }
        }
    }
    return clipboardKindCached_;
}

void App::drawLayerMenu(int layer) {
    const editclip::Kind kind = clipboardKind();
    if (ImGui::MenuItem(tr("Copy layer"))) {
        copyLayerAt(layer);
    }
    if (ImGui::MenuItem(tr("Paste layer"), nullptr, false, kind == editclip::Kind::Layer)) {
        pasteLayerAt(layer);
    }
    if (ImGui::BeginMenu(tr("Effects to other layers"))) {
        const auto pasteEffects = [&](bool everyLayer) {
            const char* text = ImGui::GetClipboardText();
            const editclip::Pasted pasted = editclip::parse(text ? text : "");
            if (!pasted.ok() || pasted.kind != editclip::Kind::Layer) {
                toast(pasted.ok() ? tr("The clipboard holds a different kind of item") : trMessage(pasted.error));
                return;
            }
            EditHistory::Transaction batch(history_, engine_.comp);
            int changed = 0;
            for (int l = 0; l < kLayerCount; ++l) {
                if (everyLayer || l == layer) {
                    engine_.comp.layers[static_cast<size_t>(l)].fx = pasted.layer.fx;
                    ++changed;
                }
            }
            toast(std::string(tr("Effects pasted into layers: ")) + std::to_string(changed));
        };
        if (ImGui::MenuItem(tr("Copy these effects to all layers"))) {
            EditHistory::Transaction batch(history_, engine_.comp);
            const EffectChain chain = engine_.comp.layers[static_cast<size_t>(layer)].fx;
            for (Layer& other : engine_.comp.layers) {
                other.fx = chain;
            }
            toast(tr("The effects of this layer are now on every layer"));
        }
        ImGui::SetItemTooltip("%s", tr("Every layer gets the same effects with the same values as this layer."));
        if (ImGui::MenuItem(tr("Paste only the effects here"), nullptr, false, kind == editclip::Kind::Layer)) {
            pasteEffects(false);
        }
        ImGui::SetItemTooltip("%s", tr("Takes only the effects from a copied layer. The clips of this layer stay."));
        if (ImGui::MenuItem(tr("Paste only the effects into all layers"), nullptr, false, kind == editclip::Kind::Layer)) {
            pasteEffects(true);
        }
        ImGui::EndMenu();
    }
}

void App::copyLayerAt(int layer) {
    if (layer < 0 || layer >= kLayerCount) {
        return;
    }
    ImGui::SetClipboardText(editclip::copyLayer(engine_.comp.layers[static_cast<size_t>(layer)]).c_str());
    clipboardKindTime_ = -1.0;
    toast(tr("Layer copied"));
}

void App::copyEffectSlot(const EffectSlot& slot) {
    if (slot.effect < 0) {
        toast(tr("This effect slot is empty"));
        return;
    }
    ImGui::SetClipboardText(editclip::copyEffect(slot).c_str());
    clipboardKindTime_ = -1.0;
    toast(tr("Effect copied"));
}

void App::copySelection() {
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    const Layer& layer = engine_.comp.layers[static_cast<size_t>(selectedLayer_)];
    if (layer.cells[static_cast<size_t>(selectedColumn_)] < 0) {
        toast(tr("The selected cell is empty"));
        return;
    }
    ImGui::SetClipboardText(editclip::copyCell(layer, static_cast<size_t>(selectedColumn_)).c_str());
    clipboardKindTime_ = -1.0;
    toast(tr("Cell copied"));
}

void App::reportPaste(const editclip::Pasted& pasted) {
    if (pasted.warnings.empty()) {
        return;
    }
    toast(std::string(tr("Pasted. Clips that are not in this project were left empty: ")) + std::to_string(pasted.warnings.size()));
}

void App::pasteLayerAt(int index) {
    if (index < 0 || index >= kLayerCount) {
        return;
    }
    const char* text = ImGui::GetClipboardText();
    const editclip::Pasted pasted = editclip::parse(text ? text : "");
    if (!pasted.ok() || pasted.kind != editclip::Kind::Layer) {
        toast(pasted.ok() ? tr("The clipboard holds a different kind of item") : trMessage(pasted.error));
        return;
    }
    EditHistory::Transaction batch(history_, engine_.comp);
    editclip::pasteLayer(engine_.comp.layers[static_cast<size_t>(index)], pasted);
    if (pasted.warnings.empty()) {
        toast(tr("Layer pasted"));
    } else {
        reportPaste(pasted);
    }
}

void App::pasteEffectInto(EffectSlot& slot) {
    const char* text = ImGui::GetClipboardText();
    const editclip::Pasted pasted = editclip::parse(text ? text : "");
    if (!pasted.ok() || pasted.kind != editclip::Kind::Effect) {
        toast(pasted.ok() ? tr("The clipboard holds a different kind of item") : trMessage(pasted.error));
        return;
    }
    EditHistory::Transaction batch(history_, engine_.comp);
    editclip::pasteEffect(slot, pasted);
    toast(tr("Effect pasted"));
}

void App::pasteSelection() {
    const char* text = ImGui::GetClipboardText();
    const editclip::Pasted pasted = editclip::parse(text ? text : "");
    if (!pasted.ok()) {
        toast(trMessage(pasted.error));
        return;
    }
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    Layer& layer = engine_.comp.layers[static_cast<size_t>(selectedLayer_)];
    switch (pasted.kind) {
    case editclip::Kind::Cell: {
        if (cellLocked(layer, selectedColumn_)) {
            toast(tr("This cell is locked"));
            break;
        }
        EditHistory::Transaction batch(history_, engine_.comp);
        editclip::pasteCell(layer, static_cast<size_t>(selectedColumn_), pasted);
        toast(tr("Cell pasted"));
        break;
    }
    case editclip::Kind::Layer:
        pasteLayerAt(selectedLayer_);
        break;
    case editclip::Kind::Effect: {
        for (EffectSlot& slot : layer.fx) {
            if (slot.effect < 0) {
                pasteEffectInto(slot);
                return;
            }
        }
        toast(tr("All effect slots of this layer are in use"));
        break;
    }
    case editclip::Kind::Chain: {
        EditHistory::Transaction batch(history_, engine_.comp);
        editclip::pasteChain(layer.fx, pasted);
        toast(tr("Effects pasted"));
        break;
    }
    case editclip::Kind::None:
        break;
    }
}

void App::drawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    if (ImGui::BeginMenu(trId("File", "menuFile"))) {
        if (ImGui::MenuItem(tr("New empty composition"))) {
            loadComposition(emptyComposition(), tr("New composition"));
        }
        if (ImGui::MenuItem(tr("Save as preset..."))) {
            focusTab_ = 0;
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Export show package..."))) {
            openShowPackages(0);
        }
        if (ImGui::MenuItem(tr("Import show package..."))) {
            openShowPackages(1);
        }
        if (ImGui::MenuItem(tr("Import Resolume composition (ResoPort)..."))) {
            openResoPort(std::string());
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Install community package..."))) {
            openCommunityPackages(1);
        }
        if (ImGui::MenuItem(tr("Community packages..."))) {
            openCommunityPackages(0);
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Open data folder"))) {
            platform::openFolder(userDataDir());
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Quit")) && !holdQuit()) {
            glfwSetWindowShouldClose(window_, GLFW_TRUE);
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("Edit"))) {
        if (ImGui::MenuItem(tr("Undo"), shortcuts::format(shortcuts_.get(shortcuts::Action::Undo)).c_str(), false, history_.canUndo())) {
            undoEdit();
        }
        ImGui::SetItemTooltip("%s", tr("Undo covers only the composition: the master, layers, cells, effects, groups, LFOs and decks. MIDI, OSC and DMX mappings, presets, the library and program settings are not part of it, and the history is gone when the program closes."));
        if (ImGui::MenuItem(tr("Redo"), shortcuts::format(shortcuts_.get(shortcuts::Action::Redo)).c_str(), false, history_.canRedo())) {
            redoEdit();
        }
        ImGui::SetItemTooltip("%s", tr("Redo covers only the composition, like Undo: mappings, presets, the library and program settings are not part of it."));
        ImGui::Separator();
        const editclip::Kind clipboardItem = clipboardKind();
        if (ImGui::MenuItem(tr("Copy"), shortcuts::format(shortcuts_.get(shortcuts::Action::Copy)).c_str())) {
            copySelection();
        }
        if (ImGui::MenuItem(tr("Paste"), shortcuts::format(shortcuts_.get(shortcuts::Action::Paste)).c_str(), false, clipboardItem != editclip::Kind::None)) {
            pasteSelection();
        }
        ImGui::EndMenu();
    }
    drawViewMenu();
    if (ImGui::BeginMenu(trId("Output", "menuOutput"))) {
        if (ImGui::MenuItem(outputs_.anyOpen() ? tr("Close output windows") : tr("Open output windows"), outputs_.anyOpen() ? shortcuts::format(shortcuts_.get(shortcuts::Action::CloseOutputs)).c_str() : nullptr)) {
            if (outputs_.anyOpen()) {
                outputs_.closeAll();
            } else {
                openOutputWindowsNormally();
            }
        }
        if (ImGui::MenuItem(tr("Fullscreen"), shortcuts::format(shortcuts_.get(shortcuts::Action::Fullscreen)).c_str(), outputs_.anyFullscreen(), outputs_.anyOpen())) {
            outputs_.toggleFullscreen(window_);
        }
        if (ImGui::MenuItem(tr("Show the number of each output"), shortcuts::format(shortcuts_.get(shortcuts::Action::IdentifyOutputs)).c_str(), false, outputs_.anyOpen())) {
            identifyOutputsUntil_ = ImGui::GetTime() + 5.0;
        }
        if (ImGui::MenuItem(tr("Frame rate in the output windows"), nullptr, settings_.outputShowFps)) {
            settings_.outputShowFps = !settings_.outputShowFps;
            saveSettings(settings_);
        }
        if (ImGui::MenuItem(tr("Outputs and mapping..."))) {
            openSettings(SettingsOutput);
        }
        if (ImGui::MenuItem(tr("Video routing..."), nullptr, routingOpen_)) {
            routingOpen_ = !routingOpen_;
        }
        if (ImGui::MenuItem(tr("New preview monitor"), nullptr, false, settings_.monitorWindows.size() < 4)) {
            settings_.monitorWindows.push_back("selected");
            saveSettings(settings_);
        }
        if (ImGui::MenuItem(tr("MIDI, OSC and DMX monitor..."), nullptr, monitorOpen_)) {
            monitorOpen_ = !monitorOpen_;
        }
        if (ImGui::MenuItem(tr("Hot standby..."), nullptr, failoverOpen_)) {
            failoverOpen_ = !failoverOpen_;
        }
        if (ImGui::MenuItem(tr("Pixel mapping..."), nullptr, pixelsOpen_)) {
            pixelsOpen_ = !pixelsOpen_;
        }
        if (ImGui::MenuItem(tr("Stage simulator..."), nullptr, stageOpen_)) {
            stageOpen_ = !stageOpen_;
        }
        if (ImGui::MenuItem(tr("VRChat stage toolkit..."), nullptr, stageToolOpen_)) {
            stageToolOpen_ = !stageToolOpen_;
        }
        ImGui::Separator();
        if (recorder_.active()) {
            if (ImGui::MenuItem(tr("Stop recording"), shortcuts::format(shortcuts_.get(shortcuts::Action::Record)).c_str())) {
                stopRecording();
            }
        } else if (ImGui::MenuItem(tr("Start recording"), shortcuts::format(shortcuts_.get(shortcuts::Action::Record)).c_str())) {
            requestRecording();
        }
        if (ImGui::MenuItem(tr("Recording settings..."))) {
            openSettings(SettingsRecording);
        }
        if (streamOut_.active()) {
            if (ImGui::MenuItem(tr("Stop network output"))) {
                stopStreamOut();
            }
        } else if (ImGui::MenuItem(tr("Start network output"), nullptr, false, !settings_.streamOutUrl.empty())) {
            startStreamOut();
        }
        if (ImGui::MenuItem(tr("Network output settings..."))) {
            openSettings(SettingsOutput);
        }
        if (ImGui::MenuItem(tr("Snapshot into a clip"))) {
            takeSnapshot();
        }
        if (ImGui::MenuItem(tr("Copy the output picture"))) {
            copyOutputPicture();
        }
        if (ImGui::MenuItem(tr("Offline render..."), nullptr, offlineOpen_)) {
            offlineOpen_ = !offlineOpen_;
        }
        if (ImGui::MenuItem(tr("Collaboration..."), nullptr, collabOpen_)) {
            collabOpen_ = !collabOpen_;
        }
        ImGui::Separator();
        bool spoutActive = spout_.active();
        if (ImGui::MenuItem(tr("Send to OBS via Spout"), nullptr, spoutActive, SpoutOutput::supported())) {
            if (spoutActive) {
                spout_.stop();
            } else {
                spout_.start(spoutName_);
            }
        }
        const bool ndiActive = ndi_.active();
        if (ImGui::MenuItem(tr("Send via NDI"), nullptr, ndiActive)) {
            if (ndiActive) {
                ndi_.stop();
            } else if (!ndi_.start(ndiName_)) {
                toast(tr("NDI runtime not found. See Settings, Output."));
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(trId("Audio", "menuAudio"))) {
        if (ImGui::MenuItem(tr("Off"), nullptr, audio_.selected().empty())) {
            audio_.select("");
        }
        if (ImGui::MenuItem(tr("Demo signal"), nullptr, audio_.selected() == AudioSystem::demoId())) {
            audio_.select(AudioSystem::demoId());
        }
        for (const AudioDevice& device : audio_.devices()) {
            std::string label = std::string(device.loopback ? tr("System audio: ") : tr("Input: ")) + device.name;
            if (ImGui::MenuItem(label.c_str(), nullptr, audio_.selected() == device.id)) {
                if (!audio_.select(device.id)) {
                    toast(trMessage(audio_.error()));
                }
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Refresh devices"))) {
            audioHub_.refreshDevices();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(trId("Timeline", "menuTimeline"))) {
        if (ImGui::MenuItem(tr("Run the timeline"), nullptr, settings_.timelineEnabled)) {
            settings_.timelineEnabled = !settings_.timelineEnabled;
            saveSettings(settings_);
        }
        if (ImGui::MenuItem(tr("Show timeline window"), nullptr, timelineOpen_)) {
            timelineOpen_ = !timelineOpen_;
            timelineFocus_ = timelineOpen_;
        }
        if (ImGui::BeginMenu(tr("Place the timeline"))) {
            if (ImGui::MenuItem(tr("Dock at the bottom"))) {
                timelineOpen_ = true;
                timelineFocus_ = true;
                timelineDockRequest_ = 1;
            }
            if (ImGui::MenuItem(tr("Dock on the right"))) {
                timelineOpen_ = true;
                timelineFocus_ = true;
                timelineDockRequest_ = 2;
            }
            if (ImGui::MenuItem(tr("Float as a window"))) {
                timelineOpen_ = true;
                timelineFocus_ = true;
                timelineDockRequest_ = 3;
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(tr("Show notes..."), nullptr, notesOpen_)) {
            notesOpen_ = !notesOpen_;
        }
        if (ImGui::MenuItem(tr("Clip clock..."), nullptr, clipClockOpen_)) {
            clipClockOpen_ = !clipClockOpen_;
        }
        drawRound4MenuItems();
        if (ImGui::MenuItem(tr("Dashboard..."), nullptr, dashboardOpen_)) {
            dashboardOpen_ = !dashboardOpen_;
        }
        if (ImGui::MenuItem(tr("Clip sound..."), nullptr, clipAudioOpen_)) {
            clipAudioOpen_ = !clipAudioOpen_;
        }
        if (ImGui::MenuItem(tr("Media manager..."), nullptr, mediaManagerOpen_)) {
            mediaManagerOpen_ = !mediaManagerOpen_;
        }
        if (ImGui::MenuItem(tr("Event automation..."), nullptr, eventsOpen_)) {
            eventsOpen_ = !eventsOpen_;
        }
        if (ImGui::MenuItem(tr("DJ show automation..."), nullptr, djShowOpen_)) {
            djShowOpen_ = !djShowOpen_;
        }
        ImGui::Separator();
        const bool canDrive = settings_.timelineEnabled;
        const bool playingNow = timeline_.runner().state() == TimelineState::Playing;
        if (ImGui::MenuItem(playingNow ? tr("Pause the timeline") : tr("Play the timeline"), nullptr, false, canDrive)) {
            timeline_.runner().toggle();
        }
        if (ImGui::MenuItem(tr("Stop the timeline"), nullptr, false, canDrive)) {
            timeline_.runner().stop();
        }
        if (ImGui::MenuItem(tr("Release hand moves"), nullptr, false, canDrive && timeline_.runner().overriddenCount() > 0)) {
            timeline_.runner().releaseAll();
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem(trId("Settings", "menuSettings"))) {
        openSettings(-1);
    }
    if (ImGui::BeginMenu(trId("Creator", "menuCreator"))) {
        if (ImGui::MenuItem(tr("Open Clip Creator"))) {
            openCreator();
        }
        if (ImGui::MenuItem(tr("New 3D scene"))) {
            openCreatorWith(std::string());
        }
        if (ImGui::BeginMenu(tr("Start from a template"))) {
            for (const BuiltinDocInfo& info : builtinDocs()) {
                if (ImGui::MenuItem(info.name)) {
                    openCreatorWith(info.name);
                }
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Shader editor..."), nullptr, shaderEditor_.open)) {
            if (shaderEditor_.open) {
                shaderEditor_.open = false;
            } else {
                openShaderEditor(std::string());
            }
        }
        if (ImGui::MenuItem(tr("Text and particles..."), nullptr, generatorDialog_.open)) {
            if (generatorDialog_.open) {
                generatorDialog_.open = false;
            } else {
                openGeneratorStudio(-1, std::string());
            }
        }
        if (ImGui::MenuItem(tr("Effect chains..."), nullptr, chainDialog_.open)) {
            if (chainDialog_.open) {
                chainDialog_.open = false;
            } else {
                openChainLibrary(selectedLayer_);
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Open scenes folder"))) {
            platform::openFolder(clipsDirectory());
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Node effect editor"), nullptr, nodesOpen_)) {
            if (nodesOpen_) {
                nodesOpen_ = false;
            } else {
                openNodeEditor(std::string());
            }
        }
        if (ImGui::MenuItem(tr("Open node effects folder"))) {
            platform::openFolder(graphsFolder().string());
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(trId("Help", "menuHelp"))) {
        if (ImGui::MenuItem(tr("Help under the mouse"), nullptr, hoverHelpOpen_)) {
            hoverHelpOpen_ = !hoverHelpOpen_;
        }
        if (ImGui::MenuItem(tr("User manual"), shortcuts::format(shortcuts_.get(shortcuts::Action::Manual)).c_str(), manualOpen_)) {
            if (manualOpen_) {
                manualOpen_ = false;
            } else {
                openManual(std::string());
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("What's new"))) {
            openWelcome(false);
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("NyrexVJ on GitHub"))) {
            platform::openUrl(ui::kRepoUrl);
        }
        if (ImGui::MenuItem(tr("Releases"))) {
            platform::openUrl(ui::kReleasesUrl);
        }
        ImGui::Separator();
        if (ImGui::BeginMenu(tr("Language"))) {
            drawLanguageChoices();
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(tr("Check for updates"), nullptr, false, !updater_.busy())) {
            updater_.checkAsync();
            updateCardCollapsed_ = false;
            openSettings(SettingsUpdates);
        }
        ImGui::EndMenu();
    }

    if (!toastText_.empty() && ImGui::GetTime() < toastUntil_) {
        ImGui::TextDisabled("%s", toastText_.c_str());
    }
    if (engine_.blackout) {
        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", tr("BLACKOUT"));
    }
    drawWatchStatus();
    ImGui::EndMainMenuBar();
}

}

namespace nvj {

bool App::holdQuit() {
    if (!settings_.confirmQuit || quitConfirmed_ || restart_) {
        return false;
    }
    quitAsk_ = true;
    return true;
}

void App::drawQuitConfirm() {
    if (quitAsk_) {
        ImGui::OpenPopup("##quitConfirm");
        quitAsk_ = false;
    }
    const float base = ImGui::GetStyle().FontSizeBase;
    const float viewportWidth = ImGui::GetMainViewport()->WorkSize.x;
    const float width = std::min(base * 32.0f, viewportWidth * 0.9f);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, FLT_MAX));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(base * 1.8f, base * 1.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(base * 0.8f, base * 0.6f));
    const bool open = ImGui::BeginPopupModal("##quitConfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
    ImGui::PopStyleVar(2);
    if (!open) {
        return;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(base * 0.8f, base * 0.6f));
    ImGui::PushFont(nullptr, base * 1.7f);
    ImGui::TextColored(ui::kAccent, "%s", tr("Quit NyrexVJ?"));
    ImGui::PopFont();
    ImGui::Spacing();
    ImGui::PushFont(nullptr, base * 1.15f);
    if (creatorUnsaved()) {
        ImGui::TextWrapped("%s", tr("The Clip Creator has a scene that is not saved."));
    }
    if (shaderEditor_.open && shaderEditor_.model.dirty()) {
        ImGui::TextWrapped("%s", tr("The shader editor has changes that are not saved."));
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", tr("The show is kept for the next start."));
    ImGui::PopStyleColor();
    ImGui::Spacing();
    bool dontAsk = !settings_.confirmQuit;
    if (ImGui::Checkbox(tr("Do not ask again"), &dontAsk)) {
        settings_.confirmQuit = !dontAsk;
        saveSettings(settings_);
    }
    ImGui::Spacing();
    ImGui::Spacing();
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const ImVec2 buttonSize((ImGui::GetContentRegionAvail().x - gap) * 0.5f, base * 2.6f);
    if (ui::accentButton(tr("Quit"), true, buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Enter, false)) {
        quitConfirmed_ = true;
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel"), buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::PopFont();
    ImGui::PopStyleVar();
    ImGui::EndPopup();
}

}

namespace nvj {

bool App::handleOscNamed(const std::string& path, const std::vector<OscArgument>& arguments) {
    const std::string layerPrefix = "layer/";
    if (path.compare(0, layerPrefix.size(), layerPrefix) != 0) {
        return false;
    }
    const size_t slash = path.find('/', layerPrefix.size());
    if (slash == std::string::npos) {
        return false;
    }
    int number = 0;
    for (size_t i = layerPrefix.size(); i < slash; ++i) {
        if (path[i] < '0' || path[i] > '9' || number > 1000) {
            return false;
        }
        number = number * 10 + (path[i] - '0');
    }
    if (number < 1 || number > kLayerCount) {
        return false;
    }
    Layer& layer = engine_.comp.layers[static_cast<size_t>(number - 1)];
    std::string what = path.substr(slash + 1);
    std::transform(what.begin(), what.end(), what.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const OscArgument* text = nullptr;
    const OscArgument* colour = nullptr;
    std::vector<float> numbers;
    for (const OscArgument& argument : arguments) {
        if (argument.type == OscArgument::Type::Text && text == nullptr) {
            text = &argument;
        } else if (argument.type == OscArgument::Type::Color && colour == nullptr) {
            colour = &argument;
        } else if (argument.type == OscArgument::Type::Float || argument.type == OscArgument::Type::Int) {
            numbers.push_back(argument.number);
        }
    }
    if ((what == "blend" || what == "blendmode" || what == "mixer") && text != nullptr) {
        std::string name = text->text;
        if (name == "Alpha" || name == "alpha") {
            name = "Normal";
        }
        const int mode = blendFromName(name);
        if (mode == BlendNormal && name != "Normal" && name != "normal") {
            return false;
        }
        EditHistory::Transaction batch(history_, engine_.comp);
        layer.blend = mode;
        return true;
    }
    if (what == "color" || what == "colora" || what == "colorb" || what == "colour" || what == "coloura" || what == "colourb") {
        std::array<float, 3> rgb{};
        if (colour != nullptr) {
            rgb = {colour->rgba[0], colour->rgba[1], colour->rgba[2]};
        } else if (numbers.size() >= 3) {
            for (int c = 0; c < 3; ++c) {
                const float v = numbers[static_cast<size_t>(c)];
                if (!std::isfinite(v)) {
                    return false;
                }
                rgb[static_cast<size_t>(c)] = std::clamp(v > 1.0f ? v / 255.0f : v, 0.0f, 1.0f);
            }
        } else {
            return false;
        }
        EditHistory::Transaction batch(history_, engine_.comp);
        if (what.back() == 'b') {
            layer.colorB = rgb;
        } else {
            layer.colorA = rgb;
        }
        return true;
    }
    if (what == "text" && text != nullptr) {
        const int textEffect = effectIndexByName("Text");
        if (textEffect < 0) {
            return false;
        }
        std::string value = text->text.substr(0, 240);
        while (!value.empty() && (static_cast<unsigned char>(value.back()) & 0xC0u) == 0x80u) {
            value.pop_back();
        }
        if (!value.empty() && static_cast<unsigned char>(value.back()) >= 0xC0u) {
            value.pop_back();
        }
        EditHistory::Transaction batch(history_, engine_.comp);
        if (layer.activeColumn >= 0) {
            for (EffectSlot& slot : layer.clipFx[static_cast<size_t>(layer.activeColumn)]) {
                if (slot.effect == textEffect) {
                    slot.resource = value;
                    return true;
                }
            }
        }
        for (EffectSlot& slot : layer.fx) {
            if (slot.effect == textEffect) {
                slot.resource = value;
                return true;
            }
        }
        return false;
    }
    return false;
}

}

namespace nvj {

void App::drawMonitorWindows() {
    std::vector<routing::Source> wanted;
    const auto resolve = [&](const std::string& name, routing::Source& out) {
        if (name == "selected") {
            out = routing::Source{routing::SourceKind::Layer, std::clamp(selectedLayer_, 0, kLayerCount - 1), false};
            return true;
        }
        return routing::parseSourceName(name, out);
    };
    for (const std::string& name : settings_.monitorWindows) {
        routing::Source source;
        if (resolve(name, source)) {
            wanted.push_back(source);
        }
    }
    engine_.setMonitorSources(wanted);
    int close = -1;
    bool changed = false;
    for (size_t i = 0; i < settings_.monitorWindows.size(); ++i) {
        std::string& name = settings_.monitorWindows[i];
        bool open = true;
        ui::setNextWindowSize(ImVec2(360.0f, 240.0f), ImGuiCond_FirstUseEver);
        const std::string title = std::string(tr("Monitor")) + " " + std::to_string(i + 1) + "###previewMonitor" + std::to_string(i);
        if (ImGui::Begin(title.c_str(), &open)) {
            routing::Source source;
            const bool routed = resolve(name, source);
            std::string label = name == "output" ? tr("Output") : (name == "preview" ? tr("Preview") : (name == "selected" ? tr("Selected layer") : (routed ? routing::senderLabel(source) : tr("Output"))));
            ImGui::SetNextItemWidth(ui::px(200.0f));
            if (ui::beginCombo("##monitorSource", label.c_str())) {
                if (ImGui::Selectable(tr("Output"), name == "output")) {
                    name = "output";
                    changed = true;
                }
                if (ImGui::Selectable(tr("Preview"), name == "preview")) {
                    name = "preview";
                    changed = true;
                }
                if (ImGui::Selectable(tr("Selected layer"), name == "selected")) {
                    name = "selected";
                    changed = true;
                }
                for (const routing::Source& choice : routing::senderChoices()) {
                    if (choice.kind == routing::SourceKind::Master) {
                        continue;
                    }
                    const std::string choiceName = routing::sourceName(choice);
                    if (ImGui::Selectable(routing::senderLabel(choice).c_str(), name == choiceName)) {
                        name = choiceName;
                        changed = true;
                    }
                }
                ImGui::EndCombo();
            }
            GLuint texture = 0;
            if (name == "preview") {
                texture = engine_.previewTexture() != 0 ? engine_.previewTexture() : engine_.outputTexture();
            } else if (routed) {
                texture = engine_.sliceSourceTexture(source);
            } else {
                texture = engine_.outputTexture();
            }
            const ImVec2 room = ImGui::GetContentRegionAvail();
            const float aspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;
            ImVec2 size(room.x, room.x / aspect);
            if (size.y > room.y) {
                size = ImVec2(room.y * aspect, room.y);
            }
            if (texture != 0 && size.x > 4.0f && size.y > 4.0f) {
                ImGui::Image(ui::texId(texture), size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            } else {
                ImGui::TextDisabled("%s", tr("No picture yet. A layer shows here while it plays."));
            }
        }
        ImGui::End();
        if (!open) {
            close = static_cast<int>(i);
        }
    }
    if (close >= 0) {
        settings_.monitorWindows.erase(settings_.monitorWindows.begin() + close);
        changed = true;
    }
    if (changed) {
        saveSettings(settings_);
    }
}

void App::drawControlMonitor() {
    ControlMonitor& monitor = control_.monitor();
    monitor.setEnabled(monitorOpen_ && !monitorPaused_);
    monitor.setClock(ImGui::GetTime());
    if (!monitorOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(620.0f, 520.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("MIDI, OSC and DMX monitor")) + "###controlMonitor";
    if (!ui::beginTool(title.c_str(), &monitorOpen_)) {
        ImGui::End();
        return;
    }
    const char* tabs[] = {"MIDI", "OSC", "DMX"};
    for (int t = 0; t < kMonitorKinds; ++t) {
        if (t > 0) {
            ImGui::SameLine();
        }
        char label[48];
        std::snprintf(label, sizeof(label), "%s (%llu)###monitorTab%d", tabs[t], monitor.total(static_cast<MonitorKind>(t)), t);
        if (ui::accentButton(label, monitorTab_ == t)) {
            monitorTab_ = t;
        }
    }
    ImGui::SameLine(0.0f, ui::px(20.0f));
    if (ImGui::Button(monitorPaused_ ? tr("Resume") : tr("Pause"))) {
        monitorPaused_ = !monitorPaused_;
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Clear"))) {
        monitor.clear();
    }
    ImGui::SameLine();
    const bool copyAll = ImGui::Button(tr("Copy"));
    ImGui::SetItemTooltip("%s", tr("Copies the messages below. Right click a line to copy only that one."));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(160.0f));
    ImGui::InputTextWithHint("##monitorFilter", tr("Filter"), monitorFilter_, sizeof(monitorFilter_));
    ImGui::TextDisabled("%s", tr("The last 200 messages, in and out. Nothing is recorded while this window is closed."));
    const MonitorKind kind = static_cast<MonitorKind>(monitorTab_);
    if (kind == MonitorKind::Dmx && !monitor.universes().empty()) {
        if (ImGui::BeginTable("##universes", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(110.0f)))) {
            ImGui::TableSetupColumn(tr("Universe"));
            ImGui::TableSetupColumn(tr("Channels"));
            ImGui::TableSetupColumn(tr("Frames"));
            ImGui::TableSetupColumn(tr("Last frame"));
            ImGui::TableHeadersRow();
            for (const auto& [universe, data] : monitor.universes()) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                char name[24];
                std::snprintf(name, sizeof(name), "%d", universe);
                if (ImGui::Selectable(name, monitor.watchedUniverse() == universe, ImGuiSelectableFlags_SpanAllColumns)) {
                    monitor.watch(universe, monitor.watchedChannel());
                }
                ImGui::TableSetColumnIndex(1);
                ImGui::Text("%d", data.length);
                ImGui::TableSetColumnIndex(2);
                ImGui::Text("%llu", data.frames);
                ImGui::TableSetColumnIndex(3);
                ImGui::Text("%.1f s", ImGui::GetTime() - data.last);
            }
            ImGui::EndTable();
        }
        const auto found = monitor.universes().find(monitor.watchedUniverse());
        if (found != monitor.universes().end()) {
            const MonitorUniverse& data = found->second;
            const float cell = ui::px(15.0f);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImDrawList* draw = ImGui::GetWindowDrawList();
            for (int c = 0; c < 512; ++c) {
                const int row = c / 32;
                const int col = c % 32;
                const ImVec2 p0(at.x + static_cast<float>(col) * cell, at.y + static_cast<float>(row) * cell);
                const int v = c < data.length ? data.values[static_cast<size_t>(c)] : 0;
                draw->AddRectFilled(p0, ImVec2(p0.x + cell - 1.0f, p0.y + cell - 1.0f), IM_COL32(v / 3, v, v / 2 + 40, 255));
                if (c + 1 == monitor.watchedChannel()) {
                    draw->AddRect(p0, ImVec2(p0.x + cell - 1.0f, p0.y + cell - 1.0f), IM_COL32(255, 255, 255, 255));
                }
            }
            ImGui::InvisibleButton("##dmxGrid", ImVec2(cell * 32.0f, cell * 16.0f));
            if (ImGui::IsItemHovered()) {
                const ImVec2 m = ImGui::GetIO().MousePos;
                const int c = static_cast<int>((m.y - at.y) / cell) * 32 + static_cast<int>((m.x - at.x) / cell);
                if (c >= 0 && c < 512) {
                    ImGui::SetTooltip(tr("Channel %d: %d"), c + 1, c < data.length ? data.values[static_cast<size_t>(c)] : 0);
                    if (ImGui::IsItemClicked()) {
                        monitor.watch(monitor.watchedUniverse(), c + 1);
                    }
                }
            }
            std::vector<float> plot(monitor.history().begin(), monitor.history().end());
            char overlay[48];
            std::snprintf(overlay, sizeof(overlay), "%s %d", tr("Channel"), monitor.watchedChannel());
            ImGui::PlotLines("##dmxHistory", plot.empty() ? nullptr : plot.data(), static_cast<int>(plot.size()), 0, overlay, 0.0f, 255.0f, ImVec2(cell * 32.0f, ui::px(60.0f)));
        } else {
            ImGui::TextDisabled("%s", tr("Click a universe to see its channels."));
        }
    }
    const std::string filter = monitorFilter_;
    const std::deque<MonitorLine>& lines = monitor.lines(kind);
    ImGui::BeginChild("##monitorLines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    std::string copied;
    int lineId = 0;
    for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
        if (!filter.empty() && it->text.find(filter) == std::string::npos) {
            continue;
        }
        char stamp[24];
        std::snprintf(stamp, sizeof(stamp), "%8.2f", it->time);
        const std::string whole = std::string(it->out ? "out " : "in ") + stamp + " " + it->text;
        if (copyAll) {
            copied += whole + "\n";
        }
        ImGui::PushID(lineId++);
        ImGui::TextColored(it->out ? ImVec4(0.55f, 0.8f, 1.0f, 1.0f) : ImVec4(0.6f, 1.0f, 0.6f, 1.0f), "%s", it->out ? tr("out") : tr("in"));
        ImGui::SameLine();
        ImGui::TextDisabled("%s", stamp);
        ImGui::SameLine();
        ImGui::TextUnformatted(it->text.c_str());
        if (ImGui::BeginPopupContextItem("##monitorLine")) {
            if (ImGui::MenuItem(tr("Copy this line"))) {
                ImGui::SetClipboardText(it->text.c_str());
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (copyAll) {
        ImGui::SetClipboardText(copied.c_str());
        toast(tr("Messages copied"));
    }
    if (lines.empty()) {
        ImGui::TextDisabled("%s", tr("Nothing yet"));
    }
    ImGui::EndChild();
    ImGui::End();
}

namespace {

char gHoverHelp[1024] = {};
int gHoverHelpFrame = -1;
bool gHoverHelpOnly = false;

bool captureHoverHelp(const char* fmt, va_list args) {
    std::vsnprintf(gHoverHelp, sizeof(gHoverHelp), fmt, args);
    gHoverHelpFrame = ImGui::GetFrameCount();
    return !gHoverHelpOnly;
}

}

void App::drawHoverHelp() {
    if (!hoverHelpOpen_) {
        GImNyrexHelpHook = nullptr;
        return;
    }
    GImNyrexHelpHook = captureHoverHelp;
    gHoverHelpOnly = hoverHelpOnly_;
    ui::setNextWindowSize(ImVec2(360.0f, 160.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Help under the mouse")) + "###hoverHelp";
    if (!ui::beginTool(title.c_str(), &hoverHelpOpen_)) {
        ImGui::End();
        return;
    }
    const bool fresh = gHoverHelpFrame >= ImGui::GetFrameCount() - 1;
    ImGui::PushTextWrapPos(0.0f);
    if (gHoverHelp[0] == '\0') {
        ImGui::TextDisabled("%s", tr("Move the mouse over a button, slider or list entry. Its help shows here at once."));
    } else if (fresh) {
        ImGui::TextUnformatted(gHoverHelp);
    } else {
        ImGui::TextDisabled("%s", gHoverHelp);
    }
    ImGui::PopTextWrapPos();
    ImGui::Separator();
    ImGui::Checkbox(tr("No pop-up help while this window is open"), &hoverHelpOnly_);
    ImGui::End();
}

void App::updateOscQuery(double dt) {
    const int port = settings_.oscQueryEnabled ? settings_.oscQueryPort : 0;
    const bool remote = settings_.oscAllowRemote;
    if (port != oscQueryRunningPort_ || remote != oscQueryRunningRemote_) {
        oscQuery_.stop();
        oscQueryAnnounce_.stop();
        oscQueryError_.clear();
        oscQueryRunningPort_ = port;
        oscQueryRunningRemote_ = remote;
        if (port > 0) {
            std::string error;
            if (!oscQuery_.start(port, remote, error)) {
                oscQueryError_ = error;
            } else if (remote) {
                mdns::Service service;
                service.instance = "NyrexVJ on " + mdns::safeLabel(mdns::localHostName());
                service.type = "_oscjson._tcp";
                service.host = "nyrexvj-" + mdns::safeLabel(mdns::localHostName());
                service.port = static_cast<std::uint16_t>(port);
                service.txt = {"app=NyrexVJ", std::string("version=") + NYREXVJ_VERSION};
                std::string announceError;
                oscQueryAnnounce_.start(service, announceError);
            }
        }
    }
    if (!oscQuery_.running()) {
        return;
    }
    oscQueryAnnounce_.update(dt);
    oscQuery_.service([this](const HttpRequestLine& request, int& status) {
        if (request.query == "HOST_INFO") {
            return oscQueryHostInfo("NyrexVJ", control_.oscListening() ? control_.oscPort() : settings_.oscPort);
        }
        if (!request.query.empty() && request.query != "VALUE" && request.query != "FULL_PATH") {
            status = 204;
            return std::string();
        }
        bool found = false;
        const std::string body = oscQueryTree(controlTargets(), request.path, [this](int index) { return control_.router().value(index); }, [](const ControlTarget& target) { return targetLabel(target); }, found);
        if (!found) {
            status = 404;
            return std::string();
        }
        return body;
    });
}

void App::updateOscAnnounce(double dt) {
    const bool wanted = settings_.oscZeroconf && settings_.oscAllowRemote && control_.oscListening();
    const int port = wanted ? control_.oscPort() : 0;
    if (port != oscAnnouncedPort_) {
        oscAnnounce_.stop();
        oscAnnounceError_.clear();
        oscAnnouncedPort_ = port;
        if (port > 0) {
            mdns::Service service;
            service.instance = "NyrexVJ on " + mdns::safeLabel(mdns::localHostName());
            service.host = "nyrexvj-" + mdns::safeLabel(mdns::localHostName());
            service.port = static_cast<std::uint16_t>(port);
            service.txt = {"app=NyrexVJ", std::string("version=") + NYREXVJ_VERSION};
            std::string error;
            if (!oscAnnounce_.start(service, error)) {
                oscAnnounceError_ = error;
            }
        }
    }
    oscAnnounce_.update(dt);
}

}
