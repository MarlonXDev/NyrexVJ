#include "check.hpp"
#include "control/stagelinq_input.hpp"
#include "core/stagelinq.hpp"
#include "stagelinq_sim.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace {

using nvj::StageLinqFrame;
using nvj::StageLinqParse;

template <class T>
concept CanSend = requires(T& value, const unsigned char* data) { value.send(data, 1); };

template <class T>
concept CanSendTo = requires(T& value, const unsigned char* data) { value.sendTo(0u, std::uint16_t{0}, data, 1); };

static_assert(!CanSend<nvj::StageLinqInput>, "the listener has no send call");
static_assert(!CanSendTo<nvj::StageLinqInput>, "the listener has no send call");
static_assert(CanSend<nvj::UdpSocket>, "the check would notice a send call");

bool validUtf8(const std::string& text) {
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        size_t extra = 0;
        if (c < 0x80) {
            extra = 0;
        } else if ((c & 0xE0) == 0xC0 && c >= 0xC2) {
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            extra = 2;
        } else if ((c & 0xF8) == 0xF0 && c <= 0xF4) {
            extra = 3;
        } else {
            return false;
        }
        if (i + extra >= text.size() + (extra == 0 ? 1 : 0) && extra != 0) {
            return false;
        }
        for (size_t k = 1; k <= extra; ++k) {
            if (i + k >= text.size() || (static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) {
                return false;
            }
        }
        if (c < 0x20 || c == 0x7F) {
            return false;
        }
        i += extra + 1;
    }
    return true;
}

StageLinqParse parse(const std::vector<unsigned char>& data, StageLinqFrame& out) {
    return nvj::parseStageLinqFrame(data.data(), data.size(), out);
}

void testParse() {
    StageLinqFrame out;
    const std::vector<unsigned char> frame = sltest::frame(sltest::token(3), sltest::widen("Prime Go"), "DISCOVERER_HOWDY_", sltest::widen("JP11"), sltest::widen("2.0.0"), 51111);
    CHECK(parse(frame, out) == StageLinqParse::Frame);
    CHECK(out.deviceName == "Prime Go");
    CHECK(out.connectionType == "DISCOVERER_HOWDY_");
    CHECK(out.softwareName == "JP11");
    CHECK(out.softwareVersion == "2.0.0");
    CHECK(out.servicePort == 51111);
    CHECK(out.announcement == nvj::StageLinqAnnouncement::Ready);
    CHECK(out.token == sltest::token(3));
    CHECK(nvj::stageLinqTokenText(out.token).size() == 32);

    CHECK(parse(sltest::exitFrame(3, "Prime Go"), out) == StageLinqParse::Frame);
    CHECK(out.announcement == nvj::StageLinqAnnouncement::Leaving);

    StageLinqFrame other;
    CHECK(parse(sltest::frame(sltest::token(1), sltest::widen("x"), "SOMETHING_ELSE", sltest::widen("a"), sltest::widen("b"), 1), other) == StageLinqParse::Other);

    CHECK(parse(sltest::frame(sltest::token(1), sltest::widen("with end"), "DISCOVERER_HOWDY_", sltest::widen("JP11"), sltest::widen("2.0.0"), 5, true), out) == StageLinqParse::Frame);
    CHECK(out.deviceName == "with end" && out.softwareVersion == "2.0.0" && out.connectionType == "DISCOVERER_HOWDY_");

    const std::u16string unicode = u"DJ M\u00fcller \u65e5\u672c \U0001F3A7";
    CHECK(parse(sltest::frame(sltest::token(1), unicode, "DISCOVERER_HOWDY_", sltest::widen("a"), sltest::widen("b"), 1), out) == StageLinqParse::Frame);
    CHECK(out.deviceName == "DJ M\xC3\xBC" "ller \xE6\x97\xA5\xE6\x9C\xAC \xF0\x9F\x8E\xA7");
    CHECK(validUtf8(out.deviceName));

    CHECK(parse(sltest::frame(sltest::token(1), std::u16string(u"a\nb\x01" u"c\x7f" u"d\x85" u"e"), "DISCOVERER_HOWDY_", sltest::widen("a"), sltest::widen("b"), 1), out) == StageLinqParse::Frame);
    CHECK(out.deviceName == "a?b?c?d?e");

    CHECK(parse(sltest::frame(sltest::token(1), u"", "DISCOVERER_HOWDY_", u"", u"", 0), out) == StageLinqParse::Frame);
    CHECK(out.deviceName.empty() && out.servicePort == 0);
    CHECK(parse(sltest::frame(sltest::token(1), sltest::widen("x"), "DISCOVERER_HOWDY_", u"", u"", 65535), out) == StageLinqParse::Frame && out.servicePort == 65535);

    std::vector<unsigned char> trailing = frame;
    trailing.push_back(0x00);
    trailing.push_back(0x11);
    CHECK(parse(trailing, out) == StageLinqParse::Frame && out.deviceName == "Prime Go");

    CHECK(nvj::parseStageLinqFrame(nullptr, 40, out) == StageLinqParse::NotStageLinq);
    CHECK(nvj::parseStageLinqFrame(frame.data(), 0, out) == StageLinqParse::NotStageLinq);
    CHECK(nvj::parseStageLinqFrame(frame.data(), 3, out) == StageLinqParse::NotStageLinq);
    const unsigned char notIt[24] = {'a', 'i', 'r', 'X'};
    CHECK(nvj::parseStageLinqFrame(notIt, sizeof(notIt), out) == StageLinqParse::NotStageLinq);
    const unsigned char shortMagic[4] = {'a', 'i', 'r', 'D'};
    CHECK(nvj::parseStageLinqFrame(shortMagic, 4, out) == StageLinqParse::Malformed);
    CHECK(nvj::parseStageLinqFrame(frame.data(), 19, out) == StageLinqParse::Malformed);
    CHECK(nvj::parseStageLinqFrame(frame.data(), 20, out) == StageLinqParse::Malformed);
}

void testMalformed() {
    StageLinqFrame out;
    const std::vector<unsigned char> good = sltest::howdy(2, "Deck");
    for (size_t cut = 0; cut + 1 < good.size(); ++cut) {
        const StageLinqParse result = nvj::parseStageLinqFrame(good.data(), cut, out);
        CHECK(result == StageLinqParse::Malformed || result == StageLinqParse::NotStageLinq);
    }
    CHECK(parse(good, out) == StageLinqParse::Frame);

    std::vector<unsigned char> odd = good;
    odd[23] = 0x07;
    CHECK(parse(odd, out) == StageLinqParse::Malformed);

    std::vector<unsigned char> huge = good;
    huge[20] = 0xff;
    huge[21] = 0xff;
    huge[22] = 0xff;
    huge[23] = 0xfe;
    CHECK(parse(huge, out) == StageLinqParse::Malformed);

    std::vector<unsigned char> beyond = good;
    beyond[22] = 0x01;
    beyond[23] = 0x00;
    CHECK(parse(beyond, out) == StageLinqParse::Malformed);

    std::vector<unsigned char> maxString = {'a', 'i', 'r', 'D'};
    maxString.insert(maxString.end(), 16, 0x01);
    sltest::putString16(maxString, std::u16string(128, u'a'));
    sltest::putString16(maxString, sltest::widen("DISCOVERER_HOWDY_"));
    sltest::putString16(maxString, u"s");
    sltest::putString16(maxString, u"v");
    maxString.push_back(0);
    maxString.push_back(80);
    CHECK(parse(maxString, out) == StageLinqParse::Frame && out.deviceName.size() == 128);

    std::vector<unsigned char> over = {'a', 'i', 'r', 'D'};
    over.insert(over.end(), 16, 0x01);
    sltest::putString16(over, std::u16string(129, u'a'));
    sltest::putString16(over, sltest::widen("DISCOVERER_HOWDY_"));
    sltest::putString16(over, u"s");
    sltest::putString16(over, u"v");
    over.push_back(0);
    over.push_back(80);
    CHECK(parse(over, out) == StageLinqParse::Malformed);

    CHECK(parse(sltest::frame(sltest::token(1), std::u16string(1, char16_t(0xD800)), "DISCOVERER_HOWDY_", u"a", u"b", 1), out) == StageLinqParse::Malformed);
    CHECK(parse(sltest::frame(sltest::token(1), std::u16string(1, char16_t(0xDC00)), "DISCOVERER_HOWDY_", u"a", u"b", 1), out) == StageLinqParse::Malformed);
    CHECK(parse(sltest::frame(sltest::token(1), std::u16string(u"\xD800" "a"), "DISCOVERER_HOWDY_", u"a", u"b", 1), out) == StageLinqParse::Malformed);

    std::vector<unsigned char> tooBig = good;
    tooBig.resize(nvj::kStageLinqMaxFrame + 1, 0);
    CHECK(parse(tooBig, out) == StageLinqParse::Malformed);
    std::vector<unsigned char> atLimit = good;
    atLimit.resize(nvj::kStageLinqMaxFrame, 0);
    CHECK(parse(atLimit, out) == StageLinqParse::Frame);

    std::string text = "keep";
    CHECK(!nvj::utf16BeToUtf8(reinterpret_cast<const unsigned char*>("\x00" "a" "\x00"), 3, text) && text.empty());
}

void testFuzz() {
    std::mt19937 random(12345);
    const std::vector<unsigned char> base = sltest::howdy(9, "Fuzz Deck");
    int accepted = 0;
    for (int round = 0; round < 6000; ++round) {
        std::vector<unsigned char> data = base;
        const int changes = 1 + static_cast<int>(random() % 4);
        for (int i = 0; i < changes; ++i) {
            data[random() % data.size()] = static_cast<unsigned char>(random());
        }
        if (round % 7 == 0) {
            data.resize(random() % (data.size() + 1));
        }
        if (round % 11 == 0) {
            for (size_t i = 0; i < 40 && i < data.size(); ++i) {
                data[i] = static_cast<unsigned char>(random());
            }
            if (data.size() >= 4) {
                data[0] = 'a';
                data[1] = 'i';
                data[2] = 'r';
                data[3] = 'D';
            }
        }
        StageLinqFrame out;
        if (nvj::parseStageLinqFrame(data.data(), data.size(), out) == StageLinqParse::Frame) {
            ++accepted;
            CHECK(validUtf8(out.deviceName) && validUtf8(out.softwareName) && validUtf8(out.softwareVersion) && validUtf8(out.connectionType));
            CHECK(out.deviceName.size() <= 384 && out.softwareName.size() <= 384 && out.softwareVersion.size() <= 384);
            CHECK(out.servicePort >= 0 && out.servicePort <= 65535);
        }
    }
    CHECK(accepted > 100);
    for (int round = 0; round < 3000; ++round) {
        std::vector<unsigned char> data(random() % 1700);
        for (unsigned char& value : data) {
            value = static_cast<unsigned char>(random());
        }
        if (data.size() >= 4 && round % 2 == 0) {
            data[0] = 'a';
            data[1] = 'i';
            data[2] = 'r';
            data[3] = 'D';
        }
        StageLinqFrame out;
        const StageLinqParse result = nvj::parseStageLinqFrame(data.data(), data.size(), out);
        CHECK(result != StageLinqParse::Frame || validUtf8(out.deviceName));
    }
}

void testTracker() {
    nvj::StageLinqTracker tracker;
    StageLinqFrame frame;
    CHECK(parse(sltest::howdy(1, "Player A"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000001);
    CHECK(tracker.deviceCount() == 1 && tracker.frames() == 1);
    CHECK(tracker.devices()[0].deviceName == "Player A" && tracker.devices()[0].address == 0x0A000001 && tracker.devices()[0].servicePort == 51111);

    tracker.advance(1.0);
    tracker.onFrame(frame, 0x0A000001);
    CHECK(tracker.deviceCount() == 1 && tracker.devices()[0].frames == 2);
    CHECK(tracker.secondsSince(tracker.devices()[0]) == 0.0);

    CHECK(parse(sltest::howdy(2, "Mixer B"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000002);
    CHECK(tracker.deviceCount() == 2);

    CHECK(parse(sltest::frame(sltest::token(1), sltest::widen("Player A renamed"), "DISCOVERER_HOWDY_", sltest::widen("JP11"), sltest::widen("2.1.0"), 51222), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000009);
    CHECK(tracker.deviceCount() == 2 && tracker.devices()[0].deviceName == "Player A renamed" && tracker.devices()[0].softwareVersion == "2.1.0" && tracker.devices()[0].servicePort == 51222 && tracker.devices()[0].address == 0x0A000009);

    tracker.advance(4.0);
    CHECK(tracker.deviceCount() == 2);
    CHECK(tracker.secondsSince(tracker.devices()[1]) == 4.0);
    CHECK(parse(sltest::howdy(1, "Player A"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000001);
    tracker.advance(6.5);
    CHECK(tracker.deviceCount() == 1 && tracker.devices()[0].deviceName == "Player A" && tracker.expired() == 1);

    CHECK(parse(sltest::exitFrame(1, "Player A"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000001);
    CHECK(tracker.deviceCount() == 0 && tracker.left() == 1);
    tracker.onFrame(frame, 0x0A000001);
    CHECK(tracker.deviceCount() == 0 && tracker.left() == 1);

    tracker.onMalformed();
    tracker.onOther();
    tracker.onOther();
    CHECK(tracker.malformed() == 1 && tracker.other() == 2);

    tracker.advance(std::nan(""));
    tracker.advance(-5.0);
    tracker.advance(std::numeric_limits<double>::infinity());
    CHECK(tracker.deviceCount() == 0);

    tracker.reset();
    CHECK(tracker.frames() == 0 && tracker.malformed() == 0 && tracker.deviceCount() == 0);
}

void testLimits() {
    nvj::StageLinqTracker tracker;
    StageLinqFrame frame;
    for (int i = 0; i < 40; ++i) {
        CHECK(parse(sltest::howdy(static_cast<unsigned char>(i), "Dev " + std::to_string(i)), frame) == StageLinqParse::Frame);
        tracker.onFrame(frame, 0x0A000100 + static_cast<unsigned>(i));
        if (i % 10 == 9) {
            tracker.advance(1.0);
        }
    }
    CHECK(tracker.deviceCount() == nvj::kStageLinqMaxDevices);
    CHECK(tracker.dropped() == 8);
    CHECK(parse(sltest::howdy(5, "Dev 5"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000105);
    CHECK(tracker.deviceCount() == nvj::kStageLinqMaxDevices && tracker.dropped() == 8);

    nvj::StageLinqTracker flooded;
    CHECK(parse(sltest::howdy(1, "Flood"), frame) == StageLinqParse::Frame);
    for (int i = 0; i < 1000; ++i) {
        flooded.onFrame(frame, 1);
    }
    CHECK(flooded.frames() == static_cast<unsigned long long>(nvj::kStageLinqMaxFramesPerSecond));
    CHECK(flooded.limited() == 1000 - static_cast<unsigned long long>(nvj::kStageLinqMaxFramesPerSecond));
    flooded.advance(1.0);
    flooded.onFrame(frame, 1);
    CHECK(flooded.frames() == static_cast<unsigned long long>(nvj::kStageLinqMaxFramesPerSecond) + 1);
    CHECK(flooded.deviceCount() == 1);
}

void testSocket() {
    nvj::StageLinqInput input;
    std::string error;
    CHECK(!input.start(0, error));
    CHECK(!error.empty());
    CHECK(!input.start(70000, error));
    CHECK(!input.running());
    nvj::StageLinqTracker tracker;
    input.poll(tracker);
    CHECK(input.datagrams() == 0);
    int port = 0;
    for (int candidate = 52891; candidate < 52910 && port == 0; ++candidate) {
        if (input.start(candidate, error)) {
            port = candidate;
        }
    }
    CHECK(port != 0);
    if (port == 0) {
        return;
    }
    CHECK(input.running() && input.port() == port);
    {
        nvj::StageLinqInput second;
        CHECK(second.start(port, error));
    }
    const std::vector<unsigned char> howdy = sltest::howdy(4, "Prime 4");
    const std::vector<unsigned char> other = sltest::frame(sltest::token(5), sltest::widen("x"), "NOT_A_TYPE", sltest::widen("a"), sltest::widen("b"), 1);
    const unsigned char garbage[7] = {1, 2, 3, 4, 5, 6, 7};
    std::vector<unsigned char> broken = howdy;
    broken.resize(30);
    CHECK(nvj::UdpSocket::sendLoopback(port, howdy.data(), static_cast<int>(howdy.size())));
    CHECK(nvj::UdpSocket::sendLoopback(port, other.data(), static_cast<int>(other.size())));
    CHECK(nvj::UdpSocket::sendLoopback(port, garbage, 7));
    CHECK(nvj::UdpSocket::sendLoopback(port, broken.data(), static_cast<int>(broken.size())));
    for (int attempt = 0; attempt < 200 && input.datagrams() < 4; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        input.poll(tracker);
    }
    CHECK(input.datagrams() == 4);
    CHECK(tracker.deviceCount() == 1);
    CHECK(tracker.devices()[0].deviceName == "Prime 4" && tracker.devices()[0].address == 0x7F000001u);
    CHECK(tracker.frames() == 1 && tracker.other() == 1 && tracker.malformed() == 2);

    std::vector<unsigned char> big(3000, 0);
    big[0] = 'a';
    big[1] = 'i';
    big[2] = 'r';
    big[3] = 'D';
    CHECK(nvj::UdpSocket::sendLoopback(port, big.data(), static_cast<int>(big.size())));
    for (int attempt = 0; attempt < 200 && input.datagrams() < 5; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        input.poll(tracker);
    }
    CHECK(input.datagrams() == 5 && tracker.malformed() == 3 && tracker.deviceCount() == 1);

    input.stop();
    CHECK(!input.running());
    input.poll(tracker);
    CHECK(input.datagrams() == 5);
}

}

int main() {
    testParse();
    testMalformed();
    testFuzz();
    testTracker();
    testLimits();
    testSocket();
    return testing::finish();
}
