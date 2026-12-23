#pragma once

#include <functional>

#include "control/control_monitor.hpp"
#include "control/control_targets.hpp"
#include "control/dmx_map.hpp"
#include "control/dmx_receiver.hpp"
#include "control/midi_feedback.hpp"
#include "control/midi_map.hpp"
#include "control/midi_ports.hpp"
#include "control/osc.hpp"
#include "control/remote_inputs.hpp"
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
    bool midiPickup = false;
    RemoteInputConfig remote;
    bool dmxEnabled = false;
    int dmxPort = kDmxInDefaultPort;
    bool dmxAllowRemote = false;
    std::vector<DmxSender> dmxSenders;
    DmxInputConfig stageInput;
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
    void setSignals(ControlTap* signals) { signals_ = signals; }
    void setSelectedLayer(int layer) { selectedLayer_ = layer; }
    ControlMonitor& monitor() { return monitor_; }
    void setOscNamedHandler(std::function<bool(const std::string&, const std::vector<OscArgument>&)> handler) { oscNamed_ = std::move(handler); }
    void setExactLaunch(bool on) { host_.setExactLaunch(on); }
    WriteSource writeSource() const { return source_; }
    double clock() const { return clock_; }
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
    MidiPorts& midiPorts() { return ports_; }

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

    std::vector<std::string> midiDevices() const { return ports_.inputNames(); }
    bool midiRunning() const { return ports_.openInputs() > 0; }
    static constexpr const char* kAnyMidiDevice = kAnyMidiInput;
    std::string midiError() const { return ports_.inputError(); }
    unsigned long long midiCount() const { return midiCount_; }
    const std::string& lastMidi() const { return lastMidi_; }
    std::vector<std::string> midiOutDevices() const { return ports_.outputNames(); }
    bool midiOutOpen() const { return ports_.outputOpen(); }
    bool midiOutSupported() const { return ports_.outputSupported(); }
    std::string midiOutError() const { return ports_.outputError(); }
    unsigned long long feedbackSent() const { return feedbackSent_; }
    unsigned long long artPollsAnswered() const { return receiver_.pollsAnswered(); }
    bool midiWaiting(size_t binding) const;
    const RemoteInputs& remoteInputs() const { return remote_; }
    RemoteInputs& remoteInputs() { return remote_; }

    static std::filesystem::path profileDirectory();
    std::vector<std::string> listProfiles() const;
    bool saveProfile(const std::string& name, std::string& error);
    bool loadProfile(const std::string& name, std::string& error);

    std::vector<MidiBinding>& bindings() { return bindings_; }
    const std::vector<MidiBinding>& bindings() const { return bindings_; }
    void markDirty();
    void removeBinding(size_t index);
    bool useBuiltinProfile(const std::string& name);
    bool loadBindings();
    bool saveBindings();

    void startLearn(int bindingIndex, const std::string& target, double seconds = 0.0);
    void cancelLearn();
    void stopLearning();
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
    bool dmxListening() const { return receiver_.artnetOpen(); }
    int dmxPort() const { return receiver_.artnetPort(); }
    const std::string& dmxError() const { return dmxError_.empty() ? receiver_.artnetError() : dmxError_; }
    const DmxReceiver& dmxReceiver() const { return receiver_; }
    DmxReceiver& dmxReceiver() { return receiver_; }
    unsigned long long dmxPackets() const { return dmxPackets_ + receiver_.artPackets(); }
    unsigned long long dmxRejected() const { return receiver_.rejected(); }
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
    void watchEncoder(const MidiEvent& event);
    void sendFeedback();
    void configureDmx(const ControlConfig& config);
    void runDeviceSetup(const std::string& bytes);
    void changeDeviceSetup(const MidiDeviceSetup& setup);
    void replaceBindings(std::vector<MidiBinding> bindings);
    void darkenLights();
    void finishDmxLearn(int universe, int channel);

    ControlHost& host_;
    ControlRouter router_;
    const Composition* comp_ = nullptr;
    EditHistory* history_ = nullptr;
    ControlWriteListener* listener_ = nullptr;
    ControlTap* tap_ = nullptr;
    ControlTap* signals_ = nullptr;
    WriteSource source_ = WriteSource::Hand;
    ControlConfig config_;
    UdpSocket socket_;
    MidiPorts ports_;
    MidiFeedback feedback_;
    MidiDeviceSetup deviceSetup_;
    unsigned outputEpoch_ = 0;
    double clock_ = 0.0;
    double quietFor_ = 1.0;
    unsigned long long feedbackSent_ = 0;
    MidiEncoderDetector encoder_;
    int encoderBinding_ = -1;
    double encoderUntil_ = 0.0;
    bool encoderDecided_ = false;
    MidiSourceGate syncGate_;
    RemoteInputs remote_;
    std::vector<MidiBinding> bindings_;
    MidiState midiState_;
    std::vector<MidiMessage> arrived_;
    std::vector<MidiMessage> injected_;
    std::vector<MidiMessage> sync_;
    std::string oscError_;
    std::string lastOsc_;
    std::array<float, 128> nodeMidi_{};
    std::array<float, 16> nodeOsc_{};
    std::string lastMidi_;
    std::string learnTarget_;
    int learnIndex_ = -1;
    double learnUntil_ = 0.0;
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
    double socketRetryAt_ = 0.0;
    DmxReceiver receiver_;
    bool dmxMapping_ = false;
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
    int dmxSkipped_ = 0;
    double dmxDirtyFor_ = 0.0;
    unsigned long long dmxPackets_ = 0;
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
