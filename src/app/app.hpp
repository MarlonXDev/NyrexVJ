#pragma once

#include <map>
#include <set>

#include "core/composition_shape.hpp"
#include "core/clip_list.hpp"
#include "app/creator.hpp"
#include "app/engine_host.hpp"
#include "app/graph_canvas.hpp"
#include "app/lineup_ui.hpp"
#include "app/generator_dialog.hpp"
#include "app/learn_menu.hpp"
#include "app/shader_editor_dialog.hpp"
#include "app/manual_view.hpp"
#include "app/node_editor.hpp"
#include "app/pack_dialog.hpp"
#include "app/resoport_dialog.hpp"
#include "app/settings_index.hpp"
#include "app/settings_pages.hpp"
#include "app/show_dialog.hpp"
#include "app/timeline_blocks.hpp"
#include "app/timeline_view.hpp"
#include "audio/audio_peaks.hpp"
#include "app/clip_audio_system.hpp"
#include "app/media_manager_system.hpp"
#include "core/fixture_library.hpp"
#include "core/folder_watch.hpp"
#include "core/path_facts.hpp"
#include "core/media_manager.hpp"
#include "core/show_schedule.hpp"
#include "core/pixel_edit.hpp"
#include "core/slice_layout.hpp"
#include "audio/audio_hub.hpp"
#include "audio/clip_audio_output.hpp"
#include "audio/output_scanner.hpp"
#include "audio/audio_system.hpp"
#include "app/api_system.hpp"
#include "app/failover_system.hpp"
#include "app/frame_guard.hpp"
#include "core/memory_watch.hpp"
#include "app/netsync_system.hpp"
#include "control/control_system.hpp"
#include "control/node_signals.hpp"
#include "control/oscquery.hpp"
#include "control/twitch_chat.hpp"
#include "core/live_drawing.hpp"
#include "core/scopes.hpp"
#include "control/key_map.hpp"
#include "core/wav_writer.hpp"
#include "control/event_system.hpp"
#include "control/knob_host.hpp"
#include "core/knob_runner.hpp"
#include "core/layer_strip.hpp"
#include "control/pixel_system.hpp"
#include "app/stagetool_ui.hpp"
#include "app/stream_ui.hpp"
#include "app/djshow_ui.hpp"
#include "app/offline_system.hpp"
#include "app/output_pictures.hpp"
#include "app/collab_system.hpp"
#include "control/link_bridge_runner.hpp"
#include "control/link_bridge_setup.hpp"
#include "control/tunnel_system.hpp"
#include "control/dj_show_system.hpp"
#include "control/stage_sim_store.hpp"
#include "scene3d/scene_model.hpp"
#include "control/mdns.hpp"
#include "media/hap_convert.hpp"
#include "platform/platform.hpp"
#include "render/stage_sim_view.hpp"
#include "render/pixel_sampler.hpp"
#include "control/osc_out.hpp"
#include "control/stage_out.hpp"
#include "control/sync_system.hpp"
#include "control/timeline_system.hpp"
#include "core/color_lut.hpp"
#include "core/edit_history.hpp"
#include "core/looks.hpp"
#include "core/frame_stats.hpp"
#include "core/i18n.hpp"
#include "core/library_meta.hpp"
#include "core/plugin_host.hpp"
#include "core/recovery.hpp"
#include "core/spatial_calibration.hpp"
#include "core/spatial_mesh.hpp"
#include "core/settings.hpp"
#include "core/edit_clipboard.hpp"
#include "core/shortcuts.hpp"
#include "core/workspace.hpp"
#include "core/person_model.hpp"
#include "media/camera_capture.hpp"
#include "media/convert_manager.hpp"
#include "media/convert_presets.hpp"
#include "media/ffmpeg_setup.hpp"
#include "media/person_model_setup.hpp"
#include "media/sdi_probe.hpp"
#include "media/video_hardware.hpp"
#include "render/asset_import.hpp"
#include "render/import_job.hpp"
#include "render/engine.hpp"
#include "render/media_player.hpp"
#include "render/gpu_health.hpp"
#include "render/output_manager.hpp"
#include "render/output_window.hpp"
#include "render/ndi_output.hpp"
#include "render/omt_output.hpp"
#include "control/laser_output.hpp"
#include "control/streamdeck_system.hpp"
#include "core/text_font.hpp"
#include "render/sdi_readback.hpp"
#include "render/recorder.hpp"
#include "render/spout_output.hpp"
#include "update/updater.hpp"

#include <imgui.h>

#include <array>
#include <chrono>
#include <deque>
#include <functional>
#include <future>
#include <atomic>
#include <mutex>
#include <thread>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct GLFWwindow;

namespace nvj {

struct EffectPresetDrag {
    int effect = -1;
    char name[48] = {};
};

struct Notice {
    std::string clock;
    std::string text;
    bool warning = false;
};

struct Question {
    std::string title;
    std::string text;
    std::string yes;
    std::function<void()> onYes;
    std::string no;
};

struct ToolWindow {
    const char* group;
    const char* label;
    bool open;
    bool inMenu;
    std::function<void()> toggle;
    std::string shortcut;
};

struct StartOptions {
    std::string preset;
    std::string clip;
    std::string effect;
    std::string language;
    std::string decks;
    std::string transition;
    std::string demoUpdate;
    std::string creator;
    std::string nodeEffect;
    bool openNodes = false;
    bool openTimeline = false;
    bool openManual = false;
    int showPackageTab = -1;
    int packageTab = -1;
    int generatorTab = -1;
    std::string generatorSelect;
    bool shaderEditor = false;
    std::string shaderEditorFile;
    int gpuParticles = -1;
    int chainTarget = -1;
    std::string chainSelect;
    std::string packageFile;
    std::string resoPortFile;
    std::string manualChapter;
    float transitionSeconds = -1.0f;
    int column = -1;
    int resolution = -1;
    int quality = -1;
    int selectLayer = -1;
    int tab = -1;
    bool triggerTab = false;
    int settingsPage = -1;
    int libraryMode = -1;
    int libraryKind = -1;
    int oscPort = 0;
    bool openOutput = false;
    bool outputPattern = false;
    std::string ndiName;
    std::string venue;
    int selectOutput = -1;
    bool openCreator = false;
    bool fresh = false;
    bool skipUpdateCheck = false;
    bool audioDemo = false;
    bool forceWelcome = false;
    bool skipWelcome = false;
    bool crashTest = false;
    bool afterCrash = false;
    int restartDelay = 0;
    int restartCount = 0;
    bool noPlugins = false;
    bool resetLayout = false;
    bool resetInterface = false;
    bool keepInterfaceScale = false;
};

struct TransitionWindow;
struct LookWindow;
struct SliceView;
struct PictureSizeForm;

std::string audioDeviceLabel(const AudioDevice& device);
const char* audioRouteTitle(int route);

class App {
public:
    bool init(GLFWwindow* window, const StartOptions& options);
    void frame(double dt, bool drawUi = true);
    void noteFrameFailure(const std::string& problem, int failedInARow);
    void startStressTest(double seconds, unsigned seed);
    int tickStressTest(double frameSeconds);
    bool stressMinimised() const;
    std::string stressReport() const;
    void startShaderEditorTest();
    void startInterfaceTest();
    int tickInterfaceTest();
    std::string interfaceTestReport() const;
    void startRoutingDemo();
    int tickShaderEditorTest();
    std::string shaderEditorTestReport() const;
    void applyPendingFonts();
    void rememberWindowGeometry(const windowgeo::State& state);
    void shutdown();
    Engine& engine() { return engine_; }
    ControlSystem& control() { return control_; }
    ApiSystem& api() { return api_; }
    NetSyncSystem& netSync() { return netSync_; }
    FailoverSystem& failover() { return failover_; }
    SyncSystem& syncSystem() { return sync_; }
    TimelineSystem& timelineSystem() { return timeline_; }
    const TimelineBlocks& timelineBlocks() const { return timelineBlocks_; }
    void setTimelineEnabled(bool enabled) { settings_.timelineEnabled = enabled; }
    DjShowSystem& djShow() { return djShow_; }
    OfflineSystem& offline() { return offline_; }
    CollabSystem& collab() { return collab_; }
    TunnelSystem& tunnel() { return tunnel_; }
    void configureCollab();
    void setCollabEnabled(bool enabled) { settings_.collabEnabled = enabled; configureCollab(); }
    OfflineContext offlineContext() const;
    void drawOfflineStrip();
    offline::JobSpec offlineSpecFromShow(bool withShow = true) const;
    void configureOffline();
    void setOfflineEnabled(bool enabled) { settings_.offlineEnabled = enabled; configureOffline(); }
    void stepDjShow(double dt) { updateDjShow(dt); }
    void setDjShowSettings(const std::string& mode, const std::string& setName) {
        settings_.djShowMode = mode;
        settings_.djShowSet = setName;
    }
    std::string djShowSettingsMode() const { return settings_.djShowMode; }
    std::string djShowSettingsSet() const { return settings_.djShowSet; }
    bool wantsRestart() const { return restart_; }
    void checkGpuHealth(long long frame);
    int dumpOutputs(const std::string& prefix);
    bool wantsVsync() const { return settings_.vsync; }
    int fpsLimit() const { return settings_.fpsLimit; }

private:
    void buildLayout(ImGuiID dock);
    void addAudioUiSteps(const std::function<void(const std::string&)>& shot);
    void buildInterfaceTest();
    void buildDeckTest(const std::function<void(const std::string&)>& shot);
    void buildVisualTest(const std::function<void(const std::string&)>& shot);
    void buildPictureScript(const std::string& path, const std::function<void(const std::string&)>& shot);
    using UiTestAdd = std::function<void(std::function<void()>, int, std::function<bool()>, std::function<void()>)>;
    using UiTestRecord = std::function<void(const std::string&, bool, const std::string&)>;
    using UiTestShot = std::function<void(const std::string&)>;
    void buildLightInterfaceTest(const UiTestAdd& add, const UiTestRecord& record, const UiTestShot& shot);
    void buildEventNightTest(const UiTestAdd& add, const UiTestRecord& record, const UiTestShot& shot);
    void buildSettingsTest(const std::function<void(const std::string&)>& shot);
    void buildNodesTest(const std::function<void(const std::string&)>& shot);
    void addTimelineUiSteps(const std::function<void(const std::string&)>& shot);
    void openNodeEditorNew();
    void handleShortcuts();
    bool shortcutPressed(shortcuts::Action action, bool repeat = false);
    bool shortcutBlocked() const;
    shortcuts::Focus shortcutFocus() const;
    bool shortcutAvailable(shortcuts::Action action) const;
    void recoverInterfaceFiles(const StartOptions& options);
    void loadShortcuts();
    void saveShortcuts();
    void updateInterfaceStyle();
    void applyPendingWorkspace();
    void refreshWorkspaces();
    void requestWorkspace(const std::string& name);
    void saveWorkspaceAs(const std::string& name);
    void deleteWorkspace(const std::string& name);
    void exportWorkspace(const std::string& name, bool openFolder);
    void importWorkspaceFile(const std::string& path);
    void resetWindowLayout();
    bool windowShown(const char* key) const;
    void setWindowShown(const char* key, bool shown);
    void showAllWindows();
    void registerWindowVisibilitySettings();
    void changeInterfaceScale(int direction);
    float recommendedInterfaceScale() const;
    void drawViewMenu();
    void drawWorkspacePanel();
    void drawShortcutsPage();
    void drawShortcutTable(const char* id, const std::vector<shortcuts::Action>& actions, bool& captureShown);
    void drawColumnKeySwitch();
    void drawNotesWindow();
    void drawClipClockWindow();
    void drawBigTimecodeWindow();
    void drawLevelMeterWindow();
    void drawUiLock();
    void drawCommandPalette();
    void drawUndoStepsWindow();
    void drawPreShowCheckWindow();
    void drawRound4Windows();
    std::vector<ToolWindow> toolWindows();
    void drawWindowMenu();
    void drawPanelMenuItems();
    void showPanel(const char* key);
    std::vector<std::pair<const char*, const char*>> panelNames() const;
    void exportShowOverview();
    void serviceFolderWatch();
    void refreshLibraryFolders();
    void serviceKeepAwake();
    struct StressState;
    std::shared_ptr<StressState> stress_;
    void runStressAction();
    void noteStressFailure(const std::string& problem);
    void takeSnapshot();
    void renderClipToFile(int layer, int column);
    void placeSnapshot();
    std::string monitorImage(bool preview, bool jpeg);
    void serviceOutputPictures();
    void copyOutputPicture();
    void pastePictureIntoCell(int layer, int column);
    void crossfaderJump(float target);
    void crossfaderButton(float target, bool clicked);
    void drawKeyboardView();
    void drawShortcutPresets();
    void drawInterfaceOptions();
    void drawMenuBar();
    void drawDeck();
    void drawOutput();
    void drawPreview();
    void drawMonitors();
    void drawMonitorMenu();
    bool monitorsWantGroups() const;
    bool monitorsWantOutput(int index) const;
    static int monitorSourceOfOutput(int index);
    bool monitorsWantMix() const;
    void drawClipPanel();
    void drawTransportBar();
    void drawTrigger();
    void drawAudioWindow();
    void drawStatusWindow();
    void drawStatusMaster();
    void drawStatusAudio();
    void drawStatusNetwork();
    void drawStatusMidi();
    void drawStatusOsc();
    void applyTimelineDock();
    void drawSceneControls(ScenePlayer& player);
    void drawLayer();
    void drawMaster();
    void drawBrowser();
    void drawPresetsTab();
    void drawMaterialPresetSection();
    std::vector<int> materialPresetTargets() const;
    int applyMaterialPresetToSelection(const DocMaterial* saved, const GlassSettings* glass);
    void drawLibraryTab();
    void drawSceneDetails(const ScenePlayer& player);
    void drawMediaDetails(const MediaPlayer& player, bool tooltip);
    void drawMediaControls(MediaPlayer& player);
    void drawPlaybackControls(MediaPlayer& player, ClipPlayback& playback);
    void drawTransportControls(Layer& layer, int column);
    void queueDroppedFiles(const std::vector<std::string>& paths);
    void serviceImports();
    void drawClipTile(int index, const ImVec2& size);
    unsigned int clipThumbnailTexture(int clip, std::string* officialName = nullptr);
    std::filesystem::path customThumbPath(const std::string& clipName) const;
    bool hasCustomThumb(int clip) const;
    unsigned int customThumbTexture(int clip);
    void setCustomThumbFromTexture(int clip, unsigned int texture);
    void setCustomThumbFromImage(int clip, int imageClip);
    void resetCustomThumb(int clip);
    void drawThumbnailMenu(int clip, int row);
    void applyCellDefaults();
    void drawQuickClipSearch(Layer& layer, int row, int column);
    void revealClipFile(int clip);
    std::string clipThumbnailPng(int clip);
    bool clipThumbnailPixels(int clip, std::vector<std::uint8_t>& rgba, int& width, int& height);
    void loadLibraryMeta();
    void saveLibraryMeta();
    void drawLibraryPopups();
    void drawLibraryClips();
    void drawLibraryEffects();
    void drawLibraryAssets();
    void openCreator();
    void openCreatorWith(const std::string& clipName);
    bool creatorSave(bool copy, bool useAsClip);
    Composition shownComposition();
    void undoEdit();
    void followStep(const Composition& before);
    void keepOpenShow(const Composition& comp);
    std::string showHistoryChange(const Composition& before);
    void copySelection();
    void pasteSelection();
    void copyLayerAt(int layer);
    void drawLayerMenu(int layer);
    void drawLayerStrip(int row, float height);
    void drawCompositionStrip(float height);
    void drawLayerStripHeader(float width);
    void drawLayerStripOptions();
    void drawLayerStripMenu(int row);
    void drawCompositionStripMenu();
    void drawCompositionTransitionMenu();
    void registerLayerStripSettings();
    void learnTarget(const std::string& id);
    bool stripFader(const char* id, const char* letter, float* value, float low, float high, const ImVec2& size, const ImVec4& tint, float resetValue, const char* format, const char* tip, const std::string& learnId);
    editclip::Kind clipboardKind() const;
    void pasteLayerAt(int layer);
    void copyEffectSlot(const EffectSlot& slot);
    void pasteEffectInto(EffectSlot& slot);
    void reportPaste(const editclip::Pasted& pasted);
    void reportHistory(bool done, const char* doneText, const char* emptyText);
    void drawPerformancePage();
    void drawGpuDiagnostics();
    void drawFeedbackSettings();
    void drawSceneQualitySettings();
    void drawGraphSettings();
    void drawRoutingWindow();
    void drawFailoverWindow();
    void drawEventWindow();
    void updateKnobs(double dt);
    void drawDashboardWindow();
    void drawClipAudioWindow();
    void keepOutputListFresh();
    void drawExtraSoundOutputs();
    void drawMediaManagerWindow();
    void drawMediaMissing();
    void drawMediaDuplicates();
    void drawMediaCollect();
    void drawMediaFolders();
    void drawMediaBusy();
    void serviceMediaManager(double dt);
    void mediaLibraryChanged();
    void startMediaCheck();
    void drawCellBatchBar();
    void drawLibraryBatchBar();
    bool clipAudioFeedsAnalysis() const;
    void updateClipAudio();
    void drawKnobCurve(int knobIndex, size_t bindingIndex);
    void drawKnobTargetPick();
    void drawEventNode(size_t index, bool& changed);
    void drawEventCanvas(bool& changed);
    void drawEventTargetPick();
    void drawPixelMapWindow();
    void drawPixelFixture(PixelFixture& fixture, bool& changed);
    void drawPixelPreview(const PixelMapConfig& config);
    void drawPixelPersonalityPick(PixelFixture& fixture, bool& changed);
    void drawPixelPersonalities(bool& changed);
    void drawPixelPointEditor(PixelFixture& fixture, bool& changed);
    void drawPixelMultiEdit(bool& changed);
    void startFixtureLibraryLoad();
    void saveFixtureLibraryLater();
    void drawStageSimWindow();
    void drawStageToolWindow();
    void drawStageToolOverview();
    void drawStageToolStrip();
    void drawStageToolPatterns();
    void drawStageToolConnection();
    void drawStageToolProfiles();
    void closeStageTool();
    void applyToolProfile(const StageProfile& profile);
    void drawStageLayout(bool& changed);
    void rebuildStageScene(const OutputSet& outputs);
    void renderStageView(double now);
    bool exportStagePlan(const std::string& path);
    bool importStageLayout(const std::string& path);
    bool saveStagePicture(const std::string& path);
    bool loadStageVenue(const std::string& name, const std::string& file);
    void applySenderSources();
    bool senderRunning(int kind) const;
    void drawDiagnosticsBadge();
    void drawPluginsPage();
    void drawReportPage();
    void refreshReportLog(bool force);
    std::vector<std::pair<std::string, std::string>> reportFacts();
    std::string reportSystemLine();
    bool createProblemReport();
    void drawPluginFrameSlot(int slot);
    void drawPluginEffectRow(const PluginSourceDesc& source);
    void updatePlugins();
    void drawFrameRateLimit();
    void drawVideoSettings();
    void drawColorSettings();
    void drawFlowSettings();
    void drawPersonSettings();
    void drawDepthSettings();
    void drawPersonModelBox();
    void applyColorSettings();
    void drawConversionSettings();
    void drawFfmpegSection();
    void drawConversionCards();
    void initConversion();
    void shutdownConversion();
    void serviceConversion();
    void applyConvertSettings();
    void offerLibraryVideos(bool manual);
    void startFfmpegCheck();
    void startFfmpegInstall();
    void drawVideoMonitor();
    void drawPassProfiler();
    void redoEdit();
    void drawCreator();
    void drawQuitConfirm();
    void drawControlMonitor();
    bool holdQuit();
    bool handleOscNamed(const std::string& path, const std::vector<OscArgument>& arguments);
    void drawNodeEditor();
    void drawNodePanels(NodeEditorState& s);
    void drawNodeMonitor(NodeEditorState& s);
    void drawNodeExamples(NodeEditorState& s);
    void updateNodeValues(NodeEditorState& s);
    void openNodeEditor(const std::string& stem);
    void syncNodeEffects(const std::string& forceName = std::string(), bool withTransitions = true);
    void syncMixers(bool force = false);
    bool drawLayerBlendCombo(const char* id, Layer& layer);
    std::map<std::string, std::pair<long long, unsigned long long>> mixerStamps_;
    bool importNodeGraph(const std::string& path);
    void shutdownCreator();
    void restoreCreatorDoc(const SceneDoc& doc);
    bool creatorUnsaved() const;
    std::string creatorDocJson() const;
    void assignClipToSelectedCell(int clip);
    void drawSingleClickOption();
    void assignClipToFreeCell(int clip, int layer);
    void addEffectToLayer(int effect, int layer);
    void addEffectToMaster(int effect);
    void drawThemePicker();
    void drawAudioTab();
    void drawDeckBar();
    void drawSettingsWindow();
    void drawSettingsNavigation();
    void drawSettingsResults();
    void drawSettingsPagePicker();
    void drawSettingsHeader(int page);
    void drawSettingsPage(int page);
    void serviceSettingsTarget();
    void resetSettingsPage(int page);
    void drawGeneralPage();
    void drawLanguageSection();
    void drawAppearancePage();
    void drawAudioPage();
    void drawAudioMeterRow();
    void drawOutputPage();
    void drawPictureSection();
    void drawStreamPage();
    void drawVideoPage();
    void drawAboutPage();
    void drawMeasuredSection();
    void drawMemorySection();
    void drawParticleSection();
    void drawSceneSwitches();
    void drawUpdateSection();
    void drawRestartButton(const char* id, bool accent);
    void drawVersionSection();
    void drawControlPage();
    void drawStagePage();
    void drawSyncPage();
    void drawSyncClockSection();
    void drawSyncMidiSection();
    void drawSyncTimecodeSection();
    void drawSyncDjLinkSection();
    void drawSyncStageLinqSection();
    void drawSyncLinkSection();
    void drawSyncLinkBridge();
    void drawLinkBridgeConsent();
    void updateLinkBridge(double now);
    void shutdownLinkBridge();
    void startLinkBridgeInstall(const linkbridge::Package& package = linkbridge::Package());
    void openLinkBridgeConsent(const std::string& version, const linkbridge::Package& package);
    void selectLinkBridgeSource();
    void releaseLinkBridgeSource();
    bool installLinkBridgeAdapter(std::string& error);
    std::filesystem::path linkBridgeFolder() const;
    void drawSyncMixxxSection();
    void drawSyncPluginSection();
    void drawSyncTrackerStatus(const LinkTracker& tracker, SyncSource source);
    void drawSyncNetworkSection();
    void drawSyncCueSection();
    void updateSync(double dt);
    void updatePluginSync(SyncConfig& config, double now);
    void updateTimeline(double dt);
    void updateEvents(double dt);
    void updateDjShow(double dt);
    void drawDjShowWindow();
    void drawDjShowLive();
    void drawDjShowSets();
    void drawDjShowLog();
    void closeDjShow();
    void drawOfflineWindow();
    void drawOfflineNewJob();
    void drawOfflineQueue();
    void drawOfflineLive();
    void drawCollabWindow();
    void drawCollabSession();
    void drawCollabChanges();
    void drawCollabPeople();
    void drawCollabUsers();
    void drawCollabTunnelHost(double now);
    void drawCollabTunnelDownload();
    void updateTunnel(double now);
    void updatePixelMap(double dt);
    void drawTimeline();
    void drawManual();
    void drawCommunityPackages();
    void openGeneratorStudio(int tab, const std::string& name);
    void drawGeneratorStudio();
    void openShaderEditor(const std::string& fileName);
    void makeVisualTools();
    void drawVisualTools();
    void openTransitionWindow(int layer, int column);
    void drawTransitionChoices(const std::string& current, int layer, int column, const std::function<void(int)>& choose);
    void scanTransitions();
    void adoptTransitions(const TransitionScan& scan);
    void useTransition(const std::string& name, int layer, int column);
    void drawDeckTransitionCombo(const char* id);
    void drawShaderEditor();
    void buildShaderEditorTest();
    void drawGeneratorTextTab();
    void drawGeneratorParticleTab();
    void drawGeneratorClipInfo(const ClipDef& def, int clip);
    void openChainLibrary(int target);
    void drawChainLibrary();
    void drawChainButtons(EffectChain& slots);
    void drawPackInstall();
    void drawPackInstalled();
    void drawPackCreate();
    void drawPackProgress();
    void startPackCheck();
    void startPackJob(PackJobKind kind, const std::function<void(PackJobResult&, const show::ProgressFn&)>& body);
    void servicePackJob();
    void openCommunityPackages(int tab);
    void importCommunityPackage(const std::string& path);
    void afterPackChange();
    void drawShowPackages();
    void drawResoPort();
    void serviceResoPort();
    void openResoPort(const std::string& path);
    void startResoPortCheck();
    void startResoPortImport();
    void startResoPortReport(bool afterImport);
    void rebuildResoPortPreview();
    std::vector<bool> resoPortSelection(int& noRoom) const;
    void cancelResoPort();
    void restoreResoPort();
    void drawShowExport();
    void drawShowImport();
    void drawShowProgress();
    void buildShowPlan();
    void startShowCheck();
    void startShowJob(ShowJobKind kind, const std::function<void(ShowJobResult&, const show::ProgressFn&)>& body);
    void serviceShowJob();
    void openShowPackages(int tab);
    void importShowPackage(const std::string& path);
    void openManual(const std::string& target);
    void manualGo(size_t chapter, const std::string& section, bool remember);
    void drawManualContents(const Manual& m);
    void drawManualChapterList(const Manual& m, size_t first, size_t end);
    void drawTimelineToolbar();
    void drawTimelineSettings();
    void drawTimelineGridChoice(float width);
    void drawTimelineGridFields();
    void drawTimelineCanvas();
    void drawTimelineLibrary();
    void drawTimelineInspector();
    void drawTimelineTargetPicker();
    double timelinePosition() const;
    void timelineSeek(double seconds);
    void timelineSelectOnly(size_t track, std::uint32_t id);
    void timelineClearSelection();
    void timelineSelectAll();
    void timelineDeleteSelection();
    void timelineCopySelection();
    void timelinePaste(double at);
    void timelineDuplicateSelection();
    void timelineSplitSelection(double at);
    void timelineNudgeSelection(int steps);
    int timelineAddItem(TimelineItemKind kind, const std::string& name, double at, int track);
    void timelineFit(float width);
    void timelineUndo();
    void timelineRedo();
    void timelineBeginEdit();
    void timelineEndEdit();
    void drawOscSection();
    void drawApiSection();
    void drawNetworkAccessSection();
    void loadFromApi(const Composition& comp, const std::string& name);
    void drawOscOutSection();
    void drawMidiSection();
    void drawProfilesSection();
    void drawBindingsSection();
    void drawDmxInputSection();
    void drawKeyMapSection();
    void applyKeyBindings();
    void applyTargetAnimations();
    void drawAnimationsWindow();
    bool drawAnimationEditor(ParamAnimation& anim);
    bool animationsOpen_ = false;
    void drawAudioSource();
    void drawAudioInputs();
    unsigned audioInputMask() const;
    void drawAudioAutoGain();
    void drawAudioTracking();
    void drawAudioTempoOptions();
    void drawAudioDelay();
    void drawAudioEvents();
    void drawAudioInputChoices(int index);
    void drawAudioInputState(int index);
    void chooseAudioInput(int index, const std::string& id);
    void keepAudioListFresh(bool opened);
    std::string audioInputLabel(int index) const;
    void drawUpdateCard();
    void drawStatusBar();
    void openSettings(int page);
    void openSettingsAt(const SettingsHit& hit);
    std::string audioSourceLabel() const;
    void loadFactoryBank();
    void drawMonitorWindows();
    void applyPaletteCycles();
    void stopColumn(int column);
    bool pushCellsAside(int row, int column);
    void drawCellCountdown(ImDrawList* draw, const Layer& layer, int column, int clip, ImVec2 centre, float radius);
    bool duplicatePickedColumns();
    bool movePickedColumns(int direction);
    bool removePickedColumns();
    void switchDeckTo(int index);
    void fillDeckFromLook(int index, const Composition& look);
    void pickDeckTab(int index);
    void toggleDeckPreparing();
    void prepareDeckNumber(int index);
    void takeDeckOnAir();
    int deckToPrepare(int direction) const;
    void moveDeckTo(int from, int to);
    void insertDeckAt(int index);
    void drawPrepareBanner();
    void drawPreparedPreview();
    void drawPreparedHint();
    bool startLineUpEntry(int index);
    void nextDj();
    void previousDj();
    void finishLineUpStart();
    void updateLineUp(double dt);
    void settleLineUp();
    void serviceLineUpColors(double dt);
    LineUpShown lineUpShownFor(int index, bool withWaiting) const;
    LineUpFacts lineUpFacts();
    void checkLineUp(double now);
    const std::vector<LineUpIssue>& lineUpIssues(int index) const;
    bool lineUpDue(int index) const;
    void adoptLineUp(const LineUp& before, const LineUpProgress& progress);
    std::string lineUpIssueText(const LineUpIssue& issue) const;
    int playingDj() const;
    int upcomingDj() const;
    std::string playingDjName() const;
    PlanTiming planTiming(const std::string& mode) const;
    void drawLineUpWindow();
    void drawLineUpNow(float width);
    void drawLineUpList();
    void drawLineUpEntry();
    void drawLineUpPaste();
    void drawLineUpMenu();
    void drawPlanQuestion();
    bool drawPlanSettings(std::string& mode, const char* id);
    void saveLineUpFile();
    void loadLineUpFile(const std::string& path);
    void serviceCover(double dt);
    void toggleStillPicture();
    void toggleEmergencyPicture();
    void drawCoverButtons();
    void drawCoverSigns(bool menuBar);
    void drawCoverSettings();
    void drawStillInset(const ImVec2& min, const ImVec2& size);
    bool splitRecording();
    std::string recordFileNameNow(const RecordSettings& settings) const;
    std::string recordPathFor(const RecordSettings& settings) const;
    void serviceRecordParts();
    void drawRecordNaming();
    void serviceShowChange();
    void drawSimpleRules(bool& changed);
    void drawSimpleRuleAction(EventNode& node, bool& changed);
    void drawEventKind(EventNode& node, const char* label, bool& changed);
    bool drawEventTargetButton(const EventNode& node, float width);
    void drawWelcome();
    void drawRecovery();
    void restoreAutosave(const AutosaveEntry& entry);
    void restoreCreatorScene();
    void keepLatestAutosave();
    void autosaveTick(double dt);
    bool recoveryPending() const { return recoveryRequested_ || recoveryOpen_; }
    void drawGrade(ColorGrade& grade);
    void drawMods(std::array<AudioMod, kModSlots>& mods, bool master);
    void drawModulators(Modulators& modulators);
    void drawEffectRack(EffectChain& slots);
    char rackSaveName_[64] = {};
    int nodeControlsShown_ = 4;
    void dropEffectOnCell(int layer, int column, int effect, const char* preset = nullptr);
    bool loadEffectPreset(EffectSlot& slot, int effect, const std::string& preset);
    const std::vector<std::string>& cachedEffectPresets(const std::string& effectName);
    void drawColumnPilot(ColumnPilot& pilot, bool group);
    void drawScopedKnobs(KnobScope scope, int index);
    bool drawTransformFields(Transform& transform, const TransformFields& options);
    void drawTransformSection(Transform& transform, const char* title, const char* id, const TransformFields& options);
    void drawLearnButton(const char* id, const LearnList& list);
    int chainControlLayer(const EffectChain& slots) const;
    LearnList effectLearn(const EffectChain& slots, int slot) const;
    void drawSliceTarget(EffectSlot& slot);
    bool recallLook(int index, bool byHand);
    void stepLook(int direction, bool byHand);
    void blendLooks(float share);
    void settleLooks();
    void drawPictureSizeChoice(const char* id);
    bool setPictureSize(int width, int height);
    void setSliceEnabled(int output, int slice, bool on);
    bool sliceEnabled(int output, int slice) const;
    void requestVenue(int index);
    void serviceVenueRequest();
    bool setLayerText(int layer, const std::string& text);
    void drawTransformGizmo(const ImVec2& imageMin, const ImVec2& imageSize);
    void drawMixer();
    void drawGroups();
    void syncSlices();
    void followShapeChange();
    void followShowTargets(const ShapeChange& change);
    void drawDisplayInfo();
    void drawOutputOmt(OutputSpec& spec, int index);
    void drawOutputSpout(OutputSpec& spec, int index);
    void drawOutputControls();
    void serviceDisplayChanges();
    void serviceFrameWatch(double dt, bool rendered);
    void startFrameWatch();
    void stopFrameWatch();
    void drawWatchStatus();
    void handleGpuReset(const GpuResetReport& report);
    void drawOutputMapping(int index);
    void drawMappingCanvas(OutputSpec& spec, int index);
    void drawOutputSlices(OutputSpec& spec);
    void drawSliceLayouts(OutputSpec& spec);
    void pollSliceLayoutLibrary();
    void saveSliceLayoutsLater();
    void drawSpatialMapping(OutputSpec& spec, int index, OutputMapping& map);
    void drawSpatialSurfaces(SpatialMapping& spatial);
    void drawSpatialCalibration(int index, SpatialMapping& spatial);
    void drawSpatialOutputView(SpatialMapping& spatial);
    void drawSpatialTopView(SpatialMapping& spatial);
    void drawSliceMask(OutputMapping& map);
    void drawOutputColor(OutputSpec& spec, int index);
    void drawSliceColor(OutputMapping& map);
    void drawOutputNdi(OutputSpec& spec, int index);
    void drawMaskImage(SliceMask& mask);
    void drawOutputBudget();
    void drawVenueControls();
    void applyVenue(const std::array<OutputSpec, kMaxOutputs>& set);
    bool importDroppedVenue(const std::string& path);
    bool captureOutput(int index, OutputCapture& out);
    void drawSpoutControls();
    void drawNdiControls();
    void drawOmtControls();
    void updateLaser(double now);
    void drawLaserWindow();
    void updateStreamDeck(double now);
    float liveControlValue(ControlItem item, int index) const;
    void setLiveControl(ControlItem item, int index, float value);
    void serviceLiveControls(double dt);
    void seekTimelineCue(bool forward);
    void serviceBackground(double dt);
    void updateStage(double dt);
    void drawLightMaster();
    void drawStripSection();
    void drawStageInputSection();
    void drawRemoteInputsSection();
    void drawStreamDeckSection();
    void streamDeckInput(const streamdeck::InputEvent& event);
    void streamDeckPressTarget(const std::string& id, bool down, float value);
    std::vector<std::uint8_t> streamDeckKeyPicture(const streamdeck::Model& model, int key, std::uint64_t& signature);
    void drawRecordingPage();
    void drawRecordingTransport();
    void drawRecordingStatusBar();
    void drawStreamOutControls();
    void drawStreamOutStatusBar();
    void drawVideoIoStatus();
    void drawStreamService(bool running);
    void drawStreamTargets(const RecordStatus& status);
    void drawStreamPicture(bool running);
    void drawStreamSound(bool running);
    void drawStreamStatus(const RecordStatus& status);
    void persistStreamOut(bool addresses = false);
    void toggleStreamTarget(int slot, bool on);
    std::vector<StreamSoundChoice> streamSoundChoices() const;
    StereoSource* streamSoundSource(const std::string& id);
    void routeStreamSound();
    PictureFrom pictureFrom(const std::string& from) const;
    void pictureSizeFrom(const std::string& from, int& width, int& height) const;
    std::string pictureFromLabel(const std::string& from, const char* first) const;
    bool pictureFromCombo(const char* label, std::string& from, const char* first);
    bool outputPictureWanted(int index) const;
    void openWantedOutputs(double now);
    bool startStreamOut();
    void stopStreamOut();
    void serviceStreamOut();
    bool startRecording();
    void requestRecording();
    void stopRecording();
    void cancelRecording();
    void serviceRecording();
    void startRecordProbe();
    RecordSettings recordSettingsFromConfig() const;
    void drawSpoutInputControls(int slot);
    void drawLiveInputControls(const ClipDef& def);
    void drawStreamControls(int slot);
    void drawOmtInput(int slot);
    std::vector<std::string> omtSources_;
    double omtSourcesAt_ = -100.0;
    void serviceLiveBrowse();
    void loadComposition(const Composition& comp, const std::string& message);
    void saveCurrentPreset();
    void saveShow();
    void startShowSave(const std::string& name);
    void runShowSave();
    void serviceShowSave();
    void finishShowSave();
    void drawSaveShowPopup();
    void loadPresetByName(const std::string& name);
    void drawPresetPopups();
    void nameEmptyDeck(const std::string& path);
    void placeFolderDeck(const FolderImport& folder);
    void drawImportProgress();
    bool deckFocused() const;
    int nextColumnToPlay(int direction) const;
    void cutSelection();
    bool clearSelection();
    bool copyCells(bool announce);
    bool refuseHeldCell(const Layer& layer, int column);
    void swapDraggedCell(int layer, int column);
    void drawCellRename();
    void drawClipReplace();
    void replaceClipInCell(int layer, int column, int clip);
    void refreshUserPresets();
    void toast(const std::string& message);
    void warn(const std::string& message, const char* topic = "");
    void warningOver(const char* topic, const std::string& message);
    void keepNotice(const std::string& message, bool warning);
    void drawNoticeInMenuBar();
    void drawMessagesWindow();
    void ask(Question question);
    void drawQuestion();
    bool liveWorkRunning() const;
    std::string liveWorkText() const;
    void requestCloseOutputs();
    void requestUpdateRestart();
    void installUpdateWhenClosing();
    void requestCancelRecording();
    void openOutputWindow(bool fullscreen);
    void openOutputWindowsNormally();
    void updateAudio(double dt);
    void passClipSound();
    void setLanguageAndSave(Language language);
    void drawLanguageChoices();
    void openWelcome(bool firstRun);

    std::unique_ptr<PluginHost> plugins_;
    std::unique_ptr<hapjobs::Manager> convert_;
    std::unique_ptr<hapjobs::Manager> proxies_;
    struct MediaSyncJob {
        std::thread worker;
        std::atomic<bool> running{false};
        std::atomic<bool> cancel{false};
        std::atomic<unsigned long long> done{0};
        std::atomic<unsigned long long> total{0};
        std::atomic<int> filesDone{0};
        std::atomic<int> filesTotal{0};
        std::mutex mutex;
        std::string status;
        std::vector<std::pair<std::string, std::string>> fetched;
        bool collected = true;
    };
    MediaSyncJob mediaSync_;
    char mediaSyncKey_[96] = {};
    int mediaSyncPort_ = 9020;
    void drawMediaSyncSection();
    void startMediaSync();
    void serviceMediaSync();
    void stopMediaSync();
    std::atomic<bool> proxiesOn_{false};
    std::atomic<std::uint64_t> proxyToggles_{0};
    void drawProxySection();
    void applyProxySettings();
    std::future<ffmpeg_setup::Capabilities> ffmpegCheck_;
    ffmpeg_setup::Capabilities ffmpegCaps_;
    bool ffmpegCapsKnown_ = false;
    ffmpeg_setup::Installer ffmpegInstaller_;
    ffmpeg_setup::Package ffmpegPackage_;
    bool ffmpegPackageKnown_ = false;
    std::string ffmpegPackageReason_;
    bool ffmpegInstallSeen_ = false;
    bool ffmpegManualOpen_ = false;
    bool convertScanPending_ = false;
    double convertListRefresh_ = 0.0;
    std::string convertCacheText_;
    std::unique_ptr<PersonModelSetup> personModelSetup_;
    bool personModelConsent_ = false;
    struct ModelFileCheck {
        int status = 0;
        std::string problem;
    };
    BackgroundValue<ModelFileCheck> personModelCheck_;
    std::optional<std::chrono::steady_clock::time_point> frameFailureSaved_;
    BackgroundValue<ModelFileCheck> depthModelCheck_;
    NodeSignals nodeSignals_;
    Engine engine_;
    EngineControlHost controlHost_{engine_};
    ControlSystem control_{engine_.comp, controlHost_};
    OscSender oscOut_;
    StageOutput stage_;
    struct LiveRequest {
        ControlItem item = ControlItem::Playing;
        int index = 0;
        float value = 0.0f;
    };
    std::vector<LiveRequest> liveRequests_;
    std::array<bool, 2> tempoNudge_{};
    std::array<double, 2> tempoNudgeTime_{};
    bool timelinePlayPending_ = false;
    bool lightBlackout_ = false;
    LineUpRun lineUpRun_;
    LineUpWindow lineUpWindow_;
    ScheduleRun scheduleRun_;
    ShowChange showChange_;
    CoverRun coverRun_;
    PrepareUi prepareUi_;
    bool coverDirty_ = false;
    bool remoteInputsDirty_ = false;
    SyncSystem sync_;
    NetSyncSystem netSync_{engine_, control_, sync_};
    FailoverSystem failover_{engine_, netSync_};
    char netHostText_[80] = {};
    char netNameText_[64] = {};
    char netKeyText_[96] = {};
    bool netTextsReady_ = false;
    TimelineSystem timeline_;
    EventSystem events_{control_, timeline_};
    EventGraph eventEdit_;
    EventGraph eventBefore_;
    History<EventGraph> eventHistory_;
    CanvasState eventCanvas_;
    bool eventCanvasView_ = false;
    bool eventGesture_ = false;
    bool eventRecorded_ = false;
    bool eventPasteReady_ = false;
    double eventPasteCheck_ = -1.0e9;
    std::string eventCanvasStatus_;
    double eventCanvasStatusUntil_ = 0.0;
    bool eventsOpen_ = false;
    bool eventsExpandAll_ = false;
    int eventPickNode_ = 0;
    bool eventPickRequest_ = false;
    char languageSearch_[64] = {};
    char eventFilter_[64] = {};
    KnobRunner knobs_;
    bool dashboardOpen_ = false;
    bool notesOpen_ = false;
    bool clipClockOpen_ = false;
    bool bigTimecodeOpen_ = false;
    bool sharedPlayheadOpen_ = false;
    void drawSharedPlayheadWindow();
    bool scheduleOpen_ = false;
    bool scopesOpen_ = false;
    bool multiviewOpen_ = false;
    bool qrOpen_ = false;
    char qrText_[1001] = {};
    int qrSize_ = 1024;
    bool qrInverted_ = false;
    unsigned int qrTexture_ = 0;
    std::string qrShown_;
    std::string qrMessage_;
    void drawQrWindow();
    void drawMultiviewWindow();
    bool liveDrawOpen_ = false;
    std::vector<DrawStroke> drawStrokes_;
    bool drawing_ = false;
    bool drawChanged_ = false;
    bool drawBaseDirty_ = true;
    float drawColor_[3] = {1.0f, 1.0f, 1.0f};
    float drawWidth_ = 0.012f;
    float drawFade_ = 0.0f;
    unsigned int drawTexture_ = 0;
    int drawTexW_ = 0;
    int drawTexH_ = 0;
    double drawLastRaster_ = 0.0;
    std::vector<unsigned char> drawBase_;
    std::vector<unsigned char> drawPixels_;
    void drawLiveDrawingWindow();
    void serviceLiveDrawing();
    int scopesSource_ = -1;
    int scopesFrame_ = 0;
    unsigned int scopesFbo_ = 0;
    unsigned int scopesReadFbo_ = 0;
    unsigned int scopesTexture_ = 0;
    std::vector<unsigned char> scopesPixels_;
    ReadbackRing scopesReadback_;
    ScopeData scopes_;
    void drawScopesWindow();
    void releaseScopes();
    void drawScheduleWindow();
    void drawLfoSteps(Lfo& lfo, double beat);
    void drawControlPageSwitch(bool keys);
    bool drawBindingPage(int& page);
    void serviceSchedule();
    void servicePlannedStarts();
    void startPlannedColumn(const PlannedColumn& row);
    int scheduleLastColumn_ = -1;
    int scheduleLastDeck_ = -1;
    PlannedColumn scheduleStart_{-1, 0, -1};
    double scheduleStartUntil_ = 0.0;
    std::array<std::array<double, kColumnCount>, kDeckCount> scheduleStarted_ = [] {
        std::array<std::array<double, kColumnCount>, kDeckCount> none{};
        for (std::array<double, kColumnCount>& deck : none) {
            deck.fill(-1.0);
        }
        return none;
    }();
    std::deque<std::string> recentClips_;
    std::array<int, kLayerCount> recentSeen_ = [] {
        std::array<int, kLayerCount> none{};
        none.fill(-1);
        return none;
    }();
    void trackRecentClips();
    void armCrashRestart();
    int restartCount_ = 0;
    double crashFreeSeconds_ = 0.0;
    void pollGamepads();
    void serviceTwitch();
    void drawTwitchSection();
    TwitchChat twitch_;
    std::map<std::string, double> twitchLast_;
    int twitchPickRow_ = -1;
    char twitchPickFilter_[64] = {};
    std::vector<std::string> twitchRecent_;
    std::string gamepadStatus_;
    std::array<std::array<int, 24>, 4> gamepadLast_ = [] {
        std::array<std::array<int, 24>, 4> none{};
        for (auto& pad : none) {
            pad.fill(-1);
        }
        return none;
    }();
    void drawFindInDecksWindow();
    bool findInDecksOpen_ = false;
    char findInDecksQuery_[96] = {};
    struct ThumbPixels {
        std::vector<std::uint8_t> rgba;
        int width = 0;
        int height = 0;
        double readAt = 0.0;
    };
    std::map<unsigned int, ThumbPixels> thumbPixels_;
    OutputPictures pictures_;
    FolderWatch folderWatch_;
    int libraryWatchId_ = -1;
    int mediaWatchId_ = -1;
    bool mediaWatchPrimed_ = false;
    bool awake_ = false;
    media::Place findInDecksPick_{-1, -1, -1};
    bool rescanQuiet_ = false;
    bool levelMeterOpen_ = false;
    std::array<float, 4> levelPeaks_{};
    std::array<float, 4> levelPeakTimes_{};
    bool undoStepsOpen_ = false;
    int undoStepsWanted_ = 0;
    bool preShowOpen_ = false;
    bool paletteRequest_ = false;
    char paletteQuery_[96] = {};
    int paletteSelection_ = 0;
    bool uiLocked_ = false;
    bool uiLockSetupOpen_ = false;
    std::string uiLockPin_;
    char uiLockPinInput_[16] = {};
    double uiLockWrongAt_ = -1.0;
    bool clipClockRemaining_ = true;
    int clipClockLayer_ = -1;
    std::string snapshotName_;
    int snapshotLayer_ = 0;
    int snapshotColumn_ = -1;
    double identifyOutputsUntil_ = 0.0;
    char effectRenameBuffer_[64] = {};
    int quickSearchLayer_ = -1;
    int quickSearchColumn_ = -1;
    char quickSearchText_[96] = {};
    bool placeIsRecording_ = false;
    bool recordArmed_ = false;
    std::uint64_t recordTriggerSum_ = 0;
    struct RecordWatch {
        int column = -2;
        double position = 0.0;
        bool done = false;
    };
    std::array<RecordWatch, kLayerCount> recordWatch_{};
    std::uint64_t triggerSum() const;
    bool recordClipsDone();
    bool layerNothingPlays() const;
    double recordArmBeat_ = 0.0;
    double recordStopBeat_ = -1.0;
    bool clipAudioOpen_ = false;
    bool mediaManagerOpen_ = false;
    bool beatLoopCatchUp_ = true;
    MediaManagerSystem mediaManager_;
    struct MediaManagerUi {
        int tab = 0;
        char relinkFile[1024] = {};
        char searchFolder[1024] = {};
        char collectFolder[1024] = {};
        char externalFolder[1024] = {};
        int selected = -1;
        std::optional<MediaScanResult> scan;
        std::vector<char> picked;
        std::optional<media::DuplicateScan> duplicates;
        std::vector<int> keep;
        std::optional<media::CollectPlan> plan;
        std::optional<media::CollectResult> collected;
        std::string message;
        std::string folderMessage;
        double presenceTimer = 0.0;
        double presenceEvery = 10.0;
        bool externalsStarted = false;
        bool requestTab = false;
    } mediaUi_;
    media::CellSelection cellSelection_;
    int deckFocusFrame_ = -10;
    media::Cell renameCell_{-1, -1};
    char cellName_[kMaxCellLabel + 1] = {};
    bool renameCellRequested_ = false;
    media::Cell replaceCell_{-1, -1};
    char replaceQuery_[96] = {};
    bool replaceCellRequested_ = false;
    std::set<int> librarySelection_;
    int libraryAnchor_ = -1;
    std::vector<int> libraryShown_;
    int libraryTotal_ = 0;
    std::string libraryShownKey_;
    double libraryShownAt_ = -1.0;
    void refreshLibraryShown(const std::vector<ClipDef>& library);
    char libraryBatchTag_[32] = {};
    struct CellBatchUi {
        int layer = 0;
        int column = 0;
        bool duplicate = false;
        media::CellPatch patch;
        std::string message;
    } cellBatch_;
    double clipAudioDevicesAt_ = 0.0;
    OutputScanner outputScanner_;
    std::vector<OutputDevice> clipAudioDevices_;
    std::string clipAudioChannelsOf_ = "-";
    int clipAudioChannels_ = 0;
    ClipAudioSystem clipAudio_;
    bool dashboardExpandAll_ = false;
    int dashboardPage_ = 0;
    bool dashboardUsedOnly_ = false;
    int knobPick_ = 0;
    bool knobPickRequest_ = false;
    char knobFilter_[64] = {};
    int knobCurveKnob_ = -1;
    int knobCurveBinding_ = -1;
    int knobCurveSelected_ = 0;
    double knobCostMicros_ = 0.0;
    size_t knobCostBindings_ = 0;
    int knobCurveDrag_ = -1;
    PixelSystem pixels_;
    PixelSampler pixelSampler_;
    PixelMapConfig pixelEdit_;
    bool pixelsOpen_ = false;
    DjShowSystem djShow_{control_};
    DjShowUi djUi_;
    bool djShowOpen_ = false;
    OfflineSystem offline_{engine_};
    bool offlineOpen_ = false;
    bool offlineShowQueue_ = false;
    CollabSystem collab_{engine_, sync_};
    bool collabOpen_ = false;
    char collabAddress_[96] = "127.0.0.1";
    char collabInvite_[256] = {};
    char collabNewName_[48] = {};
    int collabNewRole_ = 1;
    bool collabTakeShared_ = true;
    std::string collabMessage_;
    std::string collabShownInvite_;
    std::string collabShownFor_;
    std::string collabImportText_;
    TunnelSystem tunnel_;
    bool tunnelConsent_ = false;
    std::string tunnelMessage_;
    offline::JobSpec offlineDraft_;
    char offlineName_[96] = "Offline render";
    char offlineFolder_[512] = {};
    char offlineAudioPath_[512] = {};
    int offlineProfile_ = 0;
    int offlineSizeChoice_ = 1;
    int offlineWidth_ = 1920;
    int offlineHeight_ = 1080;
    int offlineFps_ = 30;
    int offlineQuality_ = 70;
    double offlineStart_ = 0.0;
    double offlineLength_ = 10.0;
    int offlineAudioMode_ = 0;
    int offlineWarmup_ = 0;
    bool offlineAlpha_ = false;
    bool offlineClipSound_ = false;
    bool offlineSoundKnown_ = false;
    bool offlineStrip_ = false;
    std::vector<std::uint8_t> offlineGrid_;
    bool offlineTimeline_ = true;
    bool offlineTimecode_ = false;
    bool offlineAllowMissing_ = false;
    std::string offlineMessage_;
    uint32_t offlineSelected_ = 0;
    StageToolUi stageTool_;
    bool stageToolOpen_ = false;
    StageSimStore stageStore_;
    StageSimView stageView_;
    StageSimConfig stageEdit_;
    StageScene stageScene_;
    StageCoverage stageCoverage_;
    bool stageCoverageValid_ = false;
    bool stageSceneValid_ = false;
    bool stageOpen_ = false;
    bool stageViewFailed_ = false;
    int stageFailedSize_ = -1;
    int stageSource_ = 0;
    OutputSet stageVenue_;
    std::string stageVenueName_;
    OutputSet stageSnapshotOutputs_;
    PixelMapConfig stageSnapshotPixels_;
    StageSimConfig stageSnapshotConfig_;
    std::vector<StageViewChoice> stageChoices_;
    int stageChoice_ = 0;
    bool stageLocked_ = false;
    SpatialDevice stageLockedDevice_;
    SpatialDevice stageDevice_;
    StageOrbit stageOrbit_;
    StagePicture stagePatternApplied_ = StagePicture::Program;
    double stageLastRender_ = 0.0;
    std::vector<std::uint8_t> stageLed_;
    char stagePlanPath_[512] = {};
    char stagePicturePath_[512] = {};
    char stageViewName_[48] = {};
    int stageVenuePick_ = -1;
    int pixelSelected_ = 0;
    std::vector<int> pixelPicked_;
    std::vector<int> pixelPointsPicked_;
    int pixelGridChoice_ = 0;
    bool pixelPointDrag_ = false;
    bool pixelPointBox_ = false;
    ImVec2 pixelPointStart_{0.0f, 0.0f};
    std::vector<PixelPoint> pixelPointOrigin_;
    PixelMultiEdit pixelMulti_;
    int pixelMultiGroup_ = 0;
    int pixelRepatchUniverse_ = 0;
    int pixelAlignChoice_ = 0;
    struct FixtureLibraryLoad {
        std::vector<Personality> list;
        int skipped = 0;
        bool damaged = false;
        bool found = false;
    };
    std::vector<Personality> fixtureLibrary_;
    std::future<FixtureLibraryLoad> fixtureLibraryLoad_;
    std::future<bool> fixtureLibrarySave_;
    bool fixtureLibraryStarted_ = false;
    bool fixtureLibraryReady_ = false;
    bool fixtureLibraryDamaged_ = false;
    int fixtureLibrarySkipped_ = 0;
    bool personalityEditing_ = false;
    std::string personalityOriginal_;
    Personality personalityDraft_;
    bool personalityToLibrary_ = false;
    std::string personalityMessage_;
    int pixelRingCount_ = 48;
    int pixelTestChoice_ = 0;
    TimelineView timelineView_;
    AudioPeakCache audioPeaks_;
    TimelineBlocks timelineBlocks_{engine_};
    bool timelineOpen_ = false;
    bool timelineFocus_ = false;
    bool timelineHasFocus_ = false;
    bool timelineWasOn_ = false;
    int timelineDockRequest_ = 0;
    ImGuiID rootDock_ = 0;
    bool manualOpen_ = false;
    ShowDialog showDialog_;
    ResoPortDialog resoPort_;
    PackDialog packDialog_;
    GeneratorDialog generatorDialog_;
    ShaderEditorDialog shaderEditor_;
    ShaderEditorUiTest shaderEditorTest_;
    ShaderEditorUiTest interfaceTest_;
    bool blackoutBefore_ = false;
    bool shortcutsNewerKept_ = false;
    std::vector<ImGuiID> navSeen_;
    ImVec2 zoomMouse_{0.0f, 0.0f};
    ImVec2 zoomPoint_{0.0f, 0.0f};
    ChainDialog chainDialog_;
    bool manualFocus_ = false;
    ManualView manualView_;
    int ltcDeviceListedFrame_ = -1;
    char cueTimeBuffer_[24] = {};
    int cueTargetPick_ = -1;
    int cueEditRow_ = -1;
    char cueFilter_[64] = {};
    bool stageDirty_ = false;
    double shaderPoll_ = 0.0;
    Settings settings_;
    Updater updater_;
    OutputManager outputs_;
    GpuHealth gpuHealth_;
    FrameGuard frameGuard_;
    MemoryWatch memoryWatch_;
    unsigned long long memoryTotalBytes_ = 0;
    double memoryTimer_ = 0.0;
    double stallNoticeAt_ = -100.0;
    bool frameWatchFailed_ = false;
    ApiSystem api_{engine_, control_, outputs_, [this](const Composition& comp, const std::string& name) { loadFromApi(comp, name); }};
    AudioHub audioHub_;
    AudioSystem& audio_ = audioHub_.input(0);
    SpoutOutput spout_;
    NdiOutput ndi_;
    OmtOutput omt_;
    LaserOutput laserOut_;
    EtherDreamFinder laserFinder_;
    HeliosFinder laserHelios_;
    PixelSampler laserSampler_;
    laser::Frame laserPreview_;
    std::vector<laser::Frame> laserRecording_;
    std::string laserMessage_;
    double laserFrameAt_ = 0.0;
    double laserRecordUntil_ = 0.0;
    bool laserOpen_ = false;
    bool laserArmed_ = false;
    StreamDeckSystem streamDeck_;
    int streamDeckPage_ = 0;
    double streamDeckDrawAt_ = 0.0;
    const streamdeck::Model* streamDeckModel_ = nullptr;
    std::array<std::uint64_t, kStreamDeckMaxKeys> streamDeckKeySig_{};
    std::unique_ptr<text::FontFace> streamDeckFont_;
    bool streamDeckFontTried_ = false;
    std::vector<streamdeck::InputEvent> streamDeckEvents_;
    char omtName_[64] = {};
    SdiOutput sdi_;
    SdiDevices sdiDevices_;
    BackgroundValue<SdiStatus> sdiStatus_;
    BackgroundValue<SdiDevices> sdiLookup_;
    bool sdiLooking_ = false;
    bool sdiListed_ = false;
    int sdiDevice_ = -1;
    int sdiMode_ = 3;
    std::string sdiError_;
    SdiOutput webcam_;
    char webcamDevice_[128] = "/dev/video10";
    int webcamMode_ = 2;
    std::string webcamError_;
    void drawWebcamOutput();
    Recorder recorder_;
    Recorder streamOut_;
    GLFWwindow* window_ = nullptr;
    std::string iniPath_;
    int tabFocusFrames_ = 0;
    bool startFocusTrigger_ = false;
    bool needsLayout_ = false;
    shortcuts::Table shortcuts_;
    std::string shortcutsPath_;
    int shortcutCapture_ = -1;
    int keyboardScope_ = -1;
    char effectPresetName_[48] = {};
    char animPresetName_[48] = {};
    std::string effectPresetMessage_;
    float crossfaderReturn_ = -1.0f;
    float crossfaderBack_ = -1.0f;
    int keyboardMods_ = 0;
    std::string shortcutMessage_;
    std::string shortcutPresetFolder_;
    char shortcutPresetNameBuf_[64] = {};
    std::string shortcutPresetPick_ = "builtin:default";
    std::string shortcutPresetMessage_;
    bool shortcutPresetMessageBad_ = false;
    bool shortcutPresetConfirmRemove_ = false;
    bool shortcutPresetsStale_ = true;
    std::vector<std::string> shortcutPresets_;
    media::Cell dragCell_{-1, -1};
    mutable double clipboardKindTime_ = -1.0;
    mutable unsigned long clipboardChange_ = 0;
    mutable editclip::Kind clipboardKindCached_ = editclip::Kind::None;
    std::vector<workspace::Entry> workspaces_;
    bool workspacesStale_ = true;
    char workspaceName_[64] = {};
    std::string workspaceMessage_;
    std::string pendingWorkspace_;
    int recoveryFlags_ = 0;
    std::string settingsNewerSaved_;
    std::string settingsNewerBackup_;
    std::string keptLayoutFrom_;
    std::string workspaceDeleteArmed_;
    char workspaceImportPath_[1024] = {};
    char workspaceExportFolder_[1024] = {};
    float dpiScale_ = 1.0f;
    float appliedSizeScale_ = 0.0f;
    bool appliedHighContrast_ = false;
    std::string appliedTheme_;
    bool appliedKeyboardNav_ = false;
    bool keyboardNavSeen_ = false;
    bool workspacePopupOpen_ = false;
    std::set<std::string> hiddenWindows_;
    float dpiOverride_ = 0.0f;
    bool fontCheckPending_ = false;
    bool scriptTried_[kFontScriptCount] = {};
    bool wantsSansFont() const;
    bool rescanModels_ = false;
    bool assetsDirty_ = true;
    std::vector<AssetFile> assetModels_;
    std::vector<AssetFile> assetTextures_;
    std::vector<AssetFile> assetPacks_;
    std::vector<AssetFile> assetMedia_;
    std::vector<std::string> pendingImports_;
    ImportJob importJob_;
    std::unique_ptr<CreatorState> creator_;
    std::unique_ptr<NodeEditorState> nodes_;
    bool nodesOpen_ = false;
    bool routingOpen_ = false;
    int keyLearn_ = -1;
    WavWriter soundRecorder_;
    AudioSplit recordSplit_{nullptr, nullptr};
    KeyMapper keyMapper_;
    bool mixMonitor_ = false;
    bool transformLinkScale_ = true;
    struct TransformGizmo {
        int mode = 0;
        int op = 0;
        Transform start;
        std::array<float, 2> press{};
    } gizmo_;
    std::array<OutputSpec, kMaxOutputs> sliceSource_{};
    ShapeWatch shapeWatch_;
    int selectedWarp_ = -1;
    int draggedWarpHandle_ = -1;
    bool sliceSourceSet_ = false;
    bool failoverOpen_ = false;
    bool failoverConfirm_ = false;
    double snapshotAt_ = -1.0;
    bool nodesFocus_ = false;
    bool nodesHasFocus_ = false;
    bool creatorOpen_ = false;
    bool creatorFocus_ = false;
    bool creatorHasFocus_ = false;
    EditHistory history_;
    double historyWait_ = 0.0;
    bool historyInteracting_ = false;
    FrameStats perfFrame_{240};
    FrameStats perfCpu_{240};
    FrameStats perfGpu_{240};
    FrameSummary perfFrameSummary_;
    FrameSummary perfCpuSummary_;
    FrameSummary perfGpuSummary_;
    std::unique_ptr<gpudiag::Monitor> diagMonitor_ = std::make_unique<gpudiag::Monitor>();
    std::future<HardwareProbeReport> hardwareProbe_;
    std::future<void> gpuListLoad_;
    HardwareProbeReport hardwareReport_;
    std::string colorApplied_;
    CubeLut colorLut_;
    std::string colorLutError_;
    std::vector<std::string> colorLutFiles_;
    bool hasHardwareReport_ = false;
    double perfRefresh_ = 0.0;
    bool restart_ = false;
    bool quitAsk_ = false;
    bool monitorOpen_ = false;
    bool hoverHelpOpen_ = false;
    bool hoverHelpOnly_ = false;
    void drawHoverHelp();
    bool monitorPaused_ = false;
    int monitorTab_ = 0;
    char monitorFilter_[64] = {};
    bool quitConfirmed_ = false;
    int selectedLayer_ = 0;
    LayerStripState layerStrip_;
    friend struct TransitionWindow;
    friend struct LookWindow;
    friend struct SliceView;
    friend struct PictureSizeForm;
    std::shared_ptr<TransitionWindow> transitionWindow_;
    std::shared_ptr<LookWindow> lookWindow_;
    std::shared_ptr<SliceView> sliceView_;
    std::shared_ptr<PictureSizeForm> pictureSizeForm_;
    BackgroundValue<std::shared_ptr<TransitionNews>> transitionNews_;
    std::shared_ptr<TransitionNews> adoptedTransitions_;
    double transitionScanAt_ = -1.0;
    LookPlayer looks_;
    float lookBlend_ = 0.0f;
    bool automating_ = false;
    int selectedColumn_ = 0;
    std::array<bool, kColumnCount> columnPicked_{};
    std::vector<std::string> networkCards_;
    double hardwareWall_ = -1.0;
    std::array<float, 8> groupSoundLevels_{};
    bool gpuPreferenceRead_ = false;
    std::string reportLogText_;
    std::vector<std::string> reportProblems_;
    std::vector<std::pair<std::string, std::string>> reportFactsCache_;
    int reportErrors_ = 0;
    int reportWarnings_ = 0;
    double reportLogReadAt_ = -1.0;
    char reportNote_[1024] = {};
    std::string reportPath_;
    std::string reportText_;
    std::string reportError_;
    bool gpuPreferenceHigh_ = false;
    double hardwareCpuSeconds_ = 0.0;
    float hardwareCpu_ = 0.0f;
    double hardwareRam_ = 0.0;
    int pianoLayer_ = -1;
    int pianoColumn_ = -1;
    int libraryMode_ = 0;
    bool effectFavOnly_ = false;
    char columnName_[48] = {};
    char columnPlan_[8] = {};
    char cellNote_[401] = {};
    char savedName_[81] = {};
    int slideshowBeats_ = 8;
    char clipListName_[64] = {};
    bool clipListEditOpen_ = false;
    std::string clipListEditName_;
    cliplist::Doc clipListEdit_;
    void makeClipList(cliplist::Mode mode, const std::string& name, const std::vector<int>& clips);
    void openClipListEditor(const ClipDef& def);
    void drawClipListEditor();
    float slideshowFade_ = 1.0f;
    bool clipTimeRemaining_ = false;
    int rangeDrag_ = 0;
    double rangeGrab_ = 0.0;
    std::set<std::string> effectPresetsOpen_;
    std::map<std::string, std::vector<std::string>> effectPresetCache_;
    double effectPresetCacheAt_ = -100.0;
    int libraryKind_ = 0;
    int selectedLibraryClip_ = -1;
    int selectedLibraryEffect_ = -1;
    char libraryFilter_[64] = {};
    LibraryMeta libraryMeta_;
    int libraryPopup_ = 0;
    int libraryPopupClip_ = -1;
    bool replaceKeepPlayback_ = true;
    char replaceFilter_[64] = {};
    char tagInput_[40] = {};
    char profileName_[64] = {};
    std::string profileMessage_;
    bool profileMessageGood_ = true;
    char effectPickFilter_[64] = {};
    struct EffectComboProbe {
        ImGuiID id = 0;
        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
    };
    EffectComboProbe effectComboProbe_;
    struct EffectListWidth {
        size_t count = 0;
        size_t characters = 0;
        float fontSize = 0.0f;
        const void* font = nullptr;
        float widest = 0.0f;
    };
    EffectListWidth effectListWidth_;
    int focusTab_ = -1;
    int focusTabAge_ = 0;
    int selectedOutput_ = 0;
    int outputTabForce_ = 0;
    std::array<OutputSpec, kMaxOutputs> savedOutputs_ = defaultOutputs();
    int gridColumns_ = 2;
    int gridRows_ = 1;
    float gridOverlap_ = 0.1f;
    int draggedPoint_ = -1;
    int draggedWarp_ = -1;
    int draggedMask_ = -1;
    int draggedHandle_ = -1;
    float snapGrid_ = 0.0f;
    bool snapToSlices_ = true;
    struct BatchJob {
        std::string source;
        int state = 0;
        std::string message;
        convertpreset::Preset preset;
        int sequenceStart = -1;
    };
    convertpreset::Preset currentBatchPreset() const;
    void addBatchSource(const std::string& path, int& added);
    std::vector<convertpreset::Preset> batchPresets_;
    bool batchPresetsLoaded_ = false;
    int batchFolderMode_ = 0;
    char batchPattern_[128] = "{name}_hap";
    char batchPresetName_[64] = {};
    float batchSequenceFps_ = 25.0f;
    bool batchOpen_ = false;
    std::vector<BatchJob> batchJobs_;
    char batchAdd_[1024] = {};
    char batchFolder_[1024] = {};
    int batchPreset_ = 0;
    int batchWidth_ = 1920;
    int batchHeight_ = 1080;
    int batchFit_ = 1;
    int batchFormat_ = 0;
    float batchTrimIn_ = 0.0f;
    float batchTrimOut_ = 0.0f;
    std::future<hapconv::Result> batchFuture_;
    std::shared_ptr<std::atomic<int>> batchDone_ = std::make_shared<std::atomic<int>>(0);
    std::shared_ptr<std::atomic<int>> batchTotal_ = std::make_shared<std::atomic<int>>(0);
    std::shared_ptr<std::atomic<bool>> batchStop_ = std::make_shared<std::atomic<bool>>(false);
    int batchRunning_ = -1;
    void drawBatchConverter();
    std::map<std::string, std::future<std::string>> picks_;
    bool browseButton(const char* id, char* buffer, size_t size, platform::PickKind kind, const char* filterName, const char* patterns);
    bool drawFolderList(const char* id, std::vector<std::string>& folders, char* buffer, size_t size);
    char pluginFolderInput_[1024] = {};
    char favoriteFolderInput_[1024] = {};
    std::string favoriteOpen_;
    std::string assetPicked_;
    std::vector<std::string> favoriteFiles_;
    std::vector<float> clipTap_;
    double audioListAt_ = 0.0;
    mdns::Responder oscAnnounce_;
    mdns::Responder oscQueryAnnounce_;
    OscQueryServer oscQuery_;
    int oscQueryRunningPort_ = 0;
    bool oscQueryRunningRemote_ = false;
    std::string oscQueryError_;
    void updateOscQuery(double dt);
    int oscAnnouncedPort_ = 0;
    std::string oscAnnounceError_;
    void updateOscAnnounce(double dt);
    unsigned int guideTexture_ = 0;
    std::string guideLoaded_;
    std::string guideError_;
    std::string guidePending_;
    std::future<std::pair<SceneImage, std::string>> guideJob_;
    char guideInput_[512] = {};
    std::vector<PixelMapConfig> pixelUndo_;
    std::vector<PixelMapConfig> pixelRedo_;
    std::vector<std::array<OutputSpec, kMaxOutputs>> outputUndo_;
    std::vector<std::array<OutputSpec, kMaxOutputs>> outputRedo_;
    std::array<OutputSpec, kMaxOutputs> outputStable_{};
    bool outputStableSet_ = false;
    bool outputEditorFocused_ = false;
    int outputFocusFrame_ = -10;
    void trackOutputUndo(bool focused);
    int sliceGridColumns_ = 2;
    int sliceGridRows_ = 2;
    unsigned int guideTextureFor(const std::string& path);
    std::vector<int> maskSelection_;
    bool lassoActive_ = false;
    Vec2f lassoStart_;
    Vec2f lassoEnd_;
    Vec2f groupDragFrom_;
    std::vector<Vec2f> maskStroke_;
    char maskImagePath_[512] = {};
    char ndiOutputName_[64] = {};
    int ndiOutputNameFor_ = -1;
    int selectedSlice_ = 0;
    struct SliceLayoutLoad {
        std::vector<SliceLayout> list;
        int skipped = 0;
        bool damaged = false;
    };
    std::vector<SliceLayout> sliceLayouts_;
    std::future<SliceLayoutLoad> sliceLayoutLoad_;
    std::future<bool> sliceLayoutSave_;
    bool sliceLayoutStarted_ = false;
    bool sliceLayoutReady_ = false;
    bool sliceLayoutDamaged_ = false;
    int sliceLayoutSkipped_ = 0;
    int sliceLayoutPick_ = 0;
    char sliceLayoutName_[kSliceLayoutMaxName + 1] = {};
    std::string sliceLayoutMessage_;
    int canvasMode_ = 0;
    int spatialOwner_ = -1;
    int spatialSurface_ = 0;
    int spatialPoint_ = 0;
    int spatialDrag_ = -1;
    bool spatialSolveFov_ = false;
    bool spatialHasResult_ = false;
    bool spatialCanUndo_ = false;
    bool spatialMeshValid_ = false;
    CalibrationResult spatialResult_;
    SpatialDevice spatialBefore_;
    OutputMapping spatialMeshKey_;
    SpatialMesh spatialMesh_;
    std::vector<std::string> venueList_;
    bool venueListDirty_ = true;
    struct VenueLoad {
        int request = 0;
        std::string name;
        std::array<OutputSpec, kMaxOutputs> set;
        bool missing = false;
        std::string error;
    };
    BackgroundValue<std::shared_ptr<const VenueLoad>> venueLoad_;
    int venueRequest_ = 0;
    int venueWanted_ = -1;
    int venueTaken_ = 0;
    int selectedVenue_ = -1;
    char venueName_[64] = {};
    char venuePath_[512] = {};
    bool mappingFollowsTexture_ = true;
    char presetName_[64] = {};
    char spoutName_[64] = {};
    bool ndiBrowsing_ = false;
    double ndiBrowseTouch_ = 0.0;
    std::vector<CameraDevice> cameraList_;
    std::array<std::array<char, 1100>, kLiveInputSlots> streamText_{};
    std::array<bool, kLiveInputSlots> streamTyping_{};
    std::array<std::string, kLiveInputSlots> streamProblem_;
    double cameraListedAt_ = -1.0e9;
    char ndiName_[64] = {};
    std::future<RecordCapabilities> recordProbe_;
    RecordCapabilities recordCaps_;
    bool recordCapsKnown_ = false;
    char recordFolder_[512] = {};
    std::string recordLastPath_;
    bool recordStarting_ = false;
    std::string recordLastNote_;
    bool recordLastFailed_ = false;
    int recordSizeChoice_ = -1;
    StreamOutUi streamUi_;
    int recordCustomWidth_ = 1920;
    int recordCustomHeight_ = 1080;
    char oscOutFilter_[64] = {};
    int oscOutPick_ = -1;
    std::string selectedUserPreset_;
    std::string loadedShow_;
    struct OpenShow {
        std::string file;
        std::shared_ptr<const Composition> rest;
    };
    std::map<std::uint32_t, OpenShow> openShows_;
    char showName_[64] = {};
    bool saveShowRequested_ = false;
    struct ShowSave {
        std::string name;
        std::shared_ptr<const Composition> show;
    };
    std::deque<ShowSave> showSaves_;
    std::string showSaving_;
    std::future<std::string> showSaveJob_;
    std::vector<std::string> presetTrash_;
    std::string presetToDelete_;
    std::string presetToOverwrite_;
    int factoryPicked_ = -1;
    std::vector<std::string> userPresets_;
    std::string toastText_;
    double toastUntil_ = 0.0;
    std::string warningText_;
    std::string warningTopic_;
    std::deque<Notice> notices_;
    bool messagesOpen_ = false;
    bool frameRateShown_ = true;
    Question question_;
    bool questionAsked_ = false;
    bool questionOpen_ = false;
    double autosaveTimer_ = 0.0;
    double pluginEffectsAt_ = 0.0;
    std::string pluginEffectsSignature_;
    double rotatingTimer_ = 0.0;
    struct AutosaveState;
    std::shared_ptr<AutosaveState> autosave_;
    bool finishAutosave(double timeoutSeconds);
    bool ownsSession_ = false;
    double crashTestAt_ = -1.0;
    unsigned long processId_ = 0;
    PreviousSession previous_;
    std::vector<AutosaveEntry> recoveryEntries_;
    bool recoveryRequested_ = false;
    bool recoveryOpen_ = false;
    bool recoveryCreator_ = false;
    int recoverySelected_ = 0;
    std::string recoveryDetails_;
    bool shutDown_ = false;
    bool welcomeOpen_ = false;
    bool welcomeRequested_ = false;
    bool welcomeFirstRun_ = false;
    std::string welcomeSince_;
    bool settingsOpen_ = false;
    bool settingsFocus_ = false;
    int settingsPage_ = SettingsAudio;
    char settingsQuery_[64] = {};
    std::string settingsQueryDone_;
    int settingsQueryLanguage_ = -1;
    std::vector<SettingsHit> settingsHits_;
    int settingsHitPick_ = 0;
    bool settingsSearchFocus_ = false;
    bool settingsTargetScroll_ = false;
    int settingsTargetFrames_ = 0;
    double settingsTargetUntil_ = 0.0;
    int settingsShownPage_ = -1;
    bool controlPageShown_ = false;
    bool mixxxDevicesReady_ = false;
    std::unique_ptr<linkbridge::Setup> linkBridgeSetup_;
    linkbridge::Runner linkBridgeRunner_;
    std::filesystem::path linkBridgeProgram_;
    std::string linkBridgeVersion_;
    std::string linkBridgeArguments_;
    std::string linkBridgeError_;
    bool linkBridgeConsentChecked_ = false;
    bool linkBridgeConsentVisible_ = false;
    int linkBridgeConsentCommand_ = 0;
    bool linkBridgeSelectPending_ = false;
    double linkBridgeCheckedAt_ = 0.0;
    double linkBridgeRetryAt_ = 0.0;
    double linkBridgeStartedAt_ = 0.0;
    int linkBridgeFailures_ = 0;
    int linkBridgeRescans_ = 0;
    std::unique_ptr<linkbridge::IndexCheck> linkBridgeIndexCheck_;
    std::string linkBridgeIndexNote_;
    linkbridge::Package linkBridgeOffer_;
    std::string linkBridgeConsentVersion_;
    linkbridge::Package linkBridgeConsentPackage_;
    bool linkBridgeUpdated_ = false;
    std::shared_ptr<SyncProvider> pluginSyncProvider_;
    std::string pluginSyncOpenKey_;
    std::string pluginSyncFailedKey_;
    std::string pluginSyncMessage_;
    double pluginSyncRetryAt_ = 0.0;
    double pluginSyncChangedAt_ = 0.0;
    unsigned long long pluginSyncUpdates_ = 0;
    float uiScaleEdit_ = 1.0f;
    bool updateCardCollapsed_ = false;
    std::string versionPickTag_;
    std::string versionNote_;
    std::string versionBackupName_;
    bool versionSwitchPending_ = false;
    bool versionChecksOff_ = false;
    std::string autoInstallKey_;
    int renameDeck_ = -1;
    bool renameRequested_ = false;
    char deckNameBuffer_[48] = {};
    int appliedVsync_ = -1;
    int oscOverridePort_ = 0;
    char targetFilter_[64] = {};
    bool dmxPickByHand_ = false;
};

}
