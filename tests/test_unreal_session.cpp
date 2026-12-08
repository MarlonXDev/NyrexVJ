#include "check.hpp"

#include "Core/NyrexContract.h"
#include "Core/NyrexSession.h"
#include "control/control_system.hpp"
#include "control/osc.hpp"
#include "control/osc_out.hpp"
#include "core/settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace NyrexCore;

using Bytes = std::vector<std::uint8_t>;

class FakeHost final : public nvj::ControlHost {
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

bool near(float a, float b) {
    return std::fabs(a - b) < 0.0001f;
}

Bytes packet(const std::string& address, std::vector<OscValue> values) {
    OscPacketMessage message;
    message.address = address;
    message.values = std::move(values);
    Bytes bytes;
    CHECK(encodeMessage(message, bytes));
    return bytes;
}

Bytes hello(int schema = 1, const std::string& version = "1.2.3", int port = 9010) {
    return packet("/nyrex/out/hello", {OscValue::fromText("NyrexVJ"), OscValue::fromInteger(schema), OscValue::fromText(version), OscValue::fromInteger(port)});
}

Bytes bye() {
    return packet("/nyrex/out/bye", {OscValue::fromInteger(1)});
}

Bytes beat(int number, int inBar) {
    return packet("/nyrex/out/beat", {OscValue::fromInteger(number), OscValue::fromInteger(inBar)});
}

Bytes onset(int count) {
    return packet("/nyrex/out/onset", {OscValue::fromInteger(count)});
}

Bytes pong(int id) {
    return packet("/nyrex/out/pong", {OscValue::fromInteger(id)});
}

Bytes audio(float bass, float mid, float high, float level, float kick) {
    return packet("/nyrex/out/audio", {OscValue::fromNumber(bass), OscValue::fromNumber(mid), OscValue::fromNumber(high), OscValue::fromNumber(level), OscValue::fromNumber(kick)});
}

Bytes parameter(const std::string& name, float value) {
    return packet("/nyrex/out/param/" + name, {OscValue::fromNumber(value)});
}

Bytes bundleBytes(const std::vector<nvj::OscMessage>& messages) {
    const std::vector<unsigned char> raw = nvj::encodeOscBundle(messages);
    return Bytes(raw.begin(), raw.end());
}

void feed(Session& session, const Bytes& bytes, double now) {
    session.onPacket(bytes.data(), bytes.size(), now);
}

Session listening(double now = 0.0) {
    Session session;
    session.setListening(true, now);
    return session;
}

Session connectedAt(double now) {
    Session session = listening(now);
    feed(session, hello(), now);
    const SessionUpdate update = session.update(now);
    CHECK(update.connected);
    return session;
}

std::vector<SessionEventKind> kinds(const SessionUpdate& update) {
    std::vector<SessionEventKind> out;
    for (const SessionEvent& event : update.events) {
        out.push_back(event.kind);
    }
    return out;
}

std::size_t count(const SessionUpdate& update, SessionEventKind kind) {
    return static_cast<std::size_t>(std::count_if(update.events.begin(), update.events.end(), [kind](const SessionEvent& event) { return event.kind == kind; }));
}

void testNothingHappensBeforeListening() {
    Session session;
    feed(session, hello(), 1.0);
    feed(session, beat(1, 0), 1.0);
    const SessionUpdate update = session.update(1.0);
    CHECK(!update.connected && !update.wasConnected);
    CHECK(update.events.empty());
    CHECK(!session.connected());
    CHECK(session.linkStats(1.0).state == LinkState::Stopped);
    CHECK(session.linkStats(1.0).packets == 0);
    std::int32_t id = 0;
    CHECK(!session.tryBeginPing(1.0, 1.0, id));
    CHECK(session.version().empty());
    CHECK(session.parameterNames().empty());
}

void testEventOrderAndConnectedOnce() {
    Session session = listening(0.0);
    feed(session, hello(), 1.0);
    feed(session, beat(1, 0), 1.0);
    feed(session, onset(10), 1.0);
    feed(session, beat(2, 1), 1.0);
    feed(session, onset(11), 1.0);
    feed(session, beat(3, 2), 1.0);

    SessionUpdate update = session.update(1.0);
    CHECK(!update.wasConnected && update.connected);
    CHECK(update.unsupportedSchema == 0);
    const std::vector<SessionEventKind> expected = {SessionEventKind::Connected, SessionEventKind::Beat, SessionEventKind::Beat, SessionEventKind::Beat, SessionEventKind::Onset, SessionEventKind::Onset};
    CHECK(kinds(update) == expected);
    CHECK(update.events.size() == 6);
    if (update.events.size() == 6) {
        CHECK(update.events[1].first == 1 && update.events[1].second == 0);
        CHECK(update.events[2].first == 2 && update.events[2].second == 1);
        CHECK(update.events[3].first == 3 && update.events[3].second == 2);
        CHECK(update.events[4].first == 10 && update.events[5].first == 11);
    }

    update = session.update(1.1);
    CHECK(update.wasConnected && update.connected);
    CHECK(update.events.empty());

    feed(session, beat(4, 3), 1.2);
    update = session.update(1.2);
    CHECK(update.events.size() == 1 && update.events[0].kind == SessionEventKind::Beat && update.events[0].first == 4 && update.events[0].second == 3);
}

void testEventsOfAnUnconnectedLinkAreDropped() {
    Session session = listening(0.0);
    feed(session, beat(1, 0), 0.5);
    feed(session, onset(1), 0.5);
    SessionUpdate update = session.update(0.5);
    CHECK(!update.connected && update.events.empty());

    feed(session, hello(), 1.0);
    update = session.update(1.0);
    CHECK(kinds(update) == std::vector<SessionEventKind>{SessionEventKind::Connected});

    Session together = listening(0.0);
    feed(together, beat(7, 3), 1.0);
    feed(together, hello(), 1.0);
    update = together.update(1.0);
    CHECK(count(update, SessionEventKind::Connected) == 1 && count(update, SessionEventKind::Beat) == 1);
}

void testTheLimitOfPendingEvents() {
    CHECK(kMaxPendingEvents == 512);
    for (const int sent : {511, 512, 513, 2000}) {
        Session session = connectedAt(0.0);
        for (int i = 0; i < sent; ++i) {
            feed(session, beat(1000 + i, i % 4), 1.0);
            feed(session, onset(5000 + i), 1.0);
        }
        const SessionUpdate update = session.update(1.0);
        const std::size_t expected = static_cast<std::size_t>(std::min<int>(sent, static_cast<int>(kMaxPendingEvents)));
        CHECK(count(update, SessionEventKind::Beat) == expected);
        CHECK(count(update, SessionEventKind::Onset) == expected);
        bool inOrder = true;
        std::int32_t nextBeat = 1000;
        std::int32_t nextOnset = 5000;
        for (const SessionEvent& event : update.events) {
            if (event.kind == SessionEventKind::Beat) {
                inOrder = inOrder && event.first == nextBeat++;
            } else if (event.kind == SessionEventKind::Onset) {
                inOrder = inOrder && event.first == nextOnset++;
            }
        }
        CHECK(inOrder);

        feed(session, beat(9, 1), 1.1);
        const SessionUpdate next = session.update(1.1);
        CHECK(count(next, SessionEventKind::Beat) == 1 && count(next, SessionEventKind::Onset) == 0);
    }
}

void testDataIsReadOnlyWhileConnected() {
    Session session = listening(0.0);
    feed(session, hello(1, "4.5.6", 9123), 1.0);
    feed(session, audio(0.4f, 0.5f, 0.6f, 0.9f, 0.1f), 1.0);
    feed(session, parameter("opa", 0.75f), 1.0);
    feed(session, parameter("lvl", 0.25f), 1.0);
    feed(session, onset(8), 1.0);

    CHECK(session.read(&NyrexState::bass) == 0.0f);
    CHECK(session.version().empty());
    float value = -1.0f;
    CHECK(!session.parameter("opa", value));
    CHECK(session.parameterNames().empty());
    {
        const std::array<float, kSpectrumBands> bands = session.spectrum();
        CHECK(bands[0] == 0.0f && bands[31] == 0.0f);
    }

    session.update(1.0);
    CHECK(session.connected());
    CHECK(near(session.read(&NyrexState::bass), 0.4f) && near(session.read(&NyrexState::level), 0.9f));
    CHECK(session.read(&NyrexState::onsetCount) == 8);
    CHECK(session.read(&NyrexState::schema) == 1);
    CHECK(session.read(&NyrexState::inputPort) == 9123);
    CHECK(session.version() == "4.5.6");
    CHECK(session.parameter("opa", value) && near(value, 0.75f));
    CHECK(!session.parameter("missing", value));
    std::vector<std::string> names = session.parameterNames();
    std::sort(names.begin(), names.end());
    CHECK(names == (std::vector<std::string>{"lvl", "opa"}));
}

void testLossResetsTheDataAndKeepsTheIdentity() {
    Session session = connectedAt(0.0);
    feed(session, audio(0.4f, 0.5f, 0.6f, 0.9f, 0.1f), 1.0);
    feed(session, parameter("opa", 0.75f), 1.0);
    feed(session, onset(8), 1.0);
    feed(session, beat(5, 1), 1.0);
    session.update(1.0);

    std::int32_t id = 0;
    CHECK(session.tryBeginPing(1.0, 1.0, id));
    CHECK(session.latencyStats().sent == 1);
    feed(session, beat(6, 2), 4.0);
    feed(session, hello(), 4.0);
    SessionUpdate update = session.update(4.9);
    CHECK(update.connected && count(update, SessionEventKind::Beat) == 1);

    feed(session, beat(7, 3), 8.0);
    update = session.update(9.1);
    CHECK(update.wasConnected && !update.connected);
    CHECK(kinds(update) == std::vector<SessionEventKind>{SessionEventKind::Disconnected});
    CHECK(!session.connected());
    CHECK(session.linkStats(9.1).state == LinkState::Lost);
    CHECK(session.linkStats(9.1).losses == 1);

    CHECK(session.state().bass == 0.0f && session.state().level == 0.0f);
    CHECK(session.state().onsetCount == 0 && session.state().beat == 0);
    CHECK(session.state().parameters.empty());
    CHECK(session.state().helloSeen && session.state().schemaSupported);
    CHECK(session.state().appName == "NyrexVJ" && session.state().appVersion == "1.2.3");
    CHECK(session.state().schema == 1 && session.state().inputPort == 9010);
    CHECK(session.latencyStats().sent == 0 && !session.latencyStats().valid);
    CHECK(session.read(&NyrexState::bass) == 0.0f);
    CHECK(session.version().empty());

    update = session.update(9.2);
    CHECK(!update.wasConnected && !update.connected && update.events.empty());
}

void testConnectedLostConnectedAgain() {
    Session session = listening(0.0);
    double now = 1.0;
    for (int cycle = 1; cycle <= 4; ++cycle) {
        feed(session, hello(), now);
        feed(session, audio(0.5f, 0.5f, 0.5f, 0.5f, 0.5f), now);
        SessionUpdate update = session.update(now);
        CHECK(!update.wasConnected && update.connected);
        CHECK(count(update, SessionEventKind::Connected) == 1 && count(update, SessionEventKind::Disconnected) == 0);
        CHECK(near(session.read(&NyrexState::bass), 0.5f));
        CHECK(session.linkStats(now).connections == static_cast<std::uint32_t>(cycle));

        update = session.update(now + 4.9);
        CHECK(update.wasConnected && update.connected && update.events.empty());

        update = session.update(now + 5.1);
        CHECK(update.wasConnected && !update.connected);
        CHECK(count(update, SessionEventKind::Disconnected) == 1 && count(update, SessionEventKind::Connected) == 0);
        CHECK(session.read(&NyrexState::bass) == 0.0f);
        CHECK(session.linkStats(now + 5.1).losses == static_cast<std::uint32_t>(cycle));
        CHECK(session.linkStats(now + 5.1).state == LinkState::Lost);
        now += 20.0;
    }
}

void testByeEndsTheLinkWithoutALoss() {
    Session session = connectedAt(0.0);
    feed(session, bye(), 1.0);
    const SessionUpdate update = session.update(1.0);
    CHECK(update.wasConnected && !update.connected);
    CHECK(kinds(update) == std::vector<SessionEventKind>{SessionEventKind::Disconnected});
    CHECK(session.linkStats(1.0).state == LinkState::Ended);
    CHECK(session.linkStats(1.0).losses == 0);
    feed(session, hello(), 2.0);
    const SessionUpdate again = session.update(2.0);
    CHECK(kinds(again) == std::vector<SessionEventKind>{SessionEventKind::Connected});
    CHECK(session.linkStats(2.0).connections == 2);
}

void testStoppingTheListenerDisconnectsAtTheNextUpdate() {
    Session session = connectedAt(0.0);
    session.setListening(false, 1.0);
    const SessionUpdate update = session.update(1.0);
    CHECK(update.wasConnected && !update.connected);
    CHECK(kinds(update) == std::vector<SessionEventKind>{SessionEventKind::Disconnected});
    CHECK(session.linkStats(1.0).state == LinkState::Stopped);
    feed(session, hello(), 2.0);
    CHECK(!session.update(2.0).connected);
    session.setListening(true, 3.0);
    feed(session, hello(), 3.0);
    CHECK(session.update(3.0).connected);
}

void testAnIncompatibleSchemaIsReportedOnceAndIgnored() {
    Session session = listening(0.0);
    feed(session, hello(2), 1.0);
    feed(session, audio(0.9f, 0.9f, 0.9f, 0.9f, 0.9f), 1.0);
    feed(session, beat(1, 0), 1.0);
    SessionUpdate update = session.update(1.0);
    CHECK(!update.connected && update.events.empty());
    CHECK(update.unsupportedSchema == 2);
    CHECK(session.linkStats(1.0).state == LinkState::Incompatible);
    CHECK(session.read(&NyrexState::bass) == 0.0f);
    CHECK(session.state().bass == 0.0f);

    update = session.update(1.5);
    CHECK(update.unsupportedSchema == 0 && !update.connected);

    feed(session, hello(1), 2.0);
    update = session.update(2.0);
    CHECK(update.connected && count(update, SessionEventKind::Connected) == 1);
    CHECK(update.unsupportedSchema == 0);
}

void testThePingLock() {
    Session session = listening(0.0);
    std::int32_t id = 0;
    CHECK(!session.tryBeginPing(0.5, 1.0, id));

    feed(session, hello(), 1.0);
    CHECK(!session.tryBeginPing(1.0, 1.0, id));
    session.update(1.0);

    CHECK(session.tryBeginPing(1.0, 1.0, id) && id > 0);
    const std::int32_t first = id;
    CHECK(!session.tryBeginPing(1.0, 1.0, id));
    CHECK(!session.tryBeginPing(1.9, 1.0, id));
    CHECK(session.tryBeginPing(2.0, 1.0, id) && id > 0 && id != first);
    CHECK(session.latencyStats().sent == 2);

    CHECK(!session.tryBeginPing(10.0, 0.0, id));
    CHECK(!session.tryBeginPing(10.0, -1.0, id));
    CHECK(!session.tryBeginPing(10.0, std::numeric_limits<double>::quiet_NaN(), id));
    CHECK(!session.tryBeginPing(std::numeric_limits<double>::infinity(), 1.0, id));

    feed(session, pong(first), 2.01);
    CHECK(session.latencyStats().received == 1 && session.latencyStats().valid);
    CHECK(session.latencyStats().lastMs > 1000.0);

    feed(session, pong(first), 2.02);
    feed(session, pong(424242), 2.02);
    CHECK(session.latencyStats().received == 1 && session.latencyStats().ignored == 2);

    session.update(6.1);
    CHECK(!session.connected());
    CHECK(!session.tryBeginPing(6.5, 1.0, id));

    feed(session, hello(), 7.0);
    session.update(7.0);
    CHECK(session.tryBeginPing(7.0, 1.0, id) && id > 0);
    CHECK(session.latencyStats().sent == 1);
}

void testResettingTheLatencyKeepsTheLink() {
    Session session = connectedAt(0.0);
    std::int32_t id = 0;
    CHECK(session.tryBeginPing(0.0, 1.0, id));
    feed(session, pong(id), 0.02);
    CHECK(session.latencyStats().received == 1);
    session.resetLatency();
    CHECK(session.latencyStats().sent == 0 && session.latencyStats().received == 0 && !session.latencyStats().valid);
    CHECK(session.connected());
    CHECK(session.tryBeginPing(0.03, 1.0, id));
}

void testBadInputAndBadClocks() {
    Session session = connectedAt(0.0);
    session.onPacket(nullptr, 10, 1.0);
    session.onPacket(nullptr, 0, 1.0);
    const Bytes bytes = hello();
    session.onPacket(bytes.data(), 0, 1.0);
    Bytes garbage(200);
    for (std::size_t i = 0; i < garbage.size(); ++i) {
        garbage[i] = static_cast<std::uint8_t>(i * 37 + 11);
    }
    feed(session, garbage, 1.0);
    feed(session, Bytes(bytes.begin(), bytes.begin() + 9), 1.0);

    SessionUpdate update = session.update(std::numeric_limits<double>::quiet_NaN());
    CHECK(update.connected && update.events.empty());
    update = session.update(std::numeric_limits<double>::infinity());
    CHECK(update.connected);
    CHECK(session.connected());
    feed(session, beat(1, 0), std::numeric_limits<double>::quiet_NaN());
    update = session.update(1.0);
    CHECK(update.connected);
    CHECK(count(update, SessionEventKind::Beat) == 1);
    CHECK(session.linkStats(1.0).state == LinkState::Connected);
}

void testTheRealSenderThroughTheSession() {
    nvj::Composition comp;
    FakeHost host;
    nvj::ControlRouter router(comp, host);
    router.set(nvj::controlTargetIndex("layer/1/opacity"), 0.75f, false);

    nvj::OscOutConfig config;
    config.enabled = true;
    config.version = "9.9.9";
    config.inputPort = 9010;
    config.params = {{"opa", "layer/1/opacity"}};
    nvj::OscSender sender;
    sender.configure(config);

    nvj::AudioFeatures features;
    features.bass = 0.4f;
    features.level = 0.9f;
    features.beatCount = 5;
    nvj::OscOutFrame frame;
    frame.audio = features;
    frame.bpm = 128.0f;
    frame.beat = 3.25;

    Session session = listening(0.0);
    feed(session, bundleBytes(sender.hello()), 1.0);
    feed(session, bundleBytes(sender.compose(frame, router, true)), 1.0);
    SessionUpdate update = session.update(1.0);
    CHECK(update.connected && count(update, SessionEventKind::Connected) == 1);
    CHECK(near(session.read(&NyrexState::bass), 0.4f) && near(session.read(&NyrexState::bpm), 128.0f));
    CHECK(session.version() == "9.9.9" && session.read(&NyrexState::inputPort) == 9010);
    float value = 0.0f;
    CHECK(session.parameter("opa", value) && near(value, 0.75f));

    frame.beat = 4.05;
    features.beatCount = 6;
    frame.audio = features;
    feed(session, bundleBytes(sender.compose(frame, router, false)), 1.5);
    update = session.update(1.5);
    CHECK(count(update, SessionEventKind::Beat) == 1 && count(update, SessionEventKind::Onset) == 1);

    std::int32_t id = 0;
    CHECK(session.tryBeginPing(1.5, 1.0, id));
    feed(session, bundleBytes(sender.pong(id)), 1.52);
    CHECK(session.latencyStats().received == 1);
    CHECK(session.latencyStats().lastMs > 19.0 && session.latencyStats().lastMs < 21.0);

    feed(session, bundleBytes(sender.bye()), 2.0);
    update = session.update(2.0);
    CHECK(kinds(update) == std::vector<SessionEventKind>{SessionEventKind::Disconnected});
    CHECK(session.linkStats(2.0).state == LinkState::Ended);
}

}

void testTheHostVersion() {
    using NyrexCore::parseHostVersion;
    CHECK(parseHostVersion("0.120.0").valid && parseHostVersion("0.120.0").minor == 120);
    CHECK(parseHostVersion("0.121.0-dev").valid && parseHostVersion("0.121.0-dev").patch == 0);
    CHECK(parseHostVersion("1.2").valid && parseHostVersion("1.2").major == 1 && parseHostVersion("1.2").patch == 0);
    CHECK(parseHostVersion("0.58.0+abc").valid);
    CHECK(!parseHostVersion("").valid);
    CHECK(!parseHostVersion("test").valid);
    CHECK(!parseHostVersion("1").valid);
    CHECK(!parseHostVersion("1.x").valid);
    CHECK(!parseHostVersion("1.2.3x").valid);
    CHECK(!parseHostVersion("99999999.1").valid);
    CHECK(NyrexCore::hostAnswersPing("0.58.0"));
    CHECK(NyrexCore::hostAnswersPing("0.120.0"));
    CHECK(NyrexCore::hostAnswersPing("1.0.0"));
    CHECK(!NyrexCore::hostAnswersPing("0.57.9"));
    CHECK(!NyrexCore::hostAnswersPing("0.40.0"));
    CHECK(NyrexCore::hostAnswersPing("unknown"));
    CHECK(NyrexCore::hostAnswersPing(""));
}

void testAnOldHostGetsNoPings() {
    Session session;
    session.setListening(true, 0.0);
    feed(session, hello(1, "0.57.0"), 1.0);
    session.update(1.0);
    CHECK(session.connected());
    CHECK(!session.hostAnswersPing());
    std::int32_t id = 0;
    CHECK(!session.tryBeginPing(5.0, 1.0, id));
    CHECK(session.latencyStats().sent == 0 && session.latencyStats().lost == 0);
    feed(session, hello(1, "0.58.0"), 6.0);
    session.update(6.0);
    CHECK(session.hostAnswersPing());
    CHECK(session.tryBeginPing(7.0, 1.0, id) && id > 0);
}

void testAPingThatWasNotSentIsNotLost() {
    Session session;
    session.setListening(true, 0.0);
    feed(session, hello(), 1.0);
    session.update(1.0);
    std::int32_t id = 0;
    CHECK(session.tryBeginPing(1.0, 1.0, id));
    CHECK(session.latencyStats().sent == 1);
    CHECK(session.cancelPing(id));
    CHECK(!session.cancelPing(id));
    CHECK(!session.cancelPing(id + 1000));
    session.update(5.0);
    const NyrexCore::LatencyStats stats = session.latencyStats();
    CHECK(stats.sent == 0 && stats.lost == 0 && stats.notSent == 1);
    session.resetLatency();
    CHECK(session.latencyStats().notSent == 0);
}

void testAvailability() {
    using NyrexCore::Availability;
    CHECK(NyrexCore::decideAvailability(false, false, true) == Availability::Available);
    CHECK(NyrexCore::decideAvailability(true, false, true) == Availability::DedicatedServer);
    CHECK(NyrexCore::decideAvailability(true, true, true) == Availability::Available);
    CHECK(NyrexCore::decideAvailability(false, false, false) == Availability::NoSocketSubsystem);
    CHECK(NyrexCore::decideAvailability(true, false, false) == Availability::DedicatedServer);
    CHECK(std::string(NyrexCore::availabilityText(Availability::Available)) == "Available.");
    CHECK(std::string(NyrexCore::availabilityText(Availability::DedicatedServer)).find("dedicated server") != std::string::npos);
    CHECK(std::string(NyrexCore::availabilityText(Availability::NoSocketSubsystem)).find("socket subsystem") != std::string::npos);
}

int main() {
    testNothingHappensBeforeListening();
    testEventOrderAndConnectedOnce();
    testEventsOfAnUnconnectedLinkAreDropped();
    testTheLimitOfPendingEvents();
    testDataIsReadOnlyWhileConnected();
    testLossResetsTheDataAndKeepsTheIdentity();
    testConnectedLostConnectedAgain();
    testByeEndsTheLinkWithoutALoss();
    testStoppingTheListenerDisconnectsAtTheNextUpdate();
    testAnIncompatibleSchemaIsReportedOnceAndIgnored();
    testThePingLock();
    testResettingTheLatencyKeepsTheLink();
    testBadInputAndBadClocks();
    testTheRealSenderThroughTheSession();
    testTheHostVersion();
    testAnOldHostGetsNoPings();
    testAPingThatWasNotSentIsNotLost();
    testAvailability();
    return testing::finish();
}
