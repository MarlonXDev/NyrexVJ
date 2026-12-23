#include "app/app.hpp"

#include "app/ui_targets.hpp"
#include "control/dmx_map.hpp"
#include "control/tcp_socket.hpp"
#include "control/udp_socket.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

constexpr int kInputPort = 46871;
constexpr int kMotionPort = 46872;
constexpr int kChatPort = 46873;

void scrollSettings(float share) {
    ImGuiWindow* best = nullptr;
    for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        if (window->WasActive && std::strstr(window->Name, "settingsWindow") != nullptr && (best == nullptr || window->ScrollMax.y > best->ScrollMax.y)) {
            best = window;
        }
    }
    if (best != nullptr) {
        ImGui::SetScrollY(best, best->ScrollMax.y * share);
    }
}

std::array<int, 3> pixelAt(const std::vector<unsigned char>& rgba, int width, int height, int x, int yFromTop) {
    const size_t at = static_cast<size_t>((height - 1 - yFromTop) * width + x) * 4u;
    if (at + 2 >= rgba.size()) {
        return {-1, -1, -1};
    }
    return {rgba[at], rgba[at + 1], rgba[at + 2]};
}

struct UiChatbox {
    UdpSocket socket;
    std::vector<OscMessage> messages;

    size_t read() {
        std::array<unsigned char, 2048> buffer{};
        std::uint32_t address = 0;
        std::uint16_t port = 0;
        for (int size = 1; size > 0;) {
            size = socket.receiveFrom(buffer.data(), static_cast<int>(buffer.size()), address, port);
            if (size > 0) {
                parseOscPacket(buffer.data(), static_cast<size_t>(size), messages);
            }
        }
        return messages.size();
    }

    std::string text(size_t index) const {
        const bool complete = index < messages.size() && messages[index].address == "/chatbox/input" && messages[index].arguments.size() == 3 && messages[index].arguments[1].type == OscArgument::Type::True && messages[index].arguments[2].type == OscArgument::Type::False;
        return complete ? messages[index].arguments[0].text : std::string("no message ") + std::to_string(index);
    }

    std::string last() {
        const size_t count = read();
        return count > 0 ? text(count - 1) : std::string("no message");
    }
};

class UiFakeDac {
public:
    std::atomic<bool> emergency{false};
    std::atomic<bool> drop{false};

    ~UiFakeDac() { close(); }

    bool open(std::string& error) {
        if (!listener_.open(laser::kEtherDreamPort, false, error)) {
            return false;
        }
        thread_ = std::thread([this]() { run(); });
        return true;
    }

    void close() {
        stop_ = true;
        if (thread_.joinable()) {
            thread_.join();
        }
        listener_.close();
    }

private:
    void run() {
        while (!stop_.load()) {
            const std::unique_ptr<TcpConnection> client = listener_.accept();
            if (client) {
                serve(*client);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    void answer(TcpConnection& client, std::uint8_t command, int playback, int buffered) {
        std::array<std::uint8_t, 22> out{};
        out[0] = 'a';
        out[1] = command;
        out[2] = 1;
        out[3] = emergency.load() ? static_cast<std::uint8_t>(kEtherDreamEmergencyStop) : std::uint8_t{0};
        out[4] = static_cast<std::uint8_t>(playback);
        out[12] = static_cast<std::uint8_t>(buffered & 0xff);
        out[13] = static_cast<std::uint8_t>(buffered >> 8);
        client.send(out.data(), static_cast<int>(out.size()));
    }

    void serve(TcpConnection& client) {
        int playback = 0;
        int buffered = 0;
        std::vector<std::uint8_t> in;
        answer(client, '?', playback, buffered);
        while (!stop_.load() && !drop.exchange(false)) {
            std::array<std::uint8_t, 8192> buffer{};
            const int got = client.receive(buffer.data(), static_cast<int>(buffer.size()));
            if (got < 0) {
                break;
            }
            in.insert(in.end(), buffer.begin(), buffer.begin() + got);
            while (!in.empty()) {
                const std::uint8_t command = in[0];
                const size_t head = command == 'b' ? 7u : (command == 'q' ? 5u : (command == 'd' ? 3u : 1u));
                const size_t need = command == 'd' && in.size() >= head ? head + 18u * (static_cast<size_t>(in[1]) + 256u * static_cast<size_t>(in[2])) : head;
                if (in.size() < need) {
                    break;
                }
                if (command == 'c') {
                    emergency = false;
                }
                playback = emergency.load() || command == 's' ? 0 : (command == 'p' ? 1 : (command == 'b' ? 2 : playback));
                buffered += command == 'd' ? static_cast<int>((need - head) / 18u) : 0;
                buffered = playback == 0 ? 0 : std::min(buffered, playback == 2 ? 900 : 1799);
                in.erase(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(need));
                answer(client, command, playback, buffered);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        client.close();
    }

    TcpListener listener_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
};

OscMessage boneMessage(const char* name, float height) {
    OscMessage message;
    message.address = "/VMC/Ext/Bone/Pos";
    message.arguments.push_back(OscArgument::fromText(name));
    for (const float value : {0.0f, height, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}) {
        message.arguments.push_back(OscArgument::fromFloat(value));
    }
    return message;
}

}

void App::buildLightInterfaceTest(const UiTestAdd& step, const UiTestRecord& record, const UiTestShot& shot) {
    const auto add = [step](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) { step(std::move(act), frames, std::move(until), std::move(check)); };
    const auto keep = std::make_shared<Settings>();
    const auto lane = [](int universe, int channel, float value) {
        DmxLane result;
        result.name = "Lamp";
        result.universe = universe;
        result.channel = channel;
        result.binding.fixed = value;
        return result;
    };
    const auto strip = [this, add, record](const std::string& name, std::function<void(DmxConfig&)> change, int x, int y, std::array<int, 3> expected) {
        add([this, change]() { change(settings_.dmx); }, 6, nullptr, [this, record, name, x, y, expected]() {
            std::vector<unsigned char> rgba;
            int width = 0;
            int height = 0;
            const bool read = engine_.readOutput(rgba, width, height);
            const std::array<int, 3> pixel = pixelAt(rgba, width, height, x, y);
            record(name, read && width == 1920 && height == 1080 && pixel == expected, std::to_string(width) + " x " + std::to_string(height) + ", " + std::to_string(pixel[0]) + " " + std::to_string(pixel[1]) + " " + std::to_string(pixel[2]));
        });
    };
    add([this, keep, lane]() {
        *keep = settings_;
        engine_.setResolutionIndex(kDefaultResolution);
        settings_.dmx = DmxConfig{};
        settings_.dmx.stripEnabled = true;
        settings_.dmx.lanes = {lane(1, 1, 1.0f), lane(2, 1, 0.5f), lane(4, 1, 1.0f), lane(3, 500, 1.0f)};
    }, 6);
    strip("the strip at the top starts with channel 1 of universe 1", [](DmxConfig&) {}, 8, 8, {255, 255, 255});
    strip("universe 2 starts at column 41 of the strip", [](DmxConfig&) {}, 40 * 16 + 8, 8, {128, 128, 128});
    strip("the strip moves to the bottom edge", [](DmxConfig& dmx) { dmx.stripAtTop = false; }, 8, 1080 - 208 + 8, {255, 255, 255});
    strip("the red, green and blue strip puts universe 4 into the green of universe 1", [](DmxConfig& dmx) { dmx.stripRgb = true; }, 8, 1080 - 208 + 8, {255, 255, 0});
    strip("the vertical strip starts at the bottom of the right edge", [](DmxConfig& dmx) {
        dmx.stripRgb = false;
        dmx.stripSide = StripSide::Right;
    }, 1712 + 8, 1080 - 8, {255, 255, 255});
    strip("universe 2 of the vertical strip starts 40 rows higher", [](DmxConfig&) {}, 1712 + 8, 1080 - 40 * 16 - 8, {128, 128, 128});
    strip("the small strip can be moved along the edge", [](DmxConfig& dmx) {
        dmx.stripSide = StripSide::None;
        dmx.stripAtTop = true;
        dmx.stripSize = StripSize::Medium;
        dmx.stripOffset = 1.0f;
    }, 640 + 5, 5, {255, 255, 255});
    strip("the light blackout turns the strip dark while the picture runs", [this](DmxConfig&) { lightBlackout_ = true; }, 640 + 5, 5, {0, 0, 0});
    add([this]() {
        lightBlackout_ = false;
        settings_.dmx.stripPadUniverses = false;
        settings_.dmx.stripSize = StripSize::Full;
        settings_.dmxInPort = kInputPort;
        settings_.dmx.input.kind = DmxInputKind::ArtNet;
        settings_.dmx.input.feeds[1] = DmxFeed::Input;
        openSettings(SettingsStage);
    }, 10, nullptr, [this, record]() {
        record("the light input opens its port", control_.dmxReceiver().artnetOpen() && control_.dmxError().empty(), control_.dmxError());
    });
    add([]() {
        std::array<std::uint8_t, kDmxChannels> data{};
        for (size_t c = 0; c < data.size(); ++c) {
            data[c] = static_cast<std::uint8_t>(c / 2);
        }
        for (int universe = 0; universe < 3; ++universe) {
            const std::vector<std::uint8_t> packet = artnetDmxPacket(universe, 1, data.data(), kDmxChannels);
            UdpSocket::sendLoopback(kInputPort, packet.data(), static_cast<int>(packet.size()));
        }
    }, 6, nullptr, [this, record]() {
        const DmxUniverses& out = stage_.universes();
        record("an Art-Net packet fills the strip without another program", out[0][101] == 50 && out[0][0] == 255 && out[1][0] == 0 && out[1][101] == 50, std::to_string(out[0][101]) + " " + std::to_string(out[0][0]) + " " + std::to_string(out[1][0]));
    });
    shot("light-stage-input");
    add([]() { scrollSettings(0.45f); }, 4);
    shot("light-stage-strip");
    add([this]() { settings_.dmx.stripPadUniverses = true; }, 2);
    add([]() { scrollSettings(0.45f); }, 4);
    shot("light-stage-strip-new");
    add([]() { scrollSettings(0.85f); }, 4);
    shot("light-stage-channels");
    const auto chatbox = std::make_shared<UiChatbox>();
    add([this, chatbox, record]() {
        std::string error;
        record("a port for the messages of the chatbox opens", chatbox->socket.open(kChatPort, false, error), error);
        settings_.vrchat = VrchatConfig{};
        settings_.vrchat.port = kChatPort;
        settings_.vrchat.chat = true;
        djShow_.title("Artist - Title");
    }, 600, [chatbox]() { return chatbox->read() >= 1; }, [chatbox, record]() { record("the title goes to the chatbox of VRChat", chatbox->text(0) == "Artist - Title", chatbox->text(0)); });
    add([]() { scrollSettings(1.0f); }, 6);
    shot("light-vrchat-chatbox");
    add([this]() { djShow_.clearTitle(); }, 600, [chatbox]() { return chatbox->last().empty(); }, [chatbox, record]() { record("without a title the chatbox is cleared", chatbox->last().empty(), chatbox->last()); });
    add([this, chatbox]() {
        chatbox->messages.clear();
        settings_.vrchat.chat = false;
        djShow_.title("Artist - Title");
    }, 40, nullptr, [this, chatbox, record]() {
        record("switched off nothing more goes to the chatbox", chatbox->read() == 0 && !stage_.vrchatSending(), std::to_string(chatbox->messages.size()));
        djShow_.clearTitle();
        settings_.vrchat = VrchatConfig{};
    });
    add([this]() {
        settings_.dmx.input.loss = DmxLoss::Fade;
        settings_.dmx.input.lossSeconds = 0.5f;
        settings_.dmx.input.fadeSeconds = 0.0f;
    }, 240, [this]() { return stage_.input().state(1) == DmxFeedState::Dark; }, [this, record]() {
        record("a lost input goes dark after the set time", stage_.universes()[1][101] == 0, std::to_string(stage_.universes()[1][101]));
    });
    add([this]() {
        settings_.dmx.input = DmxInputConfig{};
        MidiBinding fader;
        fader.number = 7;
        fader.target = "layer/1/opacity";
        fader.low = 0.2f;
        fader.high = 0.8f;
        MidiBinding knob;
        knob.number = 20;
        knob.target = "light/master";
        knob.mode = MidiMode::Relative;
        knob.encoder = MidiEncoder::SignBit;
        MidiBinding stop;
        stop.kind = MidiKind::Note;
        stop.number = 40;
        stop.target = "record/stop";
        control_.bindings() = {fader, knob, stop};
        settings_.midiPickup = true;
        engine_.comp.layers[0].opacity = 0.7f;
        settings_.remoteInputs.motion = true;
        settings_.remoteInputs.motionPort = kMotionPort;
        RemoteInput& hand = settings_.remoteInputs.inputs[0];
        hand.kind = RemoteKind::Body;
        hand.point = "head";
        hand.low = 1.0f;
        hand.high = 2.0f;
        hand.smooth = 0.0f;
        RemoteInput& fromOsc = settings_.remoteInputs.inputs[1];
        fromOsc.kind = RemoteKind::Osc;
        fromOsc.address = "/avatar/parameters/Dance";
        fromOsc.target = "macro/1";
        openSettings(SettingsControl);
    }, 10);
    add([this]() {
        control_.injectMidi({0xB0, 7, 10});
        control_.injectMidi({0xB0, 20, 65});
        const std::vector<unsigned char> packet = encodeOscBundle({boneMessage("Hips", 1.0f), boneMessage("Head", 0.6f)});
        UdpSocket::sendLoopback(kMotionPort, packet.data(), static_cast<int>(packet.size()));
    }, 6, nullptr, [this, record]() {
        record("a fader with pickup waits until it reaches the value", control_.midiWaiting(0) && std::fabs(engine_.comp.layers[0].opacity - 0.7f) < 0.001f, std::to_string(engine_.comp.layers[0].opacity));
        record("an endless knob with a sign bit moves the light master", std::fabs(settings_.dmx.lightLevel - 0.98f) < 0.002f, std::to_string(settings_.dmx.lightLevel));
        record("body motion becomes the modulation source OSC 1", std::fabs(engine_.sourceValue(BandRemote1) - 0.6f) < 0.01f, std::to_string(engine_.sourceValue(BandRemote1)));
    });
    add([]() { scrollSettings(0.12f); }, 4);
    shot("light-control-sources");
    add([]() { scrollSettings(0.6f); }, 4);
    shot("light-control-midi");
    add([]() { scrollSettings(0.85f); }, 4);
    shot("light-control-mappings");
    add([this]() {
        control_.fireTarget("transport/play", 0.0f);
        control_.fireTarget("timeline/play", 1.0f);
        control_.fireTarget("output/freeze", 1.0f);
    }, 8, nullptr, [this, record]() {
        record("play and pause can be controlled", engine_.paused, "");
        record("starting the timeline by control switches it on", settings_.timelineEnabled, "");
        record("the still picture for every way out can be switched on by control", engine_.stillPicture(), "");
    });
    add([this]() {
        control_.fireTarget("transport/play", 1.0f);
        control_.fireTarget("output/freeze", 0.0f);
        settings_.timelineEnabled = false;
        settingsOpen_ = false;
        ImGui::SetWindowFocus("###master");
    }, 8, nullptr, [this, record]() { record("the outputs run again", !engine_.stillPicture() && !engine_.paused, ""); });
    shot("light-master-panel");
    add([]() {}, 1, nullptr, [record]() {
        std::string nameless;
        for (const ControlTarget& target : controlTargets()) {
            const std::string label = targetLabel(target);
            if (label.empty() || label.back() == ' ') {
                nameless += target.id + " ";
            }
        }
        record("every control has a name", nameless.empty(), nameless);
    });
    add([this]() { learnTarget("layer/2/opacity"); }, 4, nullptr, [this, record]() { record("learning from a layer goes on while the settings are closed", !settingsOpen_ && control_.learning(), ""); });
    add([this]() { control_.injectMidi({0xB0, 55, 64}); }, 4, nullptr, [this, record]() {
        const std::vector<MidiBinding>& made = control_.bindings();
        const bool mapped = std::any_of(made.begin(), made.end(), [](const MidiBinding& binding) { return binding.number == 55 && binding.target == "layer/2/opacity"; });
        record("the next knob is mapped to the layer", mapped && !control_.learning(), std::to_string(made.size()));
    });
    add([this]() { openSettings(SettingsControl); }, 4);
    add([this]() {
        control_.remoteInputs().startLearn(1);
        keyLearn_ = 0;
    }, 3, nullptr, [this, record]() { record("an OSC source learns while its page is open", control_.remoteInputs().learnSlot() == 1, ""); });
    add([this]() { settingsOpen_ = false; }, 3, nullptr, [this, record]() { record("closing the settings ends the learning of an OSC source and of a key", control_.remoteInputs().learnSlot() < 0 && keyLearn_ < 0, ""); });
    add([this]() {
        stageToolOpen_ = true;
        stageTool_.requestTab = 0;
    }, 10, nullptr, [this, record]() {
        const bool named = std::any_of(stageTool_.report.issues.begin(), stageTool_.report.issues.end(), [](const ToolIssue& issue) { return issue.text == "VRSL cannot read this channel"; });
        record("the stage toolkit names a channel that VRSL cannot read", stageTool_.reportValid && named, std::to_string(stageTool_.report.issues.size()));
    });
    shot("light-toolkit-overview");
    add([this]() { stageTool_.requestTab = 1; }, 8, nullptr, [this, record]() {
        const size_t size = static_cast<size_t>(kVrslCells * kVrslColors);
        record("the strip tab of the toolkit draws the used layout and the other one", stageTool_.gridUsed.size() == size && stageTool_.gridOther.size() == size && stageTool_.drawMicros < 40000.0, std::to_string(stageTool_.drawMicros) + " us");
    });
    shot("light-toolkit-strip");
    add([this]() {
        settings_.dmx.stripRgb = true;
        settings_.dmx.stripSide = StripSide::Right;
    }, 8);
    shot("light-toolkit-vertical");
    add([this]() {
        stageTool_.requestTab = 2;
        stage_.setTest(StageTest::Corners);
    }, 6, nullptr, [this, record]() {
        const int top = (kVrslVerticalSectors - 1) * 3;
        record("the corner pattern lights the upper end of a vertical strip", stage_.strip()[top] > 0 && stage_.strip()[kVrslColumns * (kVrslRows - 1) * 3 + top] > 0, std::to_string(static_cast<int>(stage_.strip()[top])));
    });
    shot("light-toolkit-patterns");
    add([this]() {
        stage_.setTest(StageTest::Off);
        stageToolOpen_ = false;
    }, 4, nullptr, [this, record]() { record("closing the toolkit releases it", !stageTool_.active, ""); });
    const auto dac = std::make_shared<UiFakeDac>();
    const auto stoppedBy = [this, record](const char* name, LaserStop reason, const char* text) { record(name, !laserArmed_ && laserOut_.stoppedBy() == reason && warningText_ == tr(text), warningText_); };
    const auto arm = [this, add, record](const char* name) {
        add([this]() { laserArmed_ = true; }, 600, [this]() { return laserOut_.status().playing; }, [this, record, name]() { record(name, laserArmed_ && laserOut_.status().playing && laserOut_.stoppedBy() == LaserStop::None, laserOut_.status().error); });
    };
    add([this, dac, record]() {
        std::string error;
        record("the stand-in for a laser DAC opens its port", dac->open(error), error);
        settings_.laser = laser::Settings{};
        settings_.laser.source = laser::Source::Shape;
        settings_.laserDac = laserDacKindName(LaserDacKind::EtherDream);
        settings_.laserDacId = "127.0.0.1";
        laserOpen_ = true;
    }, 600, [this]() { return laserOut_.status().connected; }, [this, record]() { record("the laser connects to its DAC and is not armed", laserOut_.status().connected && !laserArmed_, laserOut_.status().error); });
    arm("the armed laser plays");
    add([dac]() { dac->emergency = true; }, 600, [this]() { return !laserArmed_; }, [stoppedBy]() { stoppedBy("an emergency stop disarms the laser and says why", LaserStop::EmergencyStop, "Emergency stop. The laser stays off until you arm it again."); });
    add(nullptr, 60, nullptr, [this, dac, record]() { record("the emergency stop stays until somebody arms the laser again", dac->emergency.load() && !laserArmed_ && !laserOut_.armed(), ""); });
    shot("light-laser-stopped");
    arm("the laser plays after it was armed again");
    add([dac]() { dac->drop = true; }, 600, [this]() { return !laserArmed_; }, [stoppedBy]() { stoppedBy("a lost connection disarms the laser and says why", LaserStop::ConnectionLost, "Connection lost. The laser stays off until you arm it again."); });
    add(nullptr, 600, [this]() { return laserOut_.status().connected; }, [this, record]() { record("the connection comes back without the beam", laserOut_.status().connected && !laserArmed_ && !laserOut_.status().playing, laserOut_.status().error); });
    shot("light-laser-lost");
    add([this, dac]() {
        laserOpen_ = false;
        dac->close();
    }, 2);
    add([this, keep]() {
        control_.bindings().clear();
        control_.markDirty();
        engine_.comp.layers[0].opacity = 1.0f;
        warningText_.clear();
        settings_ = *keep;
    }, 6);
}

}
