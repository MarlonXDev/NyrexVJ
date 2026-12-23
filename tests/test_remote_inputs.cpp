#include "check.hpp"

#include "control/body_motion.hpp"
#include "control/remote_inputs.hpp"
#include "control/udp_socket.hpp"
#include "core/modulation.hpp"
#include "core/remote_input.hpp"

#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

using namespace nvj;

namespace {

class QuietHost final : public ControlHost {
public:
    void triggerClip(int, int) override {}
    void triggerColumn(int) override {}
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return false; }
    void setBlackout(bool) override {}
};

bool near(float a, float b, float reach = 0.002f) {
    return std::fabs(a - b) <= reach;
}

OscMessage number(const std::string& address, std::vector<float> values) {
    OscMessage message;
    message.address = address;
    for (const float value : values) {
        message.arguments.push_back(OscArgument::fromFloat(value));
    }
    return message;
}

OscMessage pose(const std::string& address, const std::string& name, float x, float y, float z, float qx = 0.0f, float qy = 0.0f, float qz = 0.0f, float qw = 1.0f) {
    OscMessage message;
    message.address = address;
    message.arguments.push_back(OscArgument::fromText(name));
    for (const float value : {x, y, z, qx, qy, qz, qw}) {
        message.arguments.push_back(OscArgument::fromFloat(value));
    }
    return message;
}

void testOscAddress() {
    Composition comp;
    QuietHost host;
    ControlRouter router(comp, host);
    RemoteInputs remote;
    RemoteInputConfig config;
    config.inputs[0].kind = RemoteKind::Osc;
    config.inputs[0].address = "/fader/xy";
    config.inputs[0].argument = 1;
    config.inputs[0].low = 10.0f;
    config.inputs[0].high = 20.0f;
    config.inputs[0].smooth = 0.0f;
    config.inputs[0].target = "layer/1/opacity";
    config.inputs[1].kind = RemoteKind::Osc;
    config.inputs[1].address = "/avatar/parameters/Go/Dance";
    config.inputs[1].low = 1.0f;
    config.inputs[1].high = 0.0f;
    config.inputs[1].smooth = 0.0f;
    remote.configure(config);
    comp.layers[0].opacity = 0.9f;
    remote.take(number("/fader/xy", {1.0f, 12.5f}), 0.0, router);
    remote.update(0.01, router);
    CHECK(near(remote.values()[0], 0.25f) && near(comp.layers[0].opacity, 0.9f));
    remote.take(number("/fader/xy", {1.0f, 15.0f}), 0.02, router);
    remote.take(number("/other", {99.0f, 99.0f}), 0.02, router);
    remote.update(0.03, router);
    CHECK(near(remote.values()[0], 0.5f) && near(comp.layers[0].opacity, 0.5f));
    remote.take(number("/fader/xy", {1.0f}), 0.04, router);
    remote.update(0.05, router);
    CHECK(near(remote.values()[0], 0.5f));
    OscMessage flag;
    flag.address = "/avatar/parameters/Go/Dance";
    flag.arguments.push_back(OscArgument::fromBool(true));
    remote.take(flag, 0.06, router);
    remote.update(0.07, router);
    CHECK(near(remote.values()[1], 0.0f));
    float raw = 0.0f;
    CHECK(remote.raw(1, raw) && raw == 1.0f && !remote.raw(2, raw) && !remote.raw(99, raw));
    config.inputs[0].smooth = 0.5f;
    remote.configure(config);
    remote.take(number("/fader/xy", {1.0f, 20.0f}), 0.08, router);
    remote.update(0.1, router);
    CHECK(remote.values()[0] > 0.5f && remote.values()[0] < 0.7f);
    for (int i = 0; i < 200; ++i) {
        remote.update(0.1 + 0.05 * (i + 1), router);
    }
    CHECK(near(remote.values()[0], 1.0f) && near(comp.layers[0].opacity, 1.0f));
}

void testLearn() {
    Composition comp;
    QuietHost host;
    ControlRouter router(comp, host);
    RemoteInputs remote;
    RemoteInputConfig config;
    config.inputs[3].kind = RemoteKind::Osc;
    remote.configure(config);
    remote.startLearn(3);
    CHECK(remote.learnSlot() == 3);
    RemoteLearned best;
    for (int i = 0; i <= 10; ++i) {
        remote.take(number("/noise", {0.5f + 0.01f * static_cast<float>(i % 2)}), 0.0, router);
        remote.take(number("/knob", {7.0f, 0.1f + 0.08f * static_cast<float>(i)}), 0.0, router);
    }
    CHECK(remote.learned(best) && best.address == "/knob" && best.argument == 1 && near(best.low, 0.1f) && near(best.high, 0.9f));
    remote.cancelLearn();
    CHECK(remote.learnSlot() == -1);
}

void testBody() {
    BodyMotion body;
    CHECK(!body.take(number("/other", {1.0f}), 0.0));
    const float half = std::sqrt(0.5f);
    CHECK(body.take(pose("/VMC/Ext/Root/Pos", "root", 0.0f, 0.0f, 0.0f), 0.0));
    body.take(pose("/VMC/Ext/Bone/Pos", "Hips", 0.0f, 1.0f, 0.0f), 0.0);
    body.take(pose("/VMC/Ext/Bone/Pos", "Chest", 0.0f, 0.3f, 0.0f), 0.0);
    body.take(pose("/VMC/Ext/Bone/Pos", "RightUpperArm", 0.2f, 0.1f, 0.0f, 0.0f, 0.0f, half, half), 0.0);
    body.take(pose("/VMC/Ext/Bone/Pos", "RightLowerArm", 0.3f, 0.0f, 0.0f), 0.0);
    body.take(pose("/VMC/Ext/Bone/Pos", "RightHand", 0.25f, 0.0f, 0.0f), 0.0);
    body.update(0.0);
    float value = 0.0f;
    CHECK(body.value("right-hand", BodyValue::Height, value) && near(value, 1.95f));
    CHECK(body.value("right-hand", BodyValue::Side, value) && near(value, 0.2f));
    CHECK(body.value("hips", BodyValue::Height, value) && near(value, 1.0f));
    CHECK(!body.value("left-hand", BodyValue::Height, value) && !body.value("nothing", BodyValue::Height, value));
    CHECK(body.bodySeen(1.0) && !body.bodySeen(3.0));
    for (int i = 1; i <= 60; ++i) {
        body.take(pose("/VMC/Ext/Bone/Pos", "Hips", 0.0f, 1.0f + 0.02f * static_cast<float>(i), 0.0f), 0.01 * i);
        body.update(0.01 * i);
    }
    CHECK(body.value("hips", BodyValue::Speed, value) && near(value, 2.0f, 0.05f));
    body.update(2.0);
    CHECK(body.value("hips", BodyValue::Speed, value) && value == 0.0f);
    body.take(pose("/VMC/Ext/Tra/Pos", "LHR-1", 0.1f, 0.2f, 0.3f), 2.0);
    body.update(2.0);
    CHECK(body.trackers() == std::vector<std::string>({"LHR-1"}));
    CHECK(body.value("tracker:LHR-1", BodyValue::Depth, value) && near(value, 0.3f));
    OscMessage broken = pose("/VMC/Ext/Bone/Pos", "Hips", 0.0f, 9.0f, 0.0f);
    broken.arguments.resize(4);
    CHECK(body.take(broken, 3.0));
    broken = pose("/VMC/Ext/Bone/Pos", "Hips", 0.0f, std::nanf(""), 0.0f);
    body.take(broken, 3.0);
    body.update(3.0);
    CHECK(body.value("hips", BodyValue::Height, value) && near(value, 2.2f));
}

void testMotionPort() {
    Composition comp;
    QuietHost host;
    ControlRouter router(comp, host);
    RemoteInputs remote;
    RemoteInputConfig config;
    config.motion = true;
    config.motionPort = 46821;
    config.inputs[0].kind = RemoteKind::Body;
    config.inputs[0].point = "head";
    config.inputs[0].low = 1.0f;
    config.inputs[0].high = 2.0f;
    config.inputs[0].smooth = 0.0f;
    remote.configure(config);
    CHECK(remote.listening() && remote.error().empty());
    std::vector<OscMessage> bundle;
    bundle.push_back(pose("/VMC/Ext/Bone/Pos", "Hips", 0.0f, 1.0f, 0.0f));
    bundle.push_back(pose("/VMC/Ext/Bone/Pos", "Head", 0.0f, 0.5f, 0.0f));
    for (int i = 0; i < 60; ++i) {
        bundle.push_back(pose("/VMC/Ext/Bone/Pos", "RightIndexProximal" + std::to_string(i), 0.0f, 0.1f, 0.0f));
    }
    const std::vector<unsigned char> packet = encodeOscBundle(bundle);
    CHECK(packet.size() > 4000);
    CHECK(UdpSocket::sendLoopback(46821, packet.data(), static_cast<int>(packet.size())));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    remote.update(1.0, router);
    CHECK(remote.packets() == 1 && remote.bodySeen() && near(remote.values()[0], 0.5f));
}

void testSaving() {
    RemoteInputConfig config;
    config.motion = true;
    config.motionPort = 40000;
    config.inputs[2].kind = RemoteKind::Body;
    config.inputs[2].point = "tracker:abc";
    config.inputs[2].value = BodyValue::Speed;
    config.inputs[2].high = 3.0f;
    config.inputs[7].kind = RemoteKind::Osc;
    config.inputs[7].address = "/x";
    config.inputs[7].argument = 2;
    config.inputs[7].target = "light/master";
    RemoteInputConfig back;
    remoteInputsFromJson(remoteInputsToJson(config), back);
    CHECK(back == config);
    remoteInputsFromJson(nlohmann::json::array(), back);
    CHECK(back == RemoteInputConfig{});
    remoteInputsFromJson(nlohmann::json{{"motionPort", 9999999}, {"inputs", {{{"kind", "osc"}, {"argument", -4}, {"low", "x"}}, 5}}}, back);
    CHECK(back.motionPort == 65535 && back.inputs[0].kind == RemoteKind::Osc && back.inputs[0].argument == 0);
    CHECK(remoteUnit(config.inputs[2], 1.5f) == 0.5f);
    setRemoteBandMask(0b100u);
    CHECK(remoteBandVisible(BandRemote1 + 2, BandOff) && !remoteBandVisible(BandRemote1, BandOff) && remoteBandVisible(BandRemote1, BandRemote1) && remoteBandVisible(BandBass, BandOff));
    CHECK(std::string(audioBandName(BandRemote1)) == "OSC 1" && std::string(audioBandName(BandRemote8)) == "OSC 8" && BandRemote8 == AudioBandCount - 1);
}

}

int main() {
    testOscAddress();
    testLearn();
    testBody();
    testMotionPort();
    testSaving();
    return testing::finish();
}
