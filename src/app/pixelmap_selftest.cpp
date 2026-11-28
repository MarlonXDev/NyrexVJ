#include "app/pixelmap_selftest.hpp"

#include "control/pixel_out.hpp"
#include "control/udp_socket.hpp"
#include "core/log.hpp"
#include "core/pixel_map.hpp"
#include "render/engine.hpp"
#include "render/pixel_sampler.hpp"
#include "render/recorder.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;

class CheckList {
public:
    void check(const std::string& name, bool ok, const std::string& detail = std::string()) {
        json item = json::object();
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items_.push_back(item);
        if (!ok) {
            ++failed_;
            logLine("Pixel mapping self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        }
    }

    int failed() const { return failed_; }
    const json& items() const { return items_; }

private:
    json items_ = json::array();
    int failed_ = 0;
};

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

std::vector<std::uint8_t> quadrants(int width, int height) {
    std::vector<std::uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool top = y >= height / 2;
            const bool left = x < width / 2;
            std::uint8_t* p = &pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
            p[0] = top && left ? 255 : (top ? 0 : (left ? 0 : 255));
            p[1] = top && left ? 0 : (top ? 255 : (left ? 0 : 255));
            p[2] = top ? 0 : 255;
            p[3] = 255;
        }
    }
    return pixels;
}

std::vector<std::uint8_t> checker(int width, int height) {
    std::vector<std::uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::uint8_t value = ((x + y) % 2) == 0 ? 255 : 0;
            std::uint8_t* p = &pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
            p[0] = p[1] = p[2] = value;
        }
    }
    return pixels;
}

GLuint makeTexture(int width, int height, const std::vector<std::uint8_t>& pixels) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

bool captureReady(PixelSampler& sampler, unsigned int texture, int width, int height, int planeWidth) {
    bool ready = false;
    for (int i = 0; i < 3; ++i) {
        ready = sampler.capture(texture, width, height, planeWidth, steadyNowSeconds());
    }
    glFinish();
    return ready;
}

PixelSource sourceOf(const PixelSampler& sampler) {
    PixelSource source;
    source.width = sampler.planeWidth();
    source.height = sampler.planeHeight();
    source.rgba = sampler.plane();
    source.bottomUp = true;
    return source;
}

bool colorIs(const PixelSource& source, float u, float v, float r, float g, float b, float tolerance = 0.04f) {
    float sr = 0.0f;
    float sg = 0.0f;
    float sb = 0.0f;
    samplePixelSource(source, u, v, sr, sg, sb);
    return std::fabs(sr - r) <= tolerance && std::fabs(sg - g) <= tolerance && std::fabs(sb - b) <= tolerance;
}

void checkQuadrants(CheckList& recorder, const std::string& label, const PixelSource& source, float tolerance = 0.04f) {
    recorder.check(label + ": top left is red", colorIs(source, 0.25f, 0.25f, 1.0f, 0.0f, 0.0f, tolerance));
    recorder.check(label + ": top right is green", colorIs(source, 0.75f, 0.25f, 0.0f, 1.0f, 0.0f, tolerance));
    recorder.check(label + ": bottom left is blue", colorIs(source, 0.25f, 0.75f, 0.0f, 0.0f, 1.0f, tolerance));
    recorder.check(label + ": bottom right is white", colorIs(source, 0.75f, 0.75f, 1.0f, 1.0f, 1.0f, tolerance));
}

int receivePackets(UdpSocket& socket, std::vector<std::vector<unsigned char>>& packets, int wanted, int waitMillis) {
    unsigned char buffer[2048];
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitMillis);
    int count = 0;
    while (std::chrono::steady_clock::now() < end) {
        const int size = socket.receive(buffer, sizeof(buffer));
        if (size > 0) {
            packets.emplace_back(buffer, buffer + size);
            ++count;
            if (count >= wanted) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                while (socket.receive(buffer, sizeof(buffer)) > 0) {
                    ++count;
                }
                break;
            }
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
    return count;
}

void testSamplerBasics(CheckList& recorder, json& report) {
    const int width = 640;
    const int height = 360;
    GLuint texture = makeTexture(width, height, quadrants(width, height));
    PixelSampler sampler;
    recorder.check("sampler: not ready before the second capture", !sampler.capture(texture, width, height, 256, steadyNowSeconds()));
    const bool ready = captureReady(sampler, texture, width, height, 256);
    recorder.check("sampler: ready after more captures", ready);
    recorder.check("sampler: plane is 256 x 144", sampler.planeWidth() == 256 && sampler.planeHeight() == 144, std::to_string(sampler.planeWidth()) + " x " + std::to_string(sampler.planeHeight()));
    checkQuadrants(recorder, "sampler", sourceOf(sampler));
    recorder.check("sampler: picture memory is small", sampler.bytes() > 0 && sampler.bytes() < 8u * 1024u * 1024u, std::to_string(sampler.bytes()));

    const std::vector<std::uint8_t> pattern = checker(width, height);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pattern.data());
    captureReady(sampler, texture, width, height, 256);
    const std::uint8_t* plane = sampler.plane();
    const size_t count = static_cast<size_t>(sampler.planeWidth()) * static_cast<size_t>(sampler.planeHeight());
    double sum = 0.0;
    int low = 255;
    int high = 0;
    for (size_t i = 0; i < count; ++i) {
        sum += plane[i * 4u];
        low = std::min<int>(low, plane[i * 4u]);
        high = std::max<int>(high, plane[i * 4u]);
    }
    const double mean = sum / static_cast<double>(count);
    recorder.check("sampler: a one pixel checker averages to grey", mean > 118.0 && mean < 137.0, number(mean, 1));
    recorder.check("sampler: no strong aliasing on the checker", low >= 90 && high <= 165, std::to_string(low) + " to " + std::to_string(high));
    report["checkerMean"] = mean;

    sampler.release();
    recorder.check("sampler: release clears the picture", !sampler.ready() && sampler.planeWidth() == 0 && sampler.bytes() == 0);
    glDeleteTextures(1, &texture);
}

void testSamplerResize(CheckList& recorder) {
    GLuint small = makeTexture(320, 180, quadrants(320, 180));
    GLuint wide = makeTexture(800, 300, quadrants(800, 300));
    PixelSampler sampler;
    captureReady(sampler, small, 320, 180, 256);
    recorder.check("sampler resize: first size", sampler.planeWidth() == 256 && sampler.planeHeight() == 144);
    checkQuadrants(recorder, "sampler resize small", sourceOf(sampler));

    captureReady(sampler, wide, 800, 300, 256);
    recorder.check("sampler resize: new aspect follows the picture", sampler.planeWidth() == 256 && sampler.planeHeight() == 96, std::to_string(sampler.planeHeight()));
    checkQuadrants(recorder, "sampler resize wide", sourceOf(sampler));

    captureReady(sampler, wide, 800, 300, 128);
    recorder.check("sampler resize: narrower plane", sampler.planeWidth() == 128 && sampler.planeHeight() == 48);
    checkQuadrants(recorder, "sampler resize narrow", sourceOf(sampler), 0.06f);

    recorder.check("sampler resize: a bad texture is refused", !sampler.capture(0, 800, 300, 128, steadyNowSeconds()));
    recorder.check("sampler resize: a bad size is refused", !sampler.capture(wide, 0, 0, 128, steadyNowSeconds()));
    glDeleteTextures(1, &small);
    glDeleteTextures(1, &wide);
}

void testEngineTexture(Engine& engine, CheckList& recorder) {
    const int width = engine.width();
    const int height = engine.height();
    recorder.check("engine: output size is known", width > 0 && height > 0, std::to_string(width) + " x " + std::to_string(height));
    if (width <= 0 || height <= 0) {
        return;
    }
    const std::vector<std::uint8_t> pattern = quadrants(width, height);
    glBindTexture(GL_TEXTURE_2D, engine.outputTexture());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pattern.data());
    std::vector<unsigned char> read;
    int readWidth = 0;
    int readHeight = 0;
    const bool read_ok = engine.readOutput(read, readWidth, readHeight);
    recorder.check("engine: the output can be read back", read_ok && readWidth == width && readHeight == height);
    if (read_ok) {
        const size_t blue = (static_cast<size_t>(height / 4) * static_cast<size_t>(width) + static_cast<size_t>(width / 4)) * 4u;
        const size_t red = (static_cast<size_t>(height * 3 / 4) * static_cast<size_t>(width) + static_cast<size_t>(width / 4)) * 4u;
        recorder.check("engine: read back has the bottom row first", read[blue + 2] == 255 && read[blue] == 0 && read[red] == 255 && read[red + 2] == 0);
    }
    PixelSampler sampler;
    captureReady(sampler, engine.outputTexture(), width, height, 256);
    recorder.check("engine: sampler plane keeps the aspect", sampler.planeWidth() == 256 && std::abs(sampler.planeHeight() - static_cast<int>(std::lround(256.0 * height / width))) <= 1);
    checkQuadrants(recorder, "engine", sourceOf(sampler));
    sampler.release();
}

void testEndToEnd(CheckList& recorder, json& report) {
    const int width = 640;
    const int height = 360;
    GLuint texture = makeTexture(width, height, quadrants(width, height));
    PixelSampler sampler;
    captureReady(sampler, texture, width, height, 256);

    UdpSocket receiver;
    std::string error;
    const bool opened = receiver.open(46581, false, error);
    recorder.check("end to end: the test receiver opens", opened, error);
    if (!opened) {
        glDeleteTextures(1, &texture);
        return;
    }

    PixelMapConfig config;
    config.port = 46581;
    config.rate = 40;
    PixelFixture panel = makePixelMatrix(2, 2);
    panel.serpentine = false;
    panel.universe = 7;
    config.fixtures.push_back(panel);
    PixelFixture strip = makePixelStrip(2);
    strip.x = 0.0f;
    strip.y = 0.25f;
    strip.w = 1.0f;
    strip.h = 0.1f;
    strip.universe = 9;
    strip.order = PixelOrder::BGR;
    config.fixtures.push_back(strip);

    PixelOutput output;
    output.setConfig(config);
    output.setAspect(16.0f / 9.0f);

    output.setMode(PixelMode::Offline);
    output.setSource(sourceOf(sampler), sampler.capturedAt());
    double now = steadyNowSeconds();
    for (int i = 0; i < 6; ++i) {
        output.update(0.05, now + i * 0.05);
    }
    std::vector<std::vector<unsigned char>> packets;
    recorder.check("end to end: offline sends nothing", receivePackets(receiver, packets, 1, 120) == 0 && !output.socketOpen());
    recorder.check("end to end: offline still works the colours out", output.dots().size() == 6 && output.stats().frames > 0 && output.stats().offlinePackets > 0);

    output.setMode(PixelMode::Live);
    recorder.check("end to end: live opens the socket", output.sending(), output.error());
    now = steadyNowSeconds();
    output.setSource(sourceOf(sampler), now - 0.02);
    for (int i = 0; i < 4; ++i) {
        output.update(0.05, now + i * 0.05);
    }
    receivePackets(receiver, packets, 2, 400);
    recorder.check("end to end: one packet per universe", packets.size() == 2, std::to_string(packets.size()));
    const std::vector<unsigned char>* first = nullptr;
    const std::vector<unsigned char>* second = nullptr;
    for (const std::vector<unsigned char>& packet : packets) {
        if (packet.size() == 18u + 512u && packet[14] == 7) {
            first = &packet;
        }
        if (packet.size() == 18u + 512u && packet[14] == 9) {
            second = &packet;
        }
    }
    recorder.check("end to end: both universes arrive", first != nullptr && second != nullptr);
    if (first != nullptr) {
        const std::vector<unsigned char>& p = *first;
        recorder.check("end to end: Art-Net header", std::memcmp(p.data(), "Art-Net\0", 8) == 0 && p[8] == 0x00 && p[9] == 0x50 && p[11] == 14);
        recorder.check("end to end: matrix top left red", p[18] == 255 && p[19] < 8 && p[20] < 8);
        recorder.check("end to end: matrix top right green", p[21] < 8 && p[22] == 255 && p[23] < 8);
        recorder.check("end to end: matrix bottom left blue", p[24] < 8 && p[25] < 8 && p[26] == 255);
        recorder.check("end to end: matrix bottom right white", p[27] == 255 && p[28] == 255 && p[29] == 255);
        recorder.check("end to end: unused channels stay zero", p[30] == 0 && p[18 + 511] == 0);
    }
    if (second != nullptr) {
        const std::vector<unsigned char>& p = *second;
        recorder.check("end to end: first strip pixel is red written as BGR", p[18] < 8 && p[19] < 8 && p[20] == 255);
        recorder.check("end to end: second strip pixel is green written as BGR", p[21] < 8 && p[22] == 255 && p[23] < 8);
        recorder.check("end to end: strip stays inside its channels", p[24] == 0);
    }
    recorder.check("end to end: latency is measured", output.stats().latencyMs >= 0.0 && output.stats().latencyMs < 2000.0, number(output.stats().latencyMs, 1));
    report["latencyMs"] = output.stats().latencyMs;

    output.setTest(PixelTest::FirstPixels);
    for (int i = 0; i < 3; ++i) {
        output.update(0.05, now + 1.0 + i * 0.05);
    }
    packets.clear();
    receivePackets(receiver, packets, 1, 300);
    bool wireOk = false;
    for (const std::vector<unsigned char>& packet : packets) {
        if (packet.size() == 18u + 512u && packet[14] == 7) {
            wireOk = packet[18] == 255 && packet[19] == 255 && packet[20] == 255 && packet[21] == 255 && packet[22] == 0 && packet[23] == 0;
        }
    }
    recorder.check("end to end: the wire test shows the first pixels", wireOk);

    packets.clear();
    output.setMode(PixelMode::Off);
    const int blackout = receivePackets(receiver, packets, 4, 400);
    recorder.check("end to end: leaving live sends black first", blackout == 4, std::to_string(blackout));
    bool allBlack = !packets.empty();
    for (const std::vector<unsigned char>& packet : packets) {
        for (size_t i = 18; i < packet.size(); ++i) {
            allBlack = allBlack && packet[i] == 0;
        }
    }
    recorder.check("end to end: the blackout frames are all zero", allBlack);
    recorder.check("end to end: the socket is closed afterwards", !output.socketOpen());
    packets.clear();
    output.update(0.05, now + 3.0);
    recorder.check("end to end: nothing is sent when off", receivePackets(receiver, packets, 1, 120) == 0);
    sampler.release();
    glDeleteTextures(1, &texture);
}

void testTiming(CheckList& recorder, json& report) {
    const int width = 1920;
    const int height = 1080;
    GLuint texture = makeTexture(width, height, quadrants(width, height));
    PixelSampler sampler;
    captureReady(sampler, texture, width, height, 256);
    const int rounds = 120;
    const auto begin = std::chrono::steady_clock::now();
    double worst = 0.0;
    for (int i = 0; i < rounds; ++i) {
        const auto one = std::chrono::steady_clock::now();
        sampler.capture(texture, width, height, 256, steadyNowSeconds());
        worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - one).count());
    }
    glFinish();
    const double average = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / rounds;
    report["sampler1080pMs"] = average;
    report["sampler1080pWorstMs"] = worst;
    recorder.check("timing: a 1080p capture is quick enough", average < 40.0, number(average, 2) + " ms");

    PixelMapConfig config;
    for (int i = 0; i < 4; ++i) {
        PixelFixture panel = makePixelMatrix(64, 32);
        panel.universe = i * 13;
        panel.x = 0.25f * static_cast<float>(i);
        panel.w = 0.25f;
        config.fixtures.push_back(panel);
    }
    PixelOutput output;
    output.setConfig(config);
    output.setMode(PixelMode::Offline);
    output.setSource(sourceOf(sampler), steadyNowSeconds());
    double now = steadyNowSeconds();
    for (int i = 0; i < 200; ++i) {
        output.update(0.05, now + i * 0.05);
    }
    report["compose8192Us"] = output.stats().composeMicrosAverage;
    report["compose8192MaxUs"] = output.stats().composeMicrosMax;
    recorder.check("timing: 8192 pixels compose quickly", output.stats().composeMicrosAverage > 0.0 && output.stats().composeMicrosAverage < 20000.0, number(output.stats().composeMicrosAverage, 0) + " us");
    recorder.check("timing: 8192 pixels fit the universe limit", output.stats().pixels == 8192 && output.stats().universes <= kPixelMaxUniverses);
    sampler.release();
    glDeleteTextures(1, &texture);
}

}

int runPixelMapSelfTest(Engine& engine, const std::string& outputPath) {
    json report = json::object();
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    report["version"] = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    CheckList recorder;
    testSamplerBasics(recorder, report);
    testSamplerResize(recorder);
    testEngineTexture(engine, recorder);
    testEndToEnd(recorder, report);
    testTiming(recorder, report);
    recorder.check("no GL error is left", glGetError() == GL_NO_ERROR);

    report["checks"] = recorder.items();
    report["failed"] = recorder.failed();
    report["passed"] = recorder.failed() == 0;
    const std::string text = report.dump(2);
    logLine("Pixel mapping self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return recorder.failed() == 0 ? 0 : 1;
}

}
