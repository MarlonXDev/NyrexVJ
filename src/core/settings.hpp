#pragma once

#include "audio/audio_routing.hpp"
#include "core/laser.hpp"
#include "core/streamdeck.hpp"

#include "core/cover_settings.hpp"
#include "core/key_binding.hpp"
#include "core/record_name.hpp"
#include "core/color_model.hpp"
#include "core/output_map.hpp"
#include "core/remote_input.hpp"
#include "core/stage.hpp"
#include "core/stream_output.hpp"
#include "core/window_geometry.hpp"
#include "update/update_logic.hpp"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

constexpr int kSpoutInputSlots = 4;
constexpr int kLiveInputSlots = 4;

struct OscOutParam {
    std::string name;
    std::string target;
};

struct ChatCommand {
    std::string command;
    std::string target;
};

constexpr int kExtraAudioInputs = 7;

struct AudioExtraInput {
    std::string device;
    float gain = 1.0f;
    bool mix = true;
};

struct Settings {
    bool checkUpdates = true;
    bool restoreSession = true;
    bool autoInstall = true;
    bool vsync = true;
    int fpsLimit = 60;
    std::string videoDecoder = "auto";
    std::string videoGpu = "auto";
    bool hapDirect = true;
    bool videoZeroCopy = false;
    bool videoGpuConvert = true;
    bool prewarmNext = true;
    bool generatorClips = true;
    bool useProxies = false;
    int proxyWidth = 640;
    int particleLimit = 2048;
    bool gpuParticles = false;
    int gpuParticleBudgetMb = 64;
    std::string convertMode = "ask";
    std::string convertFormat = "auto";
    int convertCacheMb = 4096;
    bool ffmpegHintDismissed = false;
    bool openOutputOnStart = false;
    bool showStatusBar = true;
    int perfBudgetFps = 60;
    int gpuMemoryBudgetMb = 0;
    int gpuMemoryReserveMb = 0;
    bool gpuMemoryTrim = true;
    bool gpuMemoryLowerQuality = false;
    int feedbackBudgetMb = 256;
    bool feedbackReuse = true;
    bool feedbackRateIndependent = false;
    bool feedbackExactFade = false;
    bool graphOptimizer = true;
    bool sceneMaterialBindings = true;
    bool sceneCameraMoves = true;
    bool sceneWorlds = true;
    std::string sceneEffects = "auto";
    int sceneAntialias = -1;
    bool sceneGeometryGraphs = true;
    bool diagWarnings = true;
    int diagP99Percent = 150;
    int diagDroppedPerMinute = 5;
    int diagMemoryPercent = 85;
    int renderQuality = 0;
    bool showTimings = true;
    bool showHardware = false;
    float uiScale = 1.0f;
    bool uiAutoScale = true;
    std::string uiContrast = "standard";
    bool uiKeyboardNav = false;
    bool uiRememberWindowPosition = false;
    int windowWidth = windowgeo::kDefaultWidth;
    int windowHeight = windowgeo::kDefaultHeight;
    bool windowPlaced = false;
    int windowX = 0;
    int windowY = 0;
    bool windowMaximized = false;
    std::string flowMode = "off";
    std::string flowQuality = "balanced";
    int flowBudgetMb = 256;
    int flowShutterPercent = 50;
    bool flowBrightnessSafeCuts = false;
    bool ffglEnabled = false;
    bool audioPluginsEnabled = false;
    std::string depthMode = "off";
    int depthRate = 5;
    std::string personMode = "off";
    std::string personInput = "camera1";
    std::string personQuality = "balanced";
    int personRate = 15;
    int personSensitivity = 50;
    int personSoftness = 50;
    int personStability = 50;
    bool personRobustBackground = false;
    bool colorStage = false;
    std::string colorLut;
    float colorLutStrength = 1.0f;
    bool colorDither = false;
    bool hdrToSdr = false;
    int hdrWhiteNits = 203;
    int hdrPeakNits = 1000;
    bool hdrPeakAuto = false;
    std::string hdrTone = "shoulder";
    bool linearCompose = false;
    bool deepCompose = false;
    std::string linearTone = "clip";
    float linearPeak = 4.0f;
    bool gpuResetDetection = false;
    bool outputWatch = false;
    bool memoryWatch = false;
    UpdateChannel channel = UpdateChannel::Nightly;
    std::array<OutputSpec, kMaxOutputs> outputs = defaultOutputs();
    std::string language = "en";
    std::string theme = "arena";
    int design = 2;
    std::string lastSeenVersion;
    std::string audioDevice;
    std::array<AudioExtraInput, kExtraAudioInputs> audioExtra;
    bool audioInput1Mix = true;
    std::string audioMain = "1";
    std::string audioRecorder = "1";
    bool audioReconnect = true;
    float audioGain = 1.0f;
    bool audioAutoGain = true;
    float audioSmoothing = 0.5f;
    float audioBeatSensitivity = 0.5f;
    float audioEventSensitivity = 0.5f;
    bool audioSyncBpm = false;
    std::string audioTracking = "classic";
    std::string audioTempoRange = "auto";
    std::string audioTempoFold = "off";
    std::string audioSpectrum = "log";
    std::string audioChannel = "mix";
    float audioLatencyMs = 0.0f;
    float audioDelaySeconds = 0.0f;
    bool audioDelayMusicData = true;
    bool clipAudio = false;
    std::string clipAudioDevice;
    std::string cueAudioDevice;
    int clipAudioChannel = 1;
    std::array<ExtraAudioOutputConfig, kExtraAudioOutputs> clipAudioOutputs{};
    int clipAudioBufferMs = 0;
    int clipAudioRate = 48000;
    float clipAudioOffsetMs = 0.0f;
    bool metronome = false;
    std::vector<std::string> colorPalette;
    float metronomeVolume = 0.5f;
    std::vector<std::string> mediaFolders;
    std::vector<std::string> pluginFolders;
    std::vector<std::string> favoriteFolders;
    std::vector<std::string> paletteSets;
    std::vector<std::string> monitorWindows;
    float audioCrossLow = 150.0f;
    float audioCrossHigh = 2000.0f;
    bool spoutEnabled = false;
    std::string spoutName = "NyrexVJ";
    bool ndiEnabled = false;
    bool omtEnabled = false;
    laser::Settings laser;
    std::string laserDac;
    std::string laserDacId;
    StreamDeckSettings streamDeck;
    std::string omtName;
    std::string ndiName = "NyrexVJ";
    bool oscEnabled = false;
    int oscPort = 9010;
    bool oscAllowRemote = false;
    bool oscZeroconf = false;
    RemoteInputConfig remoteInputs;
    bool dmxInEnabled = false;
    int dmxInPort = 6454;
    bool dmxInAllowRemote = false;
    bool apiEnabled = false;
    int apiPort = 9020;
    bool apiAllowRemote = false;
    bool apiWebSocket = false;
    bool apiWebSocketWrite = false;
    std::string apiAllowedOrigins;
    std::string midiDevice;
    std::string launchQuantize = "off";
    bool midiFeedback = false;
    bool midiPickup = false;
    bool midiMiddleC4 = false;
    bool gamepadInput = false;
    bool autoRestart = false;
    bool presetsNewestFirst = false;
    bool browserSingleClick = false;
    bool twitchEnabled = false;
    bool oscQueryEnabled = false;
    bool hoverPreview = true;
    int oscQueryPort = 9012;
    std::string twitchChannel;
    float twitchCooldown = 3.0f;
    std::vector<ChatCommand> twitchCommands;
    int autoRestartDelay = 5;
    std::string midiOutDevice;
    bool oscOutEnabled = false;
    std::string oscOutHost = "127.0.0.1";
    int oscOutPort = 9011;
    int oscOutRate = 60;
    bool oscOutSpectrum = true;
    bool oscOutBundles = true;
    bool oscOutClips = false;
    bool oscOutLive = false;
    bool oscOutAllChanges = false;
    bool outputShowFps = false;
    float deckZoom = 1.0f;
    bool watchMediaFolders = false;
    std::string defaultLoop = "loop";
    std::string defaultStart = "restart";
    std::string defaultLayerBlend = "Normal";
    float nudgePercent = 8.0f;
    std::array<int, 4> monitors{-1, -1, -1, -1};
    std::vector<KeyBinding> keyBindings;
    std::vector<OscOutParam> oscOutParams;
    DmxConfig dmx;
    VrchatConfig vrchat;
    std::array<std::string, kSpoutInputSlots> spoutInputs;
    bool spoutInputFlip = false;
    std::array<std::string, kLiveInputSlots> ndiInputs;
    bool ndiReceive16 = false;
    std::array<std::string, kLiveInputSlots> cameraInputs;
    std::array<int, kLiveInputSlots> cameraPicture{};
    bool streamInputEnabled = false;
    std::array<std::string, kLiveInputSlots> streamInputs;
    int streamProfile = 1;
    bool streamListenAnyAddress = false;
    int cameraWidth = 1280;
    int cameraHeight = 720;
    int cameraFps = 30;
    std::string syncMode = "manual";
    float syncLatencyMs = 0.0f;
    bool syncBarAlign = true;
    std::string syncTempoFold = "auto";
    bool djLinkEnabled = false;
    int djLinkPlayer = 0;
    bool linkEnabled = false;
    int linkQuantum = 4;
    bool linkSendTempo = false;
    bool linkStartStop = false;
    bool linkBridgeEnabled = false;
    std::string linkBridgeConsent;
    bool stageLinqEnabled = false;
    bool mixxxEnabled = false;
    std::string mixxxDevice;
    int mixxxDeck = 0;
    std::string ltcDevice;
    std::string ltcDevice2;
    std::string netSyncRole = "off";
    int netSyncPort = 9030;
    bool netSyncAllowRemote = false;
    std::string netSyncHost = "127.0.0.1";
    std::string netSyncName;
    bool netSyncFollowControls = true;
    bool netSyncFollowClips = true;
    bool netSyncFollowClock = true;
    bool failoverEnabled = false;
    bool failoverAutoTakeover = false;
    float failoverLostAfter = 5.0f;
    bool failoverHoldOutputs = true;
    int failoverLeaderPort = 0;
    bool cuesEnabled = true;
    bool timelineEnabled = false;
    bool confirmQuit = true;
    std::string defaultTrigger = "normal";
    std::string defaultTarget = "own";
    int clipStartDelayMs = 0;
    std::string timelineSource = "auto";
    std::string timelineLost = "hold";
    std::string timelineOverride = "segment";
    std::string eventMode = "off";
    std::string scheduleMode = "off";
    std::string lineUpMode = "off";
    int planWarnSeconds = 60;
    int planGraceSeconds = 120;
    CoverSettings cover;
    bool softShowLoad = true;
    std::string djShowMode = "off";
    bool offlineEnabled = false;
    int offlineTickMs = 24;
    int offlineMemoryMb = 3072;
    std::string offlineFolder;
    bool collabEnabled = false;
    int collabPort = 9040;
    bool collabAllowRemote = false;
    std::string collabHost = "127.0.0.1";
    std::string collabName;
    bool collabAutoShare = false;
    bool collabProtectLive = true;
    bool collabTls = true;
    std::string collabTlsCert;
    std::string collabTlsKey;
    bool collabJoinTls = false;
    std::string djShowSet;
    std::string djTitleFile;
    std::string pixelMapMode = "off";
    bool outputFrameLock = true;
    bool hardwareSwapGroup = false;
    bool swapGroupBarrier = false;
    std::string senderSpout = "master";
    std::string senderNdi = "master";
    std::string senderRecord = "master";
    std::string recordProfile = "h264";
    int recordWidth = 0;
    int recordHeight = 0;
    int recordFps = 60;
    int recordQuality = 70;
    bool recordAudio = true;
    bool recordCrashSafe = true;
    int recordStartAt = 0;
    std::string recordFrom;
    int recordLengthKind = 0;
    float recordLength = 8.0f;
    bool recordIntoCell = false;
    std::string recordFolder;
    std::string recordName = kDefaultRecordName;
    bool recordPerDj = false;
    std::string snapshotFolder;
    streamout::Settings streamOut;
    std::string sdiFrom;
    std::string webcamFrom;
};

struct SettingsFileNote {
    bool newer = false;
    bool backedUp = false;
    std::string savedBy;
    std::string backup;
};

bool loadSettings(Settings& settings);
SettingsFileNote inspectSettingsFile(const std::filesystem::path& file, const std::string& currentVersion);
bool settingsFileExists();
bool backupSettingsForVersion(const std::string& version, std::string& backupName);
void applyNewInstallDefaults(Settings& settings);
bool saveSettings(const Settings& settings);
bool saveSettings(const Settings& settings, std::string* problem);

}
