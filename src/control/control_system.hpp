#pragma once

#include <functional>

#include "control/control_monitor.hpp"
#include "control/control_targets.hpp"
#include "control/dmx_map.hpp"
#include "control/midi_feedback.hpp"
#include "control/midi_input.hpp"
#include "control/midi_output.hpp"
#include "control/midi_map.hpp"
#include "control/osc.hpp"
#include "control/udp_socket.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <array>
#include <string>
#include <vector>

namespace nvj {

class EditHistory;

struct ControlConfig {
    bool oscEnabled = false;
    int oscPort = 9010;
    bool oscAllowRemote = false;
    std::string midiDevice;
    bool midiFeedback = false;
    std::string midiOutDevice;
    bool dmxEnabled = false;
    int dmxPort = kDmxInDefaultPort;
    bool dmxAllowRemote = false;
    std::vector<DmxSender> dmxSenders;
};

class ControlWriteListener {
public:
    virtual ~ControlWriteListener() = default;
    virtual void controlWritten(int target, float value, WriteSource source) = 0;
};

class ControlTap {
public:
    virtual ~ControlTap() = default;
    virtual void midi(const MidiMessage& message) = 0;
    virtual void osc(const OscMessage& message) = 0;
};

class ControlSystem final : private ControlObserver {
public:
    ControlSystem(Composition& comp, ControlHost& host);
    ~ControlSystem();

    void setWriteListener(ControlWriteListener* listener) { listener_ = listener; }
    void setHistory(EditHistory* history) { history_ = history; }
    void setTap(ControlTap* tap) { tap_ = tap; }
    void setSelectedLayer(int layer) { selectedLayer_ = layer; }
    ControlMonitor& monitor() { return monitor_; }
    void setOscNamedHandler(std::function<bool(const std::string&, const std::vector<OscArgument>&)> handler) { oscNamed_ = std::move(handler); }
    void setExactLaunch(bool on) { host_.setExactLaunch(on); }
    WriteSource writeSource() const { return source_; }
    void setWriteSource(WriteSource source) { source_ = source; }

    void configure(const ControlConfig& config);
    void update(double dt);
    void injectMidi(const MidiMessage& message);
    void takeSyncMessages(std::vector<MidiMessage>& out);
    bool fireTarget(const std::string& id, float value);
    bool setTarget(int target, float value);
    void refreshMidiDevices();
    void refreshMidiOutDevices();
    void useMidiOutput(std::unique_ptr<MidiOutput> output);

    unsigned long long oscQueries() const { return oscQueries_; }
    bool handleOsc(const OscMessage& message, std::uint32_t replyAddress = 0, std::uint16_t replyPort = 0);
    void takePings(std::vector<std::int32_t>& out);
    unsigned long long pingCount() const { return pingCount_; }
    const ControlRouter& router() const { return router_; }
    ControlRouter& router() { return router_; }

    bool oscListening() const { return socket_.isOpen(); }
    int oscPort() const { return config_.oscPort; }
    const std::string& oscError() const { return oscError_; }
    unsigned long long oscCount() const { return oscCount_; }
    const std::string& lastOsc() const { return lastOsc_; }
    const std::array<float, 128>& nodeMidi() const { return nodeMidi_; }
    const std::array<float, 16>& nodeOsc() const { return nodeOsc_; }

    const std::vector<std::string>& midiDevices() const { return midiDevices_; }
    bool midiRunning() const;
    static constexpr const char* kAnyMidiDevice = "*";
    const std::string& midiError() const { return midiError_; }
    unsigned long long midiCount() const { return midiCount_; }
    const std::string& lastMidi() const { return lastMidi_; }
    const std::vector<std::string>& midiOutDevices() const { return midiOutDevices_; }
    bool midiOutOpen() const { return output_->isOpen(); }
    bool midiOutSupported() const { return output_->supported(); }
    const std::string& midiOutError() const { return midiOutError_; }
    unsigned long long feedbackSent() const { return feedbackSent_; }
    unsigned long long artPollsAnswered() const { return artPolls_; }

    static std::filesystem::path profileDirectory();
    std::vector<std::string> listProfiles() const;
    bool saveProfile(const std::string& name, std::string& error);
    bool loadProfile(const std::string& name, std::string& error);

    std::vector<MidiBinding>& bindings() { return bindings_; }
    const std::vector<MidiBinding>& bindings() const { return bindings_; }
    void markDirty() { dirty_ = true; dirtyFor_ = 0.0; }
    bool loadBindings();
    bool saveBindings();

    void startLearn(int bindingIndex, const std::string& target);
    void cancelLearn();
    bool learning() const { return learning_; }
    const std::string& learnTarget() const { return learnTarget_; }

    std::vector<DmxBinding>& dmxBindings() { return dmxBindings_; }
    const std::vector<DmxBinding>& dmxBindings() const { return dmxBindings_; }
    void markDmxDirty();
    void removeDmxBinding(size_t index);
    bool addDmxBinding(const DmxBinding& binding, std::string& error);
    bool loadDmxBindings();
    bool saveDmxBindings();
    bool dmxDamaged() const { return dmxDamaged_; }
    int dmxSkipped() const { return dmxSkipped_; }
    bool dmxListening() const { return dmxSocket_.isOpen(); }
    int dmxPort() const { return dmxSocket_.localPort(); }
    const std::string& dmxError() const { return dmxError_; }
    unsigned long long dmxPackets() const { return dmxPackets_; }
    unsigned long long dmxRejected() const { return dmxRejected_; }
    unsigned long long dmxChanges() const { return dmxChanges_; }
    unsigned long long dmxIgnored() const { return dmxBank_.ignored(); }
    const std::vector<DmxIssue>& dmxLoops() const { return dmxLoops_; }
    const DmxBank& dmxBank() const { return dmxBank_; }
    void startDmxLearn(int bindingIndex, const std::string& target);
    void cancelDmxLearn();
    bool dmxLearning() const { return dmxLearning_; }
    const std::string& dmxLearnTarget() const { return dmxLearnTarget_; }
    const std::string& dmxLearnMessage() const { return dmxLearnMessage_; }
    void clearDmxLearnMessage() { dmxLearnMessage_.clear(); }
    void injectDmx(const ArtDmxFrame& frame);

private:
    int selectedLayer_ = 0;
    ControlMonitor monitor_;
    std::function<bool(const std::string&, const std::vector<OscArgument>&)> oscNamed_;
    void controlWritten(int target, float value) override;
    void handleMidi(const MidiMessage& message);
    void finishLearn(const MidiEvent& event);
    void handleDmx(const ArtDmxFrame& frame);
    void finishDmxLearn(int universe, int channel);

    ControlHost& host_;
    ControlRouter router_;
    const Composition* comp_ = nullptr;
    EditHistory* history_ = nullptr;
    ControlWriteListener* listener_ = nullptr;
    ControlTap* tap_ = nullptr;
    WriteSource source_ = WriteSource::Hand;
    ControlConfig config_;
    UdpSocket socket_;
    std::unique_ptr<MidiInput> midi_;
    std::unique_ptr<MidiOutput> output_;
    MidiFeedback feedback_;
    std::vector<std::string> midiOutDevices_;
    std::string midiOutError_;
    std::string appliedOutDevice_;
    double quietFor_ = 1.0;
    unsigned long long feedbackSent_ = 0;
    std::vector<std::string> midiDevices_;
    std::vector<MidiBinding> bindings_;
    MidiState midiState_;
    std::vector<std::unique_ptr<MidiInput>> extraMidi_;
    std::vector<MidiMessage> injected_;
    std::vector<MidiMessage> sync_;
    std::string oscError_;
    std::string midiError_;
    std::string lastOsc_;
    std::array<float, 128> nodeMidi_{};
    std::array<float, 16> nodeOsc_{};
    std::string lastMidi_;
    std::string learnTarget_;
    std::string appliedMidiDevice_;
    int learnIndex_ = -1;
    bool learning_ = false;
    bool configured_ = false;
    bool dirty_ = false;
    double dirtyFor_ = 0.0;
    unsigned long long oscCount_ = 0;
    unsigned long long oscQueries_ = 0;
    unsigned long long pingCount_ = 0;
    std::vector<std::int32_t> pings_;
    unsigned long long midiCount_ = 0;
    bool socketWantsOpen_ = false;
    int socketPort_ = 0;
    bool socketRemote_ = false;
    UdpSocket dmxSocket_;
    unsigned long long artPolls_ = 0;
    DmxBank dmxBank_;
    std::vector<DmxBinding> dmxBindings_;
    std::vector<int> dmxLast_;
    std::vector<char> dmxBlocked_;
    std::vector<DmxIssue> dmxLoops_;
    std::string dmxError_;
    std::string dmxLearnTarget_;
    std::string dmxLearnMessage_;
    int dmxLearnIndex_ = -1;
    bool dmxLearning_ = false;
    bool dmxDirty_ = false;
    bool dmxDamaged_ = false;
    bool dmxWanted_ = false;
    bool dmxRemote_ = false;
    int dmxWantedPort_ = 0;
    int dmxSkipped_ = 0;
    double dmxDirtyFor_ = 0.0;
    unsigned long long dmxPackets_ = 0;
    unsigned long long dmxRejected_ = 0;
    unsigned long long dmxChanges_ = 0;
};

class WriteScope {
public:
    WriteScope(ControlSystem& control, WriteSource source) : control_(control), previous_(control.writeSource()) { control_.setWriteSource(source); }
    ~WriteScope() { control_.setWriteSource(previous_); }
    WriteScope(const WriteScope&) = delete;
    WriteScope& operator=(const WriteScope&) = delete;

private:
    ControlSystem& control_;
    WriteSource previous_;
};

}
