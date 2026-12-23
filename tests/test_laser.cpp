#include "check.hpp"

#include "control/laser_output.hpp"
#include "control/tcp_socket.hpp"
#include "core/laser.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

using namespace nvj;

namespace {

std::vector<std::uint8_t> squareImage(int width, int height, int x0, int y0, int x1, int y1, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    std::vector<std::uint8_t> rgba(static_cast<size_t>(width * height * 4), 0);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            std::uint8_t* p = rgba.data() + static_cast<size_t>((y * width + x) * 4);
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255;
        }
    }
    return rgba;
}

void testSettings() {
    laser::Settings wild;
    wild.pps = 9000000;
    wild.fps = 0;
    wild.size = 7.0f;
    wild.brightness = std::nanf("");
    wild.shape = static_cast<laser::Shape>(99);
    const laser::Settings s = laser::sanitised(wild);
    CHECK(s.pps == laser::kMaxPps && s.fps == laser::kMinFps && s.size == 1.0f && s.brightness == 0.0f && s.shape == laser::Shape::Circle);
    laser::Settings normal;
    normal.pps = 30000;
    normal.fps = 30;
    CHECK(laser::framePointBudget(normal) == 1000);
    CHECK(laser::shapeFromName("star") == laser::Shape::Star);
    CHECK(laser::shapeFromName("nothing") == laser::Shape::Circle);
    CHECK(std::string(laser::shapeName(laser::Shape::Lissajous)) == "lissajous");
}

void testTrace() {
    const int w = 40;
    const int h = 30;
    const std::vector<std::uint8_t> image = squareImage(w, h, 10, 8, 29, 21, 255, 40, 0);
    const std::vector<laser::Path> traced = laser::tracePicture(image.data(), w, h, 0.5f, true);
    CHECK(traced.size() == 1);
    if (!traced.empty()) {
        const laser::Path& path = traced[0];
        CHECK(path.closed);
        CHECK(path.points.size() > 40);
        float minX = 9;
        float maxX = -9;
        for (const laser::PathPoint& p : path.points) {
            minX = std::min(minX, p.x);
            maxX = std::max(maxX, p.x);
        }
        const float scale = 2.0f / static_cast<float>(w - 1);
        CHECK(std::fabs(minX - (9.5f - 19.5f) * scale) < 0.06f);
        CHECK(std::fabs(maxX - (29.5f - 19.5f) * scale) < 0.06f);
        CHECK(path.points[0].r == 1.0f && std::fabs(path.points[0].g - 40.0f / 255.0f) < 0.01f && path.points[0].b == 0.0f);
        const laser::Path simple = laser::simplifyPath(path, 0.05f);
        CHECK(simple.closed && simple.points.size() >= 4 && simple.points.size() <= 12);
    }
    std::vector<std::uint8_t> two = squareImage(w, h, 3, 3, 8, 8, 255, 255, 255);
    const std::vector<std::uint8_t> other = squareImage(w, h, 25, 15, 35, 25, 255, 255, 255);
    for (size_t i = 0; i < two.size(); ++i) {
        two[i] = std::max(two[i], other[i]);
    }
    CHECK(laser::tracePicture(two.data(), w, h, 0.5f, false).size() == 2);
    const std::vector<std::uint8_t> black(static_cast<size_t>(w * h * 4), 0);
    CHECK(laser::tracePicture(black.data(), w, h, 0.5f, false).empty());
    CHECK(laser::tracePicture(nullptr, w, h, 0.5f, false).empty());
    laser::Settings s;
    s.minLength = 30.0f;
    s.pictureColour = false;
    s.colour = {0.0f, 1.0f, 0.0f};
    const std::vector<laser::Path> kept = laser::picturePaths(two.data(), w, h, s);
    CHECK(kept.size() == 1);
    if (!kept.empty()) {
        CHECK(kept[0].points[0].g == 1.0f && kept[0].points[0].r == 0.0f);
    }
}

void testScan() {
    laser::Settings s;
    s.pps = 30000;
    s.fps = 30;
    s.blankPoints = 6;
    s.dwellPoints = 3;
    const std::vector<laser::Path> circle = laser::shapePaths(laser::Shape::Circle, 0.0, s);
    CHECK(circle.size() == 1 && circle[0].closed && circle[0].points.size() == 64);
    const laser::Frame frame = laser::scan(circle, s);
    CHECK(!frame.points.empty() && static_cast<int>(frame.points.size()) <= laser::framePointBudget(s));
    CHECK(!frame.points.front().lit());
    CHECK(!frame.points.back().lit());
    CHECK(laser::litPoints(frame) > 64);
    float largest = 0.0f;
    for (size_t i = 1; i < frame.points.size(); ++i) {
        if (frame.points[i].lit() && frame.points[i - 1].lit()) {
            largest = std::max(largest, std::hypot(frame.points[i].x - frame.points[i - 1].x, frame.points[i].y - frame.points[i - 1].y));
        }
    }
    CHECK(largest <= s.maxStep * 1.01f);
    std::vector<laser::Path> many;
    for (int i = 0; i < 6; ++i) {
        laser::Path p;
        for (int k = 0; k < 4; ++k) {
            laser::PathPoint q;
            q.x = -0.9f + 0.3f * static_cast<float>(i) + 0.1f * static_cast<float>(k);
            q.y = 0.5f * static_cast<float>(k % 2);
            p.points.push_back(q);
        }
        many.push_back(p);
    }
    const laser::Frame several = laser::scan(many, s);
    int litRuns = 0;
    for (size_t i = 0; i < several.points.size(); ++i) {
        if (several.points[i].lit() && (i == 0 || !several.points[i - 1].lit())) {
            ++litRuns;
        }
    }
    CHECK(litRuns == 6);
    laser::Settings tight = s;
    tight.pps = 1000;
    tight.fps = 60;
    const laser::Frame squeezed = laser::scan(many, tight);
    CHECK(static_cast<int>(squeezed.points.size()) <= laser::framePointBudget(tight));
    const laser::Frame empty = laser::scan({}, s);
    CHECK(!empty.points.empty() && laser::litPoints(empty) == 0);
    for (int shape = 0; shape < static_cast<int>(laser::Shape::Count); ++shape) {
        const laser::Frame f = laser::scan(laser::shapePaths(static_cast<laser::Shape>(shape), 1.5, s), s);
        CHECK(laser::litPoints(f) > 0);
    }
}

void testPlace() {
    laser::Frame frame;
    laser::Point p;
    p.x = 1.0f;
    p.y = 0.0f;
    p.r = 1.0f;
    p.g = 1.0f;
    frame.points.push_back(p);
    laser::Settings s;
    s.size = 0.5f;
    s.offsetX = 0.2f;
    s.rotation = 90.0f;
    s.brightness = 0.4f;
    const laser::Frame placed = laser::place(frame, s, false);
    CHECK(std::fabs(placed.points[0].x - 0.2f) < 1e-4f && std::fabs(placed.points[0].y - 0.5f) < 1e-4f);
    CHECK(std::fabs(placed.points[0].r - 0.4f) < 1e-5f && placed.points[0].b == 0.0f);
    const laser::Frame dark = laser::place(frame, s, true);
    CHECK(!dark.points[0].lit());
    s.size = 1.0f;
    s.rotation = 0.0f;
    s.offsetX = 0.8f;
    s.flipX = true;
    const laser::Frame clamped = laser::place(frame, s, false);
    CHECK(std::fabs(clamped.points[0].x + 0.2f) < 1e-4f);
    s.flipX = false;
    const laser::Frame edge = laser::place(frame, s, false);
    CHECK(edge.points[0].x == 1.0f);
}

void testIlda() {
    laser::Settings s;
    const laser::Frame a = laser::scan(laser::shapePaths(laser::Shape::Square, 0.0, s), s);
    const laser::Frame b = laser::scan(laser::shapePaths(laser::Shape::Star, 0.0, s), s);
    const std::vector<std::uint8_t> file = laser::ildaFile({a, b}, "TestShow");
    CHECK(file.size() == 32 * 3 + (a.points.size() + b.points.size()) * 8);
    CHECK(std::memcmp(file.data(), "ILDA", 4) == 0 && file[7] == 5);
    CHECK(file[8] == 'T' && file[16] == 'N');
    std::vector<laser::Frame> back;
    std::string error;
    CHECK(laser::readIlda(file, back, error));
    CHECK(back.size() == 2 && back[0].points.size() == a.points.size() && back[1].points.size() == b.points.size());
    if (back.size() == 2 && !a.points.empty()) {
        size_t i = a.points.size() / 2;
        CHECK(std::fabs(back[0].points[i].x - a.points[i].x) < 1e-3f);
        CHECK(back[0].points[i].lit() == a.points[i].lit());
        CHECK(std::fabs(back[0].points[i].g - a.points[i].g) < 0.01f);
    }
    const size_t lastRecord = 32 + (a.points.size() - 1) * 8;
    CHECK((file[lastRecord + 4] & 0x80) != 0);
    std::vector<std::uint8_t> broken = file;
    broken[0] = 'X';
    CHECK(!laser::readIlda(broken, back, error));
    broken = file;
    broken.resize(40);
    CHECK(!laser::readIlda(broken, back, error));
}

void testHelios() {
    laser::Frame frame;
    laser::Point p;
    p.x = -1.0f;
    p.y = 1.0f;
    p.r = 1.0f;
    p.g = 0.5f;
    frame.points.push_back(p);
    p.x = 1.0f;
    p.y = -1.0f;
    p.r = 0.0f;
    p.g = 0.0f;
    frame.points.push_back(p);
    const std::vector<std::uint8_t> bytes = laser::heliosFrame(frame, 30000, 2);
    CHECK(bytes.size() == 2 * 7 + 5);
    CHECK(bytes[0] == 0 && bytes[1] == 0x0F && bytes[2] == 0xFF);
    CHECK(bytes[3] == 255 && bytes[4] == 128 && bytes[5] == 0 && bytes[6] == 255);
    CHECK(bytes[7] == 0xFF && bytes[8] == 0xF0 && bytes[9] == 0x00 && bytes[13] == 0);
    CHECK(bytes[14] == (30000 & 0xFF) && bytes[15] == (30000 >> 8) && bytes[16] == 2 && bytes[17] == 0 && bytes[18] == 2);
    laser::Frame odd = laser::blankFrame(109);
    const std::vector<std::uint8_t> fixed = laser::heliosFrame(odd, 30000, 2);
    CHECK(fixed.size() == 108 * 7 + 5);
    const int rate = fixed[fixed.size() - 5] | (fixed[fixed.size() - 4] << 8);
    CHECK(rate == 29725);
    CHECK(fixed[fixed.size() - 3] == 108);
}

void testEtherDreamBytes() {
    laser::Point p;
    p.x = 1.0f;
    p.y = -1.0f;
    p.r = 1.0f;
    const std::vector<std::uint8_t> data = laser::etherDreamData(&p, 1, true);
    CHECK(data.size() == 3 + 18);
    CHECK(data[0] == 'd' && data[1] == 1 && data[2] == 0);
    CHECK(data[3] == 0x00 && data[4] == 0x80);
    CHECK(data[5] == 0xFF && data[6] == 0x7F);
    CHECK(data[7] == 0x01 && data[8] == 0x80);
    CHECK(data[9] == 0xFF && data[10] == 0xFF && data[11] == 0 && data[13] == 0 && data[15] == 0xFF);
    const std::vector<std::uint8_t> begin = laser::etherDreamBegin(30000);
    CHECK(begin.size() == 7 && begin[0] == 'b' && begin[3] == (30000 & 0xFF) && begin[4] == ((30000 >> 8) & 0xFF));
    std::uint8_t response[22] = {'a', 'p', 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0x10, 0x02, 0x30, 0x75, 0, 0, 5, 0, 0, 0};
    laser::DacResponse parsed;
    CHECK(laser::parseDacResponse(response, sizeof(response), parsed));
    CHECK(parsed.response == 'a' && parsed.command == 'p' && parsed.status.playback == 1 && parsed.status.bufferFullness == 0x210 && parsed.status.pointRate == 30000 && parsed.status.pointCount == 5);
    CHECK(!laser::parseDacResponse(response, 10, parsed));
    std::uint8_t broadcast[36] = {0x00, 0x04, 0xa3, 0x01, 0x02, 0x03, 2, 0, 1, 0, 0x07, 0x07, 0xa0, 0x86, 0x01, 0x00};
    laser::DacBroadcast info;
    CHECK(laser::parseDacBroadcast(broadcast, sizeof(broadcast), info));
    CHECK(info.bufferCapacity == 0x707 && info.maxPointRate == 100000 && laser::macText(info.mac) == "00:04:a3:01:02:03");
}

struct FakeDac {
    TcpListener listener;
    std::thread thread;
    std::atomic<bool> stop{false};
    std::atomic<bool> drop{false};
    std::mutex mutex;
    int lightEngine = 0;
    bool stopHeld = false;
    int clients = 0;
    int clears = 0;
    int playback = 0;
    int fullness = 0;
    int prepares = 0;
    int begins = 0;
    int stops = 0;
    int rateCommands = 0;
    int refused = 0;
    long long points = 0;
    std::vector<std::uint8_t> firstData;
    std::uint32_t rate = 0;

    ~FakeDac() {
        stop = true;
        if (thread.joinable()) {
            thread.join();
        }
    }

    int open(int first, int last) {
        std::string error;
        for (int candidate = first; candidate < last; ++candidate) {
            if (listener.open(candidate, false, error)) {
                return candidate;
            }
        }
        return 0;
    }

    void start() {
        thread = std::thread([this]() { run(); });
    }

    void emergencyStop(bool held) {
        std::lock_guard<std::mutex> lock(mutex);
        lightEngine = kEtherDreamEmergencyStop;
        stopHeld = held;
        playback = 0;
        fullness = 0;
    }

    int count(int FakeDac::*value) {
        std::lock_guard<std::mutex> lock(mutex);
        return this->*value;
    }

    long long sent() {
        std::lock_guard<std::mutex> lock(mutex);
        return points;
    }

    char answerTo(char command) const {
        const bool stopped = lightEngine == kEtherDreamEmergencyStop;
        if (command == 'c') {
            return !stopped ? 'I' : (stopHeld ? '!' : 'a');
        }
        return stopped && command != 's' && command != '?' ? 'I' : 'a';
    }

    std::vector<std::uint8_t> response(char command, char answer = 'a') {
        std::vector<std::uint8_t> out(22, 0);
        out[0] = static_cast<std::uint8_t>(answer);
        out[1] = static_cast<std::uint8_t>(command);
        out[2] = 1;
        out[3] = static_cast<std::uint8_t>(lightEngine);
        out[4] = static_cast<std::uint8_t>(playback);
        out[12] = static_cast<std::uint8_t>(fullness & 0xff);
        out[13] = static_cast<std::uint8_t>(fullness >> 8);
        return out;
    }

    void run() {
        while (!stop.load()) {
            std::unique_ptr<TcpConnection> client = listener.accept();
            if (client) {
                serve(client);
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
    }

    void serve(std::unique_ptr<TcpConnection>& client) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            ++clients;
            playback = 0;
            fullness = 0;
        }
        const auto sendAll = [&](const std::vector<std::uint8_t>& bytes) {
            size_t sent = 0;
            while (sent < bytes.size() && !stop.load()) {
                const int n = client->send(bytes.data() + sent, static_cast<int>(bytes.size() - sent));
                if (n < 0) {
                    return;
                }
                sent += static_cast<size_t>(n);
            }
        };
        sendAll(response('?'));
        std::vector<std::uint8_t> in;
        auto last = std::chrono::steady_clock::now();
        while (!stop.load()) {
            if (drop.exchange(false)) {
                client->close();
                return;
            }
            std::uint8_t buffer[8192];
            const int got = client->receive(buffer, sizeof(buffer));
            if (got < 0) {
                return;
            }
            if (got > 0) {
                in.insert(in.end(), buffer, buffer + got);
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            std::lock_guard<std::mutex> lock(mutex);
            const auto now = std::chrono::steady_clock::now();
            if (playback == 2) {
                const double seconds = std::chrono::duration<double>(now - last).count();
                fullness = std::max(0, fullness - static_cast<int>(seconds * rate));
            }
            last = now;
            while (!in.empty()) {
                const char c = static_cast<char>(in[0]);
                size_t need = 1;
                if (c == 'd') {
                    if (in.size() < 3) {
                        break;
                    }
                    need = 3 + static_cast<size_t>(in[1] | (in[2] << 8)) * 18;
                } else if (c == 'b') {
                    need = 7;
                } else if (c == 'q') {
                    need = 5;
                }
                if (in.size() < need) {
                    break;
                }
                const char answer = answerTo(c);
                if (c == 'c') {
                    ++clears;
                    lightEngine = answer == 'a' ? 0 : lightEngine;
                } else if (answer != 'a') {
                    ++refused;
                } else if (c == 'p') {
                    playback = 1;
                    ++prepares;
                } else if (c == 'd') {
                    const int n = in[1] | (in[2] << 8);
                    if (firstData.empty()) {
                        firstData.assign(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(need));
                    }
                    points += n;
                    fullness += n;
                } else if (c == 'b') {
                    playback = 2;
                    rate = in[3] | (in[4] << 8) | (in[5] << 16) | (static_cast<std::uint32_t>(in[6]) << 24);
                    ++begins;
                } else if (c == 'q') {
                    ++rateCommands;
                } else if (c == 's') {
                    playback = 0;
                    fullness = 0;
                    ++stops;
                }
                in.erase(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(need));
                sendAll(response(c, answer));
            }
        }
    }
};

struct ArmedShow {
    FakeDac dac;
    LaserOutput output;
    laser::Frame frame;
    int port = 0;
    bool armed = false;

    ArmedShow() {
        laser::Settings s;
        frame = laser::place(laser::scan(laser::shapePaths(laser::Shape::Circle, 0.0, s), s), s, false);
        output.setPointRate(20000);
        port = dac.open(47800, 47860);
        CHECK(port != 0);
    }

    void tick() {
        output.submit(frame);
        output.setArmed(armed);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    void play(double seconds) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end) {
            tick();
        }
    }

    template <typename Condition>
    bool playUntil(Condition condition, double seconds = 6.0) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end) {
            tick();
            if (condition()) {
                return true;
            }
        }
        return false;
    }

    bool connect() {
        output.configure(LaserDacKind::EtherDream, "127.0.0.1", port);
        return playUntil([this]() { return output.status().connected; });
    }

    bool playMore() {
        const long long before = dac.sent();
        return playUntil([this, before]() { return dac.sent() > before + 2000 && output.status().playing; });
    }

    void armAgain() {
        armed = false;
        tick();
        armed = true;
        tick();
    }
};

void testEmergencyStop() {
    ArmedShow show;
    show.dac.start();
    CHECK(show.connect());
    show.armed = true;
    CHECK(show.playMore());
    CHECK(show.output.armed() && show.output.stoppedBy() == LaserStop::None);

    show.dac.emergencyStop(false);
    CHECK(show.playUntil([&]() { return !show.output.armed(); }));
    CHECK(show.output.stoppedBy() == LaserStop::EmergencyStop);
    const int prepares = show.dac.count(&FakeDac::prepares);
    const long long points = show.dac.sent();
    show.play(1.5);
    CHECK(!show.output.armed() && show.output.status().connected && !show.output.status().playing);
    CHECK(show.output.status().lightEngine == kEtherDreamEmergencyStop);
    CHECK(show.dac.count(&FakeDac::clears) == 0 && show.dac.count(&FakeDac::prepares) == prepares && show.dac.sent() == points);

    show.armAgain();
    CHECK(show.output.stoppedBy() == LaserStop::None);
    CHECK(show.playMore());
    CHECK(show.dac.count(&FakeDac::clears) == 1 && show.dac.count(&FakeDac::prepares) == prepares + 1);

    show.dac.emergencyStop(true);
    CHECK(show.playUntil([&]() { return !show.output.armed(); }));
    show.play(1.0);
    const long long stopped = show.dac.sent();
    show.armAgain();
    CHECK(show.playUntil([&]() { return !show.output.armed(); }));
    CHECK(show.output.stoppedBy() == LaserStop::EmergencyStop);
    show.play(1.0);
    CHECK(show.dac.count(&FakeDac::clears) == 2 && show.dac.sent() == stopped);
}

void testLostConnection() {
    ArmedShow show;
    show.dac.start();
    CHECK(show.connect());
    show.armed = true;
    CHECK(show.playMore());
    show.dac.drop = true;
    CHECK(show.playUntil([&]() { return !show.output.armed(); }));
    CHECK(show.output.stoppedBy() == LaserStop::ConnectionLost);
    CHECK(show.playUntil([&]() { return show.dac.count(&FakeDac::clients) == 2 && show.output.status().connected; }));
    const int prepares = show.dac.count(&FakeDac::prepares);
    const long long points = show.dac.sent();
    show.play(1.5);
    CHECK(!show.output.armed() && show.output.stoppedBy() == LaserStop::ConnectionLost && !show.output.status().playing);
    CHECK(show.dac.count(&FakeDac::prepares) == prepares && show.dac.sent() == points);
    show.armAgain();
    CHECK(show.playMore());
    CHECK(show.output.armed() && show.output.stoppedBy() == LaserStop::None);
}

void testArmingNeedsConnection() {
    ArmedShow show;
    show.armed = true;
    show.output.configure(LaserDacKind::EtherDream, "127.0.0.1", show.port);
    show.play(0.3);
    show.dac.start();
    CHECK(show.playUntil([&]() { return show.output.status().connected; }));
    show.play(1.0);
    CHECK(!show.output.armed() && show.output.stoppedBy() == LaserStop::ConnectionLost);
    CHECK(show.dac.count(&FakeDac::prepares) == 0 && show.dac.sent() == 0);
    show.armAgain();
    CHECK(show.playMore());

    FakeDac other;
    const int port = other.open(47861, 47900);
    CHECK(port != 0);
    other.start();
    show.output.configure(LaserDacKind::EtherDream, "127.0.0.1", port);
    CHECK(show.playUntil([&]() { return show.output.status().connected; }));
    show.play(0.5);
    CHECK(!show.output.armed() && show.output.stoppedBy() == LaserStop::None);
    CHECK(other.count(&FakeDac::prepares) == 0 && other.sent() == 0);
    show.output.stop();
}

void testHeliosGone() {
    LaserOutput output;
    output.configure(LaserDacKind::Helios, "250-250");
    output.setArmed(true);
    bool armed = true;
    for (int i = 0; i < 300 && armed; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        output.setArmed(true);
        armed = output.armed();
    }
    CHECK(!armed && output.stoppedBy() == LaserStop::ConnectionLost && !output.status().error.empty());
}

void testEtherDreamClient() {
    FakeDac dac;
    const int port = dac.open(47765, 47800);
    CHECK(port != 0);
    if (port == 0) {
        return;
    }
    dac.start();
    LaserOutput output;
    laser::Settings s;
    const laser::Frame frame = laser::place(laser::scan(laser::shapePaths(laser::Shape::Circle, 0.0, s), s), s, false);
    output.setPointRate(20000);
    output.configure(LaserDacKind::EtherDream, "127.0.0.1", port);
    output.submit(frame);
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    {
        std::lock_guard<std::mutex> lock(dac.mutex);
        CHECK(dac.points == 0 && dac.begins == 0);
    }
    CHECK(output.status().connected);
    output.submit(frame);
    output.setArmed(true);
    bool playing = false;
    for (int i = 0; i < 300 && !playing; ++i) {
        output.submit(frame);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        std::lock_guard<std::mutex> lock(dac.mutex);
        playing = dac.begins >= 1 && dac.points >= 2000;
    }
    CHECK(playing);
    {
        std::lock_guard<std::mutex> lock(dac.mutex);
        CHECK(dac.prepares >= 1);
        CHECK(dac.rate == 20000);
        CHECK(dac.firstData.size() >= 21);
        if (dac.firstData.size() >= 21 && !frame.points.empty()) {
            const std::int16_t x = static_cast<std::int16_t>(dac.firstData[5] | (dac.firstData[6] << 8));
            CHECK(std::abs(x - static_cast<int>(std::lround(frame.points[0].x * 32767.0f))) <= 1);
        }
    }
    output.setPointRate(25000);
    for (int i = 0; i < 100; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        std::lock_guard<std::mutex> lock(dac.mutex);
        if (dac.rateCommands > 0) {
            break;
        }
    }
    {
        std::lock_guard<std::mutex> lock(dac.mutex);
        CHECK(dac.rateCommands >= 1);
    }
    output.setArmed(false);
    bool stopped = false;
    for (int i = 0; i < 200 && !stopped; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        std::lock_guard<std::mutex> lock(dac.mutex);
        stopped = dac.stops >= 1 && dac.playback == 0;
    }
    CHECK(stopped);
    CHECK(output.status().frames > 0 && output.status().points > 0);
    output.stop();
    dac.stop = true;
    dac.thread.join();
    CHECK(!output.status().connected);
}

void testStopWhileConnecting() {
    LaserOutput output;
    output.configure(LaserDacKind::EtherDream, "10.255.255.1", laser::kEtherDreamPort);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const auto begin = std::chrono::steady_clock::now();
    output.stop();
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() < 0.5);
}

void testHeliosFinder() {
    HeliosFinder finder;
    std::string error;
    CHECK(finder.found(error).empty() && error.empty());
    finder.look(false);
    finder.stop();
    finder.look(true);
    std::string direct;
    const std::vector<LaserDacInfo> listed = listHeliosDacs(direct);
    std::vector<LaserDacInfo> found;
    for (int i = 0; i < 200 && found.empty() && error.empty(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        found = finder.found(error);
    }
    CHECK(found.size() == listed.size() && error == direct);
    finder.look(false);
    finder.stop();
}

void testStream() {
    LaserPointStream stream;
    laser::Point buffer[10];
    CHECK(stream.take(buffer, 10) == 0);
    laser::Frame a = laser::blankFrame(4);
    a.points[0].x = 0.5f;
    stream.submit(a);
    CHECK(stream.take(buffer, 10) == 10);
    CHECK(buffer[0].x == 0.5f && buffer[4].x == 0.5f && buffer[8].x == 0.5f);
    laser::Frame b = laser::blankFrame(3);
    b.points[0].x = -0.5f;
    stream.submit(b);
    CHECK(stream.take(buffer, 3) == 3);
    CHECK(buffer[0].x == 0.0f && buffer[1].x == 0.0f && buffer[2].x == -0.5f);
    laser::Frame out;
    CHECK(stream.takeFrame(out) && out.points.size() == 3);
    stream.setDark(true);
    CHECK(stream.take(buffer, 3) == 0 && !stream.takeFrame(out));
    stream.submit(b);
    CHECK(stream.take(buffer, 3) == 0 && !stream.takeFrame(out));
    stream.setDark(false);
    CHECK(stream.take(buffer, 3) == 3 && stream.takeFrame(out));
    std::this_thread::sleep_for(std::chrono::duration<double>(kLaserTimeLimit + 0.1));
    CHECK(stream.take(buffer, 3) == 0 && !stream.takeFrame(out));
    stream.submit(b);
    CHECK(stream.take(buffer, 3) == 3);
    stream.clear();
    CHECK(!stream.takeFrame(out));
    CHECK(std::string(laserDacKindName(LaserDacKind::Helios)) == "helios");
    CHECK(laserDacKindFromName("etherdream") == LaserDacKind::EtherDream);
    CHECK(laserDacKindFromName("x") == LaserDacKind::None);
}

}

int main() {
    testSettings();
    testTrace();
    testScan();
    testPlace();
    testIlda();
    testHelios();
    testEtherDreamBytes();
    testStream();
    testStopWhileConnecting();
    testHeliosFinder();
    testEtherDreamClient();
    testEmergencyStop();
    testLostConnection();
    testArmingNeedsConnection();
    testHeliosGone();
    return testing::finish();
}
