#pragma once

#include "audio/audio_features.hpp"
#include "core/mixxx_bridge.hpp"
#include "core/beat_clock.hpp"
#include "core/clip_autopilot.hpp"
#include "core/color_lut.hpp"
#include "core/color_model.hpp"
#include "core/linear_compose.hpp"
#include "core/composition.hpp"
#include "core/cover_settings.hpp"
#include "core/deck_handover.hpp"
#include "core/deck_view.hpp"
#include "core/gpu_diag.hpp"
#include "core/graph_plan.hpp"
#include "core/hardware_sync.hpp"
#include "core/launch_quantizer.hpp"
#include "core/layer_fade.hpp"
#include "core/mixer.hpp"
#include "core/output_map.hpp"
#include "core/optical_flow.hpp"
#include "core/person_mask.hpp"
#include "core/routing.hpp"
#include "core/settings.hpp"
#include "core/shader_editor.hpp"
#include "core/strobe.hpp"
#include "core/transform_smooth.hpp"
#include "core/wall_clock.hpp"
#include "render/clip_library.hpp"
#include "render/color_gpu.hpp"
#include "render/color_stage.hpp"
#include "render/dmx_strip.hpp"
#include "render/gl_util.hpp"
#include "render/person_session.hpp"
#include "render/gpu_profiler.hpp"
#include "render/live_input.hpp"
#include "render/generators.hpp"
#include "render/media_player.hpp"
#include "render/node_binding.hpp"
#include "render/node_monitor.hpp"
#include "render/scene_player.hpp"
#include "render/scene_renderer.hpp"
#include "render/shader_passes.hpp"
#include "render/spout_input.hpp"
#include "render/transition_library.hpp"
#include "core/clip_list.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

struct PluginSourceDesc;

struct ShaderPlaygroundStatus {
    bool active = false;
    bool hasWorking = false;
    bool compiling = false;
    bool parallelCompile = false;
    bool filter = false;
    bool material = false;
    bool alpha = false;
    bool paused = false;
    bool throttled = false;
    int interval = 1;
    double previewMs = 0.0;
    double lastCompileMs = 0.0;
    std::string error;
    std::string runtimeError;
    std::string note;
    bool shadertoy = false;
    bool advanced = false;
    int passCount = 1;
    std::uint64_t workingRevision = 0;
    std::uint64_t attemptedRevision = 0;
    unsigned long long compiles = 0;
    unsigned long long failures = 0;
    unsigned long long frames = 0;
};

struct FeedbackTarget : RenderTarget {
    int sourceWidth = 0;
    int sourceHeight = 0;
    unsigned long long idleSince = 0;
    int effect = -1;
};

constexpr unsigned long long kDefaultFeedbackBudgetBytes = 256ull * 1024ull * 1024ull;
constexpr size_t kFeedbackPoolMax = 8;
constexpr unsigned long long kFeedbackPoolIdleFrames = 300;

struct PluginEffectUse {
    int instances = 0;
    int failed = 0;
    unsigned long long frames = 0;
    unsigned restarts = 0;
    double latencyMs = 0.0;
    bool isolated = false;
    std::string error;
    unsigned long long reads = 0;
    unsigned long long readsSkipped = 0;
    unsigned long long handed = 0;
    unsigned long long refused = 0;
    unsigned long long shown = 0;
    unsigned long long repeated = 0;
    unsigned long long measured = 0;
    unsigned delayFrames = 0;
    unsigned delayFramesMax = 0;
    double delayFramesMean = 0.0;
    double delayMs = 0.0;
    double delayMsMax = 0.0;
    bool gpuOffered = false;
    int gpuRunning = 0;
    unsigned long long gpuFrames = 0;
    double gpuMs = 0.0;
    double gpuMsMax = 0.0;
    bool gpuTimed = false;
    std::string gpuError;
};

struct PluginGlObjects {
    long long buffers = 0;
    long long textures = 0;
    long long fences = 0;
    unsigned long long created = 0;
    unsigned long long deleted = 0;

    long long live() const { return buffers + textures + fences; }
};

struct FeedbackStats {
    size_t liveBytes = 0;
    size_t pooledBytes = 0;
    unsigned long long budget = 0;
    int live = 0;
    int pooled = 0;
    int reduced = 0;
    unsigned long long created = 0;
    unsigned long long reused = 0;
    unsigned long long denied = 0;
    bool frozen = false;
    bool reuse = true;

    size_t total() const { return liveBytes + pooledBytes; }
};

struct GpuMemory {
    size_t targets = 0;
    size_t feedback = 0;
    size_t thumbnails = 0;
    size_t sceneDepth = 0;
    size_t sceneGeometry = 0;
    size_t media = 0;
    size_t live = 0;
    size_t shaderBuffers = 0;
    size_t generators = 0;
    size_t routing = 0;
    VideoMemory video;

    size_t total() const { return targets + feedback + thumbnails + sceneDepth + sceneGeometry + media + live + shaderBuffers + generators + routing; }
};

struct RouteSlotStatus {
    bool captured = false;
    bool fresh = false;
    int width = 0;
    int height = 0;
    int copies = 0;
    int references = 0;
    size_t bytes = 0;
    GLuint preview = 0;
};

struct MemoryPolicy {
    std::uint64_t budgetBytes = 0;
    std::uint64_t reserveBytes = 0;
    bool trim = true;
    bool lowerQuality = false;
};

struct Diagnostics {
    gpudiag::DriverMemory driver;
    std::uint64_t estimateBytes = 0;
    std::uint64_t budgetBytes = 0;
    std::uint64_t residentBytes = 0;
    std::uint64_t evictableBytes = 0;
    std::uint64_t releasedBytes = 0;
    std::uint64_t releasedCount = 0;
    int pressureLevel = 0;
    bool trimming = false;
    double uploadBytesPerSecond = 0.0;
    double uploadPeakBytesPerSecond = 0.0;
    std::uint64_t uploadTotalBytes = 0;
};

struct TransitionSound {
    std::string path;
    bool running = false;
    double position = 0.0;
    double length = 0.0;
    double speed = 1.0;
    float gainDb = 0.0f;
};

struct ShapeChange;

constexpr int kLineUpPictures = 3;

struct LineUpShown {
    LineUpTokens tokens;
    std::array<std::string, kLineUpPictures> clips;
    std::string waitingSource;
    bool operator==(const LineUpShown&) const = default;
};

class Engine {
public:
    bool init();
    void shutdown();
    void syncLibrary();
    bool setResolutionIndex(int resolution);
    void applyComposition(const Composition& source);
    void followShape(const ShapeChange& change);
    void update(double dt);
    void render();
    bool switchDeck(int index);
    void duplicateActiveDeckTo(int index);
    void clearDeck(int index);
    void removeDeck(int index);
    void loadLook(const Composition& look);
    bool prepareDeck(int index);
    int preparedDeck() const { return prepared_.deck; }
    void renumberPreparedDeck(int index) { prepared_.deck = prepared_.deck >= 0 ? index : -1; }
    bool enterPreparedDeck();
    void leavePreparedDeck();
    bool viewingPreparedDeck() const { return deckView_.on(); }
    int airDeck() const { return deckView_.on() ? deckView_.air : comp.activeDeck; }
    bool layerKeptFromAir(int layer) const;
    bool clipOnAir(int clip) const;
    bool takePreparedDeck();
    bool takingDeck() const { return prepared_.taking; }
    void requestPreparedPicture() { prepared_.wanted = true; }
    GLuint preparedPicture() const { return prepared_.drawn ? prepared_.out.texture : 0; }
    void setCover(const CoverSettings& settings);
    void setStillPicture(bool on);
    bool stillPicture() const { return cover_.still; }
    float stillLevel() const { return cover_.stillLevel; }
    void setEmergencyPicture(bool on);
    bool emergencyPicture() const { return cover_.emergency; }
    float emergencyLevel() const { return cover_.emergencyLevel; }
    bool emergencyReady() const { return cover_.pictureDrawn; }
    bool emergencyOverBlackout() const { return cover_.overBlack; }
    bool pictureCovered() const { return cover_.stillLevel > 0.0f || cover_.emergencyLevel > 0.0f; }
    bool restingUnderCover() const { return cover_.resting; }
    GLuint livePicture() const { return pictureCovered() && cover_.behind.fbo ? cover_.behind.texture : out_.texture; }
    GLuint stillTexture() const;
    GLuint emergencyTexture() const { return cover_.pictureDrawn ? cover_.picture.texture : 0; }
    bool holdForNewShow();
    void showNewShow(int transition, double seconds);
    bool holdingForNewShow() const { return cover_.newShow && cover_.still; }
    void setLineUpShown(const LineUpShown& shown, bool soft);
    void setPreparedLineUp(const LineUpShown& shown);
    const LineUpShown& lineUpShown() const { return lineUpAir_.shown; }
    int lineUpClipShown(int which) const { return which >= 0 && which < kLineUpPictures ? lineUpAir_.clips[static_cast<size_t>(which)] : -1; }
    bool transitioning() const { return transition_.active; }
    const std::string& activeCustomTransition() const { return transition_.custom; }
    std::string customTransitionError(const std::string& name);
    void requestTransitionPreview(const std::string& custom, int builtin, float progress, const ShaderValues& values);
    GLuint transitionPreviewTexture() const { return transitionPreview_.texture; }
    void requestTransitionStill(const std::string& name);
    GLuint transitionStillTexture(const std::string& name) const;
    bool drawTransition(const std::string& name, int builtin, float progress, const ShaderValues& values, const RenderTarget& target, std::string& error);
    const RenderTarget* samplePicture(int which);
    bool transitionReady(const std::string& name);
    double transitionOwnSeconds(const std::string& name) const;
    TransitionSound transitionSound() const;
    std::uint64_t transitionBytes() const;
    float transitionProgress() const;
    int transitionTarget() const { return transition_.target; }
    int transitionSource() const { return transition_.from; }
    unsigned long long loopFadeSwaps() const { return loopFadeSwaps_; }
    int lastClipListItem() const { return clipListItem_; }
    bool leadFollowing() const { return leadActive_; }
    double leadSeconds() const { return leadSeconds_; }
    int loopTwinCount() const { return static_cast<int>(loopTwins_.size()); }
    void trigger(int layer, int column);
    void startBeatLoop(int layer, float beats, bool catchUp);
    void stopBeatLoop(int layer);
    float beatLoopBeats(int layer) const;
    bool beatLoopCatchUp(int layer) const;
    double shownLayerClock(int layer) const;
    std::uint32_t triggerCount(int layer) const { return layer >= 0 && layer < kLayerCount ? triggerCounts_[static_cast<size_t>(layer)] : 0; }
    std::uint32_t contentCount() const { return contentCount_; }
    void triggerColumn(int column);
    void clearLayer(int layer);
    int playLooseClip(int layer, int clip);
    void stopLooseClip(int layer, int column);
    void setLayerClock(int layer, double clock);
    struct LayerDrive {
        double seconds = 0.0;
        double step = 0.0;
        bool jump = false;
        bool held = false;
        double from = 0.0;
        bool pilot = false;
    };
    void driveLayer(int layer, const LayerDrive& drive);
    void startLayerAt(int layer, double seconds);
    bool layerDriven(int layer) const;
    bool layerHeld(int layer) const;
    double layerRate(int layer) const;
    void warmClip(int clip, double seconds);
    void setNodeExternal(const std::array<float, 128>& midi, const std::array<float, 16>& osc);
    static constexpr int kLooseGuest = -7;
    void fadeCrossfaderTo(float target);
    void cancelCrossfade() { crossfadeActive_ = false; }
    bool crossfading() const { return crossfadeActive_; }
    int startFirstClips();
    void stepClip(int layer, int direction);
    void requestTrigger(int layer, int column);
    void requestRelease(int layer, int column);
    int selectedLayer = 0;
    bool jumpToCue(int layer, int cue);
    bool continueLayer(int layer);
    bool layerHeldAtPause(int layer);
    bool jumpRandom(int layer, bool onBeat);
    std::array<float, 3> liveLayerValues(int layer) const;
    float routeSourceFactor(const Layer& layer) const;
    AnimInput targetAnimInput(const ParamAnimation& anim, int layer);
    bool routeClipTarget(int& layer, int& column);
    int findGuest(int code, int* column) const;
    void tidyGuests();
    void requestTriggerColumn(int column);
    bool autopilotSuspended = false;
    const AutopilotScheduler& autopilot() const { return autopilot_; }
    bool requestSwitchDeck(int index);
    void setQuantizeGrid(QuantizeGrid grid);
    LaunchQuantizer& quantizer() { return quantizer_; }
    void setExactLaunch(bool on) { exactLaunch_ = on; }
    void setClipStartDelay(double seconds) { clipStartDelay_ = std::clamp(seconds, 0.0, 1.0); }
    double clipStartDelay() const { return clipStartDelay_; }
    bool exactLaunch() const { return exactLaunch_; }
    const LaunchQuantizer& quantizer() const { return quantizer_; }
    QuantizeClock quantizeClock() const;
    void tap();
    void resync();
    void nudgeBeat(float amount);
    void shiftBeat(double beats);
    float sourceValue(int source) const;
    void setPluginHost(PluginHost* host);
    PluginHost* pluginHost() const { return plugins_; }
    void setAudio(const AudioFeatures& features);
    void setAudioInputs(const AudioInputBands& bands) { audioInputs_ = bands; }
    const AudioInputBands& audioInputs() const { return audioInputs_; }
    void setMixxx(const MixxxSignals& signals) { mixxx_ = signals; }
    const MixxxSignals& mixxx() const { return mixxx_; }
    bool readOutput(std::vector<unsigned char>& rgba, int& width, int& height);
    void setRemoteInputs(const std::array<float, 8>& values) { remoteInputs_ = values; }
    void setDmxStrip(bool enabled, const StripShape& shape, const std::uint8_t* pixels);
    bool dmxStripActive() const { return stripEnabled_; }
    void setDmxStripOnPicture(bool on) { stripOnPicture_ = on; }
    const DmxStrip& dmxStrip() const { return strip_; }
    int prepareAll(std::string& report);
    bool thumbnailsReady() const { return nextThumb_ >= clips_.size() && deferredThumbs_.empty() && reloadThumbs_.empty(); }
    void reloadShaderClips(const std::vector<size_t>& indices);
    void reloadGeneratorClips(const std::vector<size_t>& indices);
    void setParticleLimit(int limit);
    int particleLimit() const { return particleLimit_; }
    bool setClipText(int clip, const std::string& text);
    std::string clipText(int clip) const;
    void setGpuParticles(bool enabled, int budgetMb);
    bool gpuParticlesEnabled() const { return gpuParticles_; }
    struct ColorStageStatus {
        bool requested = false;
        bool active = false;
        bool lutLoaded = false;
        int lutSize = 0;
        std::string error;
    };
    void setColorStage(bool enabled, const CubeLut* lut, float strength);
    void setColorStrength(float strength);
    void setColorDither(bool enabled);
    bool colorDither() const { return colorStage_.dither(); }
    bool colorStageActive() const { return colorActive_; }
    FramebufferDepth outputDepth() const;
    const ColorStageStatus& colorStageStatus() const { return colorStatus_; }
    std::uint64_t colorStageBytes() const;
    struct LinearComposeStatus {
        bool requested = false;
        bool ready = false;
        unsigned long long framesLinear = 0;
        unsigned long long framesFallback = 0;
        std::string error;
    };
    void setLinearCompose(const LinearCompose& settings);
    void setDeepCompose(bool on);
    bool deepCompose() const { return deepCompose_; }
    const LinearCompose& linearCompose() const { return linearSettings_; }
    const LinearComposeStatus& linearComposeStatus() const { return linearStatus_; }
    std::uint64_t linearBytes() const;
    std::uint64_t layerFadeBytes() const;
    bool linearProgramsBuilt() const { return encodeLin_.id != 0; }
    void setHdrToSdr(const std::optional<HdrToSdr>& params) { videoGpu_.setHdr(params); }
    const std::optional<HdrToSdr>& hdrToSdr() const { return videoGpu_.hdr(); }
    int gpuParticleBudgetMb() const { return gpuParticleBudgetMb_; }
    std::uint64_t gpuParticleBytes() const { return generatorGl_.gpuParticles.budget->used(); }
    bool isGeneratorClip(int clip) const;
    GeneratorPlayer* generatorPlayer(int clip);
    void requestTextPreview(const text::TextDoc& doc, double clock);
    void requestParticlePreview(const particles::Params& params, double clock);
    void requestChainPreview(const EffectChain& slots, double clock);
    void requestNodeMonitor(const NodeMonitorRequest& request);
    const NodeMonitorState& nodeMonitor() const { return nodeMonitor_; }
    void setNodeSignals(NodeSignalSource* source) { nodeSignals_ = source; }
    NodeSignalValue nodeSignal(const NodeSignal& signal);
    float spectralFlux() const { return flux_; }
    GLuint generatorPreviewTexture() const { return generatorPreviewReady_ ? generatorPreview_.texture : 0; }
    GLuint chainPreviewTexture() const { return chainPreviewResult_ ? chainPreviewResult_->texture : 0; }
    GeneratorGl& generatorGl() { return generatorGl_; }
    TextPlayer* textEditorPlayer() { return textEditor_.get(); }
    ParticlePlayer* particleEditorPlayer() { return particleEditor_.get(); }
    void syncEffects();
    void reloadNodeEffects(const std::vector<size_t>& indices);
    int checkNodeCatalogue(std::string& report);
    std::string effectError(int effect) const;
    PluginEffectUse pluginEffectUse(const std::string& key) const;
    static PluginGlObjects pluginGlObjects();
    std::string clipError(int clip) const;
    int playingFaults(std::vector<std::string>* names = nullptr);

    GLuint outputTexture() const { return out_.texture; }
    int width() const { return out_.width; }
    int height() const { return out_.height; }
    float pictureAspect() const { return out_.height > 0 ? static_cast<float>(out_.width) / static_cast<float>(out_.height) : 16.0f / 9.0f; }
    double beat() const { return beat_; }
    BeatClock& beatClock() { return beatClock_; }
    const BeatClock& beatClock() const { return beatClock_; }
    void setTimecode(bool valid, double seconds);
    void setTrackTitle(const std::string& title) {
        if (trackTitle_ != title) {
            trackTitle_ = title;
        }
    }
    void setClipTimecode(int input, bool running, double seconds, double fps);
    void followClipTimecode();
    bool timecodeValid() const { return timecodeValid_; }
    double timecodeSeconds() const { return timecodeSeconds_; }
    double time() const { return time_; }
    GLuint clipThumbnail(int clip) const;
    bool isSceneClip(int clip) const;
    ScenePlayer* scenePlayer(int clip);
    SceneRenderer& sceneRenderer() { return sceneRenderer_; }
    void reloadScene(int clip);
    int loadedSceneCount() const;
    bool isMediaClip(int clip) const;
    MediaPlayer* mediaPlayer(int clip);
    int loadedMediaCount() const;
    GpuMemory gpuMemory() const;
    void setMemoryPolicy(const MemoryPolicy& policy);
    const MemoryPolicy& memoryPolicy() const { return memoryPolicy_; }
    const Diagnostics& diagnostics() const { return diagnostics_; }
    gpudiag::DriverMemory measureDriverMemory();
    const HardwareSyncStatus& hardwareSync() const { return hardwareSync_; }
    bool memoryTrimming() const { return memoryPolicy_.trim && (memoryPolicy_.budgetBytes > 0 || (memoryPolicy_.reserveBytes > 0 && appliedPressure_ > 0)); }
    void refreshDiagnostics();
    std::string shaderNote(int clip) const;
    std::string shaderRuntimeError(int clip) const;
    size_t shaderBufferBytes() const;
    void setShaderBufferBudget(unsigned long long bytes);
    FeedbackStats feedbackStats() const;
    size_t feedbackBytes() const;
    void setFeedbackBudget(unsigned long long bytes);
    unsigned long long feedbackBudget() const { return feedbackBudget_; }
    void setFeedbackReuse(bool on);
    void setFeedbackRateIndependent(bool on);
    bool feedbackRateIndependent() const { return feedbackRateIndependent_; }
    void setFeedbackExactFade(bool on) { feedbackExactFade_ = on; }
    bool feedbackExactFade() const { return feedbackExactFade_; }
    void setFeedbackFrozen(bool on) { feedbackFrozen_ = on; }
    bool feedbackFrozen() const { return feedbackFrozen_; }
    void resetFeedback();
    void setGraphOptimizer(bool on);
    bool graphOptimizer() const { return graphOptimizer_; }
    void setSceneMaterialBindings(bool on) { sceneMaterialBindings_ = on; }
    bool sceneMaterialBindings() const { return sceneMaterialBindings_; }
    void setSceneCameraMoves(bool on) { sceneCameraMoves_ = on; }
    bool sceneCameraMoves() const { return sceneCameraMoves_; }
    void setSceneWorlds(bool on) { sceneWorlds_ = on; }
    bool sceneWorlds() const { return sceneWorlds_; }
    void setSceneEffects(const std::string& key, int antialias);
    void prepareScenePreview(ScenePlayer& player, SceneFrame& frame);
    const char* scenePictureProblem(const PictureSource& source, int layer) const;
    int sceneEffectsStep() const { return sceneQuality_.steps(); }
    int sceneWorldLayers() const { return worldLayers_; }
    const GraphStats& graphStats() const { return graphStats_; }
    void resetGraphStats() { graphStats_ = GraphStats{}; }
    void requestShaderPlayground(double clock);
    void submitShaderPlayground(const std::string& text, std::uint64_t revision);
    void restartShaderPlayground();
    void resumeShaderPlayground();
    void releaseShaderPlayground();
    const ShaderPlaygroundStatus& shaderPlayground() const { return playground_.status; }
    GLuint shaderPlaygroundTexture() const { return playground_.hasFrame ? playground_.target.texture : 0; }
    int shaderPlaygroundWidth() const { return playground_.target.width; }
    int shaderPlaygroundHeight() const { return playground_.target.height; }
    void setVideoSettings(VideoDecodeMode mode, bool hapDirect, bool gpuConversion = true, const std::string& gpu = "auto");
    void setVideoZeroCopy(bool on);
    bool videoZeroCopy() const { return zeroCopy_; }
    VideoDecodeMode videoDecodeMode() const { return videoMode_; }
    bool hapDirect() const { return hapDirect_; }
    bool gpuConversion() const { return gpuConversion_; }
    const std::string& videoGpuChoice() const { return videoGpuChoice_; }
    const VideoGpuCaps& videoCaps() const { return videoGpu_.caps(); }
    VideoOptions videoOptions() const;
    void setFlowSettings(const flow::Settings& settings);
    void setPersonSettings(const person::Settings& settings);
    const person::Settings& personSettings() const { return personSettings_; }
    PersonSession* personSession() { return person_.get(); }
    const PersonSession* personSession() const { return person_.get(); }
    const std::string& personNote() const { return personNote_; }
    void setPersonFeedExternal(bool external) { personExternal_ = external; }
    const flow::Settings& flowSettings() const { return flowSettings_; }
    std::vector<const MediaPlayer*> activeVideos() const;
    void setGpuTiming(bool enabled) { gpuTiming_ = enabled; }
    void setQuality(int mode, double budgetMs);
    int qualityMode() const { return qualityMode_; }
    float layerScale() const { return layerScale_; }
    int layerWidth() const { return layerScale_ < 0.999f && layerLoA_.fbo ? layerLoA_.width : out_.width; }
    int layerHeight() const { return layerScale_ < 0.999f && layerLoA_.fbo ? layerLoA_.height : out_.height; }
    bool gpuTimingAvailable() const { return gpuQueries_[0] != 0; }
    double gpuFrameMs() const { return gpuMs_; }
    void setProfiling(bool enabled) { profiler_.setEnabled(enabled); }
    bool profiling() const { return profiler_.enabled(); }
    const GpuProfiler& profiler() const { return profiler_; }
    void profileFlush() { profiler_.flushNow(); }
    GLuint layerPreview(int layer) const;
    void requestPreview(int layer, int column);
    void requestClipPreview(int clip);
    void setDrawingOverlay(GLuint texture) { drawingOverlay_ = texture; }
    GLuint previewTexture() const { return previewResult_ ? previewResult_->texture : 0; }
    void setPreviewEffect(int effect) { previewEffect_ = effect; }
    int previewEffect() const { return previewEffect_; }
    bool layerLive(int layer) const;
    const AudioFeatures& audio() const { return audio_; }
    void configureSpout(const std::array<std::string, kSpoutInputSlots>& names, const std::string& excluded, bool flip);
    const SpoutReceiveStatus& spoutStatus(int slot) const;
    const std::vector<std::string>& spoutSenders();
    void configureLive(const std::array<std::string, kLiveInputSlots>& ndi, const std::array<std::string, kLiveInputSlots>& camera, const std::string& excludedNdi, const CameraMode& mode, const std::array<std::string, kLiveInputSlots>& streams = {}, stream::Profile streamProfile = stream::Profile::Balanced);
    void setLivePicture(const std::array<int, kLiveInputSlots>& bits);
    const LiveInput* liveInput(LiveKind kind, int slot) const;
    bool livePtz(LiveKind kind, int slot, const PtzCommand& command);
    LiveInputInfo liveInfo(LiveKind kind, int slot) const;
    bool livePictureArrives(const ClipDef& def) const;
    void resetLiveLatency();
    void setSenderSource(routing::SenderKind kind, const routing::Source& source);
    void setSliceSources(const std::vector<routing::Source>& sources) { sliceSources_ = sources; }
    void setMonitorSources(const std::vector<routing::Source>& sources) { monitorSources_ = sources; }
    GLuint sliceSourceTexture(const routing::Source& source) const;
    routing::Source senderSource(routing::SenderKind kind) const;
    GLuint routedTexture(routing::SenderKind kind) const;
    bool senderSourceLive(routing::SenderKind kind) const;
    void setRoutePreviewsWanted(bool wanted) { routePreviewsWanted_ = wanted; }
    void setMixPreviewsWanted(bool wanted) { mixPreviewsWanted_ = wanted; }
    GLuint mixPreviewTexture(int which) const;
    bool mixActive() const { return mixActive_; }
    bool mixTargetsAlive() const { return mixTargetsReady_; }
    unsigned long long mixPassCount() const { return mixPassCount_; }
    struct SliceInfo {
        int output = 0;
        std::uint32_t id = 0;
        bool enabled = true;
        std::array<float, 4> rect{0.0f, 0.0f, 1.0f, 1.0f};
        OutputMapping map;
        std::string name;
        std::uint32_t groups = 0;
    };
    void setSlices(std::vector<SliceInfo> slices);
    void setMediaStretch(int layer, float factor) {
        if (layer >= 0 && layer < kLayerCount) {
            mediaStretch_[static_cast<size_t>(layer)] = factor;
        }
    }
    float mediaStretch(int layer) const { return layer >= 0 && layer < kLayerCount ? mediaStretch_[static_cast<size_t>(layer)] : 1.0f; }
    bool sliceKnown(int output, std::uint32_t id) const;
    unsigned long long transformPassCount() const { return transformPassCount_; }
    size_t sliceMaskTextureCount() const { return sliceMasks_.size(); }
    int mixPreviewWidth() const { return mixPreviews_[0].width; }
    int mixPreviewHeight() const { return mixPreviews_[0].height; }
    RouteSlotStatus routeSlot(int slot) const;
    const routing::Plan& routePlan() const { return routePlan_; }
    size_t routeBytes() const;
    int routeCapturesAlive() const;
    unsigned long long routeCaptureCount() const { return routeCaptureCount_; }
    unsigned long long frameCounter() const { return frameId_; }

    Composition comp;
    bool blackout = false;
    void setPaletteColors(const std::vector<std::array<float, 3>>& colors) { paletteColors_ = colors; }
    int selectedRouteLayer = 0;
    void setGroupSound(const std::array<float, 8>& levels) { groupSound_ = levels; }
    void setMixer(const std::string& name, const std::string& body, const std::array<float, kParamCount>& controls, const std::string& error, const NodeInputs& inputs = {});
    void removeMixer(const std::string& name);
    std::vector<std::string> mixerNames() const;
    std::string mixerError(const std::string& name) const;
    void wantBusCapture(bool wanted) { busCaptureWanted_ = wanted; }
    GLuint busTexture(int which) const;
    float mouseX = 0.5f;
    float mouseY = 0.5f;
    bool holdOutput = false;
    bool paused = false;
    bool prewarmNext = true;
    void setAsyncPrograms(bool on);
    int deckHint = -1;
    bool streamListenAnyAddress = false;

    struct OfflineOptions {
        int width = 0;
        int height = 0;
        bool alpha = false;
        double startSeconds = 0.0;
    };
    bool beginOffline(const Composition& show, const OfflineOptions& options, std::string& error);
    void restartOffline();
    void settleOffline(int frames);
    void endOffline();
    bool offline() const { return offline_; }
    double layerClock(int layer) const { return shownLayerClock(layer); }
    bool offlineAlpha() const { return offlineAlpha_; }
    unsigned long long offlineWaits() const { return offlineWaits_; }
    unsigned long long offlineTimeouts() const { return offlineTimeouts_; }
    unsigned long long offlineVideoMisses() const;
    unsigned long long offlineSkippedLive() const { return offlineSkippedLive_; }

private:
    struct PassProgram {
        GLuint id = 0;
        GLint time = -1;
        GLint beat = -1;
        GLint bpm = -1;
        GLint res = -1;
        GLint colorA = -1;
        GLint colorB = -1;
        GLint rainbow = -1;
        GLint scale = -1;
        GLint audio = -1;
        GLint kick = -1;
        GLint audioTex = -1;
        GLint frame = -1;
        GLint delta = -1;
        GLint mix = -1;
        GLint fxBlend = -1;
        GLint picture = -1;
        GLint progress = -1;
        GLint wallClock = -1;
        GLint date = -1;
        GLint opaque = -1;
        GLint flash = -1;
        std::array<GLint, kMaxShaderParams> param{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
        std::array<GLint, kShaderChannels> channel{};
        std::array<GLint, kShaderChannels> channelRes{};
        std::array<GLint, kShaderChannels> channelTime{};
        NodeLocations node;
    };

    struct ClipProgram {
        GLuint id = 0;
        bool tried = false;
        std::string error;
        std::string runtimeError;
        std::string note;
        bool stale = false;
        unsigned long long staleSince = 0;
        std::vector<PassProgram> passes;
        std::shared_ptr<const ShaderPlan> plan;
        bool ready() const { return id != 0 || !passes.empty(); }
        GLint time = -1;
        GLint beat = -1;
        GLint bpm = -1;
        GLint res = -1;
        GLint colorA = -1;
        GLint colorB = -1;
        GLint rainbow = -1;
        GLint scale = -1;
        GLint audio = -1;
        GLint kick = -1;
        GLint audioTex = -1;
        GLint wallClock = -1;
        GLint date = -1;
    };

    struct EffectProgram {
        GLuint id = 0;
        bool tried = false;
        bool stale = false;
        unsigned long long staleSince = 0;
        GLint tex = -1;
        GLint prev = -1;
        GLint params = -1;
        GLint paramsX = -1;
        GLint time = -1;
        GLint beat = -1;
        GLint aspect = -1;
        GLint res = -1;
        GLint audio = -1;
        GLint kick = -1;
        GLint audioTex = -1;
        GLint mix = -1;
        GLint fxBlend = -1;
        GLint delta = -1;
        GLint clock = -1;
        GLint fadeExact = -1;
        GLint macros = -1;
        GLint person = -1;
        GLint personOn = -1;
        GLint personFit = -1;
        GLint pluginTex = -1;
        GLint pluginReady = -1;
        GLint alphaMode = -1;
        GLint alphaSource = -1;
        bool usesPrevious = false;
        NodeLocations node;
        NodeInputs inputs;
        std::vector<PassProgram> passes;
        std::shared_ptr<const ShaderPlan> plan;
        std::string error;
        std::string runtimeError;
        bool ready() const { return id != 0 || !passes.empty(); }
    };

    struct Effective {
        float opacity = 1.0f;
        float scale = 1.0f;
        float speed = 1.0f;
        ColorGrade grade;
    };

    struct CompositeProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint opacity = -1;
        GLint mode = -1;
        GLint grade = -1;
    };

    struct BlendProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint back = -1;
        GLint opacity = -1;
        GLint mode = -1;
        GLint grade = -1;
    };

    struct LinearProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint back = -1;
        GLint opacity = -1;
        GLint mode = -1;
        GLint grade = -1;
        GLint tone = -1;
        GLint peak = -1;
    };

    struct MixProgram {
        GLuint id = 0;
        GLint neutral = -1;
        GLint a = -1;
        GLint b = -1;
        GLint gains = -1;
        GLint neutralOn = -1;
        GLint neutralBelow = -1;
        GLint background = -1;
        GLint crossMode = -1;
        GLint crossPos = -1;
    };

    struct TransformProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint mask = -1;
        GLint maskOn = -1;
        GLint canvas = -1;
        GLint inverse = -1;
        GLint anchor = -1;
        GLint origin = -1;
        GLint rect = -1;
        GLint extent = -1;
        GLint mirror = -1;
        GLint sliceMode = -1;
    };

    struct SliceMaskTexture {
        GLuint texture = 0;
        int width = 0;
        int height = 0;
        bool valid = false;
        OutputMapping map;
        std::vector<std::shared_ptr<const MaskBitmap>> bitmaps;
        std::uint64_t lastUsed = 0;
    };

    struct FinalProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint level = -1;
        GLint grade = -1;
        GLint keepAlpha = -1;
    };

    struct TransitionProgram {
        GLuint id = 0;
        GLint a = -1;
        GLint b = -1;
        GLint progress = -1;
        GLint type = -1;
        GLint aspect = -1;
        GLint time = -1;
        GLint opaque = -1;
    };

    struct WipeProgram {
        GLuint id = 0;
        GLint a = -1;
        GLint b = -1;
        GLint video = -1;
        GLint kind = -1;
        GLint progress = -1;
        GLint share = -1;
        GLint edge = -1;
        GLint invert = -1;
        GLint blackClear = -1;
        GLint opaque = -1;
    };

    struct SpoutProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint fit = -1;
        GLint flip = -1;
    };

    struct MediaProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint fit = -1;
        GLint premult = -1;
        GLint backdrop = -1;
        GLint texScale = -1;
        GLint ycocg = -1;
    };

    struct Transition {
        bool active = false;
        bool frozen = false;
        float elapsed = 0.0f;
        float duration = 1.0f;
        int type = 0;
        int target = 0;
        int from = 0;
        std::string custom;
        ShaderValues values = unsetShaderValues();
        double start = 0.0;
    };

    struct PictureMix {
        std::string name;
        int type = 0;
        float progress = 0.0f;
        const ShaderValues* values = nullptr;
        double start = 0.0;
        double seconds = 1.0;
        bool opaque = true;
    };

    struct VideoWipe {
        std::string name;
        std::string path;
        int clip = -1;
        std::unique_ptr<MediaPlayer> player;
        RenderTarget picture;
        bool running = false;
        double start = 0.0;
        float progress = 0.0f;
        double seconds = 1.0;
        unsigned long long drawn = 0;
        unsigned long long wanted = 0;
    };

    struct TransitionStill {
        RenderTarget picture;
        unsigned long long version = 0;
        unsigned long long asked = 0;
        bool drawn = false;
    };

    struct PreparedDeck {
        int deck = -1;
        bool wanted = false;
        bool taking = false;
        bool drawn = false;
        bool playing = false;
        bool mediaReady = false;
        bool mixReady = false;
        bool groupsReady = false;
        bool mixFailed = false;
        double takeSince = 0.0;
        double drawnAt = -1.0;
        double lastTime = 0.0;
        unsigned long long wantedFrame = 0;
        std::array<double, kLayerCount> clocks{};
        std::array<double, kLayerCount> startBeats{};
        std::array<int, kLayerCount> shownCell{};
        std::array<Layer, kLayerCount> layers;
        std::array<Effective, kLayerCount> effective{};
        RenderTarget layerA;
        RenderTarget layerB;
        RenderTarget compA;
        RenderTarget compB;
        RenderTarget scaledA;
        RenderTarget scaledB;
        RenderTarget linearA;
        RenderTarget linearB;
        RenderTarget mixA;
        RenderTarget mixB;
        std::array<RenderTarget, 2> groups;
        RenderTarget alpha;
        RenderTarget out;
    };

    struct CoverWay {
        RenderTarget frozen;
        RenderTarget shown;
        bool held = false;
        unsigned long long usedFrame = 0;
    };

    struct Cover {
        CoverSettings settings;
        bool still = false;
        bool grab = false;
        bool newShow = false;
        int newShowTransition = -1;
        double newShowSeconds = 0.0;
        float stillLevel = 0.0f;
        bool emergency = false;
        bool overBlack = false;
        float emergencyLevel = 0.0f;
        bool sawBlackout = false;
        bool resting = false;
        bool deckDrawn = false;
        double restUntil = -1.0;
        double frameAt = -1.0;
        int clip = -1;
        bool clipKnown = false;
        std::unique_ptr<MediaPlayer> player;
        std::string playerPath;
        double clock = 0.0;
        bool pictureDrawn = false;
        RenderTarget picture;
        RenderTarget behind;
        std::map<int, CoverWay> ways;
        unsigned long long idleFrames = 0;
    };

    struct LineUpPicture {
        std::array<int, kLineUpPictures> clips{-1, -1, -1};
        std::array<int, kLineUpPictures> from{-1, -1, -1};
        std::array<double, kLineUpPictures> since{-1.0, -1.0, -1.0};
        int waiting = -1;
        LineUpShown shown;
    };

    struct CustomTransitionProgram {
        unsigned long long version = 0;
        bool tried = false;
        std::vector<PassProgram> passes;
        std::shared_ptr<const ShaderPlan> plan;
        std::string error;
        unsigned long long wanted = 0;
    };

    struct ThumbProgram {
        GLuint id = 0;
        GLint tex = -1;
        GLint texel = -1;
    };

    bool buildPrograms();
    bool makeTarget(RenderTarget& target, int width, int height);
    std::pair<RenderTarget*, RenderTarget*> layerTargetsFor(const Layer& layer, RenderTarget* source, RenderTarget* scratch);
    bool deepCompose_ = false;
    bool createTargets(int width, int height);
    void destroyTargets();
    void destroyFeedback();
    bool acquireFeedback(FeedbackTarget& slot, int width, int height);
    void releaseFeedback(FeedbackTarget& slot);
    void trimFeedbackPool(bool everything);
    bool stepPluginEffect(size_t effectIndex, const void* slotKey, const RenderTarget& in, const std::array<float, kParamCount>& params, GLuint& texture);
    void releasePluginEffects(bool everything);
    void renderClipThumbnails(int maxCount);
    bool ensureClip(size_t index);
    bool ensureScene(size_t index, bool urgent = true);
    std::unique_ptr<ScenePlayer> makeScene(const ClipDef& def) const;
    void renderSceneThumbnail(size_t index);
    void serviceScenes();
    bool ensureMedia(size_t index, bool urgent = true);
    std::unique_ptr<MediaPlayer> makeMedia(const ClipDef& def);
    void renderMediaThumbnail(size_t index);
    void serviceMedia();
    void preloadImages();
    bool imagesOverLimit_ = false;
    std::uint64_t imagePreloadLimit() const;
    void serviceFreshMedia();
    bool clipOnScreen(int clip) const;
    ClipPlayback playbackOnScreen(int clip) const;
    bool ensureGenerator(size_t index);
    std::unique_ptr<GeneratorPlayer> makeGenerator(const ClipDef& def) const;
    void renderGeneratorThumbnail(size_t index);
    void serviceGenerators();
    bool drawGenerator(size_t index, int instance, const Layer& layer, float scale, double clock, const RenderTarget& target);
    GeneratorFrame generatorFrame(const Layer& layer, float scale, double clock, int width, int height) const;
    bool drawMedia(MediaPlayer& player, float scale, bool backdrop, double clock, const ClipPlayback* playback = nullptr, FitMode fit = FitMode::Fit);
    void drawMediaQuad(MediaPlayer& player, float scale, bool backdrop, FitMode fit);
    bool drawMediaOver(MediaPlayer& player, float scale, double clock, const ClipPlayback& playback, FitMode fit, float weight);
    void blendMediaQuad(MediaPlayer& player, float scale, FitMode fit, float weight);
    void drawLoopFade(int clipIndex, const ClipDef& def, const ClipPlayback& playback, float scale, double clock, FitMode fit);
    void releaseIdleLoopTwins();
    void followLeadLayer();
    bool leadActive_ = false;
    double leadSeconds_ = 0.0;
    struct ClipListCache {
        std::string path;
        long long stamp = -1;
        cliplist::Doc doc;
        std::vector<int> clips;
        unsigned long long resolvedFrame = 0;
    };
    ClipListCache& clipListOf(int clipIndex, const ClipDef& def);
    void drawClipList(int clipIndex, const ClipDef& def, int instance, const Layer& source, float scale, double clock, const RenderTarget& target, FitMode fit);
    std::map<int, ClipListCache> clipLists_;
    std::map<std::pair<int, int>, RenderTarget> clipListTargets_;
    int clipListDepth_ = 0;
    int clipListItem_ = -1;
    struct LoopTwin {
        std::unique_ptr<MediaPlayer> player;
        LoopFadeState state;
        double lastUsed = 0.0;
        float weight = 0.0f;
        unsigned long long frame = 0;
    };
    std::map<int, LoopTwin> loopTwins_;
    unsigned long long loopFadeSwaps_ = 0;
    void prewarmMedia();
    void prewarmNextDeck();
    bool ensureEffect(size_t index);
    enum class ProgramKind { Clip, Effect, Transition, Mixer };
    bool programsPrepared(ProgramKind kind, const std::string& name, const std::function<void(std::vector<std::pair<std::string, std::string>>&)>& sources);
    void forgetPrepared(ProgramKind kind, const std::string& name);
    bool clipPrepared(size_t index);
    bool effectPrepared(size_t index);
    bool transitionPrepared(const std::string& name);
    bool mixerPrepared(const std::string& name, const std::string& body);
    bool thumbnailPrograms(size_t index);
    int nextColdEffect() const;
    void warmPrograms();
    std::map<std::pair<ProgramKind, std::string>, std::vector<std::uint64_t>> preparing_;
    bool asyncPrograms_ = false;
    int warmEffect_ = -1;
    void uploadAudio();
    struct MixerProgram {
        std::string body;
        std::array<float, kParamCount> controls{};
        NodeInputs inputs;
        NodeLocations node;
        GLuint id = 0;
        bool failed = false;
        std::string error;
    };
    std::map<std::string, MixerProgram> mixers_;
    std::map<std::string, MixerProgram> replacedMixers_;
    void dropReplacedMixer(const std::string& name);
    const MixerProgram* readyMixer(const std::string& name);
    void prepareNodeInputs(const NodeInputs& inputs, bool thumbnail = false);
    bool nodeInputsLoaded(const NodeInputs& inputs);
    bool replaceable(unsigned long long staleSince, const NodeInputs& inputs);
    void prepareNodePicture(const NodePicture& picture, NodePictureState& state, bool thumbnail);
    void drawNodeText(const NodePicture& picture, NodePictureState& state, bool wait);
    void drawNodeVideo(const NodePicture& picture, NodePictureState& state);
    void updateNodeImage(const NodePicture& picture, NodePictureState& state);
    void bindNodeInputs(const NodeLocations& at, const NodeInputs& inputs, const ShaderPassState* memory, float aspect, bool person);
    void unbindNodeInputs(const NodeLocations& at);
    void releaseNodePictures(bool all);
    NodeLut nodeLut(const std::string& name);
    GLuint nodeDepthTexture();
    void captureNodeDepth(const RenderTarget& picture);
    std::uint32_t clipStartStamp(int owner) const;
    std::array<float, kNodeInputCount> nodeInputs_{};
    std::map<std::string, NodePictureState> nodePictures_;
    NodeImageLoader nodeImageLoader_;
    NodeSignalSource* nodeSignals_ = nullptr;
    std::uint32_t chainStarts_ = 0;
    float flux_ = 0.0f;
    void renderNodeMonitor();
    void releaseNodeMonitor();
    void captureNodeMonitorSource(int layer, const RenderTarget& picture);
    NodeMonitorRequest nodeMonitorRequest_;
    NodeMonitorState nodeMonitor_;
    std::vector<float> lastSpectrum_;
    void computeEffective();
    void pushCompTempo();
    void pullClockTempo();
    void computeEffectiveFor(const std::array<Layer, kLayerCount>& layers, const std::array<LayerGroup, kGroupCount>& groups, const Master& master, std::array<Effective, kLayerCount>& effective, float& level, ColorGrade& grade) const;
    bool ensureTransitionTargets();
    void updateQuality();
    bool adaptSceneEffects();
    void destroyTransitionTargets();
    void endTransition();
    bool buildTransitionPrograms(std::string& error);
    void destroyTransitionPrograms();
    bool ensureCustomTransition(const std::string& name);
    void destroyCustomTransitions();
    void customTransitionPass(const CustomTransitionProgram& program, const RenderTarget& a, const RenderTarget& b, float progress, const ShaderValues& values, bool opaque, const RenderTarget& destination);
    void mixPictures(const RenderTarget& a, const RenderTarget& b, const PictureMix& mix, const RenderTarget& destination);
    bool videoWipePass(const RenderTarget& a, const RenderTarget& b, const videotrans::Doc& doc, const PictureMix& mix, const RenderTarget& destination);
    const videotrans::Doc* videoTransitionDoc(const std::string& name) const;
    VideoWipe* primedWipe(const std::string& name);
    VideoWipe* runningWipe(const std::string& name, const videotrans::Doc& doc, double start);
    bool primeWipe(VideoWipe& wipe, const videotrans::Doc& doc);
    void serviceVideoWipes();
    std::vector<std::string> usedTransitions() const;
    void serviceTransitions();
    void releaseUnusedTransitions();
    void renderTransitionPreview();
    void renderTransitionStill();
    void endPreparing();
    void cuePreparedClip(int layer, int column);
    void cuePreparedColumn(int column);
    void servicePreparedDeck();
    void renderPreparedDeck();
    bool ensurePreparedTargets();
    void swapPreparedTargets();
    void releasePreparedTargets();
    void keepPreparedFeedback();
    void fillPreparedLayers();
    bool preparedPlayingClip(int clip) const;
    bool mediaBusyOnAir(int clip) const;
    void drawMediaAsItIs(MediaPlayer& player, float scale, FitMode fit);
    struct RunningVideo {
        int clip = -1;
        int layer = 0;
        double clock = 0.0;
        double startBeat = 0.0;
        ClipPlayback playback;
    };
    std::vector<RunningVideo> runningVideos() const;
    void letVideosRunOn(const std::vector<RunningVideo>& running, const std::array<bool, kLayerCount>& settled);
    bool sharesMedia(int clip, int instance, double clock);
    void drawMediaAgain(int clip, float scale, FitMode fit);
    void keepStills(int clip);
    bool drawStill(int clip, int instance, const RenderTarget& target);
    void swapOutTimes();
    void startColumnsWithDeck();
    void followStayingLayers();
    bool generatorStays(int layer, int clip) const;
    void handOverRoutes(bool carryOver);
    std::uint64_t preparedBytes() const;
    void stepCover(double dt);
    bool ensureCoverProgram();
    void serviceCoverPicture();
    void drawCoverPicture();
    void applyCover();
    void coverInPlace(int way, RenderTarget& target);
    void coverBeside(int way, const RenderTarget* live);
    void drawWithLevel(GLuint texture, const RenderTarget& target, float level, bool opaque, bool add);
    GLuint coveredTexture(int way) const;
    GLuint coveredBus(int which) const;
    GLuint coveredSlice(int slot) const;
    void releaseCoverWays();
    void destroyCover();
    std::uint64_t coverBytes() const;
    bool restUnderCover();
    void finishFrame(bool profiling, size_t slot);
    void drawStrip();
    int lineUpClip(const std::string& name) const;
    void applyLineUpPicture(LineUpPicture& picture, const LineUpShown& shown, bool soft);
    void serviceLineUpPictures();
    void drawLineUpPicture(int which, int instance, const Layer& source, float scale, double clock, const RenderTarget& target, FitMode fit);
    void runLaunch(const LaunchRequest& request);
    void serviceAutopilot();
    void serviceColumnPilots();
    double columnClipSeconds(int column, int group);
    void triggerGroupColumn(int group, int column);

public:
    void triggerGroupColumnNow(int group, int column) {
        if (group >= 0 && group < kGroupCount && column >= 0 && column < kColumnCount) {
            triggerGroupColumn(group, column);
        }
    }

private:
    void armAutopilot(int layer, bool automatic);
    RenderTarget* renderDeck(const std::array<Layer, kLayerCount>& layers, const std::array<LayerGroup, kGroupCount>& groups, const Master& master, const std::array<Effective, kLayerCount>& effective, const std::array<double, kLayerCount>& clocks, int feedbackSet, bool updatePreviews, RenderTarget* landing = nullptr);
    bool ensureMixTargets(bool groups);
    void destroyMixTargets();
    void applyTransform(const Transform& transform, RenderTarget*& in, RenderTarget*& out);
    void applySliceTransform(const EffectSlot& slot, const Transform& transform, RenderTarget*& in, RenderTarget*& out);
    void placeEffect(const EffectSlot& slot, const FeedbackTarget* feedback, int index, const std::array<float, kParamCount>& still, const std::array<float, kParamCount>& values, float amount, RenderTarget*& in, RenderTarget*& out);
    void mixPlaced(const RenderTarget& original, float amount, int blend, RenderTarget*& in, RenderTarget*& out);
    int chainSlotKey(const FeedbackTarget* feedback, int slot) const;
    Transform smoothedTransform(const FeedbackTarget* feedback, int slot, const Transform& target, float glide);
    void transformPass(const RenderTarget& source, const RenderTarget& destination, const Transform& transform, const TransformFrame& frame, GLuint maskTexture, int mirror = 0, int sliceMode = 0, int blendStep = 0);
    GLuint sliceMaskTexture(const SliceInfo& info);
    void releaseSliceMasks(bool all);
    void mixPass(const RenderTarget* neutral, const RenderTarget* a, const RenderTarget* b, const CrossGains& gains, bool neutralBelow, float backgroundAlpha, const RenderTarget& destination);
    void finalPass(const RenderTarget& source, const ColorGrade& grade, float level, const RenderTarget& destination);
    void settleDeck(RenderTarget* result, const ColorGrade& grade, float level, RenderTarget& destination);
    void applyColorStageFrom(const RenderTarget& source);
    void transitionPass(const RenderTarget& a, const RenderTarget& b, float progress, int type, bool opaque, const RenderTarget& destination);
    RenderTarget* applyLayerFade(int layer, int clipIndex, const Layer& source, RenderTarget* result, RenderTarget* spare);
    bool ensureFadeTargets(int layer, int width, int height);
    void destroyFadeTargets();
    void setAudioUniforms(GLint audio, GLint kick, GLint audioTex);
    std::chrono::system_clock::time_point wallNow() const;
    void setClockUniforms(GLint wallClock, GLint date);
    const WallClock& frameWallClock();
    struct AudioRow {
        GLuint texture = 0;
        int columns = 0;
        unsigned long long frame = ~0ull;
    };
    const AudioRow& audioRow(bool wave, int columns);
    void releaseAudioRows();
    std::uint32_t chainAnimationSeed(const FeedbackTarget* feedback, int slot, size_t param) const;
    void drawClip(const ClipProgram& clip, float time, float beat, float bpm, float width, float height, const std::array<float, 3>& colorA, const std::array<float, 3>& colorB, bool rainbow, float scale);
    RenderTarget* runChain(const EffectChain& slots, FeedbackTarget* feedback, bool* feedbackUsed, RenderTarget* source, RenderTarget* scratch, int deck, int owner);
    FeedbackTarget* chainFeedback(int chain) { return &feedback_[static_cast<size_t>(chain * kMaxEffectSlots)]; }
    bool* chainUsed(int chain) { return &feedbackUsed_[static_cast<size_t>(chain * kMaxEffectSlots)]; }
    void drawLayerSource(int clipIndex, int instance, const Layer& layer, const ClipPlayback& playback, float scale, double clock, const RenderTarget& target, bool worldOwner = false, bool inWorld = false, FitMode fit = FitMode::Fit);
    void releaseClipProgram(ClipProgram& clip);
    void dropClip(size_t index);
    void dropEffect(size_t index);
    bool buildAdvancedClip(size_t index, const ClipDef& def, ClipProgram& clip);
    bool buildPlanPasses(const ShaderPlan& plan, bool shadertoy, const std::string& name, std::vector<PassProgram>& passes, std::string& errors);
    PassProgram passProgramFor(GLuint program, const ShaderPlan& plan) const;
    void servicePlayground();
    void startPlaygroundBuild();
    bool pollPlaygroundBuild();
    void finishPlaygroundBuild(bool success, const std::string& errors);
    void drawPlayground();
    void destroyPlaygroundBuild();
    bool unpremultiplyInto(const RenderTarget& source);
    bool layerSourceHasAlpha(int clipIndex) const;
    RenderTarget* runPlanEffect(size_t effectIndex, int stateKey, const EffectSlot& slot, const std::array<float, kParamCount>& params, float mixAmount, RenderTarget* in, RenderTarget* out);
    bool allocateShaderState(ShaderPassState& state, size_t clipIndex, const ShaderPlan& plan, int width, int height, std::string& error, std::string& note);
    void drawShaderInstance(size_t clipIndex, int instance, const std::array<float, 3>& colorA, const std::array<float, 3>& colorB, bool rainbow, float scale, double clock, const RenderTarget& target, const ShaderValues& stored);
    void runShaderPasses(const ShaderPlan& plan, const std::vector<PassProgram>& programs, ShaderPassState& state, const std::array<float, 3>& colorA, const std::array<float, 3>& colorB, bool rainbow, float scale, double clock, float beat, float bpm, const RenderTarget& target, bool thumbnail, const ShaderValues& values, const RenderTarget* picture, float mixAmount, const RenderTarget* second = nullptr, float progress = 0.0f);
    void renderShaderThumbnail(size_t clipIndex, const RenderTarget& target);
    void releaseIdleShaderStates();
    void serviceMemory();
    void sampleDriverMemory();
    void trimMemory(std::uint64_t estimate, std::uint64_t target);
    std::vector<char> activeAndNextCells(size_t count, bool includeNext) const;
    void restartShaders(bool carryOver);
    void forgetChains();
    void restartShaderLayer(int layer);
    void clearShaderStates(int clipIndex);
    int resolveMediaClip(const std::string& name) const;
    bool fitPreview(RenderTarget& target, int longest);
    void renderPreview();
    void pollGpuQueries();
    void downsample(const RenderTarget& source, const RenderTarget& target);
    void prepareSpout(int slot);
    bool drawSpout(int slot, float scale, FitMode fit = FitMode::Fit);
    void serviceSpout();
    void prepareLive(const ClipDef& def);
    void prepareLiveSlot(LiveKind kind, int slot);
    void servicePerson();
    bool drawLive(const ClipDef& def, float scale, FitMode fit = FitMode::Fit);
    void serviceLive();
    LiveInput* liveSlot(LiveKind kind, int slot);
    static size_t liveIndex(LiveKind kind, int slot) { return static_cast<size_t>(kind == LiveKind::Ndi ? 0 : (kind == LiveKind::Camera ? kLiveInputSlots : (kind == LiveKind::Plugin ? kLiveInputSlots * 2 : kLiveInputSlots * 3))) + static_cast<size_t>(slot); }
    void blit(const RenderTarget& source, const RenderTarget& target);

    struct PlaygroundPending {
        GLuint program = 0;
        GLuint vs = 0;
        GLuint fs = 0;
        std::string label;
    };

    struct Playground {
        bool wanted = false;
        bool hasFrame = false;
        bool restart = false;
        bool building = false;
        bool buildSucceeded = false;
        bool queued = false;
        double clock = 0.0;
        std::string queuedText;
        std::uint64_t queuedRevision = 0;
        std::uint64_t buildRevision = 0;
        std::shared_ptr<const ShaderPlan> buildPlan;
        bool buildShadertoy = false;
        std::vector<PlaygroundPending> pending;
        std::chrono::steady_clock::time_point buildStarted;
        std::shared_ptr<const ShaderPlan> plan;
        ClipProgram clip;
        ShaderPassState state;
        RenderTarget target;
        shaderedit::PreviewGovernor governor;
        std::array<GLuint, 2> queries{};
        std::array<bool, 2> queryPending{};
        std::array<bool, 2> queryStale{};
        int querySlot = 0;
        ShaderPlaygroundStatus status;
    };

    std::vector<ClipProgram> clips_;
    std::map<int, ShaderPassState> shaderStates_;
    Playground playground_;
    std::array<GLuint, 4> channelSamplers_{};
    GLuint blackTexture_ = 0;
    unsigned long long shaderBudget_ = kShaderBufferBudgetBytes;
    MemoryPolicy memoryPolicy_;
    std::uint64_t effectiveBudget_ = 0;
    Diagnostics diagnostics_;
    HardwareSyncStatus hardwareSync_;
    gpudiag::PressureLadder pressure_;
    gpudiag::TrafficMeter traffic_;
    gpudiag::DriverMemory driverMemory_;
    bool driverMemoryDisabled_ = false;
    double driverSampledAt_ = -1.0e9;
    double memoryClock_ = 0.0;
    double memoryCheckAt_ = -1.0e9;
    unsigned long long lastStreamedBytes_ = 0;
    std::uint64_t releasedBytes_ = 0;
    std::uint64_t releasedCount_ = 0;
    int appliedPressure_ = 0;
    std::vector<EffectProgram> effects_;
    CompositeProgram composite_;
    BlendProgram blend_;
    BlendProgram rack_;
    std::map<std::pair<int, int>, RenderTarget> rackTargets_;
    std::map<const RenderTarget*, std::uint64_t> spareUse_;
    void noteSpareUse(const RenderTarget& target);
    void releaseIdleSpares(bool everything);
    std::size_t spareBytes() const;
    int rackDepth_ = 0;
    MixProgram mix_;
    TransformProgram transform_;
    std::vector<SliceInfo> slices_;
    std::map<std::pair<int, std::uint32_t>, SliceMaskTexture> sliceMasks_;
    unsigned long long transformPassCount_ = 0;
    FinalProgram final_;
    TransitionProgram transition_program_;
    WipeProgram wipe_;
    GLuint sampleProgram_ = 0;
    ThumbProgram thumb_;
    SpoutProgram spoutProgram_;
    MediaProgram mediaProgram_;
    VideoGpu videoGpu_;
    ColorStage colorStage_;
    RenderTarget colorScratch_;
    LinearCompose linearSettings_;
    LinearComposeStatus linearStatus_;
    LinearProgram compositeLin_;
    LinearProgram blendLin_;
    LinearProgram encodeLin_;
    RenderTarget linA_;
    RenderTarget linB_;
    bool linearFailed_ = false;
    bool buildLinearPrograms();
    void destroyLinear();
    bool ensureLinearTargets();
    void linearEncodePass(const RenderTarget& source, const RenderTarget& destination);
    ColorStageStatus colorStatus_;
    bool colorActive_ = false;
    float colorStrength_ = 1.0f;
    bool graphOptimizer_ = true;
    bool sceneMaterialBindings_ = true;
    bool sceneCameraMoves_ = true;
    bool sceneWorlds_ = true;
    int worldLayers_ = 0;
    GraphStats graphStats_;
    void applyColorStage();
    VideoDecodeMode videoMode_ = VideoDecodeMode::Auto;
    flow::Settings flowSettings_;
    bool hapDirect_ = true;
    bool gpuConversion_ = true;
    bool zeroCopy_ = false;
    std::string videoGpuChoice_ = "auto";
    std::vector<std::unique_ptr<MediaPlayer>> media_;
    struct FreshMedia {
        std::unique_ptr<MediaPlayer> player;
        bool started = false;
        int frames = 0;
    };
    std::map<size_t, FreshMedia> freshMedia_;
    std::vector<std::unique_ptr<GeneratorPlayer>> generators_;
    std::vector<size_t> deferredGeneratorThumbs_;
    GeneratorGl generatorGl_;
    int particleLimit_ = particles::kDefaultLimit;
    bool gpuParticles_ = false;
    int gpuParticleBudgetMb_ = gpuparticles::kDefaultBudgetMb;
    std::unique_ptr<TextPlayer> textEditor_;
    std::unique_ptr<ParticlePlayer> particleEditor_;
    std::string textEditorKey_;
    std::string particleEditorKey_;
    enum class EditorPreviewKind { None, Text, Particles };
    EditorPreviewKind generatorPreviewKind_ = EditorPreviewKind::None;
    text::TextDoc generatorPreviewText_;
    particles::Params generatorPreviewParticles_;
    double generatorPreviewClock_ = 0.0;
    RenderTarget generatorPreview_;
    bool generatorPreviewReady_ = false;
    bool chainPreviewRequested_ = false;
    EffectChain chainPreviewSlots_{};
    double chainPreviewClock_ = 0.0;
    int chainPreviewClip_ = -2;
    RenderTarget chainPreviewA_;
    RenderTarget alphaScratch_;
    GLuint unpremultiplyProgram_ = 0;
    GLint unpremultiplyTex_ = -1;
    bool chainAlphaAware_ = false;
    double chainSeconds_ = -1.0;
    double chainStartBeat_ = -1.0;
    std::array<double, kLayerCount> layerStartBeat_{};
    double loadTime_ = 0.0;
    double loadBeat_ = 0.0;
    double columnTime_ = -1.0;
    double columnBeat_ = 0.0;
    int columnIndex_ = -1;
    std::uint32_t pilotBag_ = 0;
    std::uint64_t pilotSteps_ = 0;
    std::array<int, kGroupCount> groupColumn_{-1, -1};
    std::array<double, kGroupCount> groupTime_{};
    std::array<std::uint32_t, kGroupCount> groupBag_{};
    std::array<bool, kClipTimecodeInputs> clipTimecodeRunning_{};
    std::array<double, kClipTimecodeInputs> clipTimecodeSeconds_{};
    std::array<double, kClipTimecodeInputs> clipTimecodeFps_{25.0, 25.0};
    std::uint64_t randomJumpSeed_ = 0x9E3779B97F4A7C15ull;
    struct MusicState {
        float held = 0.0f;
        double seconds = 0.0;
        double stamp = -1.0;
    };
    std::unordered_map<int, MusicState> chainMusic_;
    std::unordered_map<const ParamAnimation*, MusicState> targetMusic_;
    std::vector<std::array<float, 3>> paletteColors_;
    std::array<float, 8> groupSound_{};
    bool busCaptureWanted_ = false;
    std::array<RenderTarget, 2> busCapture_;
    std::array<unsigned long long, 2> busCaptureFrame_{};
    Layer coloured(const Layer& layer) const;
    Layer paletteLayer_;
    struct SceneBackdrop {
        GLuint texture = 0;
        int width = 0;
        int height = 0;
        bool linear = false;
    };
    SceneBackdrop sceneBackdrop_;
    bool sceneDepthWanted_ = false;
    GLuint chainDepth_ = 0;
    struct ScenePictureTarget {
        RenderTarget target;
        unsigned long long drawn = 0;
        unsigned long long used = 0;
        bool shown = false;
        const char* problem = nullptr;
    };
    enum class SceneView { Layer, Editor, Thumbnail };
    void prepareScene(ScenePlayer& player, SceneFrame& frame, const Layer& layer, int instance, double clock, SceneView view);
    ScenePicture scenePicture(const PictureSource& source, const Layer& layer, int instance, double clock, SceneView view);
    const char* drawScenePicture(const PictureSource& source, const Layer& layer, int instance, double clock, RenderTarget& target);
    const char* scenePictureClip(const std::string& name, int& clip) const;
    bool sizeScenePicture(RenderTarget& target, int width, int height);
    void copyBackdrop(const RenderTarget& target);
    void initScenePictures();
    bool drawnInLayer(int clip) const;
    void startMedia(int layer);
    void playShared(int clip, MediaPlayer& player, double clock);
    void addSceneRoutes(const std::array<int, kLayerCount>& clipOf, std::vector<routing::Consumer>& consumers) const;
    void serviceScenePictures();
    void releaseScenePictures();
    size_t scenePictureBytes() const;
    std::map<std::string, ScenePictureTarget> scenePictures_;
    std::map<int, MediaTurn> mediaDrawn_;
    std::map<int, unsigned long long> sharedMedia_;
    GLuint pictureProgram_ = 0;
    GLint pictureTexture_ = -1;
    GLint pictureLinear_ = -1;
    GLint pictureSize_ = -1;
    RenderTarget testPicture_;
    void addAnimExtras(const ParamAnimation& anim, MusicState* state, AnimInput& input);
    float chainClipPosition_ = -1.0f;
    RenderTarget chainPreviewB_;
    std::array<FeedbackTarget, kMaxEffectSlots> chainPreviewFeedback_;
    std::array<bool, kMaxEffectSlots> chainPreviewFeedbackUsed_{};
    RenderTarget* chainPreviewResult_ = nullptr;
    void renderEditorPreviews();
    bool drawTextPreview(const text::TextDoc& doc, RenderTarget& target, double clock);
    bool drawParticlePreview(const particles::Params& params, RenderTarget& target, double clock);
    std::vector<size_t> deferredMediaThumbs_;
    std::array<SpoutInput, kSpoutInputSlots> spoutSlots_;
    std::array<std::string, kSpoutInputSlots> spoutNames_;
    std::string spoutExcluded_;
    bool spoutFlip_ = false;
    std::array<double, kSpoutInputSlots> spoutLastUse_{};
    std::array<unsigned long long, kSpoutInputSlots> spoutFrame_{};
    std::array<std::unique_ptr<LiveInput>, static_cast<size_t>(kLiveInputSlots) * 4> liveInputs_;
    std::array<double, static_cast<size_t>(kLiveInputSlots) * 4> liveLastUse_{};
    std::array<unsigned long long, static_cast<size_t>(kLiveInputSlots) * 4> liveFrame_{};
    std::array<std::string, kLiveInputSlots> liveNdi_;
    std::array<std::string, kLiveInputSlots> liveCamera_;
    std::array<std::string, kLiveInputSlots> liveStream_;
    std::unique_ptr<PersonSession> person_;
    person::Settings personSettings_;
    LiveInput* personInput_ = nullptr;
    std::string personNote_;
    bool personExternal_ = false;
    stream::Profile liveStreamProfile_ = stream::Profile::Balanced;
    std::string liveExcluded_;
    PluginHost* plugins_ = nullptr;
    struct PluginFx;
    bool stepPluginGpu(PluginFx& fx, const PluginSourceDesc& source, const RenderTarget& in, const std::array<float, kParamCount>& params, GLuint& texture);
    std::map<const void*, std::shared_ptr<PluginFx>> pluginFx_;
    CameraMode liveMode_;
    std::array<LivePictureOptions, kLiveInputSlots> livePicture_{};
    unsigned long long frameId_ = 0;
    double clock_ = 0.0;
    std::vector<std::string> spoutSenderList_;
    double spoutListedAt_ = -1.0e9;
    RenderTarget layerA_;
    RenderTarget layerB_;
    RenderTarget compA_;
    RenderTarget compB_;
    RenderTarget out_;
    std::array<RenderTarget, 2> deckTex_;
    std::array<RenderTarget, kLayerCount> fadeLast_;
    std::array<RenderTarget, kLayerCount> fadeFrom_;
    std::array<LayerFade, kLayerCount> layerFade_;
    IdleRelease fadeIdle_{300};
    bool fadeUsed_ = false;
    bool transitionTargetsReady_ = false;
    IdleRelease transitionIdle_{300};
    int qualityMode_ = QualityFull;
    double qualityBudgetMs_ = 1000.0 / 60.0;
    QualityController qualityController_;
    QualityController sceneQuality_;
    float layerScale_ = 1.0f;
    std::map<std::pair<int, int>, std::pair<RenderTarget, RenderTarget>> ownLayerTargets_;
    unsigned long long ownLayerTargetsFrame_ = 0;
    RenderTarget layerLoA_;
    RenderTarget layerLoB_;
    std::array<unsigned long long, kLayerCount> hiddenPreviewFrame_{};
    Transition transition_;
    std::map<std::string, CustomTransitionProgram> customTransitions_;
    ShaderPassState customTransitionState_;
    bool transitionOpaque_ = true;
    std::vector<std::string> usedTransitions_;
    std::vector<std::unique_ptr<VideoWipe>> videoWipes_;
    std::map<std::string, TransitionStill> transitionStills_;
    std::array<RenderTarget, 2> samplePictures_;
    RenderTarget transitionPreview_;
    bool previewWanted_ = false;
    std::string previewCustom_;
    int previewBuiltin_ = 0;
    float previewProgress_ = 0.0f;
    std::array<float, kLayerCount> mediaStretch_ = [] {
        std::array<float, kLayerCount> one{};
        one.fill(1.0f);
        return one;
    }();
    ShaderValues previewValues_{};
    double previewStart_ = -2.0;
    PreparedDeck prepared_;
    const RenderTarget& airPicture() const { return preparedPass_ ? prepared_.out : out_; }
    unsigned long long restartGap() const { return preparedPass_ ? kShaderPreparedGapFrames : kShaderRestartGapFrames; }
    DeckView deckView_;
    bool preparedPass_ = false;
    bool sparePlayers_ = false;
    std::vector<unsigned long long> mediaAirFrame_;
    Cover cover_;
    GLuint coverProgram_ = 0;
    GLint coverTex_ = -1;
    GLint coverLevel_ = -1;
    GLint coverOpaque_ = -1;
    LineUpPicture lineUpAir_;
    LineUpPicture lineUpOut_;
    LineUpPicture lineUpPrepared_;
    const LineUpPicture* lineUpPass_ = &lineUpAir_;
    int lineUpDepth_ = 0;
    std::array<Layer, kLayerCount> outLayers_;
    std::array<LayerGroup, kGroupCount> outGroups_;
    Master outMaster_;
    std::array<double, kLayerCount> outClocks_{};
    std::array<Effective, kLayerCount> outEffective_{};
    float outLevel_ = 1.0f;
    ColorGrade outGrade_;
    struct OutStill {
        int clip = -1;
        RenderTarget target;
    };
    std::array<OutStill, kLayerCount> outStills_;
    struct DeckTimes {
        std::array<double, kLayerCount> startBeats{};
        std::array<std::uint32_t, kLayerCount> triggers{};
        std::array<float, kLayerCount> stretch{};
        double loadTime = 0.0;
        double loadBeat = 0.0;
        double columnTime = -1.0;
        double columnBeat = 0.0;
    };
    DeckTimes outTimes_;
    std::array<bool, kLayerCount> staying_{};
    struct DeckPass {
        const std::array<Layer, kLayerCount>* layers = nullptr;
        const std::array<LayerGroup, kGroupCount>* groups = nullptr;
        const std::array<Effective, kLayerCount>* effective = nullptr;
    };
    DeckPass pass_;
    long long cycleSlot_ = -1;
    int feedbackSet_ = 0;
    std::vector<RenderTarget> clipThumbs_;
    std::vector<std::unique_ptr<ScenePlayer>> scenes_;
    SceneRenderer sceneRenderer_;
    std::vector<size_t> deferredThumbs_;
    std::vector<size_t> reloadThumbs_;
    size_t nextThumb_ = 0;
    std::array<RenderTarget, kLayerCount> previews_;
    static constexpr int kGpuQueries = 3;
    std::array<GLuint, kGpuQueries> gpuQueries_{};
    std::array<bool, kGpuQueries> gpuPending_{};
    int gpuSlot_ = 0;
    bool gpuTiming_ = true;
    bool gpuActive_ = false;
    GpuProfiler profiler_;
    double gpuMs_ = 0.0;
    RenderTarget previewA_;
    RenderTarget previewB_;
    std::array<FeedbackTarget, kMaxEffectSlots> previewFeedback_;
    std::array<FeedbackTarget, kMaxEffectSlots> previewClipFeedback_;
    std::array<bool, kMaxEffectSlots> previewClipFeedbackUsed_{};
    std::array<bool, kMaxEffectSlots> previewFeedbackUsed_{};
    RenderTarget* previewResult_ = nullptr;
    bool previewRequested_ = false;
    int previewEffect_ = -1;
    EffectChain previewEffectSlots_{};
    int previewLayer_ = 0;
    int previewColumn_ = 0;
    int previewClip_ = -1;
    int previewLibraryClip_ = -1;
    int previewDeck_ = -1;
    GLuint drawingOverlay_ = 0;
    GLuint drawingProgram_ = 0;
    void drawOverlay();
    double previewClock_ = 0.0;
    double previewLastTime_ = 0.0;
    std::array<bool, kLayerCount> live_{};
    struct RouteCapture {
        std::array<RenderTarget, 2> target;
        std::array<unsigned long long, 2> frame{};
        int current = 0;
    };
    std::array<std::array<RouteCapture, routing::kSlotCount>, routing::kDeckPasses> routeCaptures_;
    routing::CacheTracker routeCache_;
    routing::Plan routePlan_;
    std::array<routing::Source, routing::kSenderCount> senderSources_{};
    std::vector<routing::Source> sliceSources_;
    std::vector<routing::Source> monitorSources_;
    std::array<RenderTarget, routing::kSenderCount> senderTargets_;
    std::array<bool, routing::kSenderCount> senderLive_{};
    static constexpr int kMixPreviewSide = 160;
    RenderTarget mixA_;
    RenderTarget mixB_;
    std::array<RenderTarget, 2> groupTarget_;
    std::array<RenderTarget, 3> mixPreviews_;
    bool mixTargetsReady_ = false;
    bool groupTargetsReady_ = false;
    bool mixTargetsFailed_ = false;
    bool mixPreviewsWanted_ = false;
    bool mixActive_ = false;
    unsigned long long mixPassCount_ = 0;
    bool mixActiveSeen_ = false;
    IdleRelease mixIdle_{300};
    bool routePreviewsWanted_ = false;
    std::array<RenderTarget, routing::kSlotCount> routePreviews_;
    std::array<unsigned long long, routing::kSlotCount> routePreviewFrame_{};
    unsigned long long routeCaptureCount_ = 0;
    bool routeBudgetLogged_ = false;
    static constexpr size_t kRouteBudgetBytes = 512ull * 1024ull * 1024ull;
    static constexpr int kRoutePreviewWidth = 160;
    static constexpr int kRoutePreviewHeight = 90;
    routing::Plan planRouting(const std::array<int, kLayerCount>& clipOf, int deck);
    void routeCapture(int deck, int slot, const RenderTarget& source, const routing::Plan& plan);
    void drawRouted(int sourceIndex, int instance, const RenderTarget& target);
    void serviceRouting();
    void releaseRouting();
    void destroyRouteSlot(int deck, int slot);
    void blitFiltered(const RenderTarget& source, const RenderTarget& target, bool linear);
    static constexpr int kEffectStateBase = 100000;
    static constexpr int kNodeMonitorKey = 900;
    static constexpr int kEffectKeyBase = 1000;
    static constexpr int kChainsPerSet = kLayerCount + 1 + kGroupCount + kLayerCount;
    static constexpr int kClipChainBase = kLayerCount + 1 + kGroupCount;
    static constexpr int kFeedbackSets = 2;
    std::array<FeedbackTarget, kFeedbackSets * kChainsPerSet * kMaxEffectSlots> feedback_;
    std::vector<FeedbackTarget> feedbackPool_;
    unsigned long long feedbackBudget_ = kDefaultFeedbackBudgetBytes;
    bool feedbackReuse_ = true;
    bool feedbackRateIndependent_ = false;
    bool feedbackExactFade_ = false;
    bool feedbackFrozen_ = false;
    int fxBlend_ = 0;
    float flash_ = 0.0f;
    std::map<int, strobe::State> strobes_;
    float strobeLight(int key, const strobe::Settings& settings);
    float frameDelta_ = 0.0f;
    float fadeDelta_ = 0.0f;
    std::map<int, SmoothTransformState> smoothStates_;
    unsigned long long feedbackCreated_ = 0;
    unsigned long long feedbackReused_ = 0;
    unsigned long long feedbackDenied_ = 0;
    bool feedbackReduceLogged_ = false;
    bool feedbackDenyLogged_ = false;
    std::array<bool, kFeedbackSets * kChainsPerSet * kMaxEffectSlots> feedbackUsed_{};
    std::array<int, kFeedbackSets * kLayerCount> clipChainClip_{};
    std::array<double, kLayerCount> layerClock_{};
    struct DriveState {
        LayerDrive drive;
        bool on = false;
        bool once = false;
    };
    bool takeDrive(int layer, double step);
    std::array<DriveState, kLayerCount> drives_{};
    std::array<double, kLayerCount> drivenBeats_ = [] {
        std::array<double, kLayerCount> beats{};
        beats.fill(-1.0);
        return beats;
    }();
    std::array<bool, kLayerCount> heldLayers_{};
    double mediaBeat_ = -1.0;
    struct BeatLoop {
        bool active = false;
        float beats = 1.0f;
        bool catchUp = true;
        double start = 0.0;
        double length = 0.0;
    };
    std::array<BeatLoop, kLayerCount> beatLoop_{};
    std::array<std::array<double, kColumnCount>, kLayerCount> awayClock_{};
    std::array<std::array<double, kColumnCount>, kLayerCount> awayAt_{};
    std::array<std::array<bool, kColumnCount>, kLayerCount> awayKnown_{};
    std::array<std::array<double, kColumnCount>, kLayerCount> guestPlaced_{};
    std::array<std::array<bool, kColumnCount>, kLayerCount> guestStarted_{};
    void rememberAway(int layer);
    void resetPlayState();
    std::array<double, kLayerCount> shownClocks() const;
    bool crossfadeActive_ = false;
    float crossfadeTarget_ = 0.5f;
    std::array<float, kLayerCount> faderOpacity_ = [] { std::array<float, kLayerCount> values{}; values.fill(-1.0f); return values; }();
    FullscreenTriangle triangle_;
    DmxStrip strip_;
    bool stripEnabled_ = false;
    StripShape stripShape_;
    bool stripOnPicture_ = true;
    std::array<float, 8> remoteInputs_{};
    int currentResolution_ = -1;
    double time_ = 0.0;
    double beat_ = 0.0;
    std::array<std::uint32_t, kLayerCount> triggerCounts_{};
    std::uint32_t contentCount_ = 0;
    AutopilotScheduler autopilot_;
    BeatClock beatClock_;
    LaunchQuantizer quantizer_;
    bool exactLaunch_ = false;
    bool launchAutomatic_ = false;
    double clipStartDelay_ = 0.0;
    int crossMode_ = -1;
    float crossPos_ = 0.5f;
    struct OfflineSaved {
        Composition comp;
        int resolution = -1;
        bool paused = false;
        bool blackout = false;
        bool holdOutput = false;
        int quality = QualityFull;
        MemoryPolicy memory;
        BeatClock beatClock;
        bool graphOptimizer = true;
        PluginHost* plugins = nullptr;
        flow::Settings flow;
        person::Settings person;
    };
    bool offline_ = false;
    bool offlineAlpha_ = false;
    OfflineSaved offlineSaved_;
    unsigned long long offlineWaits_ = 0;
    unsigned long long offlineTimeouts_ = 0;
    unsigned long long offlineSkippedLive_ = 0;
    bool offlineAwait(const std::function<bool()>& attempt, const std::function<bool()>& hopeless);
    void forgetPlayState();
    void offlineCold(double startSeconds);
    double offlineStart_ = 0.0;
    double lastCompBpm_ = 0.0;
    double lastClockBpm_ = 0.0;
    bool clockStarted_ = false;
    bool timecodeValid_ = false;
    double timecodeSeconds_ = 0.0;
    std::string trackTitle_;
    AudioFeatures audioInput_;
    AudioInputBands audioInputs_;
    MixxxSignals mixxx_;
    AudioFeatures audio_;
    GLuint audioTexture_ = 0;
    std::map<std::pair<bool, int>, AudioRow> audioRows_;
    WallClock wallClock_;
    unsigned long long wallClockFrame_ = ~0ull;
    std::chrono::system_clock::time_point offlineWallStart_{};
    std::array<Effective, kLayerCount> effective_{};
    float effectiveLevel_ = 1.0f;
    ColorGrade effectiveMasterGrade_;
};

}
