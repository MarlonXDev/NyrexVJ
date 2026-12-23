#pragma once

#include "audio/audio_input.hpp"
#include "control/djlink_input.hpp"
#include "control/link_session.hpp"
#include "control/midi_map.hpp"
#include "control/mixxx_input.hpp"
#include "control/stagelinq_input.hpp"
#include "core/beat_clock.hpp"
#include "core/cue_list.hpp"
#include "core/delay_line.hpp"
#include "core/djlink.hpp"
#include "core/link_tracker.hpp"
#include "core/ltc.hpp"
#include "core/midi_clock.hpp"
#include "core/mixxx_bridge.hpp"
#include "core/stagelinq.hpp"
#include "core/timecode.hpp"

#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct SyncConfig {
    SyncMode mode = SyncMode::Manual;
    double latencyMs = 0.0;
    double musicDelaySeconds = 0.0;
    bool barAlign = true;
    TempoFold tempoFold = TempoFold::Auto;
    bool djLink = false;
    bool stageLinq = false;
    int djPlayer = 0;
    int djPort = kDjLinkBeatPort;
    std::string ltcDevice;
    std::string ltcDevice2;
    bool cues = true;
    bool link = false;
    int linkQuantum = kLinkQuantumDefault;
    bool linkSendTempo = false;
    bool linkStartStop = false;
    double linkBpm = 120.0;
    bool mixxx = false;
    std::string mixxxDevice;
    int mixxxDeck = 0;
    bool plugin = false;
    int pluginQuantum = kLinkQuantumDefault;
    bool pluginSendTempo = false;
    bool pluginStartStop = false;
};

enum class TimecodeSource { None, Ltc, Mtc, Network };

class SyncSystem {
public:
    SyncSystem();
    ~SyncSystem();

    void configure(const SyncConfig& config);
    void update(double dt, const std::vector<MidiMessage>& midi, BeatClock& clock);
    void update(double dt, const std::vector<MidiMessage>& midi, BeatClock& clock, double now);
    void pushLtcSamples(const float* samples, size_t count, int sampleRate);
    void reportNetworkTimecode(double seconds, double age, FrameRate rate);
    void clearNetworkTimecode();

    bool timecodeActive() const { return source_ != TimecodeSource::None; }
    TimecodeSource timecodeSource() const { return source_; }
    double timecodeSeconds() const { return seconds_; }
    Timecode timecode() const { return timecode_; }
    const std::vector<Cue>& firedCues() const { return fired_; }

    const MidiClockTracker& midiClock() const { return midiClock_; }
    const TimecodeTracker& mtcTracker() const { return mtcTracker_; }
    const TimecodeTracker& ltcTracker() const { return ltcTracker_; }
    const TimecodeTracker& networkTracker() const { return networkTracker_; }
    const MtcDecoder& mtc() const { return mtc_; }
    const LtcDecoder& ltc() const { return ltc_; }
    const DjLinkTracker& djLink() const { return dj_; }
    const LinkTracker& link() const { return link_; }
    LinkStatus linkStatus() const;
    bool linkBuilt() const { return linkSession_ != nullptr || abletonLinkBuilt(); }
    void setLinkSession(std::unique_ptr<LinkSession> session);
    bool syncLinkTransport(bool& playing);
    bool syncTransport(bool& playing);
    const LinkTracker& pluginTracker() const { return plugin_; }
    LinkStatus pluginStatus() const;
    bool pluginSessionPresent() const { return pluginSession_ != nullptr; }
    bool sendingLocked() const { return sendingLocked_; }
    void setPluginSession(std::unique_ptr<LinkSession> session);
    const MixxxTracker& mixxx() const { return mixxx_; }
    MixxxInput& mixxxInput() { return mixxxInput_; }
    const MixxxInput& mixxxInput() const { return mixxxInput_; }
    bool stageLinqListening() const { return stageLinqInput_.running(); }
    const StageLinqTracker& stageLinq() const { return stageLinq_; }
    const std::string& stageLinqError() const { return stageLinqError_; }
    unsigned long long stageLinqDatagrams() const { return stageLinqInput_.datagrams(); }
    bool djLinkListening() const { return djInput_.running(); }
    const std::string& djLinkError() const { return djError_; }
    bool ltcRunning() const { return ltcInput_ && ltcInput_->running(); }
    const std::string& ltcError() const { return ltcError_; }
    bool ltc2Running() const { return ltcInput2_ && ltcInput2_->running(); }
    const std::string& ltc2Error() const { return ltcError2_; }
    const LtcDecoder& ltc2() const { return ltc2_; }
    const TimecodeTracker& ltc2Tracker() const { return ltcTracker2_; }
    void pushLtc2Samples(const float* samples, size_t count, int sampleRate);
    const std::vector<AudioDevice>& ltcDevices() const { return ltcDevices_; }
    void refreshLtcDevices();
    double midiNowSeconds() const { return now_; }

    std::vector<Cue>& cues() { return cues_; }
    const std::vector<Cue>& cues() const { return cues_; }
    const CueRunner& cueRunner() const { return runner_; }
    bool loadCues();
    bool saveCues();
    void markCuesDirty() { cuesDirty_ = true; cuesDirtyFor_ = 0.0; }

private:
    void serviceLtc(double dt);
    void serviceTimecodeSource();
    void reportMusic(SyncObservation observation, BeatClock& clock);
    void releaseMusic(BeatClock& clock);

    SyncConfig config_;
    bool configured_ = false;
    bool sendingLocked_ = false;
    MidiClockTracker midiClock_;
    MtcDecoder mtc_;
    TimecodeTracker mtcTracker_;
    TimecodeTracker ltcTracker_;
    TimecodeTracker networkTracker_;
    LtcDecoder ltc_;
    DjLinkTracker dj_;
    DjLinkInput djInput_;
    std::string djError_;
    int djPortApplied_ = 0;
    StageLinqTracker stageLinq_;
    StageLinqInput stageLinqInput_;
    std::string stageLinqError_;
    int stageLinqApplied_ = -1;
    LinkTracker link_;
    LinkTracker plugin_;
    std::unique_ptr<LinkSession> pluginSession_;
    int pluginEnabledApplied_ = -1;
    int pluginStartStopApplied_ = -1;
    std::unique_ptr<LinkSession> linkSession_;
    bool linkSessionInjected_ = false;
    int linkEnabledApplied_ = -1;
    int linkStartStopApplied_ = -1;
    MixxxTracker mixxx_;
    MixxxInput mixxxInput_;
    DelayLine<SyncObservation> musicDelay_{65536};
    std::unique_ptr<AudioInput> ltcInput_;
    std::string ltcDeviceApplied_;
    std::string ltcError_;
    LtcDecoder ltc2_;
    TimecodeTracker ltcTracker2_;
    std::unique_ptr<AudioInput> ltcInput2_;
    std::string ltcDevice2Applied_;
    std::string ltcError2_;
    std::vector<float> ltcScratch2_;
    std::vector<LtcFrame> ltcFrames2_;
    std::vector<AudioDevice> ltcDevices_;
    std::vector<float> ltcScratch_;
    std::vector<float> ltcStereo_;
    std::vector<LtcFrame> ltcFrames_;
    TimecodeSource source_ = TimecodeSource::None;
    double seconds_ = 0.0;
    Timecode timecode_;
    double now_ = 0.0;
    std::vector<Cue> cues_;
    std::vector<Cue> fired_;
    CueRunner runner_;
    bool cuesDirty_ = false;
    double cuesDirtyFor_ = 0.0;
};

}
