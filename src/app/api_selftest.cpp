#include "app/api_selftest.hpp"
#include "nyrexvj_build_info.h"

#include "app/app.hpp"
#include "control/api_security.hpp"
#include "control/control_targets.hpp"
#include "control/http_client.hpp"
#include "control/ws_client.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "platform/platform.hpp"
#include "render/engine.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

struct Report {
    json items = json::array();
    int failed = 0;
    int passed = 0;

    void check(bool ok, const std::string& name, const std::string& detail = std::string()) {
        json item;
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items.push_back(item);
        if (ok) {
            ++passed;
        } else {
            ++failed;
            logLine("API self test FAILED: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        }
    }
};

struct Rig {
    App& app;
    Engine& engine;
    ApiSystem& api;

    explicit Rig(App& target) : app(target), engine(target.engine()), api(target.api()) {}

    void frame() {
        api.update(1.0 / 60.0, 60.0f);
        engine.update(1.0 / 60.0);
    }

    template <typename Fn>
    auto pump(Fn fn) -> decltype(fn()) {
        auto future = std::async(std::launch::async, fn);
        while (future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return future.get();
    }

    std::string raw(const std::string& method, const std::string& path, const std::string& body, bool authorized, const std::string& extra = std::string()) const {
        std::string text = method + " " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(api.port()) + "\r\n";
        if (authorized) {
            text += "Authorization: Bearer " + api.token() + "\r\n";
        }
        text += extra;
        if (!body.empty()) {
            text += "Content-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
        }
        return text + "\r\n" + body;
    }

    HttpExchange call(const std::string& method, const std::string& path, const std::string& body = std::string(), bool authorized = true, const std::string& extra = std::string()) {
        const int port = api.port();
        const std::string text = raw(method, path, body, authorized, extra);
        return pump([port, text] { return httpExchange(port, text, 4000); });
    }

    json callJson(const std::string& method, const std::string& path, const std::string& body = std::string(), int* status = nullptr) {
        const HttpExchange reply = call(method, path, body);
        if (status != nullptr) {
            *status = reply.status;
        }
        json parsed = json::parse(reply.body, nullptr, false);
        return parsed.is_discarded() ? json::object() : parsed;
    }

    void settle() {
        for (int i = 0; i < 3; ++i) {
            frame();
        }
    }
};

bool near(double a, double b, double tolerance = 0.002) {
    return std::fabs(a - b) <= tolerance;
}

json socketWait(Rig& rig, ws::Client& client, const std::function<bool(const json&)>& wanted, int timeoutMs = 3000) {
    return rig.pump([&client, &wanted, timeoutMs] {
        const auto end = Clock::now() + std::chrono::milliseconds(timeoutMs);
        while (Clock::now() < end) {
            const int left = std::max(1, static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count()));
            std::string text;
            if (!client.readText(text, left)) {
                return json();
            }
            json parsed = json::parse(text, nullptr, false);
            if (!parsed.is_discarded() && wanted(parsed)) {
                return parsed;
            }
        }
        return json();
    });
}

json socketType(Rig& rig, ws::Client& client, const std::string& type, int timeoutMs = 3000) {
    return socketWait(rig, client, [&type](const json& message) { return message.value("type", "") == type; }, timeoutMs);
}

bool socketOpen(Rig& rig, ws::Client& client, bool authorized = true) {
    const int port = rig.api.port();
    const std::string header = authorized ? "Authorization: Bearer " + rig.api.token() + "\r\n" : std::string();
    return rig.pump([&client, port, header] { return client.connect(port, header, "nyrexvj.v1", 3000); });
}

void socketSelfTest(Rig& rig, Report& report, const ApiConfig& base) {
    Engine& engine = rig.engine;
    const float originalOpacity = engine.comp.layers[1].opacity;
    report.check(!rig.api.webSocketActive(), "the WebSocket is off by default");
    {
        ws::Client client;
        report.check(!socketOpen(rig, client) && client.status() == 404, "the WebSocket address answers 404 while the stream is off", std::to_string(client.status()));
    }

    ApiConfig readOnly = base;
    readOnly.webSocket = true;
    readOnly.webSocketWrite = false;
    rig.api.configure(readOnly);
    report.check(rig.api.running() && rig.api.webSocketActive() && !rig.api.webSocketWrite(), "the WebSocket starts read-only", rig.api.error());
    rig.settle();
    {
        ws::Client client;
        const bool opened = socketOpen(rig, client);
        report.check(opened && client.status() == 101 && client.acceptOk(), "a token in the handshake opens the stream");
        const json hello = socketType(rig, client, "hello");
        report.check(hello.value("type", "") == "hello" && hello["rights"] == json::array({"read"}), "the greeting names the rights");
        client.sendText("{\"type\":\"subscribe\",\"id\":1,\"topics\":[\"status\",\"layers\"]}");
        const json status = socketWait(rig, client, [](const json& m) { return m.value("type", "") == "state" && m.value("topic", "") == "status"; });
        report.check(status.contains("data") && near(status["data"].value("masterLevel", -1.0), engine.comp.master.level), "the first state matches the program");
        const float before = engine.comp.layers[1].opacity;
        client.sendText("{\"type\":\"control\",\"id\":\"w\",\"control\":\"layer/2/opacity\",\"value\":0.1}");
        const json refused = socketType(rig, client, "error");
        report.check(refused.value("code", "") == "forbidden", "a read-only stream refuses changes");
        report.check(near(engine.comp.layers[1].opacity, before, 0.0001), "a refused change leaves the program alone");
    }
    {
        ws::Client client;
        const int port = rig.api.port();
        const bool opened = rig.pump([&client, port] { return client.connect(port, "Authorization: Bearer wrong\r\n", "", 3000); });
        report.check(!opened && client.status() == 401, "a wrong token is refused at the handshake", std::to_string(client.status()));
    }

    ApiConfig writable = base;
    writable.webSocket = true;
    writable.webSocketWrite = true;
    rig.api.configure(writable);
    rig.settle();
    report.check(rig.api.running() && rig.api.webSocketActive() && rig.api.webSocketWrite(), "the WebSocket restarts with changes allowed", rig.api.error());
    {
        ws::Client client;
        report.check(socketOpen(rig, client, false) && client.status() == 101, "a stream can open before it signs in");
        client.sendText("{\"type\":\"auth\",\"id\":\"a\",\"token\":\"" + rig.api.token() + "\"}");
        const json hello = socketType(rig, client, "hello");
        report.check(hello.value("type", "") == "hello" && hello["rights"] == json::array({"read", "write"}), "a token in the first message signs in");
        client.sendText("{\"type\":\"subscribe\",\"topics\":[\"controls:layer/2/\"],\"rate\":30}");
        const json state = socketWait(rig, client, [](const json& m) { return m.value("type", "") == "state" && m.value("topic", "") == "controls:layer/2/"; });
        report.check(state.contains("data") && state["data"].contains("layer/2/opacity"), "a control topic lists the values of one layer");
        client.sendText("{\"type\":\"control\",\"id\":\"c1\",\"control\":\"layer/2/opacity\",\"value\":0.37}");
        const json result = socketWait(rig, client, [](const json& m) { return m.value("id", "") == "c1"; });
        report.check(result.value("type", "") == "result" && result.value("ok", false), "a control change is answered with a result");
        report.check(near(engine.comp.layers[1].opacity, 0.37), "the change reaches the program", std::to_string(engine.comp.layers[1].opacity));
        const json delta = socketWait(rig, client, [](const json& m) { return m.value("type", "") == "delta" && m.contains("changes") && m["changes"].contains("layer/2/opacity"); });
        report.check(delta.contains("changes") && near(delta["changes"].value("layer/2/opacity", -1.0), 0.37), "the new value comes back as a delta");
        client.sendText("{\"type\":\"control\",\"id\":\"c2\",\"control\":\"layer/2/opacity\",\"value\":4}");
        report.check(socketType(rig, client, "error").value("code", "") == "value_out_of_range", "a value outside 0 to 1 is refused");
        client.sendText("{\"type\":\"control\",\"id\":\"c3\",\"control\":\"nothing/here\",\"value\":0.5}");
        report.check(socketType(rig, client, "error").value("code", "") == "unknown_control", "an unknown control is refused");
        client.sendText("not json");
        report.check(socketType(rig, client, "error").value("code", "") == "bad_json", "a broken message gets an error and the stream stays open");
        client.sendText("{\"type\":\"resync\",\"id\":\"r\"}");
        const json resync = socketWait(rig, client, [](const json& m) { return m.value("type", "") == "state"; });
        report.check(resync.contains("data") && near(resync["data"].value("layer/2/opacity", -1.0), 0.37), "a resync sends the whole state again");
        client.sendFrame(ws::Opcode::Binary, "x");
        ws::Message frame;
        const bool closed = rig.pump([&client, &frame] {
            for (int i = 0; i < 30; ++i) {
                if (client.read(frame, 200) && frame.opcode == ws::Opcode::Close) {
                    return true;
                }
            }
            return false;
        });
        report.check(closed && client.peerCloseCode() == ws::kCloseUnsupported, "a binary message closes the stream with 1003");
    }
    {
        ws::Client client;
        const int port = rig.api.port();
        const bool opened = rig.pump([&client, port] { return client.connect(port, "Origin: http://evil.example\r\n", "", 3000); });
        report.check(!opened && client.status() == 403, "a page from another site cannot open the stream", std::to_string(client.status()));
    }
    {
        const api::ServerStats stats = rig.api.serverStats();
        report.check(stats.wsAccepted >= 1 && stats.wsMessagesIn >= 6 && stats.wsMessagesOut >= 10, "the server counts the stream traffic", std::to_string(stats.wsAccepted) + " accepted, " + std::to_string(stats.wsMessagesIn) + " in, " + std::to_string(stats.wsMessagesOut) + " out");
        rig.settle();
        report.check(rig.pump([&rig] {
            for (int i = 0; i < 100; ++i) {
                if (rig.api.serverStats().webSockets == 0) {
                    return true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            return false;
        }), "closed streams leave no connection behind");
    }
    ws::Client leaving;
    report.check(socketOpen(rig, leaving), "a stream opens once more before turning off");
    ApiConfig plain = base;
    rig.api.configure(plain);
    ws::Message goodbye;
    const bool told = rig.pump([&leaving, &goodbye] {
        while (leaving.read(goodbye, 200)) {
            if (goodbye.opcode == ws::Opcode::Close) {
                return true;
            }
        }
        return false;
    });
    report.check(told && leaving.peerCloseCode() == ws::kCloseGoingAway, "turning the WebSocket off tells open streams with 1001", std::string(told ? "told" : "not told") + ", code " + std::to_string(leaving.peerCloseCode()) + (leaving.closed() ? ", closed" : ", open"));
    report.check(!rig.api.webSocketActive(), "the stream is off again after turning it off");
    engine.comp.layers[1].opacity = originalOpacity;
}

}

int runApiSelfTest(App& app, const std::string& outputPath) {
    Rig rig(app);
    Report report;
    json out;
    out["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));

    std::error_code ec;
    fs::remove(api::tokenPath(), ec);

    report.check(!rig.api.running(), "the web interface is off by default");
    rig.api.update(1.0 / 60.0, 60.0f);
    report.check(!rig.api.running() && rig.api.queued() == 0, "an update with the interface off does nothing");

    ApiConfig config;
    config.enabled = true;
    config.port = 0;
    config.allowRemote = false;
    rig.api.configure(config);
    report.check(rig.api.running(), "the server starts when turned on", rig.api.error());
    if (!rig.api.running()) {
        out["items"] = report.items;
        out["failed"] = report.failed;
        if (!outputPath.empty()) {
            std::ofstream file(outputPath);
            file << out.dump(2);
        }
        return 1;
    }
    rig.settle();
    report.check(rig.api.port() > 0, "the server reports the bound port");
    report.check(api::validTokenFormat(rig.api.token()), "the token has the expected format");
    report.check(fs::exists(api::tokenPath()), "the token is saved in its own file");
    std::string stored;
    report.check(api::loadToken(stored) && stored == rig.api.token(), "the saved token matches");
#ifndef _WIN32
    const fs::perms permissions = fs::status(api::tokenPath(), ec).permissions();
    report.check((permissions & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none, "the token file is private to the user");
#endif
    report.check(rig.api.browserUrl().find("/#token=") != std::string::npos, "the browser address carries the token in the fragment");

    Composition look = factoryPresets().front();
    rig.engine.applyComposition(look);
    for (int i = 0; i < 20; ++i) {
        rig.frame();
    }

    json status = rig.callJson("GET", "/api/v1/status");
    report.check(status.value("app", "") == "NyrexVJ", "status names the program");
    report.check(status.value("version", "") == NYREXVJ_VERSION, "status reports the program version");
    report.check(status.value("composition", "") == rig.engine.comp.name, "status reports the composition");
    report.check(near(status.value("bpm", 0.0), rig.engine.comp.bpm, 0.01), "status reports the tempo");

    report.check(rig.call("GET", "/api/v1/status", "", false).status == 401, "no token is refused");
    report.check(rig.call("GET", "/api/v1/status", "", true, "Origin: http://evil.example\r\n").status == 403, "a foreign origin is refused");
    report.check(rig.call("GET", "/api/v1/status", "", true, "Sec-Fetch-Site: cross-site\r\n").status == 403, "a cross-site request is refused");
    {
        const int port = rig.api.port();
        const std::string text = "GET /api/v1/status HTTP/1.1\r\nHost: attacker.example:" + std::to_string(port) + "\r\nAuthorization: Bearer " + rig.api.token() + "\r\n\r\n";
        report.check(rig.pump([port, text] { return httpExchange(port, text, 3000); }).status == 403, "a foreign host name is refused");
    }
    report.check(rig.call("OPTIONS", "/api/v1/status", "", true, "Origin: http://evil.example\r\nAccess-Control-Request-Method: PUT\r\n").status == 403, "a cross-origin preflight is refused");
    report.check(rig.call("GET", "/").status == 200, "the web page is served");

    json controls = rig.callJson("GET", "/api/v1/controls");
    report.check(controls.contains("controls") && controls["controls"].size() == controlTargets().size(), "the control list matches the control targets");

    int code = 0;
    json level = rig.callJson("PUT", "/api/v1/controls/master/level", "{\"value\":0.4}", &code);
    rig.settle();
    report.check(code == 200 && near(rig.engine.comp.master.level, 0.4), "setting the master level reaches the engine", std::to_string(rig.engine.comp.master.level));
    report.check(near(level.value("value", -1.0), 0.4), "the reply reports the applied value");
    json read = rig.callJson("GET", "/api/v1/controls/master/level");
    report.check(near(read.value("value", -1.0), 0.4), "the value reads back from the next snapshot");

    rig.callJson("PUT", "/api/v1/controls/layer/1/opacity", "{\"value\":0.25}", &code);
    rig.settle();
    report.check(code == 200 && near(rig.engine.comp.layers[0].opacity, 0.25), "setting a layer opacity reaches the engine");

    rig.callJson("PUT", "/api/v1/controls/master/blackout", "{\"value\":true}", &code);
    report.check(code == 200 && rig.engine.blackout, "blackout turns on");
    rig.callJson("PUT", "/api/v1/controls/master/blackout", "{\"value\":false}", &code);
    report.check(code == 200 && !rig.engine.blackout, "blackout turns off");

    rig.callJson("PUT", "/api/v1/controls/master/level", "{\"value\":2}", &code);
    report.check(code == 400, "a value above one is refused");
    rig.callJson("PUT", "/api/v1/controls/master/level", "{\"value\":\"x\"}", &code);
    report.check(code == 400, "a text value is refused");
    rig.callJson("PUT", "/api/v1/controls/master/nothing", "{\"value\":1}", &code);
    report.check(code == 404, "an unknown control is refused");

    int filled = -1;
    for (int column = 0; column < kColumnCount; ++column) {
        if (rig.engine.comp.layers[0].cells[static_cast<size_t>(column)] >= 0) {
            filled = column;
            break;
        }
    }
    report.check(filled >= 0, "the test look has a clip on layer 1");
    if (filled >= 0) {
        rig.engine.comp.layers[0].activeColumn = -1;
        rig.callJson("POST", "/api/v1/layers/1/clips/" + std::to_string(filled + 1) + "/trigger", "", &code);
        rig.settle();
        report.check(code == 200 && rig.engine.comp.layers[0].activeColumn == filled, "triggering a clip starts it");
        rig.callJson("POST", "/api/v1/layers/1/clear", "", &code);
        rig.settle();
        report.check(code == 200 && rig.engine.comp.layers[0].activeColumn == -1, "clearing a layer stops it");
    }
    rig.engine.comp.layers[0].setCell(rig.engine.comp.columnCount - 1, -1);
    for (int i = 0; i < 20; ++i) {
        rig.frame();
    }
    int empty = -1;
    for (int column = 0; column < rig.engine.comp.columnCount; ++column) {
        if (rig.engine.comp.layers[0].cells[static_cast<size_t>(column)] < 0) {
            empty = column;
            break;
        }
    }
    if (empty >= 0) {
        rig.callJson("POST", "/api/v1/layers/1/clips/" + std::to_string(empty + 1) + "/trigger", "", &code);
        report.check(code == 409, "an empty cell is reported");
    }
    rig.callJson("POST", "/api/v1/columns/1/trigger", "", &code);
    report.check(code == 200, "a column can be triggered");

    const std::vector<Composition>& looks = factoryPresets();
    json presets = rig.callJson("GET", "/api/v1/presets");
    report.check(presets.contains("factory") && presets["factory"].size() == looks.size(), "the factory presets are listed");
    if (looks.size() > 1) {
        const std::string target = looks[1].name;
        rig.callJson("POST", "/api/v1/presets/load", json{{"source", "factory"}, {"name", target}}.dump(), &code);
        rig.settle();
        report.check(code == 200 && rig.engine.comp.name == target, "a factory preset loads on the main thread", rig.engine.comp.name);
    }
    rig.callJson("POST", "/api/v1/presets/load", "{\"source\":\"factory\",\"name\":\"No such preset\"}", &code);
    report.check(code == 404, "an unknown preset is refused");
    rig.callJson("POST", "/api/v1/presets/load", "{\"source\":\"user\",\"name\":\"../../etc/passwd\"}", &code);
    report.check(code == 400, "a path in a preset name is refused");

    Composition mine = looks.front();
    mine.name = "ApiSelfTestPreset";
    std::string saveError;
    report.check(saveUserPreset(mine, "ApiSelfTestPreset", saveError), "a user preset can be saved for the test", saveError);
    presets = rig.callJson("GET", "/api/v1/presets");
    bool listed = false;
    for (const json& name : presets.value("user", json::array())) {
        listed = listed || name == "ApiSelfTestPreset";
    }
    report.check(listed, "the user preset is listed");
    rig.callJson("POST", "/api/v1/presets/load", "{\"source\":\"user\",\"name\":\"ApiSelfTestPreset\"}", &code);
    rig.settle();
    report.check(code == 200 && rig.engine.comp.name == "ApiSelfTestPreset", "a user preset loads on the main thread", rig.engine.comp.name);

    {
        std::ofstream broken(fs::path(presetsDirectory()) / "ApiBrokenPreset.json");
        broken << "{ this is not a preset";
    }
    const std::string before = rig.engine.comp.name;
    rig.callJson("POST", "/api/v1/presets/load", "{\"source\":\"user\",\"name\":\"ApiBrokenPreset\"}", &code);
    rig.settle();
    report.check(code == 422 && rig.engine.comp.name == before, "a broken preset is refused and changes nothing");
    deleteUserPreset("ApiSelfTestPreset");
    deleteUserPreset("ApiBrokenPreset");

    json layers = rig.callJson("GET", "/api/v1/layers");
    report.check(layers.contains("layers") && layers["layers"].size() == static_cast<size_t>(rig.engine.comp.layerCount), "the layers are listed");
    json decks = rig.callJson("GET", "/api/v1/decks");
    report.check(decks.contains("decks") && decks["decks"].size() == kDeckCount, "the decks are listed");
    json clips = rig.callJson("GET", "/api/v1/clips");
    report.check(clips.contains("clips") && !clips["clips"].empty(), "the clip library is listed");
    json effects = rig.callJson("GET", "/api/v1/effects");
    report.check(effects.contains("effects") && !effects["effects"].empty(), "the effect library is listed");
    json outputs = rig.callJson("GET", "/api/v1/outputs");
    report.check(outputs.contains("outputs") && !outputs["outputs"].empty(), "the outputs are listed");

    {
        const double begin = platform::processCpuSeconds();
        const auto started = Clock::now();
        for (int i = 0; i < 2000; ++i) {
            rig.api.update(1.0 / 60.0, 60.0f);
        }
        const double idleMs = std::chrono::duration<double, std::milli>(Clock::now() - started).count() / 2000.0;
        out["updateIdleMs"] = idleMs;
        out["updateIdleCpuSeconds"] = platform::processCpuSeconds() - begin;
        const auto snapStart = Clock::now();
        for (int i = 0; i < 200; ++i) {
            rig.api.buildSnapshot(60.0f);
        }
        const double snapshotMs = std::chrono::duration<double, std::milli>(Clock::now() - snapStart).count() / 200.0;
        out["snapshotMs"] = snapshotMs;
        report.check(snapshotMs < 2.0, "building a snapshot stays cheap", std::to_string(snapshotMs) + " ms");
    }

    {
        const std::uint64_t appliedBefore = rig.api.applied();
        const auto begin = Clock::now();
        const int port = rig.api.port();
        const std::string text = rig.raw("PUT", "/api/v1/controls/master/level", "{\"value\":0.9}", true);
        auto future = std::async(std::launch::async, [port, text] { return httpExchange(port, text, 4000); });
        std::this_thread::sleep_for(std::chrono::milliseconds(1400));
        const HttpExchange stalled = future.get();
        const double waited = std::chrono::duration<double>(Clock::now() - begin).count();
        report.check(stalled.status == 503, "a stalled main thread gives a clear busy answer", std::to_string(stalled.status));
        report.check(waited < 2.5, "the client is not held up for long when the main thread stalls", std::to_string(waited));
        for (int i = 0; i < 4; ++i) {
            rig.frame();
        }
        report.check(rig.api.applied() == appliedBefore && !near(rig.engine.comp.master.level, 0.9), "a command that timed out is not applied later");
    }

    rig.engine.comp.master.level = 0.4f;
    {
        int limited = 0;
        const int port = rig.api.port();
        const std::string text = rig.raw("GET", "/api/v1/status", "", true);
        auto future = std::async(std::launch::async, [&limited, port, text] {
            for (int i = 0; i < 300; ++i) {
                if (httpExchange(port, text, 2000).status == 429) {
                    ++limited;
                }
            }
            return limited;
        });
        while (future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            rig.frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        future.get();
        report.check(limited > 0, "a burst of requests is rate limited", std::to_string(limited));
    }

    rig.api.restart();
    rig.api.configure(config);
    rig.settle();
    report.check(rig.api.running(), "the server restarts on request");
    for (int i = 0; i < 6; ++i) {
        const int port = rig.api.port();
        const std::string text = "GET /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nAuthorization: Bearer 0000\r\n\r\n";
        rig.pump([port, text] { return httpExchange(port, text, 2000); });
    }
    const HttpExchange lockedOut = rig.call("GET", "/api/v1/status");
    report.check(lockedOut.status == 429, "repeated wrong tokens lock the address out", std::to_string(lockedOut.status));

    const std::string oldToken = rig.api.token();
    rig.api.regenerateToken();
    rig.api.configure(config);
    rig.settle();
    report.check(rig.api.running() && rig.api.token() != oldToken, "a new token replaces the old one");
    const HttpExchange fresh = rig.call("GET", "/api/v1/status");
    report.check(fresh.status == 200, "the new token works and the lockout is gone after the restart", std::to_string(fresh.status));
    {
        const int port = rig.api.port();
        const std::string text = "GET /api/v1/status HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nAuthorization: Bearer " + oldToken + "\r\n\r\n";
        report.check(rig.pump([port, text] { return httpExchange(port, text, 3000); }).status == 401, "the old token no longer works");
    }

    socketSelfTest(rig, report, config);

    const int closedPort = rig.api.port();
    ApiConfig off;
    off.enabled = false;
    rig.api.configure(off);
    report.check(!rig.api.running(), "turning the interface off stops the server");
    report.check(httpExchange(closedPort, "GET / HTTP/1.1\r\nHost: x\r\n\r\n", 500).status == -1, "the port is closed after turning off");
    report.check(rig.api.queued() == 0, "no command stays queued after turning off");

    out["items"] = report.items;
    out["passed"] = report.passed;
    out["failed"] = report.failed;
    logLine("API self test: " + std::to_string(report.passed) + " passed, " + std::to_string(report.failed) + " failed");
    if (!outputPath.empty()) {
        std::ofstream file(outputPath);
        file << out.dump(2);
    }
    return report.failed == 0 ? 0 : 1;
}

namespace {

struct Spread {
    double avg = 0.0;
    double p50 = 0.0;
    double p95 = 0.0;
    double p99 = 0.0;
    double max = 0.0;
};

Spread spreadOf(std::vector<double> values) {
    Spread out;
    if (values.empty()) {
        return out;
    }
    std::sort(values.begin(), values.end());
    double sum = 0.0;
    for (const double value : values) {
        sum += value;
    }
    const auto at = [&values](double fraction) {
        return values[std::min(values.size() - 1, static_cast<size_t>(fraction * static_cast<double>(values.size())))];
    };
    out.avg = sum / static_cast<double>(values.size());
    out.p50 = at(0.5);
    out.p95 = at(0.95);
    out.p99 = at(0.99);
    out.max = values.back();
    return out;
}

json spreadJson(const Spread& spread) {
    return json{{"avg", spread.avg}, {"p50", spread.p50}, {"p95", spread.p95}, {"p99", spread.p99}, {"max", spread.max}};
}

}

int runApiBenchmark(App& app, const std::string& spec, const std::string& outputPath) {
    int frames = 240;
    if (!spec.empty()) {
        frames = std::clamp(std::atoi(spec.c_str()), 60, 3000);
    }
    Rig rig(app);
    Engine& engine = rig.engine;
    engine.setGpuTiming(false);
    const std::vector<Composition>& looks = factoryPresets();
    if (!looks.empty()) {
        Composition look = looks.front();
        look.resolution = 0;
        engine.applyComposition(look);
    }
    engine.setResolutionIndex(0);

    json report;
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    report["resolution"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());
    report["frames"] = frames;

    ApiConfig on;
    on.enabled = true;
    on.port = 0;

    const auto runPhase = [&](const std::string& name, bool enabled, int clients, bool flood, int sockets = 0) {
        ApiConfig config = enabled ? on : ApiConfig{};
        if (enabled && sockets >= 0) {
            config.webSocket = sockets > 0 || name == "websocket idle";
            config.webSocketWrite = config.webSocket;
        }
        rig.api.configure(config);
        for (int i = 0; i < 20; ++i) {
            rig.frame();
            engine.render();
        }
        glFinish();
        std::atomic<bool> stop{false};
        std::atomic<long long> requests{0};
        std::vector<std::thread> workers;
        if (enabled && clients > 0) {
            const int port = rig.api.port();
            const std::string status = rig.raw("GET", "/api/v1/status", "", true);
            const std::string layers = rig.raw("GET", "/api/v1/layers", "", true);
            const std::string controls = rig.raw("GET", "/api/v1/controls", "", true);
            const std::string write = rig.raw("PUT", "/api/v1/controls/layer/2/opacity", "{\"value\":" + std::to_string(engine.comp.layers[1].opacity) + "}", true);
            for (int i = 0; i < clients; ++i) {
                workers.emplace_back([&, port, status, layers, controls, write, i] {
                    int turn = i;
                    while (!stop.load()) {
                        const std::string& pick = turn % 4 == 0 ? status : turn % 4 == 1 ? layers : turn % 4 == 2 ? controls : write;
                        ++turn;
                        httpExchange(port, pick, 1500);
                        ++requests;
                        if (!flood) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        }
                    }
                });
            }
        }
        std::vector<std::thread> socketWorkers;
        std::mutex socketMutex;
        std::vector<double> roundTrips;
        std::atomic<long long> socketReceived{0};
        std::atomic<long long> socketRateLimited{0};
        std::atomic<int> socketFailed{0};
        const api::ServerStats socketsBefore = rig.api.serverStats();
        if (enabled && sockets > 0) {
            const int port = rig.api.port();
            const std::string token = rig.api.token();
            const float opacity = engine.comp.layers[1].opacity;
            for (int i = 0; i < sockets; ++i) {
                socketWorkers.emplace_back([&, port, token, opacity, i] {
                    ws::Client client;
                    if (!client.connect(port, "Authorization: Bearer " + token + "\r\n", "nyrexvj.v1", 3000)) {
                        ++socketFailed;
                        return;
                    }
                    client.sendText("{\"type\":\"subscribe\",\"topics\":[\"controls\",\"layers\",\"status\"],\"rate\":30}");
                    const bool writer = i % 2 == 0;
                    long long counter = 0;
                    while (!stop.load() && !client.closed()) {
                        if (!writer) {
                            std::string text;
                            if (client.readText(text, 100)) {
                                ++socketReceived;
                            }
                            continue;
                        }
                        const std::string id = std::to_string(i) + "-" + std::to_string(++counter);
                        const auto begin = Clock::now();
                        client.sendText("{\"type\":\"control\",\"id\":\"" + id + "\",\"control\":\"layer/2/opacity\",\"value\":" + std::to_string(opacity) + "}");
                        const auto limit = begin + std::chrono::milliseconds(1500);
                        while (Clock::now() < limit && !stop.load()) {
                            std::string text;
                            if (!client.readText(text, 50)) {
                                if (client.closed()) {
                                    break;
                                }
                                continue;
                            }
                            ++socketReceived;
                            const json message = json::parse(text, nullptr, false);
                            if (message.is_discarded() || message.value("id", "") != id) {
                                continue;
                            }
                            if (message.value("type", "") == "result") {
                                std::lock_guard<std::mutex> lock(socketMutex);
                                roundTrips.push_back(std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
                            } else if (message.value("code", "") == "rate_limited") {
                                ++socketRateLimited;
                            }
                            break;
                        }
                        if (!flood) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(25));
                        }
                    }
                    client.sendFrame(ws::Opcode::Close, "");
                });
            }
            const auto settleEnd = Clock::now() + std::chrono::seconds(3);
            while (Clock::now() < settleEnd && rig.api.serverStats().webSockets < sockets - socketFailed.load()) {
                rig.frame();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        std::vector<double> work;
        std::vector<double> update;
        const double cpuStart = platform::processCpuSeconds();
        const auto wallStart = Clock::now();
        auto next = Clock::now();
        for (int i = 0; i < frames; ++i) {
            const auto begin = Clock::now();
            const auto apiBegin = Clock::now();
            rig.api.update(1.0 / 60.0, 60.0f);
            update.push_back(std::chrono::duration<double, std::milli>(Clock::now() - apiBegin).count());
            engine.update(1.0 / 60.0);
            engine.render();
            glFinish();
            work.push_back(std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
            next += std::chrono::microseconds(16667);
            if (next > Clock::now()) {
                std::this_thread::sleep_until(next);
            } else {
                next = Clock::now();
            }
        }
        const double wall = std::chrono::duration<double>(Clock::now() - wallStart).count();
        const double cpu = platform::processCpuSeconds() - cpuStart;
        stop = true;
        for (std::thread& worker : workers) {
            worker.join();
        }
        for (std::thread& worker : socketWorkers) {
            worker.join();
        }
        json item;
        if (sockets > 0) {
            const api::ServerStats socketsAfter = rig.api.serverStats();
            json socket;
            socket["clients"] = sockets;
            socket["failedConnects"] = socketFailed.load();
            socket["messagesReceivedByClients"] = static_cast<long long>(socketReceived.load());
            socket["messagesPerSecond"] = wall > 0.0 ? static_cast<double>(socketReceived.load()) / wall : 0.0;
            socket["serverMessagesIn"] = static_cast<long long>(socketsAfter.wsMessagesIn - socketsBefore.wsMessagesIn);
            socket["serverMessagesOut"] = static_cast<long long>(socketsAfter.wsMessagesOut - socketsBefore.wsMessagesOut);
            socket["rateLimitedReplies"] = static_cast<long long>(socketRateLimited.load());
            socket["closedAsTooSlow"] = static_cast<long long>(socketsAfter.wsSlowClosed - socketsBefore.wsSlowClosed);
            socket["controlRoundTrips"] = static_cast<long long>(roundTrips.size());
            socket["controlRoundTripMs"] = spreadJson(spreadOf(roundTrips));
            item["webSocket"] = socket;
        }
        item["frameMs"] = spreadJson(spreadOf(work));
        item["apiUpdateMs"] = spreadJson(spreadOf(update));
        item["cpuSeconds"] = cpu;
        item["wallSeconds"] = wall;
        item["cpuPercentOfOneCore"] = wall > 0.0 ? 100.0 * cpu / wall : 0.0;
        item["requests"] = static_cast<long long>(requests.load());
        item["requestsPerSecond"] = wall > 0.0 ? static_cast<double>(requests.load()) / wall : 0.0;
        report["phases"][name] = item;
        logLine("API benchmark " + name + ": " + std::to_string(spreadOf(work).avg) + " ms per frame, " + std::to_string(requests.load()) + " requests");
    };

    runPhase("off", false, 0, false);
    runPhase("idle", true, 0, false);
    runPhase("clients", true, 3, false);
    runPhase("flood", true, 6, true);
    runPhase("websocket idle", true, 0, false, 0);
    runPhase("websocket", true, 0, false, 8);
    runPhase("websocket and web clients", true, 3, false, 8);
    runPhase("websocket flood", true, 0, true, 8);
    rig.api.configure(ApiConfig{});
    runPhase("off again", false, 0, false);

    if (!outputPath.empty()) {
        std::ofstream file(outputPath);
        file << report.dump(2);
    }
    return 0;
}

}
