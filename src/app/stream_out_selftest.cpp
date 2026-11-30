#include "app/stream_out_selftest.hpp"

#include "core/composition.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/stream_output.hpp"
#include "platform/platform.hpp"
#include "render/gl_util.hpp"
#include "render/recorder.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

struct OutSpec {
    stream::Profile profile = stream::Profile::Balanced;
    std::string url;
    std::string codec = "h264";
    int width = 640;
    int height = 360;
    int fps = 30;
    int quality = 60;
    double seconds = 10.0;
    double limit = 120.0;
    bool markers = false;
    bool reconnect = false;
    bool reject = false;
    bool noConnect = false;
    double markerStep = 0.25;
    int resolution = 0;
    std::string stopFile;
};

double secondsSince(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

double unixSeconds() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::vector<std::string> splitBar(const std::string& text) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : text) {
        if (c == '|') {
            parts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    parts.push_back(current);
    return parts;
}

OutSpec parseSpec(const std::string& text) {
    OutSpec spec;
    const std::vector<std::string> parts = splitBar(text);
    std::string head = parts.empty() ? std::string() : parts.front();
    const size_t at = head.find('@');
    if (at != std::string::npos && head.find("://") != std::string::npos && at < head.find("://")) {
        const std::string name = head.substr(0, at);
        spec.profile = name == "low" || name == "lowlatency" ? stream::Profile::LowLatency : (name == "smooth" ? stream::Profile::Smooth : stream::Profile::Balanced);
        head = head.substr(at + 1);
    }
    spec.url = head;
    for (size_t i = 1; i < parts.size(); ++i) {
        const size_t equals = parts[i].find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = parts[i].substr(0, equals);
        const std::string value = parts[i].substr(equals + 1);
        if (key == "codec") {
            spec.codec = value;
        } else if (key == "size") {
            const size_t x = value.find('x');
            if (x != std::string::npos) {
                spec.width = std::atoi(value.substr(0, x).c_str());
                spec.height = std::atoi(value.substr(x + 1).c_str());
            }
        } else if (key == "fps") {
            spec.fps = std::atoi(value.c_str());
        } else if (key == "quality") {
            spec.quality = std::atoi(value.c_str());
        } else if (key == "seconds") {
            spec.seconds = std::atof(value.c_str());
        } else if (key == "limit") {
            spec.limit = std::atof(value.c_str());
        } else if (key == "markers") {
            spec.markers = value == "1";
        } else if (key == "reconnect") {
            spec.reconnect = value == "1";
        } else if (key == "reject") {
            spec.reject = value == "1";
        } else if (key == "noconnect") {
            spec.noConnect = value == "1";
        } else if (key == "res") {
            spec.resolution = std::clamp(std::atoi(value.c_str()), 0, kResolutionCount - 1);
        } else if (key == "step") {
            spec.markerStep = std::atof(value.c_str());
        } else if (key == "stopfile") {
            spec.stopFile = value;
        }
    }
    return spec;
}

struct Spread {
    double avg = 0.0;
    double p50 = 0.0;
    double p95 = 0.0;
    double p99 = 0.0;
    double max = 0.0;
    size_t count = 0;
};

Spread spreadOf(std::vector<double> values) {
    Spread spread;
    spread.count = values.size();
    if (values.empty()) {
        return spread;
    }
    std::sort(values.begin(), values.end());
    double sum = 0.0;
    for (double value : values) {
        sum += value;
    }
    const auto at = [&](double fraction) {
        const size_t index = static_cast<size_t>(std::min<double>(static_cast<double>(values.size() - 1), std::floor(fraction * static_cast<double>(values.size()))));
        return values[index];
    };
    spread.avg = sum / static_cast<double>(values.size());
    spread.p50 = at(0.50);
    spread.p95 = at(0.95);
    spread.p99 = at(0.99);
    spread.max = values.back();
    return spread;
}

json spreadJson(const Spread& spread) {
    json out;
    out["count"] = spread.count;
    out["avg"] = spread.avg;
    out["p50"] = spread.p50;
    out["p95"] = spread.p95;
    out["p99"] = spread.p99;
    out["max"] = spread.max;
    return out;
}

const char* linkName(LinkState link) {
    switch (link) {
    case LinkState::Off:
        return "off";
    case LinkState::Connecting:
        return "connecting";
    case LinkState::Waiting:
        return "waiting";
    case LinkState::Connected:
        return "connected";
    case LinkState::Retrying:
        return "retrying";
    }
    return "off";
}

void paintMarker(const RenderTarget& target, int hue) {
    static const float colours[8][3] = {
        {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 0.0f},
        {1.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f},
    };
    target.bind();
    const float* colour = colours[hue & 7];
    glClearColor(colour[0], colour[1], colour[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

}

int runStreamOutSelfTest(Engine& engine, const std::string& specText, const std::string& outputPath) {
    json report;
    const OutSpec spec = parseSpec(specText);
    report["profile"] = streamout::outputSpec(spec.profile).name;
    report["expectRejection"] = spec.reject;
    json timeline = json::array();
    const auto finish = [&](bool ok) {
        report["timeline"] = timeline;
        report["passed"] = ok;
        const std::string text = report.dump(2);
        logLine("Stream output self test result:\n" + text);
        if (!outputPath.empty()) {
            std::ofstream out(outputPath);
            out << text << '\n';
        }
        return ok ? 0 : 1;
    };
    const auto note = [&](const std::string& event) {
        json item;
        item["unix"] = unixSeconds();
        item["event"] = event;
        timeline.push_back(item);
        logLine("STREAM-OUT-PHASE " + event);
    };

    const streamout::Check check = streamout::checkTarget(spec.url, spec.profile);
    report["accepted"] = check.ok;
    if (!check.ok) {
        report["message"] = check.error;
        logLine("STREAM-OUT-PHASE rejected " + check.error);
        return finish(spec.reject && !check.error.empty());
    }
    if (spec.reject) {
        report["error"] = "the address was accepted but was expected to be refused";
        return finish(false);
    }
    report["target"] = check.target.display;
    report["role"] = streamout::roleName(check.target.role);
    report["opensPort"] = check.target.opensPort;

    const RecordCapabilities caps = probeRecordCapabilities();
    streamout::Settings settings;
    settings.url = spec.url;
    settings.profile = static_cast<int>(spec.profile);
    settings.codec = spec.codec;
    settings.width = spec.width;
    settings.height = spec.height;
    settings.fps = spec.fps;
    settings.quality = spec.quality;
    settings = streamout::normalize(settings);
    RecordProfile wantedProfile = RecordProfile::H264Software;
    streamout::codecProfile(settings.codec, wantedProfile);
    if (!caps.available(wantedProfile)) {
        report["error"] = "the encoder is not available: " + caps.profiles[static_cast<size_t>(wantedProfile)].detail;
        report["skipped"] = true;
        return finish(false);
    }

    engine.setGpuTiming(false);
    const std::vector<Composition>& looks = factoryPresets();
    if (!looks.empty()) {
        Composition look = looks.front();
        look.resolution = spec.resolution;
        engine.applyComposition(look);
        report["composition"] = look.name;
    }
    engine.setResolutionIndex(spec.resolution);
    report["sourceResolution"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());

    RenderTarget marker;
    if (spec.markers && !marker.create(320, 180)) {
        report["error"] = "the marker picture cannot be created";
        return finish(false);
    }

    const auto period = std::chrono::duration<double>(1.0 / 60.0);
    auto nextTick = Clock::now();
    const auto pace = [&]() {
        nextTick += std::chrono::duration_cast<Clock::duration>(period);
        const auto now = Clock::now();
        if (nextTick > now) {
            std::this_thread::sleep_until(nextTick);
        } else if (now - nextTick > std::chrono::milliseconds(100)) {
            nextTick = now;
        }
    };
    const auto frameStep = [&]() {
        engine.update(1.0 / 60.0);
        engine.render();
    };
    for (int i = 0; i < 20; ++i) {
        frameStep();
    }
    glFinish();

    std::vector<double> baseline;
    for (int i = 0; i < 180; ++i) {
        const auto begin = Clock::now();
        frameStep();
        glFinish();
        baseline.push_back(std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
        pace();
    }
    report["baselineFrameMs"] = spreadJson(spreadOf(baseline));

    Recorder recorder;
    const RecordSettings record = streamout::toRecordSettings(settings, check.target);
    std::string error;
    std::string detail;
    const double cpuStart = platform::processCpuSeconds();
    const auto wallStart = Clock::now();
    if (!recorder.startNetwork(record, check.target, engine.width(), engine.height(), error, detail)) {
        report["error"] = error + (detail.empty() ? std::string() : ": " + detail);
        return finish(false);
    }
    note("started");

    std::map<std::string, std::vector<double>> frameByLink;
    std::map<std::string, std::vector<double>> captureByLink;
    std::map<std::string, double> cpuByLink;
    std::map<std::string, double> wallByLink;
    json markerLog = json::array();
    int hue = 0;
    auto lastMarker = Clock::now();
    bool wasConnected = false;
    bool everConnected = false;
    bool lostSeen = false;
    bool reconnectedSeen = false;
    Clock::time_point connectedAt;
    Clock::time_point reconnectedAt;
    double firstConnectSeconds = -1.0;
    std::string lastLink = "connecting";
    double lastCpu = cpuStart;
    auto lastWall = wallStart;
    uint64_t reconnectsBefore = 0;
    bool done = false;
    std::string stopReason;
    while (!done) {
        const auto begin = Clock::now();
        frameStep();
        const RecordStatus before = recorder.status();
        const std::string linkNow = linkName(before.link);
        const auto captureBegin = Clock::now();
        if (spec.markers) {
            if (secondsSince(lastMarker) >= std::max(spec.markerStep, 0.0) && (spec.markerStep > 0.0 || markerLog.empty())) {
                lastMarker = Clock::now();
                hue = spec.markerStep > 0.0 ? (hue + 1) & 7 : 0;
                paintMarker(marker, hue);
                json item;
                item["unix"] = unixSeconds();
                item["hue"] = hue;
                markerLog.push_back(item);
            }
            recorder.capture(marker.texture, marker.width, marker.height, steadyNowSeconds());
        } else {
            recorder.capture(engine.outputTexture(), engine.width(), engine.height(), steadyNowSeconds());
        }
        const double captureMs = std::chrono::duration<double, std::milli>(Clock::now() - captureBegin).count();
        recorder.service();
        glFinish();
        const double frameMs = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        frameByLink[linkNow].push_back(frameMs);
        captureByLink[linkNow].push_back(captureMs);
        const double cpuNow = platform::processCpuSeconds();
        const auto wallNow = Clock::now();
        cpuByLink[linkNow] += cpuNow - lastCpu;
        wallByLink[linkNow] += std::chrono::duration<double>(wallNow - lastWall).count();
        lastCpu = cpuNow;
        lastWall = wallNow;

        const RecordStatus status = recorder.status();
        const bool connectedNow = status.connected;
        if (connectedNow && !wasConnected) {
            if (!everConnected) {
                everConnected = true;
                connectedAt = Clock::now();
                firstConnectSeconds = secondsSince(wallStart);
                note("connected");
            } else {
                reconnectedSeen = true;
                reconnectedAt = Clock::now();
                note("reconnected");
            }
        }
        if (!connectedNow && wasConnected) {
            lostSeen = true;
            note("lost");
        }
        wasConnected = connectedNow;
        reconnectsBefore = status.reconnects;
        lastLink = linkNow;

        if (status.state == RecordState::Failed) {
            stopReason = "failed: " + status.error + " " + status.detail;
            done = true;
        } else if (!spec.stopFile.empty() && std::filesystem::exists(spec.stopFile)) {
            stopReason = "stop file";
            done = true;
        } else if (secondsSince(wallStart) >= spec.limit) {
            stopReason = "time limit";
            done = true;
        } else if (spec.noConnect) {
            if (secondsSince(wallStart) >= spec.seconds) {
                stopReason = "ran";
                done = true;
            }
        } else if (everConnected) {
            const bool ranLongEnough = secondsSince(connectedAt) >= spec.seconds;
            if (spec.reconnect) {
                if (reconnectedSeen && secondsSince(reconnectedAt) >= spec.seconds) {
                    stopReason = "reconnected and ran";
                    done = true;
                }
            } else if (ranLongEnough) {
                stopReason = "ran";
                done = true;
            }
        }
        pace();
    }
    (void)reconnectsBefore;
    (void)lastLink;

    const RecordStatus last = recorder.status();
    const auto stopBegin = Clock::now();
    recorder.stop(steadyNowSeconds());
    RecordEvent event = RecordEvent::None;
    const auto deadline = Clock::now() + std::chrono::seconds(30);
    while (Clock::now() < deadline && event == RecordEvent::None) {
        event = recorder.service();
        if (event == RecordEvent::None) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    const double stopSeconds = secondsSince(stopBegin);
    note("stopped");
    const RecordStatus final = recorder.status();

    json windows = json::object();
    for (const auto& entry : frameByLink) {
        json item;
        item["frameMs"] = spreadJson(spreadOf(entry.second));
        item["captureMs"] = spreadJson(spreadOf(captureByLink[entry.first]));
        const double wall = wallByLink[entry.first];
        item["seconds"] = wall;
        item["cpuPercentOfOneCore"] = wall > 0.0 ? cpuByLink[entry.first] / wall * 100.0 : 0.0;
        windows[entry.first] = item;
    }
    report["windows"] = windows;
    report["stopReason"] = stopReason;
    report["stopSeconds"] = stopSeconds;
    report["firstConnectSeconds"] = firstConnectSeconds;
    report["markers"] = markerLog;
    json link;
    link["encoder"] = final.encoder;
    link["size"] = std::to_string(final.width) + "x" + std::to_string(final.height);
    link["fps"] = final.fps;
    link["framesEncoded"] = final.frames;
    link["bytes"] = final.bytes;
    link["reconnects"] = final.reconnects;
    link["connectAttempts"] = final.connectAttempts;
    link["framesAway"] = final.framesAway;
    link["framesStale"] = final.framesStale;
    link["sendTimeouts"] = final.sendTimeouts;
    link["droppedPool"] = final.droppedPool;
    link["droppedReadback"] = final.droppedReadback;
    link["queueMax"] = final.queueMax;
    link["pool"] = final.pool;
    link["poolBytes"] = static_cast<double>(final.pool) * static_cast<double>(recordFrameBytes(record));
    link["encodeMsAverage"] = final.encodeMs;
    link["encodeMsMax"] = final.encodeMsMax;
    link["sendMsAverage"] = final.sendMs;
    link["sendMsMax"] = final.sendMsMax;
    link["captureMsMax"] = final.captureMsMax;
    link["lastError"] = final.lastError;
    link["error"] = final.error;
    link["detail"] = final.detail;
    report["output"] = link;
    report["lastStatusBeforeStop"] = {{"connected", last.connected}, {"link", linkName(last.link)}};
    report["lostSeen"] = lostSeen;
    report["reconnectedSeen"] = reconnectedSeen;
    marker.destroy();

    bool ok = everConnected && stopReason != "time limit" && event != RecordEvent::Failed && stopSeconds < 10.0;
    if (spec.noConnect) {
        ok = !everConnected && stopReason == "ran" && final.connectAttempts >= 2 && event != RecordEvent::Failed && stopSeconds < 10.0;
    }
    if (spec.reconnect) {
        ok = ok && lostSeen && reconnectedSeen && final.reconnects >= 1;
    }
    report["everConnected"] = everConnected;
    return finish(ok);
}

}
