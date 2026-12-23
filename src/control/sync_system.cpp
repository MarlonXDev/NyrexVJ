#include "control/sync_system.hpp"

#include "control/midi_input.hpp"
#include "core/log.hpp"
#include "core/recovery.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace nvj {

namespace {

constexpr double kCueSaveDelay = 0.5;

std::filesystem::path cuesPath() {
    return std::filesystem::path(userDataDir()) / "cues.json";
}

}

SyncSystem::SyncSystem() {
    plugin_.setSource(SyncSource::Plugin);
    plugin_.setTempoOnly(true);
    plugin_.setAcknowledgedTransport(true);
}

SyncSystem::~SyncSystem() {
    if (cuesDirty_) {
        saveCues();
    }
}

void SyncSystem::refreshLtcDevices() {
    std::unique_ptr<AudioInput> probe = createAudioInput();
    ltcDevices_ = probe ? probe->listDevices() : std::vector<AudioDevice>();
}

void SyncSystem::configure(const SyncConfig& requested) {
    SyncConfig config = requested;
    sendingLocked_ = config.link && config.plugin && linkBuilt() && pluginSession_ != nullptr;
    if (sendingLocked_) {
        config.linkSendTempo = false;
        config.linkStartStop = false;
        config.pluginSendTempo = false;
        config.pluginStartStop = false;
    }
    if (!configured_ || config.ltcDevice != ltcDeviceApplied_) {
        if (ltcInput_) {
            ltcInput_->stop();
            ltcInput_.reset();
        }
        ltcError_.clear();
        ltc_.reset();
        ltcTracker_.reset();
        if (!config.ltcDevice.empty()) {
            ltcInput_ = createAudioInput();
            if (!ltcInput_ || !ltcInput_->start(config.ltcDevice, ltcError_)) {
                if (ltcError_.empty()) {
                    ltcError_ = "The timecode input could not be started";
                }
                ltcInput_.reset();
            }
        }
        ltcDeviceApplied_ = config.ltcDevice;
    }
    if (!configured_ || config.ltcDevice2 != ltcDevice2Applied_) {
        if (ltcInput2_) {
            ltcInput2_->stop();
            ltcInput2_.reset();
        }
        ltcError2_.clear();
        ltc2_.reset();
        ltcTracker2_.reset();
        if (!config.ltcDevice2.empty()) {
            if (config.ltcDevice2 == config.ltcDevice) {
                ltcError2_ = "The second timecode input needs another audio input than the first one";
            } else {
                ltcInput2_ = createAudioInput();
                if (!ltcInput2_ || !ltcInput2_->start(config.ltcDevice2, ltcError2_)) {
                    if (ltcError2_.empty()) {
                        ltcError2_ = "The second timecode input could not be started";
                    }
                    ltcInput2_.reset();
                }
            }
        }
        ltcDevice2Applied_ = config.ltcDevice2;
    }
    const int wantedPort = config.djLink ? config.djPort : 0;
    if (!configured_ || wantedPort != djPortApplied_) {
        djInput_.stop();
        djError_.clear();
        dj_.reset();
        if (wantedPort != 0) {
            djInput_.start(wantedPort, djError_);
        }
        djPortApplied_ = wantedPort;
    }
    const int wantedStageLinq = config.stageLinq ? 1 : 0;
    if (wantedStageLinq != stageLinqApplied_) {
        stageLinqInput_.stop();
        stageLinqError_.clear();
        stageLinq_.reset();
        if (wantedStageLinq != 0) {
            stageLinqInput_.start(kStageLinqDiscoveryPort, stageLinqError_);
        }
        stageLinqApplied_ = wantedStageLinq;
    }
    dj_.setPlayer(config.djPlayer);
    if (config.link && !linkSession_ && !linkSessionInjected_) {
        linkSession_ = createLinkSession(config.linkBpm);
    }
    if (linkSession_) {
        const int enabled = config.link ? 1 : 0;
        const int startStop = config.link && config.linkStartStop ? 1 : 0;
        if (enabled != linkEnabledApplied_) {
            linkSession_->setEnabled(config.link);
            linkEnabledApplied_ = enabled;
        }
        if (startStop != linkStartStopApplied_) {
            linkSession_->setStartStopSync(startStop != 0);
            linkStartStopApplied_ = startStop;
        }
    }
    mixxx_.setEnabled(config.mixxx);
    mixxx_.setDeck(config.mixxxDeck);
    mixxxInput_.configure(config.mixxx, config.mixxxDevice);
    link_.setTempoFold(config.tempoFold);
    plugin_.setTempoFold(config.tempoFold);
    link_.setQuantum(config.linkQuantum);
    link_.setSendTempo(config.link && config.linkSendTempo);
    link_.setStartStop(config.link && config.linkStartStop);
    if (pluginSession_) {
        const int enabled = config.plugin ? 1 : 0;
        const int startStop = config.plugin && config.pluginStartStop ? 1 : 0;
        if (enabled != pluginEnabledApplied_) {
            pluginSession_->setEnabled(config.plugin);
            pluginEnabledApplied_ = enabled;
        }
        if (startStop != pluginStartStopApplied_) {
            pluginSession_->setStartStopSync(startStop != 0);
            pluginStartStopApplied_ = startStop;
        }
    }
    plugin_.setQuantum(config.pluginQuantum);
    plugin_.setSendTempo(config.plugin && config.pluginSendTempo);
    plugin_.setStartStop(config.plugin && config.pluginStartStop);
    config_ = config;
    configured_ = true;
}

void SyncSystem::setLinkSession(std::unique_ptr<LinkSession> session) {
    linkSession_ = std::move(session);
    linkSessionInjected_ = true;
    linkEnabledApplied_ = -1;
    linkStartStopApplied_ = -1;
    link_.reset();
}

void SyncSystem::setPluginSession(std::unique_ptr<LinkSession> session) {
    pluginSession_ = std::move(session);
    pluginEnabledApplied_ = -1;
    pluginStartStopApplied_ = -1;
    plugin_.reset();
}

LinkStatus SyncSystem::pluginStatus() const {
    if (!config_.plugin) {
        return LinkStatus::Off;
    }
    if (!pluginSession_) {
        return LinkStatus::Unavailable;
    }
    return plugin_.status();
}

LinkStatus SyncSystem::linkStatus() const {
    if (!config_.link) {
        return LinkStatus::Off;
    }
    if (!linkSession_) {
        return LinkStatus::Unavailable;
    }
    return link_.status();
}

bool SyncSystem::syncLinkTransport(bool& playing) {
    if (!config_.link || !config_.linkStartStop || !linkSession_) {
        return false;
    }
    bool incoming = false;
    if (link_.takeTransport(incoming)) {
        link_.noteLocalPlaying(incoming);
        playing = incoming;
        return true;
    }
    bool outgoing = false;
    if (link_.takeLocalPlaying(playing, outgoing)) {
        linkSession_->requestPlaying(outgoing);
    }
    return false;
}

bool SyncSystem::syncTransport(bool& playing) {
    bool changed = false;
    if (config_.link && config_.linkStartStop && linkSession_) {
        changed = syncLinkTransport(playing);
    }
    if (!changed && config_.plugin && config_.pluginStartStop && pluginSession_) {
        bool incoming = false;
        if (plugin_.takeTransport(incoming)) {
            plugin_.noteLocalPlaying(incoming);
            playing = incoming;
            return true;
        }
        bool outgoing = false;
        if (plugin_.takeLocalPlaying(playing, outgoing)) {
            pluginSession_->requestPlaying(outgoing);
        }
    }
    return changed;
}

void SyncSystem::pushLtcSamples(const float* samples, size_t count, int sampleRate) {
    if (samples == nullptr || count == 0 || sampleRate <= 0) {
        return;
    }
    if (sampleRate != ltc_.sampleRate()) {
        ltc_.setSampleRate(sampleRate);
    }
    ltcFrames_.clear();
    ltc_.push(samples, count, ltcFrames_);
    const double pushed = ltc_.samplesPushed();
    for (const LtcFrame& frame : ltcFrames_) {
        const double age = std::max((pushed - frame.endSample) / static_cast<double>(ltc_.sampleRate()), 0.0);
        const double seconds = static_cast<double>(timecodeToFrames(frame.timecode) + 1) / exactFps(frame.timecode.rate);
        ltcTracker_.report(seconds, age, frame.timecode.rate);
    }
}

void SyncSystem::pushLtc2Samples(const float* samples, size_t count, int sampleRate) {
    if (samples == nullptr || count == 0 || sampleRate <= 0) {
        return;
    }
    if (sampleRate != ltc2_.sampleRate()) {
        ltc2_.setSampleRate(sampleRate);
    }
    ltcFrames2_.clear();
    ltc2_.push(samples, count, ltcFrames2_);
    const double pushed = ltc2_.samplesPushed();
    for (const LtcFrame& frame : ltcFrames2_) {
        const double age = std::max((pushed - frame.endSample) / static_cast<double>(ltc2_.sampleRate()), 0.0);
        const double seconds = static_cast<double>(timecodeToFrames(frame.timecode) + 1) / exactFps(frame.timecode.rate);
        ltcTracker2_.report(seconds, age, frame.timecode.rate);
    }
}

void SyncSystem::serviceLtc(double dt) {
    ltcTracker2_.advance(dt);
    if (ltcInput2_ && ltcInput2_->running()) {
        ltcInput2_->drain(ltcStereo_);
        stereoToMono(ltcStereo_.data(), ltcStereo_.size() / 2, AudioChannel::Mix, ltcScratch2_);
        pushLtc2Samples(ltcScratch2_.data(), ltcScratch2_.size(), ltcInput2_->sampleRate());
    }
    ltcTracker_.advance(dt);
    if (!ltcInput_ || !ltcInput_->running()) {
        return;
    }
    ltcInput_->drain(ltcStereo_);
    stereoToMono(ltcStereo_.data(), ltcStereo_.size() / 2, AudioChannel::Mix, ltcScratch_);
    pushLtcSamples(ltcScratch_.data(), ltcScratch_.size(), ltcInput_->sampleRate());
}

void SyncSystem::serviceTimecodeSource() {
    TimecodeSource wanted = TimecodeSource::None;
    if (networkTracker_.running()) {
        wanted = TimecodeSource::Network;
    } else if (ltcTracker_.running()) {
        wanted = TimecodeSource::Ltc;
    } else if (mtcTracker_.running()) {
        wanted = TimecodeSource::Mtc;
    }
    const TimecodeTracker* tracker = wanted == TimecodeSource::Network ? &networkTracker_ : wanted == TimecodeSource::Ltc ? &ltcTracker_ : wanted == TimecodeSource::Mtc ? &mtcTracker_ : nullptr;
    if (tracker == nullptr) {
        source_ = TimecodeSource::None;
        return;
    }
    source_ = wanted;
    seconds_ = tracker->position();
    timecode_ = timecodeFromSeconds(seconds_, tracker->rate());
}

void SyncSystem::reportNetworkTimecode(double seconds, double age, FrameRate rate) {
    networkTracker_.report(seconds, age, rate);
}

void SyncSystem::clearNetworkTimecode() {
    networkTracker_.reset();
}

void SyncSystem::update(double dt, const std::vector<MidiMessage>& midi, BeatClock& clock) {
    update(dt, midi, clock, midiNow());
}

void SyncSystem::update(double dt, const std::vector<MidiMessage>& midi, BeatClock& clock, double now) {
    now_ = now;
    for (const MidiMessage& message : midi) {
        const double stamp = message.time > 0.0 && message.time <= now_ ? message.time : now_;
        switch (message.status) {
        case 0xF8:
            midiClock_.onClock(stamp);
            break;
        case 0xFA:
            midiClock_.onStart(stamp);
            break;
        case 0xFB:
            midiClock_.onContinue(stamp);
            break;
        case 0xFC:
            midiClock_.onStop(stamp);
            break;
        case 0xF2:
            midiClock_.onSongPosition((message.data1 & 0x7F) | ((message.data2 & 0x7F) << 7), stamp);
            break;
        case 0xF1: {
            MtcFix fix;
            if (mtc_.pushQuarterFrame(message.data1 & 0x7F, fix)) {
                mtcTracker_.report(fix.seconds, std::max(now_ - stamp, 0.0), fix.timecode.rate);
            }
            break;
        }
        default:
            break;
        }
    }
    mtcTracker_.advance(dt);
    networkTracker_.advance(dt);
    serviceLtc(dt);
    dj_.advance(dt);
    djInput_.poll(dj_);
    stageLinq_.advance(dt);
    stageLinqInput_.poll(stageLinq_);
    serviceTimecodeSource();

    clock.setMode(config_.mode);
    clock.setLatency(config_.latencyMs / 1000.0);

    SyncObservation observation;
    while (midiClock_.takeObservation(observation, now_, config_.barAlign)) {
        clock.report(observation);
    }
    musicDelay_.setDelay(config_.musicDelaySeconds);
    while (dj_.takeObservation(observation, config_.barAlign)) {
        reportMusic(observation, clock);
    }
    link_.update(config_.link && linkSession_ ? linkSession_->sample(static_cast<double>(link_.quantum())) : LinkSample{});
    while (link_.takeObservation(observation, config_.barAlign)) {
        clock.report(observation);
    }
    plugin_.update(config_.plugin && pluginSession_ ? pluginSession_->sample(static_cast<double>(plugin_.quantum())) : LinkSample{});
    while (plugin_.takeObservation(observation, config_.barAlign)) {
        reportMusic(observation, clock);
    }
    mixxxInput_.poll(mixxx_, now_);
    mixxx_.update(now_);
    while (mixxx_.takeObservation(observation, now_)) {
        reportMusic(observation, clock);
    }
    releaseMusic(clock);
    double linkTempo = 0.0;
    if (link_.takeTempoToSend(clock.bpm(), clock.active() == SyncSource::Link || clock.mode() == SyncMode::Link, linkTempo) && linkSession_) {
        linkSession_->requestTempo(linkTempo);
    }
    double pluginTempo = 0.0;
    if (plugin_.takeTempoToSend(clock.bpm(), clock.active() == SyncSource::Plugin || clock.mode() == SyncMode::Plugin, pluginTempo) && pluginSession_) {
        pluginSession_->requestTempo(pluginTempo);
    }
    TimecodeTracker* tracker = source_ == TimecodeSource::Ltc ? &ltcTracker_ : source_ == TimecodeSource::Mtc ? &mtcTracker_ : nullptr;
    if (source_ == TimecodeSource::Network) {
        networkTracker_.takeJump();
    }
    if (tracker != nullptr) {
        SyncObservation timecodeObservation;
        timecodeObservation.source = SyncSource::Timecode;
        timecodeObservation.hasPhase = true;
        timecodeObservation.modulus = 0;
        timecodeObservation.beat = seconds_ * clock.bpm() / 60.0;
        timecodeObservation.jump = tracker->takeJump();
        clock.report(timecodeObservation);
    }

    fired_.clear();
    if (config_.cues) {
        for (size_t index : runner_.advance(cues_, source_ != TimecodeSource::None, seconds_)) {
            fired_.push_back(cues_[index]);
        }
    } else {
        runner_.reset();
    }
    if (cuesDirty_) {
        cuesDirtyFor_ += dt;
        if (cuesDirtyFor_ >= kCueSaveDelay) {
            saveCues();
        }
    }
}

void SyncSystem::reportMusic(SyncObservation observation, BeatClock& clock) {
    if (musicDelay_.active()) {
        musicDelay_.push(now_, observation);
        return;
    }
    if (observation.source == SyncSource::Mixxx) {
        observation.beat += std::round(clock.beat() - observation.beat);
    }
    clock.report(observation);
}

void SyncSystem::releaseMusic(BeatClock& clock) {
    SyncObservation observation;
    double late = 0.0;
    while (musicDelay_.pop(now_, observation, late)) {
        observation.age += late;
        if (observation.source == SyncSource::Mixxx) {
            observation.beat += std::round(clock.beat() - observation.beat);
        }
        clock.report(observation);
    }
}

bool SyncSystem::loadCues() {
    std::ifstream file(cuesPath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    if (!cuesFromJson(buffer.str(), cues_)) {
        std::error_code ec;
        std::filesystem::path damaged = cuesPath();
        damaged += ".damaged";
        std::filesystem::copy_file(cuesPath(), damaged, std::filesystem::copy_options::overwrite_existing, ec);
        logLine(jsonFileIsNewer(cuesPath(), "version", 1) ? "The cue list was made with a newer version of NyrexVJ and is not used. A copy was kept as cues.json.damaged" : "The cue list could not be read. A copy was kept as cues.json.damaged");
        return false;
    }
    return true;
}

bool SyncSystem::saveCues() {
    cuesDirty_ = false;
    cuesDirtyFor_ = 0.0;
    sortCues(cues_);
    return writeFileAtomic(cuesPath(), cuesToJson(cues_));
}

}
