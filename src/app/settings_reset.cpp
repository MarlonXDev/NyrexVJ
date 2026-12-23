#include "app/settings_reset.hpp"

#include "app/settings_pages.hpp"
#include "core/settings.hpp"

#include <memory>

namespace nvj {

namespace {

void resetAudio(Settings& s, const Settings& fresh) {
    s.audioGain = fresh.audioGain;
    s.audioSmoothing = fresh.audioSmoothing;
    s.audioBeatSensitivity = fresh.audioBeatSensitivity;
    s.audioSyncBpm = fresh.audioSyncBpm;
    s.audioTracking = fresh.audioTracking;
    s.audioAutoGain = fresh.audioAutoGain;
    s.audioTempoRange = fresh.audioTempoRange;
    s.audioTempoFold = fresh.audioTempoFold;
    s.audioDelaySeconds = fresh.audioDelaySeconds;
    s.audioDelayMusicData = fresh.audioDelayMusicData;
    s.audioEventSensitivity = fresh.audioEventSensitivity;
    s.audioSpectrum = fresh.audioSpectrum;
    s.audioChannel = fresh.audioChannel;
    s.audioLatencyMs = fresh.audioLatencyMs;
    s.audioCrossLow = fresh.audioCrossLow;
    s.audioCrossHigh = fresh.audioCrossHigh;
    s.audioReconnect = fresh.audioReconnect;
    s.audioInput1Mix = fresh.audioInput1Mix;
    s.audioMain = fresh.audioMain;
    s.audioRecorder = fresh.audioRecorder;
    for (size_t i = 0; i < s.audioExtra.size(); ++i) {
        s.audioExtra[i].gain = fresh.audioExtra[i].gain;
        s.audioExtra[i].mix = fresh.audioExtra[i].mix;
    }
}

void resetSync(Settings& s, const Settings& fresh) {
    s.syncMode = fresh.syncMode;
    s.syncLatencyMs = fresh.syncLatencyMs;
    s.syncBarAlign = fresh.syncBarAlign;
    s.syncTempoFold = fresh.syncTempoFold;
    s.djLinkEnabled = fresh.djLinkEnabled;
    s.djLinkPlayer = fresh.djLinkPlayer;
    s.linkEnabled = fresh.linkEnabled;
    s.linkQuantum = fresh.linkQuantum;
    s.linkSendTempo = fresh.linkSendTempo;
    s.linkStartStop = fresh.linkStartStop;
    s.stageLinqEnabled = fresh.stageLinqEnabled;
    s.mixxxEnabled = fresh.mixxxEnabled;
    s.mixxxDeck = fresh.mixxxDeck;
    s.netSyncRole = fresh.netSyncRole;
    s.netSyncAllowRemote = fresh.netSyncAllowRemote;
    s.netSyncFollowControls = fresh.netSyncFollowControls;
    s.netSyncFollowClips = fresh.netSyncFollowClips;
    s.netSyncFollowClock = fresh.netSyncFollowClock;
    s.cuesEnabled = fresh.cuesEnabled;
}

void resetOutput(Settings& s, const Settings& fresh) {
    s.vsync = fresh.vsync;
    s.fpsLimit = fresh.fpsLimit;
    s.outputShowFps = fresh.outputShowFps;
    s.outputFrameLock = fresh.outputFrameLock;
    s.hardwareSwapGroup = fresh.hardwareSwapGroup;
    s.swapGroupBarrier = fresh.swapGroupBarrier;
    s.softShowLoad = fresh.softShowLoad;
    CoverSettings cover = fresh.cover;
    cover.clip = s.cover.clip;
    cover.color = s.cover.color;
    s.cover = cover;
}

void resetRecording(Settings& s, const Settings& fresh) {
    s.recordProfile = fresh.recordProfile;
    s.recordWidth = fresh.recordWidth;
    s.recordHeight = fresh.recordHeight;
    s.recordFps = fresh.recordFps;
    s.recordQuality = fresh.recordQuality;
    s.recordAudio = fresh.recordAudio;
    s.recordCrashSafe = fresh.recordCrashSafe;
    s.recordStartAt = fresh.recordStartAt;
    s.recordFrom = fresh.recordFrom;
    s.recordLengthKind = fresh.recordLengthKind;
    s.recordLength = fresh.recordLength;
    s.recordIntoCell = fresh.recordIntoCell;
    s.recordPerDj = fresh.recordPerDj;
}

void resetVideo(Settings& s, const Settings& fresh) {
    s.videoDecoder = fresh.videoDecoder;
    s.videoGpu = fresh.videoGpu;
    s.hapDirect = fresh.hapDirect;
    s.videoZeroCopy = fresh.videoZeroCopy;
    s.videoGpuConvert = fresh.videoGpuConvert;
    s.prewarmNext = fresh.prewarmNext;
    s.useProxies = fresh.useProxies;
    s.proxyWidth = fresh.proxyWidth;
    s.convertMode = fresh.convertMode;
    s.convertFormat = fresh.convertFormat;
    s.convertCacheMb = fresh.convertCacheMb;
    s.flowMode = fresh.flowMode;
    s.flowQuality = fresh.flowQuality;
    s.flowBudgetMb = fresh.flowBudgetMb;
    s.flowShutterPercent = fresh.flowShutterPercent;
    s.flowBrightnessSafeCuts = fresh.flowBrightnessSafeCuts;
    s.depthMode = fresh.depthMode;
    s.depthRate = fresh.depthRate;
    s.personMode = fresh.personMode;
    s.personQuality = fresh.personQuality;
    s.personRate = fresh.personRate;
    s.personSensitivity = fresh.personSensitivity;
    s.personSoftness = fresh.personSoftness;
    s.personStability = fresh.personStability;
    s.personRobustBackground = fresh.personRobustBackground;
    s.colorStage = fresh.colorStage;
    s.colorLutStrength = fresh.colorLutStrength;
    s.colorDither = fresh.colorDither;
    s.hdrToSdr = fresh.hdrToSdr;
    s.hdrWhiteNits = fresh.hdrWhiteNits;
    s.hdrPeakNits = fresh.hdrPeakNits;
    s.hdrPeakAuto = fresh.hdrPeakAuto;
    s.hdrTone = fresh.hdrTone;
    s.linearCompose = fresh.linearCompose;
    s.deepCompose = fresh.deepCompose;
    s.linearTone = fresh.linearTone;
    s.linearPeak = fresh.linearPeak;
}

void resetStage(Settings& s, const Settings& fresh) {
    DmxConfig dmx = fresh.dmx;
    dmx.lanes = s.dmx.lanes;
    dmx.artnetHost = s.dmx.artnetHost;
    dmx.artnetBind = s.dmx.artnetBind;
    dmx.artnetPort = s.dmx.artnetPort;
    dmx.artnetNet = s.dmx.artnetNet;
    dmx.artnetFirstUniverse = s.dmx.artnetFirstUniverse;
    dmx.sacnHost = s.dmx.sacnHost;
    dmx.sacnBind = s.dmx.sacnBind;
    dmx.sacnFirstUniverse = s.dmx.sacnFirstUniverse;
    dmx.input.artnetFirst = s.dmx.input.artnetFirst;
    dmx.input.sacnFirst = s.dmx.input.sacnFirst;
    dmx.input.sacnBind = s.dmx.input.sacnBind;
    dmx.input.followers = s.dmx.input.followers;
    s.dmx = dmx;
    VrchatConfig vrchat = fresh.vrchat;
    vrchat.params = s.vrchat.params;
    vrchat.host = s.vrchat.host;
    vrchat.port = s.vrchat.port;
    vrchat.chatText = s.vrchat.chatText;
    s.vrchat = vrchat;
}

void resetControl(Settings& s, const Settings& fresh) {
    s.oscEnabled = fresh.oscEnabled;
    s.oscPort = fresh.oscPort;
    s.oscAllowRemote = fresh.oscAllowRemote;
    s.oscZeroconf = fresh.oscZeroconf;
    s.oscQueryEnabled = fresh.oscQueryEnabled;
    s.oscQueryPort = fresh.oscQueryPort;
    s.dmxInEnabled = fresh.dmxInEnabled;
    s.dmxInPort = fresh.dmxInPort;
    s.dmxInAllowRemote = fresh.dmxInAllowRemote;
    s.remoteInputs.motion = fresh.remoteInputs.motion;
    s.remoteInputs.motionPort = fresh.remoteInputs.motionPort;
    s.remoteInputs.motionRemote = fresh.remoteInputs.motionRemote;
    s.apiEnabled = fresh.apiEnabled;
    s.apiPort = fresh.apiPort;
    s.apiAllowRemote = fresh.apiAllowRemote;
    s.apiWebSocket = fresh.apiWebSocket;
    s.apiWebSocketWrite = fresh.apiWebSocketWrite;
    s.midiFeedback = fresh.midiFeedback;
    s.midiPickup = fresh.midiPickup;
    s.midiMiddleC4 = fresh.midiMiddleC4;
    s.gamepadInput = fresh.gamepadInput;
    s.twitchEnabled = fresh.twitchEnabled;
    s.twitchCooldown = fresh.twitchCooldown;
    s.oscOutEnabled = fresh.oscOutEnabled;
    s.oscOutRate = fresh.oscOutRate;
    s.oscOutSpectrum = fresh.oscOutSpectrum;
    s.oscOutBundles = fresh.oscOutBundles;
    s.oscOutClips = fresh.oscOutClips;
    s.oscOutLive = fresh.oscOutLive;
    s.oscOutAllChanges = fresh.oscOutAllChanges;
    s.streamDeck.enabled = fresh.streamDeck.enabled;
    s.streamDeck.brightness = fresh.streamDeck.brightness;
    s.streamDeck.mode = fresh.streamDeck.mode;
    s.streamDeck.firstLayer = fresh.streamDeck.firstLayer;
}

void resetGeneral(Settings& s, const Settings& fresh) {
    s.restoreSession = fresh.restoreSession;
    s.openOutputOnStart = fresh.openOutputOnStart;
    s.autoRestart = fresh.autoRestart;
    s.autoRestartDelay = fresh.autoRestartDelay;
    s.confirmQuit = fresh.confirmQuit;
    s.defaultLoop = fresh.defaultLoop;
    s.defaultStart = fresh.defaultStart;
    s.defaultTrigger = fresh.defaultTrigger;
    s.defaultTarget = fresh.defaultTarget;
    s.clipStartDelayMs = fresh.clipStartDelayMs;
    s.defaultLayerBlend = fresh.defaultLayerBlend;
    s.nudgePercent = fresh.nudgePercent;
}

void resetAppearance(Settings& s, const Settings& fresh) {
    s.theme = fresh.theme;
    s.uiScale = fresh.uiScale;
    s.uiAutoScale = fresh.uiAutoScale;
    s.uiContrast = fresh.uiContrast;
    s.uiKeyboardNav = fresh.uiKeyboardNav;
    s.uiRememberWindowPosition = fresh.uiRememberWindowPosition;
    s.showStatusBar = fresh.showStatusBar;
}

void resetPerformance(Settings& s, const Settings& fresh) {
    s.vsync = fresh.vsync;
    s.fpsLimit = fresh.fpsLimit;
    s.gpuResetDetection = fresh.gpuResetDetection;
    s.outputWatch = fresh.outputWatch;
    s.memoryWatch = fresh.memoryWatch;
    s.perfBudgetFps = fresh.perfBudgetFps;
    s.showTimings = fresh.showTimings;
    s.showHardware = fresh.showHardware;
    s.renderQuality = fresh.renderQuality;
    s.particleLimit = fresh.particleLimit;
    s.gpuParticles = fresh.gpuParticles;
    s.gpuParticleBudgetMb = fresh.gpuParticleBudgetMb;
    s.generatorClips = fresh.generatorClips;
    s.gpuMemoryBudgetMb = fresh.gpuMemoryBudgetMb;
    s.gpuMemoryReserveMb = fresh.gpuMemoryReserveMb;
    s.gpuMemoryTrim = fresh.gpuMemoryTrim;
    s.gpuMemoryLowerQuality = fresh.gpuMemoryLowerQuality;
    s.feedbackBudgetMb = fresh.feedbackBudgetMb;
    s.feedbackReuse = fresh.feedbackReuse;
    s.feedbackRateIndependent = fresh.feedbackRateIndependent;
    s.feedbackExactFade = fresh.feedbackExactFade;
    s.graphOptimizer = fresh.graphOptimizer;
    s.sceneEffects = fresh.sceneEffects;
    s.sceneAntialias = fresh.sceneAntialias;
    s.sceneMaterialBindings = fresh.sceneMaterialBindings;
    s.sceneCameraMoves = fresh.sceneCameraMoves;
    s.sceneWorlds = fresh.sceneWorlds;
    s.sceneGeometryGraphs = fresh.sceneGeometryGraphs;
    s.diagWarnings = fresh.diagWarnings;
    s.diagP99Percent = fresh.diagP99Percent;
    s.diagDroppedPerMinute = fresh.diagDroppedPerMinute;
    s.diagMemoryPercent = fresh.diagMemoryPercent;
}

void resetUpdates(Settings& s, const Settings& fresh) {
    s.channel = fresh.channel;
    s.checkUpdates = fresh.checkUpdates;
    s.autoInstall = fresh.autoInstall;
}

}

void resetSettingsValues(Settings& settings, int page) {
    const auto fresh = std::make_unique<Settings>();
    applyNewInstallDefaults(*fresh);
    switch (page) {
    case SettingsAudio:
        resetAudio(settings, *fresh);
        break;
    case SettingsSync:
        resetSync(settings, *fresh);
        break;
    case SettingsOutput:
        resetOutput(settings, *fresh);
        break;
    case SettingsRecording:
        resetRecording(settings, *fresh);
        break;
    case SettingsVideo:
        resetVideo(settings, *fresh);
        break;
    case SettingsStage:
        resetStage(settings, *fresh);
        break;
    case SettingsControl:
        resetControl(settings, *fresh);
        break;
    case SettingsGeneral:
        resetGeneral(settings, *fresh);
        break;
    case SettingsAppearance:
        resetAppearance(settings, *fresh);
        break;
    case SettingsPerformance:
        resetPerformance(settings, *fresh);
        break;
    case SettingsUpdates:
        resetUpdates(settings, *fresh);
        break;
    default:
        break;
    }
}

}
