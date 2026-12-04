#include "check.hpp"
#include "control/stagelinq_input.hpp"
#include "core/stagelinq.hpp"
#include "stagelinq_sim.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifndef NYREXVJ_TEST_DATA
#error NYREXVJ_TEST_DATA is not defined
#endif

namespace {

namespace fs = std::filesystem;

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


const char* parseName(StageLinqParse value) {
    switch (value) {
    case StageLinqParse::Frame:
        return "Frame";
    case StageLinqParse::NotStageLinq:
        return "NotStageLinq";
    case StageLinqParse::Other:
        return "Other";
    case StageLinqParse::Malformed:
        return "Malformed";
    }
    return "?";
}

struct Fixture {
    std::string name;
    std::vector<unsigned char> bytes;
    std::map<std::string, std::string> expect;
    bool valid = false;
};

bool hexDigit(char c, int& out) {
    if (c >= '0' && c <= '9') {
        out = c - '0';
    } else if (c >= 'a' && c <= 'f') {
        out = c - 'a' + 10;
    } else if (c >= 'A' && c <= 'F') {
        out = c - 'A' + 10;
    } else {
        return false;
    }
    return true;
}

bool appendHexGroup(const std::string& group, std::vector<unsigned char>& bytes) {
    if (group.size() % 2 != 0) {
        return false;
    }
    for (size_t i = 0; i < group.size(); i += 2) {
        int high = 0;
        int low = 0;
        if (!hexDigit(group[i], high) || !hexDigit(group[i + 1], low)) {
            return false;
        }
        bytes.push_back(static_cast<unsigned char>(high * 16 + low));
    }
    return true;
}

Fixture loadFixture(const fs::path& path) {
    Fixture fixture;
    fixture.name = path.filename().string();
    std::ifstream file(path, std::ios::binary);
    fixture.valid = file.is_open();
    std::string line;
    while (std::getline(file, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
            line.pop_back();
        }
        if (!line.empty() && line[0] == '@') {
            const size_t space = line.find(' ');
            const std::string key = line.substr(1, space == std::string::npos ? std::string::npos : space - 1);
            fixture.expect[key] = space == std::string::npos ? std::string() : line.substr(space + 1);
            continue;
        }
        std::istringstream words(line.substr(0, line.find('#')));
        std::string group;
        while (words >> group) {
            if (!appendHexGroup(group, fixture.bytes)) {
                fixture.valid = false;
            }
        }
    }
    return fixture;
}

std::vector<Fixture> loadFixtures(const fs::path& folder) {
    std::vector<fs::path> paths;
    std::error_code error;
    for (fs::directory_iterator it(folder, error); !error && it != fs::directory_iterator(); it.increment(error)) {
        if (it->is_regular_file() && it->path().extension() == ".hex") {
            paths.push_back(it->path());
        }
    }
    std::sort(paths.begin(), paths.end());
    std::vector<Fixture> fixtures;
    for (const fs::path& path : paths) {
        fixtures.push_back(loadFixture(path));
    }
    return fixtures;
}

void checkFixture(bool ok, const Fixture& fixture, const char* what) {
    testing::check(ok, (fixture.name + ": " + what).c_str(), __LINE__);
}

std::map<std::string, unsigned long long> trackerExpectation(const Fixture& fixture) {
    std::map<std::string, unsigned long long> values;
    const auto found = fixture.expect.find("tracker");
    if (found == fixture.expect.end()) {
        return values;
    }
    std::istringstream words(found->second);
    std::string pair;
    while (words >> pair) {
        const size_t equals = pair.find('=');
        if (equals == std::string::npos || equals + 1 >= pair.size()) {
            values["?"] = 0;
            continue;
        }
        values[pair.substr(0, equals)] = std::strtoull(pair.c_str() + equals + 1, nullptr, 10);
    }
    return values;
}

std::string expectedValue(const Fixture& fixture, const char* key) {
    const auto found = fixture.expect.find(key);
    return found == fixture.expect.end() ? std::string("<missing>") : found->second;
}

void checkFields(const Fixture& fixture, const std::array<unsigned char, nvj::kStageLinqTokenSize>& token, const std::string& deviceName, const std::string& softwareName, const std::string& softwareVersion, int servicePort, const char* where) {
    const std::string label = std::string(where) + " ";
    const auto expected = [&](const char* key) {
        return expectedValue(fixture, key);
    };
    checkFixture(nvj::stageLinqTokenText(token) == expected("token"), fixture, (label + "token").c_str());
    checkFixture(deviceName == expected("deviceName"), fixture, (label + "device name").c_str());
    checkFixture(softwareName == expected("softwareName"), fixture, (label + "software name").c_str());
    checkFixture(softwareVersion == expected("softwareVersion"), fixture, (label + "software version").c_str());
    checkFixture(std::to_string(servicePort) == expected("servicePort"), fixture, (label + "service port").c_str());
}

int openFree(nvj::StageLinqInput& input, int first, int last) {
    std::string error;
    for (int candidate = first; candidate < last; ++candidate) {
        if (input.start(candidate, error)) {
            return candidate;
        }
    }
    return 0;
}

bool pollFor(nvj::StageLinqInput& input, nvj::StageLinqTracker& tracker, unsigned long long datagrams) {
    for (int attempt = 0; attempt < 200 && input.datagrams() < datagrams; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        input.poll(tracker);
    }
    return input.datagrams() == datagrams;
}

void replayFixture(const Fixture& fixture, nvj::StageLinqInput& input, int port) {
    checkFixture(fixture.valid && !fixture.bytes.empty(), fixture, "is readable hex with at least one byte");
    const auto result = fixture.expect.find("result");
    checkFixture(result != fixture.expect.end(), fixture, "has an @result line");
    checkFixture(fixture.expect.count("tracker") == 1, fixture, "has a @tracker line");
    if (!fixture.valid || fixture.bytes.empty() || result == fixture.expect.end()) {
        return;
    }
    StageLinqFrame frame;
    const StageLinqParse parsed = nvj::parseStageLinqFrame(fixture.bytes.data(), fixture.bytes.size(), frame);
    checkFixture(result->second == parseName(parsed), fixture, "parser result");
    if (parsed == StageLinqParse::Frame) {
        const std::string announcement = frame.announcement == nvj::StageLinqAnnouncement::Ready ? "Ready" : "Leaving";
        checkFixture(announcement == expectedValue(fixture, "announcement"), fixture, "announcement");
        checkFixture(frame.connectionType == expectedValue(fixture, "connectionType"), fixture, "connection type");
        checkFields(fixture, frame.token, frame.deviceName, frame.softwareName, frame.softwareVersion, frame.servicePort, "parser");
    }

    nvj::StageLinqTracker tracker;
    const unsigned long long before = input.datagrams();
    checkFixture(nvj::UdpSocket::sendLoopback(port, fixture.bytes.data(), static_cast<int>(fixture.bytes.size())), fixture, "was sent to the loopback socket");
    checkFixture(pollFor(input, tracker, before + 1), fixture, "arrived at the listener");
    const std::map<std::string, unsigned long long> expected = trackerExpectation(fixture);
    const std::map<std::string, unsigned long long> counted = {
        {"devices", tracker.deviceCount()},
        {"frames", tracker.frames()},
        {"other", tracker.other()},
        {"malformed", tracker.malformed()},
        {"left", tracker.left()},
    };
    for (const auto& item : expected) {
        const auto found = counted.find(item.first);
        checkFixture(found != counted.end() && found->second == item.second, fixture, ("tracker " + item.first).c_str());
    }
    checkFixture(tracker.dropped() == 0 && tracker.limited() == 0 && tracker.expired() == 0, fixture, "tracker has no dropped, limited or expired frame");
    if (tracker.deviceCount() == 1 && parsed == StageLinqParse::Frame) {
        const nvj::StageLinqDevice& device = tracker.devices()[0];
        checkFields(fixture, device.token, device.deviceName, device.softwareName, device.softwareVersion, device.servicePort, "listed");
        checkFixture(device.address == 0x7F000001u, fixture, "listed address is the loopback sender");
    }
}

void testReplay() {
    const fs::path root = fs::path(NYREXVJ_TEST_DATA) / "stagelinq";
    const std::vector<Fixture> synthetic = loadFixtures(root / "synthetic");
    const std::vector<Fixture> captured = loadFixtures(root / "captured");
    CHECK(synthetic.size() >= 20);
    nvj::StageLinqInput input;
    const int port = openFree(input, 52911, 52951);
    CHECK(port != 0);
    if (port == 0) {
        return;
    }
    for (const Fixture& fixture : synthetic) {
        replayFixture(fixture, input, port);
    }
    for (const Fixture& fixture : captured) {
        replayFixture(fixture, input, port);
    }
    CHECK(input.datagrams() == synthetic.size() + captured.size());
    std::printf("StageLinq replay: %zu synthetic fixtures replayed, %zu real captures%s\n", synthetic.size(), captured.size(),
                captured.empty() ? ", not verified against any real device" : " replayed (captures of the maintainer's own equipment, they say nothing about other devices or firmware)");
}

void announce(nvj::StageLinqTracker& tracker, unsigned char seed, const std::string& name, std::uint32_t address) {
    StageLinqFrame frame;
    CHECK(parse(sltest::howdy(seed, name), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, address);
}

bool listed(const nvj::StageLinqTracker& tracker, const std::string& name) {
    return std::any_of(tracker.devices().begin(), tracker.devices().end(), [&](const nvj::StageLinqDevice& device) {
        return device.deviceName == name;
    });
}

void testSameTokenAlternates() {
    nvj::StageLinqTracker tracker;
    StageLinqFrame frame;
    const std::array<unsigned char, 16> token = sltest::token(7);
    const std::vector<unsigned char> kindA = sltest::frame(token, sltest::widen("Kind A"), "DISCOVERER_HOWDY_", sltest::widen("SW-A"), sltest::widen("1.0.0"), 51111);
    const std::vector<unsigned char> kindB = sltest::frame(token, sltest::widen("Kind B"), "DISCOVERER_HOWDY_", sltest::widen("SW-B"), sltest::widen("2.0.0"), 51222);
    double firstSeen = -1.0;
    for (int round = 0; round < 6; ++round) {
        const bool first = round % 2 == 0;
        CHECK(parse(first ? kindA : kindB, frame) == StageLinqParse::Frame);
        tracker.onFrame(frame, 0x0A000001);
        CHECK(tracker.deviceCount() == 1);
        const nvj::StageLinqDevice& device = tracker.devices()[0];
        CHECK(device.deviceName == (first ? "Kind A" : "Kind B"));
        CHECK(device.softwareName == (first ? "SW-A" : "SW-B"));
        CHECK(device.softwareVersion == (first ? "1.0.0" : "2.0.0"));
        CHECK(device.servicePort == (first ? 51111 : 51222));
        CHECK(device.frames == static_cast<unsigned long long>(round + 1));
        if (round == 0) {
            firstSeen = device.firstSeen;
        }
        CHECK(device.firstSeen == firstSeen);
        tracker.advance(0.5);
    }
    CHECK(tracker.frames() == 6 && tracker.expired() == 0 && tracker.dropped() == 0 && tracker.malformed() == 0);
}

void testTwoTokensSameName() {
    nvj::StageLinqTracker tracker;
    announce(tracker, 1, "Prime Go", 0x0A000001);
    announce(tracker, 2, "Prime Go", 0x0A000002);
    CHECK(tracker.deviceCount() == 2);
    CHECK(tracker.devices()[0].deviceName == "Prime Go" && tracker.devices()[1].deviceName == "Prime Go");
    CHECK(tracker.devices()[0].token != tracker.devices()[1].token);

    StageLinqFrame frame;
    CHECK(parse(sltest::exitFrame(1, "Prime Go"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A000001);
    CHECK(tracker.deviceCount() == 1 && tracker.left() == 1);
    CHECK(tracker.devices()[0].token == sltest::token(2));

    announce(tracker, 1, "Prime Go", 0x0A000001);
    CHECK(tracker.deviceCount() == 2);
    tracker.advance(6.0);
    announce(tracker, 2, "Prime Go", 0x0A000002);
    tracker.advance(5.0);
    CHECK(tracker.deviceCount() == 1 && tracker.expired() == 1);
    CHECK(tracker.devices()[0].token == sltest::token(2));
}

void testForeignTraffic() {
    nvj::StageLinqInput input;
    const int port = openFree(input, 52951, 52991);
    CHECK(port != 0);
    if (port == 0) {
        return;
    }
    std::vector<std::vector<unsigned char>> foreign;
    foreign.push_back({'Q', 's', 'p', 't', '1', 'W', 'm', 'J', 'O', 'L', 0x28, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
    foreign.push_back({'/', 'p', 'i', 'n', 'g', 0, 0, 0, ',', 'i', 0, 0, 0, 0, 0, 1});
    foreign.push_back({0x12, 0x34, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 3, 'w', 'w', 'w', 0, 0, 1, 0, 1});
    std::vector<unsigned char> noise(200);
    for (size_t i = 0; i < noise.size(); ++i) {
        noise[i] = static_cast<unsigned char>(i * 7 + 3);
    }
    foreign.push_back(noise);
    foreign.push_back({'a', 'i', 'r', 'D', 1, 2, 3});

    StageLinqFrame frame;
    int notStageLinq = 0;
    int malformed = 0;
    for (const std::vector<unsigned char>& datagram : foreign) {
        const StageLinqParse result = parse(datagram, frame);
        notStageLinq += result == StageLinqParse::NotStageLinq ? 1 : 0;
        malformed += result == StageLinqParse::Malformed ? 1 : 0;
    }
    CHECK(notStageLinq == 4 && malformed == 1);

    nvj::StageLinqTracker tracker;
    for (const std::vector<unsigned char>& datagram : foreign) {
        CHECK(nvj::UdpSocket::sendLoopback(port, datagram.data(), static_cast<int>(datagram.size())));
    }
    CHECK(pollFor(input, tracker, foreign.size()));
    CHECK(tracker.malformed() == foreign.size());
    CHECK(tracker.other() == 0 && tracker.frames() == 0 && tracker.deviceCount() == 0);

    const std::vector<unsigned char> good = sltest::howdy(4, "Prime 4");
    CHECK(nvj::UdpSocket::sendLoopback(port, good.data(), static_cast<int>(good.size())));
    CHECK(pollFor(input, tracker, foreign.size() + 1));
    CHECK(tracker.malformed() == foreign.size() && tracker.frames() == 1 && tracker.deviceCount() == 1);
}

void testForgedTokens() {
    nvj::StageLinqTracker forgedFirst;
    for (unsigned char seed = 1; seed <= 32; ++seed) {
        announce(forgedFirst, seed, "Fake " + std::to_string(seed), 0x0A0000FE);
    }
    CHECK(forgedFirst.deviceCount() == nvj::kStageLinqMaxDevices && forgedFirst.dropped() == 0);
    announce(forgedFirst, 100, "Real Player", 0x0A000010);
    CHECK(forgedFirst.deviceCount() == nvj::kStageLinqMaxDevices && forgedFirst.dropped() == 1);
    CHECK(!listed(forgedFirst, "Real Player"));
    for (int round = 0; round < 3; ++round) {
        forgedFirst.advance(5.0);
        for (unsigned char seed = 1; seed <= 32; ++seed) {
            announce(forgedFirst, seed, "Fake " + std::to_string(seed), 0x0A0000FE);
        }
        announce(forgedFirst, 100, "Real Player", 0x0A000010);
    }
    CHECK(forgedFirst.deviceCount() == nvj::kStageLinqMaxDevices && forgedFirst.dropped() == 4 && forgedFirst.expired() == 0);
    CHECK(!listed(forgedFirst, "Real Player"));
    forgedFirst.advance(10.5);
    CHECK(forgedFirst.deviceCount() == 0 && forgedFirst.expired() == 32);
    announce(forgedFirst, 100, "Real Player", 0x0A000010);
    CHECK(forgedFirst.deviceCount() == 1 && listed(forgedFirst, "Real Player"));

    nvj::StageLinqTracker realFirst;
    announce(realFirst, 100, "Real Player", 0x0A000010);
    announce(realFirst, 101, "Real Mixer", 0x0A000011);
    for (unsigned char seed = 1; seed <= 40; ++seed) {
        announce(realFirst, seed, "Fake " + std::to_string(seed), 0x0A0000FE);
    }
    CHECK(realFirst.deviceCount() == nvj::kStageLinqMaxDevices && realFirst.dropped() == 10);
    CHECK(listed(realFirst, "Real Player") && listed(realFirst, "Real Mixer"));

    nvj::StageLinqTracker flooded;
    for (int i = 0; i < nvj::kStageLinqMaxFramesPerSecond; ++i) {
        announce(flooded, 1, "Fake 1", 0x0A0000FE);
    }
    CHECK(flooded.frames() == static_cast<unsigned long long>(nvj::kStageLinqMaxFramesPerSecond) && flooded.limited() == 0);
    announce(flooded, 100, "Real Player", 0x0A000010);
    CHECK(flooded.limited() == 1 && !listed(flooded, "Real Player") && flooded.deviceCount() == 1);
    flooded.advance(1.0);
    announce(flooded, 100, "Real Player", 0x0A000010);
    CHECK(flooded.deviceCount() == 2 && listed(flooded, "Real Player"));
}

void testTokenTakeover() {
    nvj::StageLinqTracker tracker;
    announce(tracker, 100, "Real Player", 0x0A000010);
    CHECK(tracker.deviceCount() == 1 && tracker.devices()[0].address == 0x0A000010);
    announce(tracker, 100, "Other Name", 0x0A0000FE);
    CHECK(tracker.deviceCount() == 1 && tracker.devices()[0].deviceName == "Other Name" && tracker.devices()[0].address == 0x0A0000FE);
    StageLinqFrame frame;
    CHECK(parse(sltest::exitFrame(100, "anything"), frame) == StageLinqParse::Frame);
    tracker.onFrame(frame, 0x0A0000FD);
    CHECK(tracker.deviceCount() == 0 && tracker.left() == 1);
}

}

int main() {
    testParse();
    testMalformed();
    testFuzz();
    testTracker();
    testLimits();
    testSocket();
    testReplay();
    testSameTokenAlternates();
    testTwoTokensSameName();
    testForeignTraffic();
    testForgedTokens();
    testTokenTakeover();
    return testing::finish();
}
