#include "check.hpp"
#include "timer_probe.hpp"

#include "control/plugin_sync_session.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/crash_handler.hpp"
#include "core/dynlib.hpp"
#include "core/log.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_host.hpp"
#include "core/plugin_manifest.hpp"
#include "core/plugin_params.hpp"
#include "core/plugin_table.hpp"
#include "core/plugin_worker.hpp"
#include "core/plugin_worker_process.hpp"
#include "core/plugin_worker_protocol.hpp"
#include "core/recovery.hpp"
#include "render/effect_library.hpp"

#include "nyrexvj_plugin.h"

extern "C" {
#include "plugins/abi_entry.h"
size_t abi_v1_0_count(void);
const AbiEntry* abi_v1_0_entry(size_t index);
size_t abi_v1_1_count(void);
const AbiEntry* abi_v1_1_entry(size_t index);
size_t abi_v1_2_count(void);
const AbiEntry* abi_v1_2_entry(size_t index);
size_t abi_v1_3_count(void);
const AbiEntry* abi_v1_3_entry(size_t index);
size_t abi_v1_4_count(void);
const AbiEntry* abi_v1_4_entry(size_t index);
size_t abi_current_count(void);
const AbiEntry* abi_current_entry(size_t index);
}

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#define NVJ_DUP _dup
#define NVJ_DUP2 _dup2
#define NVJ_CLOSE _close
#define NVJ_FILENO _fileno
#else
#include <sys/resource.h>
#include <unistd.h>
#define NVJ_DUP dup
#define NVJ_DUP2 dup2
#define NVJ_CLOSE close
#define NVJ_FILENO fileno
#endif

namespace {

using namespace nvj;
namespace fs = std::filesystem;

std::string gSelf;

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void pause(int milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

fs::path freshDir(const std::string& name) {
    const fs::path dir = fs::temp_directory_path() / ("nvj_plugin_test_" + name);
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

const char* libraryFileName() {
#ifdef _WIN32
    return "plugin.dll";
#else
    return "plugin.so";
#endif
}

std::string manifestText(const std::string& id, unsigned major, unsigned minor, const std::string& extra = std::string()) {
    return std::string("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"") + id + "\",\"name\":\"Test " + id + "\",\"pluginVersion\":\"1.0.0\",\"api\":{\"major\":" + std::to_string(major) + ",\"minor\":" + std::to_string(minor) + "}," + extra + "\"library\":{\"linux-x64\":\"plugin.so\",\"windows-x64\":\"plugin.dll\"}}";
}

void writeText(const fs::path& path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

fs::path installPlugin(const fs::path& dataDir, const std::string& folder, const std::string& library, const std::string& id, unsigned major = 1, unsigned minor = kPluginApiMinor, const std::string& extra = std::string()) {
    const fs::path dir = pluginsFolder(dataDir) / folder;
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::copy_file(library, dir / libraryFileName(), fs::copy_options::overwrite_existing, ec);
    writeText(dir / "plugin.json", manifestText(id, major, minor, extra));
    return dir;
}

void enablePlugins(const fs::path& dataDir, const std::vector<std::string>& ids) {
    PluginConfig config = readPluginConfig(dataDir);
    for (const std::string& id : ids) {
        config.setEnabled(id, true);
    }
    writePluginConfig(dataDir, config);
}

bool waitFor(PluginHost& host, const std::function<bool()>& done, double seconds) {
    const double end = now() + seconds;
    while (now() < end) {
        host.update();
        if (done()) {
            return true;
        }
        pause(2);
    }
    host.update();
    return done();
}

PluginState stateOf(const PluginHost& host, const std::string& id) {
    const PluginInfo* info = host.find(id);
    return info != nullptr ? info->state : PluginState::Incompatible;
}

std::string messageOf(const PluginHost& host, const std::string& id) {
    const PluginInfo* info = host.find(id);
    return info != nullptr ? info->message : std::string();
}

bool settled(const PluginHost& host, const std::string& id) {
    const PluginState state = stateOf(host, id);
    return state != PluginState::Loading && state != PluginState::NotEnabled;
}

struct LoadResult {
    PluginState state = PluginState::NotEnabled;
    std::string message;
};

LoadResult loadBroken(const std::string& name, const std::string& library, unsigned minor = kPluginApiMinor) {
    const fs::path dir = freshDir("load_" + name);
    installPlugin(dir, "broken", library, "broken", 1, minor);
    enablePlugins(dir, {"broken"});
    PluginHost host(dir);
    waitFor(host, [&]() { return settled(host, "broken"); }, 3.0);
    LoadResult result;
    result.state = stateOf(host, "broken");
    result.message = messageOf(host, "broken");
    return result;
}

struct StderrCapture {
    int saved = -1;
    std::FILE* file = nullptr;
    fs::path path;

    explicit StderrCapture(const fs::path& target) : path(target) {
        std::fflush(stderr);
        saved = NVJ_DUP(NVJ_FILENO(stderr));
        file = std::fopen(path.string().c_str(), "wb");
        if (file != nullptr) {
            NVJ_DUP2(NVJ_FILENO(file), NVJ_FILENO(stderr));
        }
    }

    std::string finish() {
        std::fflush(stderr);
        if (saved >= 0) {
            NVJ_DUP2(saved, NVJ_FILENO(stderr));
            NVJ_CLOSE(saved);
            saved = -1;
        }
        if (file != nullptr) {
            std::fclose(file);
            file = nullptr;
        }
        std::string text;
        readWholeFile(path, text);
        return text;
    }
};

size_t countLines(const std::string& text, const std::string& needle) {
    size_t count = 0;
    size_t position = 0;
    while ((position = text.find(needle, position)) != std::string::npos) {
        ++count;
        position += needle.size();
    }
    return count;
}

void testManifest() {
    const fs::path dir = freshDir("manifest");
    const fs::path base = pluginsFolder(dir);
    writeText(base / "good" / "plugin.json", manifestText("good", 1, 0));
    writeText(base / "good" / "plugin.so", "x");
    writeText(base / "good" / "plugin.dll", "x");
    writeText(base / "wrongmajor" / "plugin.json", manifestText("wrongmajor", 2, 0));
    writeText(base / "wrongmajor" / "plugin.so", "x");
    writeText(base / "wrongmajor" / "plugin.dll", "x");
    writeText(base / "newerminor" / "plugin.json", manifestText("newerminor", 1, kPluginApiMinor + 1));
    writeText(base / "newerminor" / "plugin.so", "x");
    writeText(base / "newerminor" / "plugin.dll", "x");
    writeText(base / "nolibrary" / "plugin.json", manifestText("nolibrary", 1, 0));
    writeText(base / "badid" / "plugin.json", manifestText("Bad Id", 1, 0));
    writeText(base / "notjson" / "plugin.json", "this is not json");
    writeText(base / "empty" / "readme.txt", "no manifest here");

    const std::vector<PluginEntry> entries = scanPlugins(base);
    CHECK(entries.size() == 6);
    auto find = [&](const std::string& folder) -> const PluginEntry* {
        for (const PluginEntry& entry : entries) {
            if (entry.directory.filename().string() == folder) {
                return &entry;
            }
        }
        return nullptr;
    };
    CHECK(find("good") != nullptr && find("good")->usable());
    CHECK(find("good") != nullptr && find("good")->manifest.id == "good");
    CHECK(find("good") != nullptr && find("good")->manifest.name == "Test good");
    CHECK(find("good") != nullptr && find("good")->manifest.version == "1.0.0");
    CHECK(find("wrongmajor") != nullptr && find("wrongmajor")->problem == PluginProblem::WrongMajor);
    CHECK(find("newerminor") != nullptr && find("newerminor")->problem == PluginProblem::NewerMinor);
    CHECK(find("nolibrary") != nullptr && find("nolibrary")->problem == PluginProblem::MissingLibrary);
    CHECK(find("badid") != nullptr && find("badid")->problem == PluginProblem::BadId);
    CHECK(find("notjson") != nullptr && find("notjson")->problem == PluginProblem::NotJson);
    CHECK(find("empty") == nullptr);

    const std::vector<PluginEntry> newerHost = scanPlugins(base, 1, kPluginApiMinor + 1);
    for (const PluginEntry& entry : newerHost) {
        if (entry.directory.filename() == "newerminor") {
            CHECK(entry.usable());
        }
        if (entry.directory.filename() == "wrongmajor") {
            CHECK(entry.problem == PluginProblem::WrongMajor);
        }
    }
    const std::vector<PluginEntry> olderPlugin = scanPlugins(base, 1, 0);
    CHECK(olderPlugin.size() == 6);

    PluginEntry slash = parseManifest("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"x\",\"name\":\"X\",\"api\":{\"major\":1,\"minor\":0},\"library\":{\"linux-x64\":\"../evil.so\",\"windows-x64\":\"..\\\\evil.dll\"}}", base / "x", 1, 0, "linux-x64");
    CHECK(slash.problem == PluginProblem::BadLibraryName);
    PluginEntry newer = parseManifest("{\"format\":\"nyrexvj-plugin\",\"version\":2,\"id\":\"x\",\"name\":\"X\"}", base / "x", 1, 0, "linux-x64");
    CHECK(newer.problem == PluginProblem::NewerFormat);
    PluginEntry otherSystem = parseManifest("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"x\",\"name\":\"X\",\"api\":{\"major\":1,\"minor\":0},\"library\":{\"macos-arm64\":\"x.dylib\"}}", base / "x", 1, 0, "linux-x64");
    CHECK(otherSystem.problem == PluginProblem::NoLibrary);
    const std::string bothSystems = "{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"x\",\"name\":\"X\",\"api\":{\"major\":1,\"minor\":0},\"library\":{\"linux-x64\":\"x.so\",\"macos-arm64\":\"x-mac.so\"}}";
    CHECK(parseManifest(bothSystems, base / "x", 1, 0, "macos-arm64").manifest.library == "x-mac.so");
    CHECK(parseManifest(bothSystems, base / "x", 1, 0, "macos-x64").manifest.library == "x.so");
    CHECK(parseManifest(bothSystems, base / "x", 1, 0, "windows-x64").problem == PluginProblem::NoLibrary);
    PluginEntry big = parseManifest(std::string(kMaxManifestBytes + 10, ' '), base / "x", 1, 0, "linux-x64");
    CHECK(big.problem == PluginProblem::TooLarge);

    CHECK(validPluginId("my-plugin_1.2"));
    CHECK(!validPluginId(""));
    CHECK(!validPluginId("-start"));
    CHECK(!validPluginId("Upper"));
    CHECK(!validPluginId("a/b"));
    CHECK(!validPluginId(std::string(kMaxPluginIdLength + 1, 'a')));

    std::string example;
    if (readWholeFile(NVJ_PLUGIN_EXAMPLE_MANIFEST, example)) {
        const PluginEntry shipped = parseManifest(example, fs::path(NVJ_PLUGIN_EXAMPLE_MANIFEST).parent_path(), 1, kPluginApiMinor, "linux-x64");
        CHECK(shipped.manifest.id == "nyrexvj-example");
        CHECK(shipped.manifest.apiMajor == 1 && shipped.manifest.apiMinor == kPluginApiMinor);
        CHECK(shipped.manifest.library == "nyrexvj_example.so");
    } else {
        CHECK(false);
    }
    std::string exampleSync;
    if (readWholeFile(NVJ_PLUGIN_EXAMPLE_SYNC_MANIFEST, exampleSync)) {
        const PluginEntry shipped = parseManifest(exampleSync, fs::path(NVJ_PLUGIN_EXAMPLE_SYNC_MANIFEST).parent_path(), 1, kPluginApiMinor, "linux-x64");
        CHECK(shipped.manifest.id == "nyrexvj-example-sync" && shipped.manifest.category == "sync.provider");
        CHECK(shipped.manifest.apiMajor == 1 && shipped.manifest.apiMinor == kPluginApiMinor);
        CHECK(shipped.manifest.library == "nyrexvj_example_sync.so");
        CHECK(shipped.problem == PluginProblem::MissingLibrary || shipped.usable());
    } else {
        CHECK(false);
    }
}

void testConfigAndSafeList() {
    PluginConfig config;
    config.setEnabled("a", true);
    config.setEnabled("b", true);
    config.setEnabled("a", true);
    config.setEnabled("c", false);
    CHECK(config.enabled.size() == 2);
    CHECK(config.isEnabled("a") && config.isEnabled("b") && !config.isEnabled("c"));
    config.setEnabled("a", false);
    CHECK(!config.isEnabled("a"));
    config.modulation[0] = "b/pulse";
    config.modulation[7] = "b/other";
    config.frames[3] = "b/plasma";
    config.parameters["b/pulse"] = {0.1f, 0.2f, 0.3f, 0.4f};
    const PluginConfig round = pluginConfigFromJson(pluginConfigToJson(config));
    CHECK(round.enabled == config.enabled);
    CHECK(round.modulation == config.modulation);
    CHECK(round.frames == config.frames);
    CHECK(round.parameters.size() == 1);
    CHECK(std::fabs(round.parametersFor("b/pulse")[2] - 0.3f) < 1.0e-6f);
    CHECK(std::fabs(round.parametersFor("missing/key")[0] - 0.5f) < 1.0e-6f);

    CHECK(pluginConfigFromJson("garbage").enabled.empty());
    CHECK(pluginConfigFromJson("{\"format\":\"other\",\"version\":1,\"enabled\":[\"a\"]}").enabled.empty());
    CHECK(pluginConfigFromJson("{\"format\":\"nyrexvj-plugin-settings\",\"version\":2,\"enabled\":[\"a\"]}").enabled.empty());
    const PluginConfig messy = pluginConfigFromJson("{\"format\":\"nyrexvj-plugin-settings\",\"version\":1,\"enabled\":[\"ok\",\"../bad\",5,\"Also Bad\"],\"modulation\":[\"a/b\",\"nope\",\"../x/y\"],\"frames\":[3],\"parameters\":{\"a/b\":[2.5,-1,\"x\",0.25],\"bad key\":[0.1]}}");
    CHECK(messy.enabled.size() == 1 && messy.enabled[0] == "ok");
    CHECK(messy.modulation[0] == "a/b" && messy.modulation[1].empty() && messy.modulation[2].empty());
    CHECK(messy.frames[0].empty());
    CHECK(messy.parameters.size() == 1);
    const std::array<float, kPluginParameters> clamped = messy.parametersFor("a/b");
    CHECK(clamped[0] == 1.0f && clamped[1] == 0.0f && std::fabs(clamped[2] - 0.5f) < 1.0e-6f && std::fabs(clamped[3] - 0.25f) < 1.0e-6f);

    std::string key = pluginSourceKey("plug", "src");
    std::string pluginId;
    std::string sourceId;
    CHECK(key == "plug/src");
    CHECK(splitPluginSourceKey(key, pluginId, sourceId) && pluginId == "plug" && sourceId == "src");
    CHECK(!splitPluginSourceKey("nosplit", pluginId, sourceId));
    CHECK(!splitPluginSourceKey("/src", pluginId, sourceId));
    CHECK(!splitPluginSourceKey("plug/", pluginId, sourceId));
    CHECK(!splitPluginSourceKey("Plug/src", pluginId, sourceId));

    const fs::path dir = freshDir("config");
    CHECK(readPluginConfig(dir).enabled.empty());
    CHECK(writePluginConfig(dir, config));
    CHECK(readPluginConfig(dir).enabled == config.enabled);
    CHECK(readPluginSafeList(dir).empty());
    CHECK(addToPluginSafeList(dir, {"one", "two", "Bad Id", "one"}, "test reason", 42));
    std::vector<PluginSafeEntry> safe = readPluginSafeList(dir);
    CHECK(safe.size() == 2);
    CHECK(inPluginSafeList(safe, "one") && inPluginSafeList(safe, "two") && !inPluginSafeList(safe, "three"));
    CHECK(safe.size() == 2 && safe[0].reason == "test reason" && safe[0].time == 42);
    CHECK(removeFromPluginSafeList(dir, "one"));
    safe = readPluginSafeList(dir);
    CHECK(safe.size() == 1 && safe[0].id == "two");
    CHECK(removeFromPluginSafeList(dir, "never-there"));
    CHECK(pluginSafeListFromJson("garbage").empty());
    CHECK(pluginSafeListFromJson("{\"format\":\"x\",\"disabled\":[{\"id\":\"a\"}]}").empty());
}

void testCrashMarkers() {
    const int first = crashMarkerAcquire("alpha");
    const int second = crashMarkerAcquire("beta");
    CHECK(first >= 0 && second >= 0 && first != second);
    CHECK(crashMarkerActive().empty());
    crashMarkerEnter(first);
    std::vector<std::string> active = crashMarkerActive();
    CHECK(active.size() == 1 && active[0] == "alpha");
    crashMarkerEnter(second);
    CHECK(crashMarkerActive().size() == 2);
    crashMarkerLeave(first);
    active = crashMarkerActive();
    CHECK(active.size() == 1 && active[0] == "beta");
    crashMarkerLeave(second);
    CHECK(crashMarkerActive().empty());
    crashMarkerEnter(-1);
    crashMarkerLeave(-1);
    crashMarkerEnter(kCrashMarkerSlots);
    crashMarkerRelease(-1);
    crashMarkerRelease(first);
    crashMarkerRelease(second);
    const int reused = crashMarkerAcquire(std::string(200, 'x'));
    CHECK(reused >= 0);
    crashMarkerEnter(reused);
    active = crashMarkerActive();
    CHECK(active.size() == 1 && active[0].size() == static_cast<size_t>(kCrashMarkerIdLength - 1));
    crashMarkerRelease(reused);
    CHECK(crashMarkerActive().empty());

    std::vector<int> slots;
    for (int i = 0; i < kCrashMarkerSlots + 4; ++i) {
        slots.push_back(crashMarkerAcquire("fill"));
    }
    const int taken = static_cast<int>(std::count_if(slots.begin(), slots.end(), [](int slot) { return slot >= 0; }));
    CHECK(taken == kCrashMarkerSlots);
    for (int slot : slots) {
        crashMarkerRelease(slot);
    }
    CHECK(crashMarkerAcquire("again") >= 0);
    for (int i = 0; i < kCrashMarkerSlots; ++i) {
        crashMarkerRelease(i);
    }

    const std::vector<std::string> ids = pluginsInCrashReport("NyrexVJ 1\nreason: x\nplugin: alpha\r\nplugin: beta \nplugin: alpha\nplugin: \nplugins: no\n");
    CHECK(ids.size() == 2 && ids[0] == "alpha" && ids[1] == "beta");
    CHECK(pluginsInCrashReport("").empty());
    CHECK(pluginsInCrashReport("no plugin lines\n").empty());
}

void testExamplePlugin() {
    const fs::path dir = freshDir("example");
    installPlugin(dir, "example", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
    PluginHost idle(dir);
    CHECK(idle.plugins().size() == 1);
    CHECK(stateOf(idle, "nyrexvj-example") == PluginState::NotEnabled);
    CHECK(idle.runningInstances() == 0 && !idle.loading());
    idle.update();
    pause(100);
    idle.update();
    CHECK(stateOf(idle, "nyrexvj-example") == PluginState::NotEnabled);

    enablePlugins(dir, {"nyrexvj-example"});
    PluginHost blocked(dir, false);
    pause(100);
    blocked.update();
    CHECK(stateOf(blocked, "nyrexvj-example") == PluginState::NotEnabled);
    CHECK(!blocked.allowLoading());
    blocked.setEnabled("nyrexvj-example", true);
    pause(100);
    blocked.update();
    CHECK(stateOf(blocked, "nyrexvj-example") == PluginState::NotEnabled);

    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 3.0));
    const PluginInfo* info = host.find("nyrexvj-example");
    CHECK(info != nullptr);
    if (info == nullptr) {
        return;
    }
    CHECK(info->sources.size() == 2);
    if (info->sources.size() == 2) {
        CHECK(info->sources[0].id == "pulse" && info->sources[0].kind == kPluginSourceKindModulation && info->sources[0].parameterCount == 2);
        CHECK(info->sources[0].key == "nyrexvj-example/pulse");
        CHECK(info->sources[0].parameterNames[0] == "Rate" && info->sources[0].parameterNames[1] == "Kick mix");
        CHECK(info->sources[1].id == "plasma" && info->sources[1].kind == kPluginSourceKindFrame && info->sources[1].parameterCount == 3);
    }
    CHECK(host.findSource("nyrexvj-example/pulse") != nullptr);
    CHECK(host.findSource("nyrexvj-example/missing") == nullptr);
    CHECK(host.findSource("garbage") == nullptr);

    const std::string pulse = "nyrexvj-example/pulse";
    CHECK(host.modulation(0) == 0.0f);
    host.assignModulation(0, pulse);
    host.setParameter(pulse, 0, 0.8f);
    host.setParameter(pulse, 1, 0.0f);
    float low = 2.0f;
    float high = -1.0f;
    const double window = nvj_test::timersCalm() ? 0.6 : 2.5;
    const double start = now();
    while (now() - start < window) {
        host.update();
        const float value = host.modulation(0);
        if (now() - start > 0.15) {
            low = std::min(low, value);
            high = std::max(high, value);
        }
        pause(3);
    }
    CHECK(low >= 0.0f && high <= 1.0f);
    CHECK(high - low > 0.3f);
    PluginRunStats stats = host.modulationStats(0);
    CHECK(stats.running && !stats.failed);
    CHECK(stats.calls > 5);
    CHECK(stats.maxCallMs < kPluginModulationBudget * 1000.0);
    CHECK(host.runningInstances() == 1);

    host.setParameter(pulse, 1, 1.0f);
    PluginHostSnapshot snapshot;
    snapshot.kick = 0.8f;
    host.publish(snapshot);
    pause(150);
    for (int i = 0; i < 5; ++i) {
        host.update();
        CHECK(std::fabs(host.modulation(0) - 0.8f) < 0.01f);
        pause(20);
    }
    snapshot.kick = 0.1f;
    host.publish(snapshot);
    pause(150);
    CHECK(std::fabs(host.modulation(0) - 0.1f) < 0.01f);

    host.setParameter(pulse, 5, 0.5f);
    host.setParameter(pulse, -1, 0.5f);
    host.setParameter(pulse, 0, std::nanf(""));
    host.assignModulation(99, pulse);
    host.assignModulation(-1, pulse);
    CHECK(host.modulation(99) == 0.0f && host.modulation(-1) == 0.0f);
    CHECK(host.modulation(5) == 0.0f);

    std::string error;
    CHECK(host.openFrameSource("nyrexvj-example/pulse", error) == nullptr && !error.empty());
    CHECK(host.openFrameSource("nyrexvj-example/missing", error) == nullptr);
    CHECK(host.openFrameSource("", error) == nullptr);
    CHECK(host.openFrameSource("nobody/plasma", error) == nullptr);

    std::unique_ptr<LiveSource> source = host.openFrameSource("nyrexvj-example/plasma", error);
    CHECK(source != nullptr);
    if (!source) {
        return;
    }
    LiveFrame first;
    const double wait = now() + 3.0;
    bool got = false;
    while (now() < wait && !got) {
        host.update();
        got = source->take(first);
        pause(5);
    }
    CHECK(got);
    CHECK(first.format == LiveFormat::Rgba && first.width == kPluginFrameWidth && first.height == kPluginFrameHeight);
    CHECK(first.stride == kPluginFrameWidth * 4);
    CHECK(first.data.size() == static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4);
    if (first.data.size() == static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4) {
        bool opaque = true;
        bool varied = false;
        for (size_t i = 3; i < first.data.size(); i += 4 * 997) {
            opaque = opaque && first.data[i] == 255;
        }
        for (size_t i = 0; i < first.data.size() - 4; i += 4 * 1013) {
            varied = varied || first.data[i] != first.data[0] || first.data[i + 1] != first.data[1];
        }
        CHECK(opaque);
        CHECK(varied);
    }
    LiveFrame second;
    got = false;
    const double again = now() + 3.0;
    while (now() < again && !got) {
        host.update();
        got = source->take(second);
        pause(5);
    }
    CHECK(got && second.id > first.id);
    LiveStatus status = source->status();
    CHECK(status.state == LiveState::Live);
    CHECK(status.frames >= 2);
    const double settle = now() + 4.0;
    while (now() < settle && source->status().frames < 12) {
        host.update();
        pause(10);
    }
    status = source->status();
    CHECK(status.frames >= 12);
    CHECK(status.fps > 5.0 && status.fps < 60.0);
    CHECK(status.width == kPluginFrameWidth && status.height == kPluginFrameHeight);
    CHECK(contains(status.source, "Test nyrexvj-example") && contains(status.source, "Plasma"));
    CHECK(source->running());
    source->stop();
    CHECK(!source->running());
    source.reset();
    host.assignModulation(0, "");
    CHECK(host.modulation(0) == 0.0f);
    pause(100);
    host.update();
    CHECK(host.runningInstances() == 0);

    host.assignModulation(1, pulse);
    host.modulation(1);
    CHECK(waitFor(host, [&]() { return host.runningInstances() == 1; }, 1.0));
    const double idleStart = now();
    CHECK(waitFor(host, [&]() { return host.runningInstances() == 0; }, kPluginIdleSeconds + 2.0));
    CHECK(now() - idleStart > kPluginIdleSeconds - 0.3);
    host.modulation(1);
    CHECK(waitFor(host, [&]() { return host.runningInstances() == 1; }, 1.0));

    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
    CHECK(host.abandonedInstances() == 0);
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded);

    host.setEnabled("nyrexvj-example", false);
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::NotEnabled);
    CHECK(!readPluginConfig(dir).isEnabled("nyrexvj-example"));
    host.setEnabled("nyrexvj-example", true);
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 3.0));
    CHECK(readPluginConfig(dir).isEnabled("nyrexvj-example"));
    CHECK(readPluginConfig(dir).modulation[1] == pulse);
}


void setEnv(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value);
    SetEnvironmentVariableA(name, value[0] != '\0' ? value : nullptr);
#else
    setenv(name, value, 1);
#endif
}

struct EnvGuard {
    std::string name;

    EnvGuard(const char* variable, const char* value) : name(variable) { setEnv(variable, value); }
    ~EnvGuard() { setEnv(name.c_str(), ""); }
};

const char* kProbeNames[8] = {"entries", "overlap", "destroys", "live", "cap_known", "cap_unknown", "limit", "fail_text"};

void assignProbeSlots(PluginHost& host) {
    for (int i = 0; i < 8; ++i) {
        host.assignModulation(i, std::string("probe/") + kProbeNames[i]);
    }
}

bool probeIs(PluginHost& host, int slot, float expected, double seconds = 2.0) {
    return waitFor(host, [&]() { return std::fabs(host.modulation(slot) - expected) < 0.001f; }, seconds);
}

std::string manifestWith(const std::string& id, unsigned major, unsigned minor, const std::string& requiresJson) {
    return std::string("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"") + id + "\",\"name\":\"Test " + id + "\",\"api\":{\"major\":" + std::to_string(major) + ",\"minor\":" + std::to_string(minor) + "}," + (requiresJson.empty() ? std::string() : "\"requires\":" + requiresJson + ",") + "\"library\":{\"linux-x64\":\"plugin.so\",\"windows-x64\":\"plugin.dll\"}}";
}

fs::path dummyPluginFolder(const std::string& name) {
    const fs::path dir = freshDir(name);
    writeText(dir / "plugin.so", "x");
    writeText(dir / "plugin.dll", "x");
    return dir;
}

void testAbiLayout() {
    std::map<std::string, AbiEntry> before;
    std::map<std::string, AbiEntry> after;
    for (size_t i = 0; i < abi_v1_0_count(); ++i) {
        const AbiEntry* entry = abi_v1_0_entry(i);
        before[entry->name] = *entry;
    }
    for (size_t i = 0; i < abi_current_count(); ++i) {
        const AbiEntry* entry = abi_current_entry(i);
        after[entry->name] = *entry;
    }
    CHECK(before.size() > 50);
    std::map<std::string, AbiEntry> middle;
    for (size_t i = 0; i < abi_v1_1_count(); ++i) {
        const AbiEntry* entry = abi_v1_1_entry(i);
        middle[entry->name] = *entry;
    }
    CHECK(middle.size() > before.size());
    for (const auto& item : middle) {
        const auto found = after.find(item.first);
        CHECK(found != after.end());
        if (found == after.end()) {
            continue;
        }
        if (item.first == "NvjPlugin sizeof") {
            CHECK(found->second.offset > item.second.offset);
            continue;
        }
        CHECK(found->second.offset == item.second.offset);
        CHECK(found->second.size == item.second.size);
    }
    std::map<std::string, AbiEntry> frozen;
    for (size_t i = 0; i < abi_v1_2_count(); ++i) {
        const AbiEntry* entry = abi_v1_2_entry(i);
        frozen[entry->name] = *entry;
    }
    CHECK(frozen.size() > middle.size());
    for (const auto& item : frozen) {
        const auto found = after.find(item.first);
        CHECK(found != after.end());
        if (found == after.end()) {
            continue;
        }
        if (item.first == "NvjPlugin sizeof") {
            CHECK(found->second.offset >= item.second.offset);
            continue;
        }
        CHECK(found->second.offset == item.second.offset);
        CHECK(found->second.size == item.second.size);
    }
    std::map<std::string, AbiEntry> released;
    for (size_t i = 0; i < abi_v1_3_count(); ++i) {
        const AbiEntry* entry = abi_v1_3_entry(i);
        released[entry->name] = *entry;
    }
    CHECK(released.size() > frozen.size());
    for (const auto& item : frozen) {
        const auto found = released.find(item.first);
        CHECK(found != released.end());
        if (found == released.end()) {
            continue;
        }
        if (item.first == "NvjPlugin sizeof") {
            CHECK(found->second.offset > item.second.offset);
            continue;
        }
        CHECK(found->second.offset == item.second.offset);
        CHECK(found->second.size == item.second.size);
    }
    for (const auto& item : released) {
        const auto found = after.find(item.first);
        CHECK(found != after.end());
        if (found == after.end()) {
            continue;
        }
        if (item.first.size() > 7 && item.first.compare(item.first.size() - 7, 7, " sizeof") == 0) {
            CHECK(found->second.offset >= item.second.offset);
        } else {
            CHECK(found->second.offset == item.second.offset);
            CHECK(found->second.size == item.second.size);
        }
    }
    CHECK(released.size() < after.size());
    std::map<std::string, AbiEntry> gpu;
    for (size_t i = 0; i < abi_v1_4_count(); ++i) {
        const AbiEntry* entry = abi_v1_4_entry(i);
        gpu[entry->name] = *entry;
    }
    CHECK(gpu.size() > released.size());
    for (const auto& item : released) {
        const auto found = gpu.find(item.first);
        CHECK(found != gpu.end());
        if (found == gpu.end()) {
            continue;
        }
        if (item.first == "NvjPlugin sizeof") {
            CHECK(found->second.offset > item.second.offset);
            continue;
        }
        CHECK(found->second.offset == item.second.offset);
        CHECK(found->second.size == item.second.size);
    }
    for (const auto& item : gpu) {
        const auto found = after.find(item.first);
        CHECK(found != after.end());
        if (found != after.end()) {
            CHECK(found->second.offset == item.second.offset);
            CHECK(found->second.size == item.second.size);
        }
    }
    if (kPluginApiMinor == 4) {
        CHECK(gpu.size() == after.size());
    } else {
        CHECK(gpu.size() <= after.size());
    }
    if (sizeof(void*) == 8) {
        CHECK(released["NvjPlugin sizeof"].offset == 120);
        CHECK(released["NvjPlugin.process_frame"].offset == 112);
        CHECK(released["NvjEffectFrame sizeof"].offset == 56);
        CHECK(released["NvjHost sizeof"].offset == 80);
        CHECK(frozen["NvjPlugin sizeof"].offset == 112);
        CHECK(frozen["NvjPlugin.sync_update"].offset == 104);
        CHECK(frozen["NvjHost sizeof"].offset == 80);
        CHECK(frozen["NvjSyncState sizeof"].offset == 56);
        CHECK(frozen["NvjSyncRequest sizeof"].offset == 56);
        CHECK(frozen["NvjParameterInfo sizeof"].offset == 152);
        CHECK(frozen["NvjValue sizeof"].offset == 80);
    }
    for (const auto& item : before) {
        const auto found = after.find(item.first);
        CHECK(found != after.end());
        if (found == after.end()) {
            continue;
        }
        if (item.first == "NvjHost sizeof" || item.first == "NvjPlugin sizeof") {
            CHECK(found->second.offset > item.second.offset);
            continue;
        }
        CHECK(found->second.offset == item.second.offset);
        CHECK(found->second.size == item.second.size);
    }
    if (sizeof(void*) == 8) {
        CHECK(before["NvjHost sizeof"].offset == 56);
        CHECK(after["NvjHost sizeof"].offset == 80);
        CHECK(after["NvjHost.get_parameter"].offset == 48);
        CHECK(after["NvjHost.has_capability"].offset == 56);
        CHECK(after["NvjHost.get_limits"].offset == 64);
        CHECK(after["NvjHost.set_error"].offset == 72);
        CHECK(after["NvjPlugin sizeof"].offset == 128);
        CHECK(after["NvjPlugin.describe_gpu_effect"].offset == 120);
        CHECK(after["NvjGpuEffect sizeof"].offset == 8 + 4 * 24);
        CHECK(after["NvjGpuPass.fragment"].offset == 8);
        CHECK(before["NvjPlugin sizeof"].offset == 88);
        CHECK(after["NvjPlugin.process_frame"].offset == 112);
        CHECK(after["NvjEffectFrame sizeof"].offset == 56);
        CHECK(after["NvjEffectFrame.width"].offset == 4);
        CHECK(after["NvjEffectFrame.pixel_format"].offset == 16);
        CHECK(after["NvjEffectFrame.time"].offset == 24);
        CHECK(after["NvjEffectFrame.input"].offset == 40);
        CHECK(after["NvjEffectFrame.output"].offset == 48);
        CHECK(after["const NVJ_SOURCE_EFFECT_VIDEO"].offset == 4);
        CHECK(after["const NVJ_PIXEL_RGBA8_STRAIGHT"].offset == 1);
        CHECK(after["NvjPlugin.get_parameter_info"].offset == 88);
        CHECK(after["NvjPlugin.set_parameter"].offset == 96);
        CHECK(after["NvjPlugin.sync_update"].offset == 104);
        CHECK(after["NvjPlugin.source_count"].offset == 40);
        CHECK(after["NvjPlugin.get_source"].offset == 48);
        CHECK(after["NvjPlugin.frame"].offset == 80);
        CHECK(after["NvjSourceInfo sizeof"].offset == 64);
        CHECK(after["NvjSourceInfo.parameter_names"].offset == 32);
        CHECK(after["NvjImage sizeof"].offset == 24);
        CHECK(after["NvjImage.data"].offset == 16);
        CHECK(after["NvjAudio sizeof"].offset == 24);
        CHECK(after["NvjBeat sizeof"].offset == 24);
        CHECK(after["NvjLimits sizeof"].offset == 56);
    }
    CHECK(sizeof(NvjHost) == after["NvjHost sizeof"].offset);
    CHECK(sizeof(NvjLimits) == after["NvjLimits sizeof"].offset);
    CHECK(kPluginApiMajor == NYREXVJ_PLUGIN_API_MAJOR);
    CHECK(kPluginApiMinor == NYREXVJ_PLUGIN_API_MINOR);
    CHECK(static_cast<unsigned>(kPluginParameters) == NYREXVJ_PLUGIN_MAX_PARAMETERS);
    CHECK(kPluginFrameWidth <= static_cast<int>(NYREXVJ_PLUGIN_MAX_WIDTH) && kPluginFrameHeight <= static_cast<int>(NYREXVJ_PLUGIN_MAX_HEIGHT));
    CHECK(kPluginSourceKindModulation == NVJ_SOURCE_MODULATION && kPluginSourceKindFrame == NVJ_SOURCE_FRAME);
    CHECK(NVJ_OK == 0 && NVJ_FAILED == 1);
}

void testCapabilityList() {
    const std::vector<std::string>& list = pluginHostCapabilities();
    CHECK(list.size() == 15);
    CHECK(pluginHostHasCapability("effect.video") && pluginHostHasCapability("frame.process"));
    CHECK(std::string(NYREXVJ_CAP_EFFECT_VIDEO) == "effect.video" && std::string(NYREXVJ_CAP_FRAME_PROCESS) == "frame.process");
    for (const std::string& name : list) {
        CHECK(validCapabilityName(name));
        CHECK(pluginHostHasCapability(name));
    }
    CHECK(!pluginHostHasCapability("isolation.process"));
    CHECK(!pluginHostHasCapability("vendor.future"));
    CHECK(!pluginHostHasCapability(""));
    CHECK(!pluginHostHasCapability("HOST.LOG"));
    CHECK(validCapabilityName("a") && validCapabilityName("host.log") && validCapabilityName("a-b_c.d"));
    CHECK(!validCapabilityName("") && !validCapabilityName(".a") && !validCapabilityName("a.") && !validCapabilityName("-a") && !validCapabilityName("a b") && !validCapabilityName("A") && !validCapabilityName("a/b"));
    CHECK(!validCapabilityName(std::string(kMaxCapabilityLength + 1, 'a')));
    CHECK(validCapabilityName(std::string(kMaxCapabilityLength, 'a')));
}

void testRequires() {
    const fs::path dir = dummyPluginFolder("requires");
    const auto parse = [&](const std::string& requiresJson) {
        return parseManifest(manifestWith("req", 1, kPluginApiMinor, requiresJson), dir, 1, kPluginApiMinor, "linux-x64");
    };
    PluginEntry none = parse("");
    CHECK(none.usable() && none.manifest.requiredCapabilities.empty());
    PluginEntry empty = parse("[]");
    CHECK(empty.usable() && empty.manifest.requiredCapabilities.empty());
    PluginEntry known = parse("[\"host.audio\",\"source.frame\",\"host.audio\"]");
    CHECK(known.usable());
    CHECK(known.manifest.requiredCapabilities.size() == 2);
    PluginEntry future = parse("[\"host.audio\",\"vendor.future\",\"vendor.other\"]");
    CHECK(future.problem == PluginProblem::MissingCapability);
    CHECK(contains(future.detail, "vendor.future") && contains(future.detail, "vendor.other") && !contains(future.detail, "host.audio"));
    CHECK(parse("\"host.audio\"").problem == PluginProblem::BadRequires);
    CHECK(parse("{\"a\":1}").problem == PluginProblem::BadRequires);
    CHECK(parse("[5]").problem == PluginProblem::BadRequires);
    CHECK(parse("[null]").problem == PluginProblem::BadRequires);
    CHECK(parse("[\"\"]").problem == PluginProblem::BadRequires);
    CHECK(parse("[\"Host.Audio\"]").problem == PluginProblem::BadRequires);
    CHECK(parse("[\"a b\"]").problem == PluginProblem::BadRequires);
    CHECK(parse("[\"" + std::string(kMaxCapabilityLength + 1, 'a') + "\"]").problem == PluginProblem::BadRequires);
    std::string many = "[";
    for (size_t i = 0; i < kMaxPluginRequires + 1; ++i) {
        many += std::string(i == 0 ? "" : ",") + "\"host.log\"";
    }
    CHECK(parse(many + "]").problem == PluginProblem::BadRequires);
    std::string limit = "[";
    for (size_t i = 0; i < kMaxPluginRequires; ++i) {
        limit += std::string(i == 0 ? "" : ",") + "\"host.log\"";
    }
    CHECK(parse(limit + "]").usable());
    CHECK(std::string(pluginProblemName(PluginProblem::MissingCapability)).size() > 10);
    CHECK(std::string(pluginProblemName(PluginProblem::BadRequires)).size() > 10);

    const fs::path data = freshDir("requires_host");
    const fs::path folder = pluginsFolder(data) / "future";
    fs::create_directories(folder);
    fs::copy_file(NVJ_PLUGIN_CRASHLOAD, folder / libraryFileName(), fs::copy_options::overwrite_existing);
    writeText(folder / "plugin.json", manifestWith("future", 1, kPluginApiMinor, "[\"vendor.future\"]"));
    enablePlugins(data, {"future"});
    PluginHost host(data);
    pause(150);
    host.update();
    CHECK(stateOf(host, "future") == PluginState::Incompatible);
    CHECK(host.find("future")->errorKind == PluginErrorKind::Incompatible);
    CHECK(contains(messageOf(host, "future"), "vendor.future"));
    host.setEnabled("future", true);
    pause(100);
    host.update();
    CHECK(stateOf(host, "future") == PluginState::Incompatible);
    CHECK(!host.loading());
    CHECK(pluginThreadsAlive() == 0);
}

void testVersionMatrix() {
    const fs::path dir = dummyPluginFolder("matrix");
    const unsigned hosts[][2] = {{1, 0}, {1, 1}, {1, 2}, {2, 0}};
    const unsigned plugins[][2] = {{0, 0}, {1, 0}, {1, 1}, {1, 2}, {1, 65535}, {2, 0}, {2, 1}, {3, 0}};
    int usable = 0;
    int total = 0;
    for (const auto& host : hosts) {
        for (const auto& plugin : plugins) {
            const PluginEntry entry = parseManifest(manifestWith("matrix", plugin[0], plugin[1], ""), dir, host[0], host[1], "linux-x64");
            PluginProblem expected = PluginProblem::None;
            if (plugin[0] == 0) {
                expected = PluginProblem::BadApi;
            } else if (plugin[0] != host[0]) {
                expected = PluginProblem::WrongMajor;
            } else if (plugin[1] > host[1]) {
                expected = PluginProblem::NewerMinor;
            }
            CHECK(entry.problem == expected);
            ++total;
            usable += entry.usable() ? 1 : 0;
        }
    }
    CHECK(total == 32);
    CHECK(usable == 7);
    CHECK(parseManifest(manifestWith("matrix", 1, 70000, ""), dir, 1, 1, "linux-x64").problem == PluginProblem::BadApi);
    CHECK(parseManifest("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"m\",\"name\":\"M\",\"api\":{\"major\":1,\"minor\":-1},\"library\":{\"linux-x64\":\"plugin.so\"}}", dir, 1, 1, "linux-x64").problem == PluginProblem::BadApi);
    CHECK(parseManifest("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"m\",\"name\":\"M\",\"api\":{\"major\":1.5,\"minor\":0},\"library\":{\"linux-x64\":\"plugin.so\"}}", dir, 1, 1, "linux-x64").problem == PluginProblem::BadApi);
}

void testLibraryAndManifestMustAgree() {
    const fs::path dir = freshDir("agree");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe", 1, 0);
    enablePlugins(dir, {"probe"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return settled(host, "probe"); }, 3.0));
    CHECK(stateOf(host, "probe") == PluginState::Failed);
    CHECK(host.find("probe")->errorKind == PluginErrorKind::Incompatible);
    CHECK(contains(messageOf(host, "probe"), "plugin.json says 1.0"));
}

void testLegacyPlugin() {
    const fs::path dir = freshDir("legacy");
    installPlugin(dir, "legacy", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
    enablePlugins(dir, {"nyrexvj-legacy"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; }, 3.0));
    const PluginInfo* info = host.find("nyrexvj-legacy");
    CHECK(info != nullptr && info->entry.manifest.apiMinor == 0 && info->sources.size() == 2);
    CHECK(host.findSource("nyrexvj-legacy/level") != nullptr && host.findSource("nyrexvj-legacy/tone") != nullptr);
    host.assignModulation(0, "nyrexvj-legacy/level");
    host.setParameter("nyrexvj-legacy/level", 0, 1.0f);
    PluginHostSnapshot snapshot;
    snapshot.level = 0.5f;
    host.publish(snapshot);
    CHECK(waitFor(host, [&]() { return std::fabs(host.modulation(0) - 0.75f) < 0.001f; }, 2.0));
    host.setParameter("nyrexvj-legacy/level", 0, 0.0f);
    CHECK(waitFor(host, [&]() { return std::fabs(host.modulation(0) - 0.25f) < 0.001f; }, 2.0));
    host.setParameter("nyrexvj-legacy/tone", 0, 1.0f);
    std::string error;
    std::unique_ptr<LiveSource> source = host.openFrameSource("nyrexvj-legacy/tone", error);
    CHECK(source != nullptr);
    if (source != nullptr) {
        LiveFrame frame;
        bool got = false;
        const double end = now() + 3.0;
        while (now() < end && !got) {
            host.update();
            got = source->take(frame);
            pause(5);
        }
        CHECK(got && frame.width == kPluginFrameWidth && frame.height == kPluginFrameHeight);
        CHECK(got && frame.data.size() == static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4);
        CHECK(got && frame.data[0] == 255 && frame.data[3] == 255);
        source->stop();
    }
    CHECK(host.runnerStats("nyrexvj-legacy/tone").calls > 0);
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
    CHECK(host.abandonedInstances() == 0);
}

void testCapabilityQueries() {
    const fs::path dir = freshDir("capabilities");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"probe"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    assignProbeSlots(host);
    CHECK(probeIs(host, 4, 1.0f));
    CHECK(probeIs(host, 5, 0.0f));
    CHECK(probeIs(host, 6, static_cast<float>(kPluginFrameWidth) / 4096.0f));
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testPluginErrorText() {
    const fs::path dir = freshDir("errortext");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"probe"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    assignProbeSlots(host);
    CHECK(waitFor(host, [&]() { host.modulation(7); return stateOf(host, "probe") == PluginState::Failed; }, 3.0));
    CHECK(host.find("probe")->errorKind == PluginErrorKind::CallFailed);
    CHECK(contains(messageOf(host, "probe"), "modulation returned an error"));
    CHECK(contains(messageOf(host, "probe"), "the plugin says: the probe refuses to go on"));
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testPluginErrorTextLimits() {
    const fs::path dir = freshDir("errortext_long");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"probe"});
    EnvGuard guard("NVJ_PROBE_LONG_TEXT", "1");
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    assignProbeSlots(host);
    CHECK(waitFor(host, [&]() { host.modulation(7); return stateOf(host, "probe") == PluginState::Failed; }, 3.0));
    const std::string message = messageOf(host, "probe");
    const std::string marker = "(the plugin says: ";
    const size_t begin = message.find(marker);
    CHECK(begin != std::string::npos);
    if (begin != std::string::npos) {
        const size_t from = begin + marker.size();
        const size_t end = message.rfind(')');
        CHECK(end != std::string::npos && end > from);
        const std::string said = end != std::string::npos && end > from ? message.substr(from, end - from) : std::string();
        CHECK(said.size() == kPluginMaxErrorText);
        CHECK(said.compare(0, 5, "abcde") == 0);
    }
    bool control = false;
    for (const char c : message) {
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) == 0x7f) {
            control = true;
        }
    }
    CHECK(!control);
    CHECK(message.size() < kPluginMaxErrorText + 200);
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

struct BrokenCase {
    const char* name;
    const char* library;
    PluginErrorKind kind;
    const char* message;
    unsigned minor = kPluginApiMinor;
};

void testTableGuardsAndErrorKinds() {
    const BrokenCase cases[] = {
        {"tableoverflow", NVJ_PLUGIN_TABLEOVERFLOW, PluginErrorKind::Guard, "wrote behind the plugin table"},
        {"tablesize", NVJ_PLUGIN_TABLESIZE, PluginErrorKind::Guard, "reports a table of"},
        {"sourceoverflow", NVJ_PLUGIN_SOURCEOVERFLOW, PluginErrorKind::Guard, "wrote behind the source description"},
        {"entrytext", NVJ_PLUGIN_ENTRYTEXT, PluginErrorKind::Load, "the plugin says: no license file found"},
        {"entryfail", NVJ_PLUGIN_ENTRYFAIL, PluginErrorKind::Load, "entry function returned an error"},
        {"noentry", NVJ_PLUGIN_NOENTRY, PluginErrorKind::Load, "no nyrexvj_plugin_entry"},
        {"mismatch", NVJ_PLUGIN_MISMATCH, PluginErrorKind::Incompatible, "reports API 2.0"},
        {"idmismatch", NVJ_PLUGIN_IDMISMATCH, PluginErrorKind::Incompatible, "id differs"},
        {"duplicate", NVJ_PLUGIN_DUPLICATE, PluginErrorKind::Load, "two sources"},
        {"toomany", NVJ_PLUGIN_TOOMANY, PluginErrorKind::Load, "9 sources", 1},
    };
    for (const BrokenCase& item : cases) {
        const fs::path dir = freshDir(std::string("guard_") + item.name);
        installPlugin(dir, "broken", item.library, "broken", 1, item.minor);
        enablePlugins(dir, {"broken"});
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        const PluginInfo* info = host.find("broken");
        CHECK(info != nullptr && info->errorKind == item.kind);
        CHECK(contains(messageOf(host, "broken"), item.message));
        CHECK(host.waitForThreads(3.0) == 0);
    }
}

void testRuntimeErrorKinds() {
    struct RuntimeCase {
        const char* name;
        const char* library;
        PluginErrorKind kind;
        bool frame;
    };
    const RuntimeCase cases[] = {
        {"slow", NVJ_PLUGIN_SLOW, PluginErrorKind::Timeout, false},
        {"fail", NVJ_PLUGIN_FAIL, PluginErrorKind::CallFailed, false},
        {"errortext", NVJ_PLUGIN_ERRORTEXT, PluginErrorKind::CallFailed, false},
        {"overflow", NVJ_PLUGIN_OVERFLOW, PluginErrorKind::Guard, true},
        {"imagechanged", NVJ_PLUGIN_IMAGECHANGED, PluginErrorKind::BadOutput, true},
        {"slowframe", NVJ_PLUGIN_SLOWFRAME, PluginErrorKind::Timeout, true},
    };
    for (const RuntimeCase& item : cases) {
        const fs::path dir = freshDir(std::string("kind_") + item.name);
        installPlugin(dir, "broken", item.library, "broken");
        enablePlugins(dir, {"broken"});
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        std::unique_ptr<LiveSource> source;
        if (item.frame) {
            std::string error;
            source = host.openFrameSource("broken/img", error);
            CHECK(source != nullptr);
        } else {
            host.assignModulation(0, "broken/mod");
        }
        CHECK(waitFor(host, [&]() {
            if (!item.frame) {
                host.modulation(0);
            }
            return stateOf(host, "broken") == PluginState::Failed;
        }, 4.0));
        const PluginInfo* info = host.find("broken");
        CHECK(info != nullptr && info->errorKind == item.kind);
        if (std::string(item.name) == "errortext") {
            CHECK(contains(messageOf(host, "broken"), "the plugin says: the device was unplugged"));
        }
        source.reset();
        host.stopAll();
        CHECK(host.waitForThreads(4.0) == 0);
    }
    CHECK(std::string(pluginErrorKindName(PluginErrorKind::Timeout)) == "time budget");
    CHECK(std::string(pluginErrorKindName(PluginErrorKind::None)) == "none");
}

void testEntryOncePerProcess() {
    const fs::path dir = freshDir("entry_once");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"probe"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    assignProbeSlots(host);
    CHECK(probeIs(host, 0, 1.0f / 16.0f));
    for (int cycle = 0; cycle < 25; ++cycle) {
        host.modulation(3);
        host.setEnabled("probe", false);
        CHECK(stateOf(host, "probe") == PluginState::NotEnabled);
        host.setEnabled("probe", true);
        CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
        CHECK(host.find("probe")->sources.size() == 8);
    }
    CHECK(probeIs(host, 0, 1.0f / 16.0f));
    CHECK(probeIs(host, 1, 0.0f));
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
    CHECK(host.liveInstancesOf("probe") == 0);
    CHECK(host.abandonedInstances() == 0);
    CHECK(readPluginConfig(dir).isEnabled("probe"));
}

void testDisableWhileLoading() {
    const fs::path dir = freshDir("disable_loading");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    EnvGuard slow("NVJ_PROBE_LOAD_MS", "300");
    PluginHost host(dir);
    host.setEnabled("probe", true);
    CHECK(stateOf(host, "probe") == PluginState::Loading);
    pause(50);
    host.setEnabled("probe", false);
    CHECK(stateOf(host, "probe") == PluginState::NotEnabled);
    CHECK(waitFor(host, [&]() { return !host.loading(); }, 3.0));
    pause(100);
    host.update();
    CHECK(stateOf(host, "probe") == PluginState::NotEnabled);
    CHECK(!readPluginConfig(dir).isEnabled("probe"));
    assignProbeSlots(host);
    CHECK(host.modulation(0) == 0.0f);
    CHECK(host.runningInstances() == 0);

    host.setEnabled("probe", true);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    EnvGuard fast("NVJ_PROBE_LOAD_MS", "0");
    CHECK(probeIs(host, 0, 1.0f / 16.0f));
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testEnableTwiceWhileLoading() {
    const fs::path dir = freshDir("enable_twice");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    EnvGuard slow("NVJ_PROBE_LOAD_MS", "250");
    PluginHost host(dir);
    host.setEnabled("probe", true);
    host.setEnabled("probe", true);
    host.setEnabled("probe", false);
    host.setEnabled("probe", true);
    CHECK(stateOf(host, "probe") == PluginState::Loading);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    EnvGuard fast("NVJ_PROBE_LOAD_MS", "0");
    assignProbeSlots(host);
    CHECK(probeIs(host, 0, 1.0f / 16.0f));
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testReenableWaitsForOldInstances() {
    const fs::path dir = freshDir("reenable_destroy");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"probe"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    assignProbeSlots(host);
    host.modulation(3);
    CHECK(waitFor(host, [&]() { return host.runningInstances() == 1; }, 2.0));
    EnvGuard slow("NVJ_PROBE_DESTROY_MS", "300");
    const double begin = now();
    host.setEnabled("probe", false);
    host.setEnabled("probe", true);
    CHECK(stateOf(host, "probe") == PluginState::Loading);
    CHECK(waitFor(host, [&]() { return stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    CHECK(now() - begin > 0.25);
    EnvGuard fast("NVJ_PROBE_DESTROY_MS", "0");
    CHECK(probeIs(host, 1, 0.0f));
    CHECK(probeIs(host, 0, 1.0f / 16.0f));

    host.modulation(3);
    host.setEnabled("probe", false);
    host.setEnabled("probe", true);
    host.setEnabled("probe", false);
    CHECK(stateOf(host, "probe") == PluginState::NotEnabled);
    pause(400);
    host.update();
    CHECK(stateOf(host, "probe") == PluginState::NotEnabled);
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testFailedStaysFailed() {
    const fs::path dir = freshDir("failed_stays");
    installPlugin(dir, "broken", NVJ_PLUGIN_ENTRYFAIL, "broken");
    enablePlugins(dir, {"broken"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    for (int i = 0; i < 3; ++i) {
        host.setEnabled("broken", false);
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        host.setEnabled("broken", true);
        pause(50);
        host.update();
        CHECK(stateOf(host, "broken") == PluginState::Failed);
    }
    CHECK(!host.loading());
    CHECK(host.waitForThreads(3.0) == 0);
}

void testInstanceLimits() {
    const fs::path dir = freshDir("instance_limits");
    installPlugin(dir, "broken", NVJ_PLUGIN_FINE, "broken");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"broken", "probe"});
    PluginLimits limits;
    limits.instancesPerPlugin = 2;
    limits.instancesTotal = 3;
    PluginHost host(dir, true, limits);
    CHECK(host.limits().instancesPerPlugin == 2);
    CHECK(waitFor(host, [&]() { return stateOf(host, "broken") == PluginState::Loaded && stateOf(host, "probe") == PluginState::Loaded; }, 3.0));
    std::string error;
    std::unique_ptr<LiveSource> first = host.openFrameSource("broken/img", error);
    std::unique_ptr<LiveSource> second = host.openFrameSource("broken/img", error);
    CHECK(first != nullptr && second != nullptr);
    error.clear();
    std::unique_ptr<LiveSource> third = host.openFrameSource("broken/img", error);
    CHECK(third == nullptr);
    CHECK(contains(error, "limit") && contains(error, "2 running instances"));
    CHECK(stateOf(host, "broken") == PluginState::Loaded);

    assignProbeSlots(host);
    host.modulation(0);
    CHECK(waitFor(host, [&]() { return host.runningInstances() == 3; }, 2.0));
    host.modulation(1);
    const PluginRunStats refused = host.modulationStats(1);
    CHECK(!refused.running && refused.errorKind == PluginErrorKind::Limit && contains(refused.error, "3 plugin instances"));
    CHECK(host.liveInstancesOf("broken") == 2 && host.liveInstancesOf("probe") == 1);
    CHECK(stateOf(host, "probe") == PluginState::Loaded);

    first.reset();
    CHECK(waitFor(host, [&]() { return host.liveInstancesOf("broken") <= 1; }, 2.0));
    host.modulation(1);
    CHECK(waitFor(host, [&]() { return host.modulationStats(1).running; }, 2.0));
    second.reset();
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testAbandonedLimit() {
    const fs::path dir = freshDir("abandoned_limit");
    installPlugin(dir, "broken", NVJ_PLUGIN_HANG, "broken");
    installPlugin(dir, "probe", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(dir, {"broken"});
    PluginLimits limits;
    limits.abandoned = 1;
    PluginHost host(dir, true, limits);
    CHECK(waitFor(host, [&]() { return stateOf(host, "broken") == PluginState::Loaded; }, 3.0));
    host.assignModulation(0, "broken/mod");
    CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 3.0));
    CHECK(host.find("broken")->errorKind == PluginErrorKind::Timeout);
    CHECK(waitFor(host, [&]() { return host.abandonedInstances() >= 1; }, 2.0));
    host.setEnabled("probe", true);
    CHECK(stateOf(host, "probe") == PluginState::Failed);
    CHECK(host.find("probe")->errorKind == PluginErrorKind::Limit);
    CHECK(contains(messageOf(host, "probe"), "stuck"));
    CHECK(!host.loading());
    pause(100);
    host.update();
    CHECK(stateOf(host, "probe") == PluginState::Failed);
}

void testDutyLimit() {
    if (!nvj_test::timingTrusted("the duty limit")) {
        return;
    }
    const fs::path dir = freshDir("duty_limit");
    installPlugin(dir, "broken", NVJ_PLUGIN_BUSYFRAME, "broken");
    enablePlugins(dir, {"broken"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return stateOf(host, "broken") == PluginState::Loaded; }, 3.0));
    std::string error;
    std::unique_ptr<LiveSource> source = host.openFrameSource("broken/img", error);
    CHECK(source != nullptr);
    const double end = now() + 3.0;
    while (now() < end) {
        host.update();
        LiveFrame frame;
        source->take(frame);
        pause(5);
    }
    const PluginRunStats stats = host.runnerStats("broken/img");
    CHECK(stateOf(host, "broken") == PluginState::Loaded);
    CHECK(stats.running && !stats.failed);
    CHECK(stats.throttled);
    CHECK(stats.duty > 0.6 && stats.duty < 0.86);
    CHECK(stats.frames >= 10 && stats.frames <= 40);
    CHECK(stats.maxCallMs < 100.0);
    source.reset();
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);

    const fs::path other = freshDir("duty_fast");
    installPlugin(other, "good", NVJ_PLUGIN_PROBE, "probe");
    enablePlugins(other, {"probe"});
    PluginHost fast(other);
    CHECK(waitFor(fast, [&]() { return stateOf(fast, "probe") == PluginState::Loaded; }, 3.0));
    assignProbeSlots(fast);
    fast.modulation(0);
    pause(600);
    fast.modulation(0);
    const PluginRunStats quick = fast.modulationStats(0);
    CHECK(!quick.throttled && quick.duty < 0.2 && quick.calls > 10);
    fast.stopAll();
    CHECK(fast.waitForThreads(3.0) == 0);
}

struct FuzzRandom {
    uint64_t state;

    explicit FuzzRandom(uint64_t seed) : state(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}

    uint64_t next() {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 0x2545F4914F6CDD1Dull;
    }

    size_t below(size_t limit) { return limit == 0 ? 0 : static_cast<size_t>(next() % limit); }
};

const char* kFuzzTokens[] = {"null", "true", "false", "[]", "{}", "-1", "0", "1", "65536", "1e999", "-0", "1.5", "\"\"", "\"\\u0000\"", "\"\\ud800\"", "\"a/b\"", "\"../x\"", "[[[[[[", "]]]]]]", "{\"a\":", "\"id\"", "\"api\"", "\"library\"", "\"requires\"", "\"enabled\"", "\"format\"", "\"disabled\"", "\"parameters\"", "\"version\"", "\"nyrexvj-plugin\"", ":", ",", "\"", "\\", "\xff\xfe", "\n"};

std::string mutateText(const std::string& base, FuzzRandom& random) {
    std::string text = base;
    const size_t operations = 1 + random.below(4);
    for (size_t i = 0; i < operations; ++i) {
        const size_t kind = random.below(9);
        if (text.empty()) {
            text = "{}";
        }
        const size_t at = random.below(text.size());
        switch (kind) {
        case 0:
            text[at] = static_cast<char>(random.below(256));
            break;
        case 1:
            text.erase(at, 1 + random.below(std::min<size_t>(12, text.size() - at)));
            break;
        case 2:
            text.insert(at, kFuzzTokens[random.below(sizeof(kFuzzTokens) / sizeof(kFuzzTokens[0]))]);
            break;
        case 3:
            text.resize(at);
            break;
        case 4: {
            const size_t length = 1 + random.below(std::min<size_t>(40, text.size() - at));
            text.insert(random.below(text.size()), text.substr(at, length));
            break;
        }
        case 5: {
            const size_t start = text.find('"', at);
            if (start != std::string::npos) {
                const size_t finish = text.find('"', start + 1);
                if (finish != std::string::npos) {
                    text.replace(start, finish - start + 1, kFuzzTokens[random.below(sizeof(kFuzzTokens) / sizeof(kFuzzTokens[0]))]);
                }
            }
            break;
        }
        case 6:
            text.insert(at, std::string(1 + random.below(300), static_cast<char>('0' + random.below(10))));
            break;
        case 7:
            text.insert(at, std::string(1 + random.below(2000), '['));
            break;
        default:
            text.swap(text);
            text.insert(at, 1, static_cast<char>(random.below(32)));
            break;
        }
    }
    return text;
}

void testFuzzManifest() {
    const fs::path dir = dummyPluginFolder("fuzz_manifest");
    const std::string bases[] = {
        manifestWith("fuzzed", 1, 0, ""),
        manifestWith("fuzzed", 1, kPluginApiMinor, "[\"host.audio\",\"source.frame\"]"),
        std::string("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"a.b-c_d\",\"name\":\"Name\",\"pluginVersion\":\"2.0\",\"api\":{\"major\":1,\"minor\":0},\"library\":{\"linux-x64\":\"plugin.so\",\"windows-x64\":\"plugin.dll\"}}"),
    };
    FuzzRandom random(7);
    int usable = 0;
    int rejected = 0;
    int threw = 0;
    const int rounds = 20000;
    const double begin = now();
    for (int i = 0; i < rounds; ++i) {
        std::string text = mutateText(bases[random.below(3)], random);
        if (i % 1000 == 999) {
            text = std::string(kMaxManifestBytes + 1 + random.below(100), 'x');
        }
        if (i % 1500 == 1499) {
            text = std::string(kMaxManifestBytes - 10, '[');
        }
        PluginEntry entry;
        try {
            entry = parseManifest(text, dir, 1, kPluginApiMinor, "linux-x64");
        } catch (...) {
            ++threw;
            continue;
        }
        if (!entry.usable()) {
            ++rejected;
            CHECK(entry.problem != PluginProblem::None);
            continue;
        }
        ++usable;
        const PluginManifest& manifest = entry.manifest;
        const bool good = validPluginId(manifest.id) && !manifest.name.empty() && manifest.name.size() <= kMaxPluginNameLength && manifest.version.size() <= kMaxPluginVersionLength && manifest.apiMajor == kPluginApiMajor && manifest.apiMinor <= kPluginApiMinor && manifest.requiredCapabilities.size() <= kMaxPluginRequires && !manifest.library.empty() && manifest.library.find('/') == std::string::npos && manifest.library.find('\\') == std::string::npos && fs::is_regular_file(entry.libraryPath);
        bool capabilities = true;
        for (const std::string& name : manifest.requiredCapabilities) {
            capabilities = capabilities && validCapabilityName(name) && pluginHostHasCapability(name);
        }
        CHECK(good);
        CHECK(capabilities);
    }
    CHECK(threw == 0);
    CHECK(usable > 200);
    CHECK(rejected > 5000);
    CHECK(now() - begin < 30.0);
}

void testFuzzSettingsFiles() {
    PluginConfig sample;
    sample.setEnabled("alpha", true);
    sample.setEnabled("beta.two", true);
    sample.modulation[0] = "alpha/pulse";
    sample.modulation[7] = "beta.two/x";
    sample.frames[1] = "alpha/plasma";
    sample.parameters["alpha/pulse"] = {0.1f, 0.9f, 0.5f, 0.0f};
    const std::string configBase = pluginConfigToJson(sample);
    std::vector<PluginSafeEntry> entries(2);
    entries[0].id = "alpha";
    entries[0].reason = "crashed in the last session";
    entries[0].time = 1700000000;
    entries[1].id = "beta";
    entries[1].time = 5;
    const std::string safeBase = pluginSafeListToJson(entries);
    FuzzRandom random(11);
    int threw = 0;
    int parsedConfig = 0;
    int parsedSafe = 0;
    for (int i = 0; i < 20000; ++i) {
        const std::string configText = mutateText(configBase, random);
        try {
            const PluginConfig config = pluginConfigFromJson(configText);
            bool good = config.enabled.size() <= kMaxPluginConfigEntries && config.parameters.size() <= kMaxPluginConfigEntries;
            for (const std::string& id : config.enabled) {
                good = good && validPluginId(id);
            }
            std::string pluginId;
            std::string sourceId;
            for (const std::string& key : config.modulation) {
                good = good && (key.empty() || splitPluginSourceKey(key, pluginId, sourceId));
            }
            for (const std::string& key : config.frames) {
                good = good && (key.empty() || splitPluginSourceKey(key, pluginId, sourceId));
            }
            for (const auto& item : config.parameters) {
                for (float value : item.second) {
                    good = good && std::isfinite(value) && value >= 0.0f && value <= 1.0f;
                }
            }
            CHECK(good);
            CHECK(pluginConfigToJson(pluginConfigFromJson(pluginConfigToJson(config))) == pluginConfigToJson(config));
            parsedConfig += config.enabled.empty() ? 0 : 1;
        } catch (...) {
            ++threw;
        }
        const std::string safeText = mutateText(safeBase, random);
        try {
            const std::vector<PluginSafeEntry> parsed = pluginSafeListFromJson(safeText);
            bool good = parsed.size() <= kMaxPluginConfigEntries;
            for (const PluginSafeEntry& entry : parsed) {
                good = good && validPluginId(entry.id) && entry.reason.size() <= 120;
            }
            CHECK(good);
            parsedSafe += parsed.empty() ? 0 : 1;
        } catch (...) {
            ++threw;
        }
    }
    CHECK(threw == 0);
    CHECK(parsedConfig > 500);
    CHECK(parsedSafe > 500);
    CHECK(pluginConfigFromJson("{\"format\":5}").enabled.empty());
    CHECK(pluginSafeListFromJson("{\"format\":5}").empty());
    CHECK(pluginSafeListFromJson("{\"format\":\"nyrexvj-plugin-safe-list\",\"disabled\":[{\"id\":5},{\"id\":\"ok\",\"reason\":7}]}").size() == 1);
}

void testFuzzCrashReports() {
    FuzzRandom random(13);
    const std::string base = "NyrexVJ crash report\nversion: 0.33.0\nplugin: alpha\nplugin: beta.two\nreason: signal 11\n";
    int found = 0;
    for (int i = 0; i < 5000; ++i) {
        const std::string text = mutateText(base, random);
        const fs::path dir = freshDir("fuzz_crash");
        const std::vector<std::string> ids = recordPluginCrashes(dir, text, 1700000000);
        for (const std::string& id : ids) {
            ++found;
        }
        for (const PluginSafeEntry& entry : readPluginSafeList(dir)) {
            CHECK(validPluginId(entry.id));
        }
        if (i % 500 != 0) {
            continue;
        }
    }
    CHECK(found > 1000);
}

void testFuzzPluginTables() {
    const fs::path dir = freshDir("fuzz_tables");
    installPlugin(dir, "fuzz", NVJ_PLUGIN_FUZZ, "fuzz");
    enablePlugins(dir, {"fuzz"});
    int loaded = 0;
    int failed = 0;
    int ran = 0;
    std::map<PluginErrorKind, int> kinds;
    const int seeds = 400;
    for (int seed = 1; seed <= seeds; ++seed) {
        EnvGuard guard("NVJ_FUZZ_SEED", std::to_string(seed).c_str());
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "fuzz"); }, 3.0));
        const PluginInfo* info = host.find("fuzz");
        CHECK(info != nullptr);
        if (info == nullptr) {
            continue;
        }
        if (info->state == PluginState::Failed) {
            ++failed;
            CHECK(info->errorKind != PluginErrorKind::None);
            CHECK(!info->message.empty());
            CHECK(info->message.size() < 600);
            ++kinds[info->errorKind];
            continue;
        }
        CHECK(info->state == PluginState::Loaded);
        ++loaded;
        CHECK(info->errorKind == PluginErrorKind::None);
        CHECK(!info->sources.empty() && info->sources.size() <= static_cast<size_t>(NYREXVJ_PLUGIN_MAX_SOURCES));
        std::vector<std::string> ids;
        int slot = 0;
        std::vector<std::unique_ptr<LiveSource>> sources;
        for (const PluginSourceDesc& source : info->sources) {
            CHECK(validPluginId(source.id));
            CHECK(!source.name.empty() && source.name.size() <= kMaxPluginNameLength);
            CHECK(source.parameterCount >= 0 && source.parameterCount <= kPluginParameters);
            CHECK(std::find(ids.begin(), ids.end(), source.id) == ids.end());
            ids.push_back(source.id);
            if (source.kind == kPluginSourceKindModulation && slot < kPluginModulationSlots) {
                host.assignModulation(slot++, source.key);
            } else if (source.kind == kPluginSourceKindFrame && sources.size() < 3) {
                std::string error;
                std::unique_ptr<LiveSource> opened = host.openFrameSource(source.key, error);
                if (opened) {
                    sources.push_back(std::move(opened));
                }
            }
        }
        const double end = now() + 0.05;
        while (now() < end) {
            host.update();
            for (int i = 0; i < slot; ++i) {
                const float value = host.modulation(i);
                CHECK(std::isfinite(value) && value >= 0.0f && value <= 1.0f);
            }
            for (std::unique_ptr<LiveSource>& source : sources) {
                LiveFrame frame;
                if (source->take(frame)) {
                    CHECK(frame.width == kPluginFrameWidth && frame.height == kPluginFrameHeight);
                }
            }
            pause(2);
        }
        ++ran;
        sources.clear();
        host.stopAll();
        CHECK(host.waitForThreads(3.0) == 0);
        CHECK(host.abandonedInstances() == 0);
    }
    CHECK(loaded > 60);
    CHECK(failed > 100);
    CHECK(ran == loaded);
    CHECK(kinds[PluginErrorKind::Guard] > 0);
    CHECK(kinds[PluginErrorKind::Incompatible] > 0);
    CHECK(kinds[PluginErrorKind::Load] > 0);
    CHECK(pluginThreadsAlive() == 0);
}


void testCompatibilityBeforeCode() {
    const fs::path dir = freshDir("compat");
    installPlugin(dir, "major", NVJ_PLUGIN_CRASHLOAD, "major-two", 2, 0);
    installPlugin(dir, "minor", NVJ_PLUGIN_CRASHLOAD, "minor-newer", 1, kPluginApiMinor + 1);
    installPlugin(dir, "fine", NVJ_PLUGIN_EXAMPLE, "fine-one", 1, 0);
    enablePlugins(dir, {"major-two", "minor-newer"});
    PluginHost host(dir);
    pause(150);
    host.update();
    CHECK(stateOf(host, "major-two") == PluginState::Incompatible);
    CHECK(stateOf(host, "minor-newer") == PluginState::Incompatible);
    CHECK(contains(messageOf(host, "major-two"), "major"));
    CHECK(contains(messageOf(host, "minor-newer"), "newer"));
    CHECK(!host.loading());
    host.setEnabled("major-two", true);
    pause(100);
    host.update();
    CHECK(stateOf(host, "major-two") == PluginState::Incompatible);
    CHECK(stateOf(host, "fine-one") == PluginState::NotEnabled);
    CHECK(pluginThreadsAlive() == 0);
}

void testBrokenLoads() {
    struct Case {
        const char* name;
        const char* library;
        const char* message;
        unsigned minor = kPluginApiMinor;
    };
    const Case cases[] = {
        {"mismatch", NVJ_PLUGIN_MISMATCH, "reports API 2.0"},
        {"idmismatch", NVJ_PLUGIN_IDMISMATCH, "id differs"},
        {"entryfail", NVJ_PLUGIN_ENTRYFAIL, "entry function returned an error"},
        {"noentry", NVJ_PLUGIN_NOENTRY, "no nyrexvj_plugin_entry"},
        {"duplicate", NVJ_PLUGIN_DUPLICATE, "two sources"},
        {"toomany", NVJ_PLUGIN_TOOMANY, "9 sources", 1},
        {"nomodulation", NVJ_PLUGIN_NOMODULATION, "no modulation function"},
    };
    for (const Case& item : cases) {
        const LoadResult result = loadBroken(item.name, item.library, item.minor);
        CHECK(result.state == PluginState::Failed);
        CHECK(contains(result.message, item.message));
    }

    const fs::path dir = freshDir("notalibrary");
    const fs::path folder = pluginsFolder(dir) / "garbage";
    writeText(folder / "plugin.json", manifestText("garbage", 1, 0));
    writeText(folder / "plugin.so", "this is not a shared library");
    writeText(folder / "plugin.dll", "this is not a shared library");
    enablePlugins(dir, {"garbage"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return settled(host, "garbage"); }, 3.0));
    CHECK(stateOf(host, "garbage") == PluginState::Failed);
    CHECK(contains(messageOf(host, "garbage"), "could not be loaded"));
}

void testSlowAndFailing() {
    const fs::path dir = freshDir("runtime");
    installPlugin(dir, "broken", NVJ_PLUGIN_SLOW, "broken");
    installPlugin(dir, "good", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
    enablePlugins(dir, {"broken", "nyrexvj-example"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return settled(host, "broken") && settled(host, "nyrexvj-example"); }, 3.0));
    CHECK(stateOf(host, "broken") == PluginState::Loaded);
    host.assignModulation(0, "broken/mod");
    host.assignModulation(1, "nyrexvj-example/pulse");
    host.setParameter("nyrexvj-example/pulse", 1, 0.0f);
    const double start = now();
    float lowest = 2.0f;
    float highest = -1.0f;
    while (now() - start < 2.0 && stateOf(host, "broken") != PluginState::Failed) {
        host.update();
        host.modulation(0);
        const float value = host.modulation(1);
        if (now() - start > 0.3) {
            lowest = std::min(lowest, value);
            highest = std::max(highest, value);
        }
        pause(3);
    }
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    CHECK(contains(messageOf(host, "broken"), "time budget"));
    CHECK(host.modulation(0) == 0.0f);
    for (int i = 0; i < 30; ++i) {
        host.update();
        const float value = host.modulation(1);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        pause(10);
    }
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded);
    CHECK(highest - lowest > 0.1f);
    CHECK(!host.modulationStats(1).failed);
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testFailingCalls() {
    {
        const fs::path dir = freshDir("fail");
        installPlugin(dir, "broken", NVJ_PLUGIN_FAIL, "broken");
        enablePlugins(dir, {"broken"});
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        host.assignModulation(0, "broken/mod");
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 3.0));
        CHECK(contains(messageOf(host, "broken"), "returned an error"));
        CHECK(host.modulation(0) == 0.0f);
        CHECK(host.runningInstances() == 0);
        std::string error;
        CHECK(host.openFrameSource("broken/img", error) == nullptr);
        CHECK(!error.empty());
        host.setEnabled("broken", true);
        pause(100);
        host.update();
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        const fs::path dir = freshDir("createfail");
        installPlugin(dir, "broken", NVJ_PLUGIN_CREATEFAIL, "broken");
        enablePlugins(dir, {"broken"});
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        host.assignModulation(0, "broken/mod");
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 3.0));
        CHECK(contains(messageOf(host, "broken"), "create returned an error"));
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        const fs::path dir = freshDir("range");
        installPlugin(dir, "broken", NVJ_PLUGIN_RANGE, "broken");
        enablePlugins(dir, {"broken"});
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        host.assignModulation(0, "broken/mod");
        bool inRange = true;
        float last = -1.0f;
        const double start = now();
        while (now() - start < 0.8) {
            host.update();
            last = host.modulation(0);
            inRange = inRange && std::isfinite(last) && last >= 0.0f && last <= 1.0f;
            pause(3);
        }
        CHECK(inRange);
        CHECK(std::fabs(last - 0.25f) < 1.0e-6f);
        CHECK(stateOf(host, "broken") == PluginState::Loaded);
        CHECK(!host.modulationStats(0).failed);
    }
}

void testFrameSourceGuards() {
    struct Case {
        const char* name;
        const char* library;
        const char* message;
    };
    const Case cases[] = {
        {"overflow", NVJ_PLUGIN_OVERFLOW, "outside of the image"},
        {"imagechanged", NVJ_PLUGIN_IMAGECHANGED, "changed the image description"},
        {"slowframe", NVJ_PLUGIN_SLOWFRAME, "time budget"},
    };
    for (const Case& item : cases) {
        const fs::path dir = freshDir(std::string("frame_") + item.name);
        installPlugin(dir, "broken", item.library, "broken");
        enablePlugins(dir, {"broken"});
        PluginHost host(dir);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        std::string error;
        std::unique_ptr<LiveSource> source = host.openFrameSource("broken/img", error);
        CHECK(source != nullptr);
        if (!source) {
            continue;
        }
        CHECK(waitFor(host, [&]() { return !source->running(); }, 3.0));
        host.update();
        const LiveStatus status = source->status();
        CHECK(status.state == LiveState::SignalLost);
        CHECK(contains(status.error, item.message));
        LiveFrame frame;
        CHECK(!source->take(frame));
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        source.reset();
        host.update();
        CHECK(host.waitForThreads(3.0) == 0);
    }
}

void testHangStaysResponsive() {
    const fs::path dir = freshDir("hang");
    installPlugin(dir, "broken", NVJ_PLUGIN_HANG, "broken");
    enablePlugins(dir, {"broken"});
    PluginHost host(dir);
    CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
    host.assignModulation(0, "broken/mod");
    double longest = 0.0;
    const double start = now();
    while (now() - start < 1.0) {
        const double begin = now();
        host.update();
        host.modulation(0);
        longest = std::max(longest, now() - begin);
        pause(2);
    }
    CHECK(longest < 0.1);
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    CHECK(contains(messageOf(host, "broken"), "time budget"));
    CHECK(host.abandonedInstances() == 1);
    CHECK(host.modulation(0) == 0.0f);
    CHECK(host.runningInstances() == 0);
    const double stopBegin = now();
    host.stopAll();
    CHECK(now() - stopBegin < 0.1);
    CHECK(pluginThreadsAlive() >= 1);
}

void testSlowLoadStaysResponsive() {
    const fs::path dir = freshDir("loadslow");
    installPlugin(dir, "broken", NVJ_PLUGIN_LOADSLOW, "broken");
    enablePlugins(dir, {"broken"});
    double longest = 0.0;
    const double begin = now();
    PluginHost host(dir);
    longest = std::max(longest, now() - begin);
    CHECK(stateOf(host, "broken") == PluginState::Loading);
    CHECK(host.loading());
    const double start = now();
    while (now() - start < kPluginLoadBudget + 1.0 && stateOf(host, "broken") == PluginState::Loading) {
        const double tick = now();
        host.update();
        longest = std::max(longest, now() - tick);
        pause(5);
    }
    CHECK(longest < 0.1);
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    CHECK(contains(messageOf(host, "broken"), "did not finish"));
    CHECK(!host.loading());
    CHECK(host.abandonedInstances() == 1);
}

void testLogLimit() {
    const fs::path dir = freshDir("logspam");
    installPlugin(dir, "broken", NVJ_PLUGIN_LOGSPAM, "broken");
    enablePlugins(dir, {"broken"});
    StderrCapture capture(dir / "stderr.txt");
    {
        PluginHost host(dir);
        waitFor(host, [&]() { return settled(host, "broken"); }, 3.0);
        host.assignModulation(0, "broken/mod");
        const double start = now();
        while (now() - start < 1.2) {
            host.update();
            host.modulation(0);
            pause(3);
        }
        host.stopAll();
        host.waitForThreads(2.0);
    }
    const std::string output = capture.finish();
    const size_t lines = countLines(output, "plugin broken info: spam");
    CHECK(lines >= 10);
    CHECK(lines <= 2 * static_cast<size_t>(kPluginLogsPerSecond) + 5);
}

#ifdef _WIN32
LPTOP_LEVEL_EXCEPTION_FILTER gPreviousFilter = nullptr;

LONG WINAPI endChildFilter(EXCEPTION_POINTERS* info) {
    if (gPreviousFilter != nullptr) {
        gPreviousFilter(info);
    }
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

int crashChild(const std::string& dataDir) {
    const fs::path dir(dataDir);
    std::error_code ec;
    fs::create_directories(recoveryDirectory(dir), ec);
    installCrashHandler(crashReportPath(dir).string(), "test");
#ifdef _WIN32
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    gPreviousFilter = SetUnhandledExceptionFilter(endChildFilter);
#endif
    PluginHost host(dir);
    waitFor(host, [&]() { return settled(host, "broken"); }, 3.0);
    host.assignModulation(0, "broken/mod");
    const double start = now();
    while (now() - start < 4.0) {
        host.update();
        host.modulation(0);
        pause(3);
    }
    return 3;
}

#if defined(__GLIBC__) && !defined(__SANITIZE_ADDRESS__)
int heapCrashChild(const std::string& dataDir) {
    const fs::path dir(dataDir);
    std::error_code ec;
    fs::create_directories(recoveryDirectory(dir), ec);
    installCrashHandler(crashReportPath(dir).string(), "test");
    std::thread idle([]() { std::this_thread::sleep_for(std::chrono::seconds(30)); });
    idle.detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    volatile size_t request = 24;
    for (int i = 0; i < 512; ++i) {
        volatile unsigned char* block = static_cast<volatile unsigned char*>(std::malloc(request));
        for (int k = 0; k < 32; ++k) {
            block[k] = 0xff;
        }
    }
    for (int round = 0; round < 100000; ++round) {
        void* more = std::malloc(24 + static_cast<size_t>(round % 200));
        if (round % 3 == 0) {
            std::free(more);
        }
    }
    return 3;
}
#endif

int runChild(const fs::path& dir) {
    std::string command = "\"" + gSelf + "\" --crash-child \"" + dir.string() + "\"";
#ifdef _WIN32
    command = "\"" + command + "\"";
#endif
    return std::system(command.c_str());
}

#if defined(__GLIBC__) && !defined(__SANITIZE_ADDRESS__)
void testCrashInsideTheMemoryManager() {
    const fs::path dir = freshDir("child_heap");
    const std::string command = "timeout 60 \"" + gSelf + "\" --heap-crash-child \"" + dir.string() + "\" > /dev/null 2>&1";
    const int code = std::system(command.c_str());
    CHECK(code != 0);
    CHECK(code != 124 * 256);
    std::string report;
    CHECK(readWholeFile(crashReportPath(dir), report));
    CHECK(report.find("reason: program aborted (SIGABRT)") != std::string::npos);
    CHECK(report.find("NyrexVJ test") == 0);
}
#endif

void testCrashLeadsToSafeMode() {
    struct Case {
        const char* name;
        const char* library;
    };
    const Case cases[] = {
        {"crash", NVJ_PLUGIN_CRASH},
        {"crashcreate", NVJ_PLUGIN_CRASHCREATE},
        {"crashload", NVJ_PLUGIN_CRASHLOAD},
    };
    for (const Case& item : cases) {
        const fs::path dir = freshDir(std::string("child_") + item.name);
        installPlugin(dir, "broken", item.library, "broken");
        enablePlugins(dir, {"broken"});
        const int code = runChild(dir);
        CHECK(code != 0);
        std::string report;
        CHECK(readWholeFile(crashReportPath(dir), report));
        const std::vector<std::string> ids = pluginsInCrashReport(report);
        CHECK(ids.size() == 1 && ids[0] == "broken");

        CHECK(readPluginSafeList(dir).empty());
        const std::vector<std::string> recorded = recordPluginCrashes(dir, report, 1234);
        CHECK(recorded.size() == 1 && recorded[0] == "broken");
        const std::vector<PluginSafeEntry> safe = readPluginSafeList(dir);
        CHECK(safe.size() == 1 && safe[0].id == "broken" && safe[0].time == 1234);

        const int threadsBefore = pluginThreadsAlive();
        PluginHost host(dir);
        CHECK(readPluginConfig(dir).isEnabled("broken"));
        CHECK(stateOf(host, "broken") == PluginState::SafeMode);
        CHECK(!host.loading());
        host.assignModulation(0, "broken/mod");
        pause(150);
        host.update();
        CHECK(host.modulation(0) == 0.0f);
        CHECK(host.runningInstances() == 0);
        CHECK(pluginThreadsAlive() == threadsBefore);
        host.setEnabled("broken", true);
        pause(100);
        host.update();
        CHECK(stateOf(host, "broken") == PluginState::SafeMode);
        CHECK(!host.loading());

        host.clearSafeMode("broken");
        CHECK(stateOf(host, "broken") == PluginState::NotEnabled);
        CHECK(readPluginSafeList(dir).empty());
        CHECK(!readPluginConfig(dir).isEnabled("broken"));
        if (std::string(item.name) == "crashload") {
            continue;
        }
        host.setEnabled("broken", true);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 3.0));
        CHECK(stateOf(host, "broken") == PluginState::Loaded);
        host.stopAll();
        host.waitForThreads(2.0);
    }

    const fs::path dir = freshDir("child_none");
    installPlugin(dir, "broken", NVJ_PLUGIN_CRASH, "broken");
    CHECK(recordPluginCrashes(dir, "NyrexVJ 1\nreason: x\n", 1).empty());
    CHECK(readPluginSafeList(dir).empty());
}

}


PluginLimits workerLimits() {
    PluginLimits limits;
    limits.workerBackoff = 0.01;
    return limits;
}

void isolate(const fs::path& dataDir, const std::vector<std::string>& ids) {
    PluginConfig config = readPluginConfig(dataDir);
    for (const std::string& id : ids) {
        config.setIsolated(id, true);
    }
    writePluginConfig(dataDir, config);
}

int childProcessCount() {
#ifdef __linux__
    int count = 0;
    const int me = static_cast<int>(getpid());
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator("/proc", ec)) {
        const std::string name = entry.path().filename().string();
        if (name.empty() || !std::all_of(name.begin(), name.end(), [](char c) { return c >= '0' && c <= '9'; })) {
            continue;
        }
        std::ifstream stat(entry.path() / "stat");
        std::string line;
        std::getline(stat, line);
        const size_t close = line.rfind(')');
        if (close == std::string::npos || close + 2 >= line.size()) {
            continue;
        }
        std::istringstream rest(line.substr(close + 2));
        char state = 0;
        int parent = 0;
        rest >> state >> parent;
        if (parent == me) {
            ++count;
        }
    }
    return count;
#else
    return -1;
#endif
}

bool valueReaches(PluginHost& host, int slot, float expected, double seconds) {
    return waitFor(host, [&]() { return std::fabs(host.modulation(slot) - expected) < 0.001f; }, seconds);
}

void testWorkerProtocol() {
    using namespace nvj::worker;
    HelloRequest hello;
    hello.apiMajor = 1;
    hello.apiMinor = 1;
    hello.mode = Mode::Run;
    hello.width = 1280;
    hello.height = 720;
    hello.maxInstances = 12;
    hello.pluginId = "probe";
    hello.library = "/tmp/pl\xC3\xBCgin dir/plugin.so";
    HelloRequest helloBack;
    CHECK(decode(encode(hello), helloBack));
    CHECK(helloBack.apiMajor == 1 && helloBack.apiMinor == 1 && helloBack.mode == Mode::Run && helloBack.width == 1280 && helloBack.height == 720 && helloBack.maxInstances == 12 && helloBack.inputImage == 0);
    CHECK(helloBack.pluginId == "probe" && helloBack.library == hello.library);

    HelloReply reply;
    reply.ok = true;
    reply.description.apiMajor = 1;
    reply.description.apiMinor = 1;
    reply.description.id = "probe";
    reply.description.name = "Probe";
    reply.description.version = "1.2.3";
    for (int i = 0; i < 3; ++i) {
        plugintable::RawSource source;
        source.id = "src" + std::to_string(i);
        source.name = "Source " + std::to_string(i);
        source.kind = static_cast<uint32_t>(1 + i % 2);
        source.parameterCount = 2;
        source.parameterNames[0] = "Rate";
        source.parameterNames[1] = "Mix";
        reply.description.sources.push_back(source);
    }
    reply.sourceCount = 3;
    HelloReply replyBack;
    CHECK(decode(encode(reply), replyBack) && replyBack.ok);
    CHECK(replyBack.description.id == "probe" && replyBack.description.version == "1.2.3" && replyBack.sourceCount == 3);
    DescribeSourceReply described;
    described.ok = true;
    described.source = reply.description.sources[2];
    DescribeSourceReply describedBack;
    CHECK(decode(encode(described), describedBack) && describedBack.ok);
    CHECK(describedBack.source.id == "src2" && describedBack.source.kind == 1 && describedBack.source.parameterNames[1] == "Mix" && !describedBack.source.typed);

    {
        DescribeSourceRequest askBack;
        DescribeSourceRequest ask;
        ask.sourceIndex = 17;
        CHECK(decode(encode(ask), askBack) && askBack.sourceIndex == 17);

        DescribeSourceReply typed;
        typed.ok = true;
        typed.source.id = std::string(32, 's');
        typed.source.name = std::string(40, 'n');
        typed.source.kind = 3;
        typed.source.typed = true;
        for (unsigned i = 0; i < 16; ++i) {
            PluginParamDesc param;
            param.id = std::string(32, static_cast<char>('a' + i));
            param.name = std::string(40, 'N');
            param.type = PluginParamType::Enum;
            param.minimum = 0;
            param.maximum = 7;
            param.defaultNumber = 2;
            param.defaultText = std::string(63, 'd');
            for (unsigned o = 0; o < 8; ++o) {
                param.options.push_back(std::string(24, static_cast<char>('A' + o)));
            }
            param.unit = std::string(8, 'u');
            param.description = std::string(80, 'x');
            typed.source.params.push_back(param);
        }
        typed.source.parameterCount = 16;
        const std::vector<uint8_t> bytes = encode(typed);
        CHECK(bytes.size() <= kMaxPayload);
        DescribeSourceReply typedBack;
        CHECK(decode(bytes, typedBack) && typedBack.ok && typedBack.source.typed && typedBack.source.params.size() == 16);
        CHECK(typedBack.source.params[15].id == std::string(32, 'p') && typedBack.source.params[15].options.size() == 8);
        CHECK(typedBack.source.params[3].options[7] == std::string(24, 'H') && typedBack.source.params[3].description == std::string(80, 'x'));
        CHECK(typedBack.source.params[0].type == PluginParamType::Enum && typedBack.source.params[0].defaultText == std::string(63, 'd'));
        for (size_t cut = 0; cut < bytes.size(); cut += 37) {
            std::vector<uint8_t> shortened(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(cut));
            DescribeSourceReply scratch;
            CHECK(!decode(shortened, scratch));
        }

        SyncCall call;
        call.call.time = 12.5;
        call.call.delta = 0.01;
        call.request.flags = NVJ_SYNC_REQUEST_TEMPO | NVJ_SYNC_REQUEST_TRANSPORT;
        call.request.time = 12.5;
        call.request.delta = 0.01;
        call.request.hostBpm = 128.25;
        call.request.quantum = 8.0;
        call.request.setBpm = 131.5;
        call.request.setPlaying = 1;
        SyncCall callBack;
        CHECK(decode(encode(call), callBack));
        CHECK(callBack.request.flags == call.request.flags && callBack.request.hostBpm == 128.25 && callBack.request.quantum == 8.0);
        CHECK(callBack.request.setBpm == 131.5 && callBack.request.setPlaying == 1 && callBack.call.time == 12.5);

        SyncReply syncReply;
        syncReply.status = CallStatus::Ok;
        syncReply.callMicros = 345;
        syncReply.pluginError = "none";
        syncReply.state.status = NVJ_SYNC_ACTIVE;
        syncReply.state.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT;
        syncReply.state.participants = 3;
        syncReply.state.bpm = 127.75;
        syncReply.state.beat = 33.25;
        syncReply.state.quantum = 4.0;
        syncReply.state.age = 0.002;
        syncReply.state.playing = 1;
        SyncReply syncBack;
        CHECK(decode(encode(syncReply), syncBack));
        CHECK(syncBack.status == CallStatus::Ok && syncBack.callMicros == 345 && syncBack.pluginError == "none");
        CHECK(syncBack.state.status == NVJ_SYNC_ACTIVE && syncBack.state.participants == 3 && syncBack.state.bpm == 127.75);
        CHECK(syncBack.state.beat == 33.25 && syncBack.state.playing == 1 && syncBack.state.flags == syncReply.state.flags);
        const std::vector<uint8_t> syncBytes = encode(syncReply);
        for (size_t cut = 0; cut + 1 < syncBytes.size(); cut += 5) {
            std::vector<uint8_t> shortened(syncBytes.begin(), syncBytes.begin() + static_cast<std::ptrdiff_t>(cut));
            SyncReply scratch;
            CHECK(!decode(shortened, scratch));
        }

        SetParameterRequest set;
        set.parameterIndex = 4;
        set.type = static_cast<uint32_t>(PluginParamType::String);
        set.number = 2.5;
        set.text = std::string(300, 't');
        SetParameterRequest setBack;
        CHECK(decode(encode(set), setBack));
        CHECK(setBack.parameterIndex == 4 && setBack.type == set.type && setBack.number == 2.5 && setBack.text.size() <= kMaxText);
        CHECK(validMessageType(static_cast<uint16_t>(MessageType::SetParameter)));
        CHECK(validMessageType(static_cast<uint16_t>(MessageType::CallEffect)) && validMessageType(static_cast<uint16_t>(MessageType::EffectReply)));
        CHECK(!validMessageType(static_cast<uint16_t>(MessageType::EffectReply) + 1) && !validMessageType(0));
        CHECK(kProtocolVersion == 3);
        CHECK(std::string(messageTypeName(MessageType::CallEffect)) == "effect call" && std::string(messageTypeName(MessageType::EffectReply)) == "effect reply");

        EffectCall effect;
        effect.call.time = 3.5;
        effect.call.delta = 0.0166;
        effect.call.snapshot.kick = 0.75f;
        effect.call.parameters = {0.1f, 0.2f, 0.3f, 0.4f};
        effect.width = 1920;
        effect.height = 1080;
        EffectCall effectBack;
        CHECK(decode(encode(effect), effectBack));
        CHECK(effectBack.width == 1920 && effectBack.height == 1080 && effectBack.call.time == 3.5 && effectBack.call.snapshot.kick == 0.75f && effectBack.call.parameters[3] == 0.4f);
        const std::vector<uint8_t> effectBytes = encode(effect);
        for (size_t cut = 0; cut < effectBytes.size(); ++cut) {
            EffectCall scratch;
            CHECK(!decode(std::vector<uint8_t>(effectBytes.begin(), effectBytes.begin() + static_cast<std::ptrdiff_t>(cut)), scratch));
        }
        std::vector<uint8_t> effectLong = effectBytes;
        effectLong.push_back(0);
        EffectCall effectScratch;
        CHECK(!decode(effectLong, effectScratch));
        std::vector<uint8_t> effectWrongLength = effectBytes;
        effectWrongLength[0] = static_cast<uint8_t>(effectWrongLength[0] + 1);
        CHECK(!decode(effectWrongLength, effectScratch));

        HelloRequest inputHello;
        inputHello.mode = Mode::Run;
        inputHello.width = 1920;
        inputHello.height = 1080;
        inputHello.maxInstances = 12;
        inputHello.inputImage = 1;
        inputHello.pluginId = "effect";
        inputHello.library = "/x";
        HelloRequest inputBack;
        CHECK(decode(encode(inputHello), inputBack) && inputBack.inputImage == 1 && inputBack.width == 1920);
        inputHello.inputImage = 2;
        CHECK(!decode(encode(inputHello), inputBack));
    }

    HelloReply failure;
    failure.ok = false;
    failure.kind = static_cast<uint32_t>(PluginErrorKind::Incompatible);
    failure.error = std::string(600, 'e');
    HelloReply failureBack;
    CHECK(decode(encode(failure), failureBack) && !failureBack.ok && failureBack.error.size() == kMaxText && failureBack.kind == static_cast<uint32_t>(PluginErrorKind::Incompatible));

    HelloReply many = reply;
    many.sourceCount = 60;
    HelloReply manyBack;
    CHECK(decode(encode(many), manyBack) && manyBack.sourceCount == kMaxSources);

    CreateRequest createBack;
    CreateRequest create;
    create.sourceIndex = 5;
    CHECK(decode(encode(create), createBack) && createBack.sourceIndex == 5);
    CreateReply createReplyBack;
    CreateReply createReply;
    createReply.ok = false;
    createReply.pluginError = "no device";
    CHECK(decode(encode(createReply), createReplyBack) && !createReplyBack.ok && createReplyBack.pluginError == "no device");

    CallRequest call;
    call.time = 12.5;
    call.delta = 0.016;
    call.snapshot.bass = 0.1f;
    call.snapshot.mid = 0.2f;
    call.snapshot.high = 0.3f;
    call.snapshot.level = 0.4f;
    call.snapshot.kick = 0.5f;
    call.snapshot.beat = 33.25;
    call.snapshot.bpm = 128.0f;
    call.snapshot.beatsPerBar = 3;
    call.parameters = {0.25f, 0.5f, 0.75f, 1.0f};
    CallRequest callBack;
    CHECK(decode(encode(call), callBack));
    CHECK(callBack.time == 12.5 && callBack.delta == 0.016 && callBack.snapshot.kick == 0.5f && callBack.snapshot.beat == 33.25 && callBack.snapshot.bpm == 128.0f && callBack.snapshot.beatsPerBar == 3);
    CHECK(callBack.parameters[0] == 0.25f && callBack.parameters[3] == 1.0f);

    CallReply answer;
    answer.status = CallStatus::Guard;
    answer.value = 0.75f;
    answer.callMicros = 1234;
    answer.pluginError = "oops";
    CallReply answerBack;
    CHECK(decode(encode(answer), answerBack) && answerBack.status == CallStatus::Guard && answerBack.value == 0.75f && answerBack.callMicros == 1234 && answerBack.pluginError == "oops");

    LogMessage log;
    log.level = 2;
    log.text = std::string(900, 'l');
    LogMessage logBack;
    CHECK(decode(encode(log), logBack) && logBack.level == 2 && logBack.text.size() == plugintable::kMaxLogLength);

    const std::vector<uint8_t> callBytes = encode(call);
    for (size_t n = 0; n < callBytes.size(); ++n) {
        CallRequest partial;
        CHECK(!decode(std::vector<uint8_t>(callBytes.begin(), callBytes.begin() + static_cast<std::ptrdiff_t>(n)), partial));
    }
    std::vector<uint8_t> longer = callBytes;
    longer.push_back(0);
    CallRequest tooLong;
    CHECK(!decode(longer, tooLong));
    const std::vector<uint8_t> replyBytes = encode(reply);
    for (size_t n = 0; n < replyBytes.size(); ++n) {
        HelloReply partial;
        CHECK(!decode(std::vector<uint8_t>(replyBytes.begin(), replyBytes.begin() + static_cast<std::ptrdiff_t>(n)), partial));
    }
    std::vector<uint8_t> badKind = encode(failure);
    badKind[1] = 0x7F;
    HelloReply badKindOut;
    CHECK(!decode(badKind, badKindOut));
    std::vector<uint8_t> badStatus = encode(answer);
    badStatus[0] = 9;
    CallReply badStatusOut;
    CHECK(!decode(badStatus, badStatusOut));
    std::vector<uint8_t> badMode = encode(hello);
    badMode[8] = 7;
    HelloRequest badModeOut;
    CHECK(!decode(badMode, badModeOut));

    const std::vector<uint8_t> first = encodeMessage(MessageType::CallFrame, 7, callBytes);
    const std::vector<uint8_t> second = encodeMessage(MessageType::Log, 0, encode(log));
    std::vector<uint8_t> joined = first;
    joined.insert(joined.end(), second.begin(), second.end());
    for (size_t split = 0; split <= joined.size(); ++split) {
        StreamDecoder decoder;
        decoder.feed(joined.data(), split);
        decoder.feed(joined.data() + split, joined.size() - split);
        Message one;
        Message two;
        Message none;
        CHECK(decoder.next(one) == DecodeStatus::Message && one.type == MessageType::CallFrame && one.sequence == 7 && one.payload == callBytes);
        CHECK(decoder.next(two) == DecodeStatus::Message && two.type == MessageType::Log);
        CHECK(decoder.next(none) == DecodeStatus::NeedMore && decoder.buffered() == 0);
    }
    {
        StreamDecoder decoder;
        size_t messages = 0;
        for (uint8_t byte : joined) {
            decoder.feed(&byte, 1);
            Message item;
            while (decoder.next(item) == DecodeStatus::Message) {
                ++messages;
            }
        }
        CHECK(messages == 2 && !decoder.failed());
    }

    const auto badStream = [&](const std::function<void(std::vector<uint8_t>&)>& change, bool protocolMismatch) {
        std::vector<uint8_t> bytes = encodeMessage(MessageType::Create, 1, encode(create));
        change(bytes);
        StreamDecoder decoder;
        decoder.feed(bytes.data(), bytes.size());
        Message item;
        const bool bad = decoder.next(item) == DecodeStatus::Bad && decoder.failed() && !decoder.error().empty();
        const bool stays = decoder.next(item) == DecodeStatus::Bad;
        decoder.feed(first.data(), first.size());
        const bool noRecovery = decoder.next(item) == DecodeStatus::Bad;
        return bad && stays && noRecovery && (!protocolMismatch || decoder.foundProtocol() == 7);
    };
    CHECK(badStream([](std::vector<uint8_t>& bytes) { bytes[0] ^= 0xFF; }, false));
    CHECK(badStream([](std::vector<uint8_t>& bytes) { bytes[4] = 7; }, true));
    CHECK(badStream([](std::vector<uint8_t>& bytes) { bytes[6] = 99; }, false));
    CHECK(badStream([](std::vector<uint8_t>& bytes) { bytes[6] = 0; }, false));
    CHECK(badStream([](std::vector<uint8_t>& bytes) { bytes[8] = 0x01; bytes[9] = 0x20; }, false));
    {
        std::vector<uint8_t> bytes = encodeMessage(MessageType::Create, 1, std::vector<uint8_t>(kMaxPayload + 500, 1));
        CHECK(bytes.size() == kHeaderBytes + kMaxPayload);
        StreamDecoder decoder;
        decoder.feed(bytes.data(), bytes.size() - 1);
        Message item;
        CHECK(decoder.next(item) == DecodeStatus::NeedMore);
        decoder.feed(bytes.data() + bytes.size() - 1, 1);
        CHECK(decoder.next(item) == DecodeStatus::Message && item.payload.size() == kMaxPayload);
    }
    {
        StreamDecoder other(2);
        const std::vector<uint8_t> bytes = encodeMessage(MessageType::Create, 1, encode(create), 2);
        other.feed(bytes.data(), bytes.size());
        Message item;
        CHECK(other.next(item) == DecodeStatus::Message);
    }

    unsigned long long seed = 0x9E3779B97F4A7C15ull;
    const auto random = [&]() {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;
        return seed;
    };
    size_t accepted = 0;
    for (int round = 0; round < 6000; ++round) {
        std::vector<uint8_t> bytes;
        if (round % 3 == 0) {
            bytes.resize(static_cast<size_t>(random() % 200));
            for (uint8_t& byte : bytes) {
                byte = static_cast<uint8_t>(random());
            }
        } else {
            bytes = round % 3 == 1 ? encodeMessage(MessageType::HelloReply, 3, encode(reply)) : encodeMessage(MessageType::CallReply, 4, encode(answer));
            const size_t flips = 1 + static_cast<size_t>(random() % 4);
            for (size_t i = 0; i < flips; ++i) {
                bytes[static_cast<size_t>(random() % bytes.size())] = static_cast<uint8_t>(random());
            }
        }
        StreamDecoder decoder;
        size_t offset = 0;
        while (offset < bytes.size()) {
            const size_t piece = std::min(bytes.size() - offset, 1 + static_cast<size_t>(random() % 40));
            decoder.feed(bytes.data() + offset, piece);
            offset += piece;
            Message item;
            while (decoder.next(item) == DecodeStatus::Message) {
                ++accepted;
                HelloReply a;
                CreateRequest b;
                CreateReply c;
                CallRequest d;
                CallReply e;
                LogMessage f;
                HelloRequest g;
                EffectCall h;
                decode(item.payload, h);
                decode(item.payload, a);
                decode(item.payload, b);
                decode(item.payload, c);
                decode(item.payload, d);
                decode(item.payload, e);
                decode(item.payload, f);
                decode(item.payload, g);
                CHECK(item.payload.size() <= kMaxPayload);
            }
        }
        CHECK(decoder.buffered() <= bytes.size());
    }
    CHECK(accepted > 0);
}

void testIsolatedProbeAndDescription() {
    const fs::path plain = freshDir("iso_probe_plain");
    installPlugin(plain, "probe", NVJ_PLUGIN_PROBE, "probe");
    installPlugin(plain, "example", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
    installPlugin(plain, "legacy", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
    enablePlugins(plain, {"probe", "nyrexvj-example", "nyrexvj-legacy"});
    const fs::path boxed = freshDir("iso_probe_boxed");
    installPlugin(boxed, "probe", NVJ_PLUGIN_PROBE, "probe");
    installPlugin(boxed, "example", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
    installPlugin(boxed, "legacy", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
    enablePlugins(boxed, {"probe", "nyrexvj-example", "nyrexvj-legacy"});
    isolate(boxed, {"probe", "nyrexvj-example", "nyrexvj-legacy"});
    EnvGuard capability("NVJ_PROBE_CAP", "isolation.process");

    PluginHost one(plain, true, workerLimits());
    PluginHost two(boxed, true, workerLimits());
    CHECK(two.isolationAvailable() && two.isolated("probe") && !one.isolated("probe"));
    const auto loaded = [&](PluginHost& host) { return stateOf(host, "probe") == PluginState::Loaded && stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; };
    CHECK(waitFor(one, [&]() { return loaded(one); }, 5.0));
    CHECK(waitFor(two, [&]() { return loaded(two); }, 5.0));
    for (const char* id : {"probe", "nyrexvj-example", "nyrexvj-legacy"}) {
        const PluginInfo* a = one.find(id);
        const PluginInfo* b = two.find(id);
        CHECK(a != nullptr && b != nullptr);
        if (a == nullptr || b == nullptr) {
            continue;
        }
        CHECK(a->sources.size() == b->sources.size());
        for (size_t i = 0; i < a->sources.size() && i < b->sources.size(); ++i) {
            CHECK(a->sources[i].id == b->sources[i].id && a->sources[i].name == b->sources[i].name && a->sources[i].key == b->sources[i].key);
            CHECK(a->sources[i].kind == b->sources[i].kind && a->sources[i].parameterCount == b->sources[i].parameterCount);
            CHECK(a->sources[i].parameterNames == b->sources[i].parameterNames);
        }
    }

    assignProbeSlots(one);
    assignProbeSlots(two);
    CHECK(waitFor(one, [&]() { one.modulation(5); return one.modulationStats(5).calls > 3; }, 3.0));
    CHECK(one.modulation(5) == 0.0f && !one.modulationStats(5).isolated);
    CHECK(valueReaches(two, 5, 1.0f, 3.0));
    CHECK(two.modulationStats(5).isolated && two.modulationStats(5).restarts == 0 && !two.modulationStats(5).failed);
    CHECK(valueReaches(two, 4, 1.0f, 3.0));
    CHECK(valueReaches(two, 6, static_cast<float>(kPluginFrameWidth) / 4096.0f, 3.0));
    CHECK(waitFor(two, [&]() { two.modulation(6); return two.modulationStats(6).calls > 10; }, 3.0));
    CHECK(two.modulationStats(6).lastRoundTripMs > 0.0 && two.modulationStats(6).lastRoundTripMs < 20.0);
    CHECK(two.liveInstancesOf("probe") >= 3);
    CHECK(childProcessCount() >= 3 || childProcessCount() < 0);

    two.assignModulation(0, "nyrexvj-legacy/level");
    two.setParameter("nyrexvj-legacy/level", 0, 1.0f);
    PluginHostSnapshot snapshot;
    snapshot.level = 0.5f;
    two.publish(snapshot);
    CHECK(valueReaches(two, 0, 0.75f, 3.0));
    two.setParameter("nyrexvj-legacy/level", 0, 0.0f);
    CHECK(valueReaches(two, 0, 0.25f, 3.0));
    snapshot.level = 1.0f;
    two.publish(snapshot);
    CHECK(valueReaches(two, 0, 0.5f, 3.0));

    two.setParameter("nyrexvj-legacy/tone", 0, 1.0f);
    std::string error;
    std::unique_ptr<LiveSource> source = two.openFrameSource("nyrexvj-legacy/tone", error);
    CHECK(source != nullptr);
    if (source) {
        LiveFrame frame;
        bool got = false;
        const double end = now() + 4.0;
        while (now() < end && !got) {
            two.update();
            got = source->take(frame);
            pause(5);
        }
        CHECK(got && frame.width == kPluginFrameWidth && frame.height == kPluginFrameHeight);
        CHECK(got && frame.data.size() == static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4);
        bool whole = got && frame.data.size() == static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4;
        for (int y = 0; whole && y < kPluginFrameHeight; y += 7) {
            for (int x = 0; x < kPluginFrameWidth; x += 13) {
                const uint8_t* pixel = frame.data.data() + (static_cast<size_t>(y) * kPluginFrameWidth + static_cast<size_t>(x)) * 4;
                if (pixel[0] != 255 || pixel[2] != static_cast<uint8_t>(y & 255) || pixel[3] != 255) {
                    whole = false;
                    break;
                }
            }
        }
        CHECK(whole);
        const PluginRunStats stats = two.runnerStats("nyrexvj-legacy/tone");
        CHECK(stats.isolated && stats.frames > 0 && stats.lastRoundTripMs > 0.0 && !stats.failed);
        source->stop();
    }
    CHECK(!two.modulationStats(0).failed);
    one.stopAll();
    two.stopAll();
    CHECK(one.waitForThreads(5.0) == 0);
    CHECK(two.abandonedInstances() == 0);
    two.update();
    CHECK(childProcessCount() <= 0);
}

void testIsolatedCrash() {
    const fs::path dir = freshDir("iso_crash");
    installPlugin(dir, "broken", NVJ_PLUGIN_CRASH, "broken");
    installPlugin(dir, "good", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
    enablePlugins(dir, {"broken", "nyrexvj-example"});
    isolate(dir, {"broken"});
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return settled(host, "broken") && settled(host, "nyrexvj-example"); }, 5.0));
    CHECK(stateOf(host, "broken") == PluginState::Loaded);
    host.assignModulation(0, "broken/mod");
    host.assignModulation(1, "nyrexvj-example/pulse");
    host.setParameter("nyrexvj-example/pulse", 1, 0.0f);
    unsigned seenRestarts = 0;
    float lowest = 2.0f;
    float highest = -1.0f;
    const double start = now();
    while (now() - start < 8.0 && stateOf(host, "broken") != PluginState::Failed) {
        host.update();
        host.modulation(0);
        const float value = host.modulation(1);
        seenRestarts = std::max(seenRestarts, host.modulationStats(0).restarts);
        if (now() - start > 0.3) {
            lowest = std::min(lowest, value);
            highest = std::max(highest, value);
        }
        pause(3);
    }
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    CHECK(host.find("broken")->errorKind == PluginErrorKind::Crash);
    CHECK(contains(messageOf(host, "broken"), "the plugin process stopped"));
    CHECK(contains(messageOf(host, "broken"), "4 times"));
    CHECK(seenRestarts == 3);
    CHECK(host.abandonedInstances() == 0);
    CHECK(host.modulation(0) == 0.0f);
    for (int i = 0; i < 40; ++i) {
        host.update();
        const float value = host.modulation(1);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        pause(10);
    }
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded);
    CHECK(highest - lowest > 0.1f);
    CHECK(!host.modulationStats(1).failed);
    host.setEnabled("broken", true);
    pause(100);
    host.update();
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
    CHECK(childProcessCount() <= 0);
}

void testIsolatedCrashAtCreateAndLoad() {
    {
        const fs::path dir = freshDir("iso_crashcreate");
        installPlugin(dir, "broken", NVJ_PLUGIN_CRASHCREATE, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        CHECK(stateOf(host, "broken") == PluginState::Loaded);
        host.assignModulation(0, "broken/mod");
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 8.0));
        CHECK(host.find("broken")->errorKind == PluginErrorKind::Crash);
        CHECK(host.abandonedInstances() == 0);
        CHECK(host.waitForThreads(5.0) == 0);
    }
    {
        const fs::path dir = freshDir("iso_crashload");
        installPlugin(dir, "broken", NVJ_PLUGIN_CRASHLOAD, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        CHECK(host.find("broken")->errorKind == PluginErrorKind::Crash);
        CHECK(contains(messageOf(host, "broken"), "while loading"));
        CHECK(host.abandonedInstances() == 0);
        CHECK(host.waitForThreads(5.0) == 0);
        CHECK(readPluginSafeList(dir).empty());
    }
}

void testIsolatedRestartRecovers() {
    const fs::path dir = freshDir("iso_once");
    installPlugin(dir, "broken", NVJ_PLUGIN_CRASHONCE, "broken");
    enablePlugins(dir, {"broken"});
    isolate(dir, {"broken"});
    const std::string marker = (dir / "marker.txt").string();
    EnvGuard guard("NVJ_BROKEN_MARKER", marker.c_str());
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
    host.assignModulation(0, "broken/mod");
    CHECK(valueReaches(host, 0, 0.5f, 6.0));
    CHECK(host.modulationStats(0).restarts == 1);
    CHECK(!host.modulationStats(0).failed);
    CHECK(stateOf(host, "broken") == PluginState::Loaded);
    CHECK(fs::exists(marker));
    CHECK(readPluginSafeList(dir).empty());
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
}

void testIsolatedHangIsStopped() {
    const fs::path dir = freshDir("iso_hang");
    installPlugin(dir, "broken", NVJ_PLUGIN_HANG, "broken");
    enablePlugins(dir, {"broken"});
    isolate(dir, {"broken"});
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
    host.assignModulation(0, "broken/mod");
    double longest = 0.0;
    const double start = now();
    while (now() - start < 2.0 && stateOf(host, "broken") != PluginState::Failed) {
        const double begin = now();
        host.update();
        host.modulation(0);
        longest = std::max(longest, now() - begin);
        pause(2);
    }
    CHECK(longest < 0.1);
    CHECK(stateOf(host, "broken") == PluginState::Failed);
    CHECK(host.find("broken")->errorKind == PluginErrorKind::Timeout);
    CHECK(contains(messageOf(host, "broken"), "did not answer"));
    CHECK(contains(messageOf(host, "broken"), "was stopped"));
    CHECK(host.abandonedInstances() == 0);
    CHECK(host.waitForThreads(3.0) == 0);
    CHECK(host.runningInstances() == 0);
    CHECK(childProcessCount() <= 0);
}

void testIsolatedSlowAndLoadHang() {
    {
        const fs::path dir = freshDir("iso_slow");
        installPlugin(dir, "broken", NVJ_PLUGIN_SLOW, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        host.assignModulation(0, "broken/mod");
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 4.0));
        CHECK(host.find("broken")->errorKind == PluginErrorKind::Timeout);
        CHECK(contains(messageOf(host, "broken"), "time budget"));
        CHECK(host.abandonedInstances() == 0);
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        const fs::path dir = freshDir("iso_loadslow");
        installPlugin(dir, "broken", NVJ_PLUGIN_LOADSLOW, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        double longest = 0.0;
        const double begin = now();
        PluginHost host(dir, true, workerLimits());
        longest = std::max(longest, now() - begin);
        CHECK(stateOf(host, "broken") == PluginState::Loading);
        const double start = now();
        while (now() - start < kPluginIsolatedLoadBudget + 1.0 && stateOf(host, "broken") == PluginState::Loading) {
            const double tick = now();
            host.update();
            longest = std::max(longest, now() - tick);
            pause(5);
        }
        CHECK(longest < 0.1);
        CHECK(stateOf(host, "broken") == PluginState::Loaded);
        CHECK(host.abandonedInstances() == 0);
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        const fs::path dir = freshDir("iso_loadhang");
        installPlugin(dir, "broken", NVJ_PLUGIN_LOADHANG, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        double longest = 0.0;
        PluginHost host(dir, true, workerLimits());
        const double start = now();
        while (now() - start < kPluginIsolatedLoadBudget + 2.0 && stateOf(host, "broken") == PluginState::Loading) {
            const double tick = now();
            host.update();
            longest = std::max(longest, now() - tick);
            pause(5);
        }
        CHECK(longest < 0.1);
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        CHECK(host.find("broken")->errorKind == PluginErrorKind::Timeout);
        CHECK(contains(messageOf(host, "broken"), "did not finish"));
        CHECK(host.abandonedInstances() == 0);
        CHECK(host.waitForThreads(3.0) == 0);
        CHECK(childProcessCount() <= 0);
    }
}

void testIsolatedBrokenOutput() {
    struct Case {
        const char* name;
        const char* library;
        PluginErrorKind kind;
        const char* message;
        bool frame;
    };
    const Case cases[] = {
        {"fail", NVJ_PLUGIN_FAIL, PluginErrorKind::CallFailed, "returned an error", false},
        {"createfail", NVJ_PLUGIN_CREATEFAIL, PluginErrorKind::CallFailed, "create returned an error", false},
        {"overflow", NVJ_PLUGIN_OVERFLOW, PluginErrorKind::Guard, "outside of the image", true},
        {"imagechanged", NVJ_PLUGIN_IMAGECHANGED, PluginErrorKind::BadOutput, "changed the image description", true},
        {"slowframe", NVJ_PLUGIN_SLOWFRAME, PluginErrorKind::Timeout, "time budget", true},
    };
    for (const Case& item : cases) {
        const fs::path dir = freshDir(std::string("iso_out_") + item.name);
        installPlugin(dir, "broken", item.library, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        std::unique_ptr<LiveSource> source;
        if (item.frame) {
            std::string error;
            source = host.openFrameSource("broken/img", error);
            CHECK(source != nullptr);
        } else {
            host.assignModulation(0, "broken/mod");
        }
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 5.0));
        CHECK(host.find("broken")->errorKind == item.kind);
        const std::string said = messageOf(host, "broken");
        const bool coarseTimeout = item.kind == PluginErrorKind::Timeout && !nvj_test::timersCalm() && contains(said, "did not answer");
        CHECK(contains(said, item.message) || coarseTimeout);
        if (!contains(said, item.message)) {
            std::printf("%s: %s\n", item.name, said.c_str());
        }
        CHECK(host.abandonedInstances() == 0);
        if (source) {
            LiveFrame frame;
            CHECK(!source->take(frame));
            CHECK(source->status().state == LiveState::SignalLost);
            source.reset();
        }
        host.update();
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        const fs::path dir = freshDir("iso_out_range");
        installPlugin(dir, "broken", NVJ_PLUGIN_RANGE, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        host.assignModulation(0, "broken/mod");
        bool inRange = true;
        float last = -1.0f;
        const double start = now();
        while (now() - start < 1.0) {
            host.update();
            last = host.modulation(0);
            inRange = inRange && std::isfinite(last) && last >= 0.0f && last <= 1.0f;
            pause(3);
        }
        CHECK(inRange);
        CHECK(std::fabs(last - 0.25f) < 1.0e-6f);
        CHECK(stateOf(host, "broken") == PluginState::Loaded);
    }
    {
        const fs::path dir = freshDir("iso_out_errortext");
        installPlugin(dir, "broken", NVJ_PLUGIN_ERRORTEXT, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        host.assignModulation(0, "broken/mod");
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "broken") == PluginState::Failed; }, 5.0));
        CHECK(contains(messageOf(host, "broken"), "the plugin says: the device was unplugged"));
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        const fs::path dir = freshDir("iso_out_entrytext");
        installPlugin(dir, "broken", NVJ_PLUGIN_ENTRYTEXT, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        CHECK(stateOf(host, "broken") == PluginState::Failed);
        CHECK(contains(messageOf(host, "broken"), "the plugin says: no license file found"));
    }
}

void testIsolatedLoadErrorsMatchInProcess() {
    struct Case {
        const char* name;
        const char* library;
        unsigned minor = kPluginApiMinor;
    };
    const Case cases[] = {
        {"entryfail", NVJ_PLUGIN_ENTRYFAIL},
        {"noentry", NVJ_PLUGIN_NOENTRY},
        {"duplicate", NVJ_PLUGIN_DUPLICATE},
        {"mismatch", NVJ_PLUGIN_MISMATCH},
        {"toomany", NVJ_PLUGIN_TOOMANY, 1},
        {"idmismatch", NVJ_PLUGIN_IDMISMATCH},
        {"nomodulation", NVJ_PLUGIN_NOMODULATION},
        {"tableoverflow", NVJ_PLUGIN_TABLEOVERFLOW},
        {"tablesize", NVJ_PLUGIN_TABLESIZE},
        {"sourceoverflow", NVJ_PLUGIN_SOURCEOVERFLOW},
    };
    for (const Case& item : cases) {
        const LoadResult plain = loadBroken(std::string("iso_cmp_a_") + item.name, item.library, item.minor);
        const fs::path dir = freshDir(std::string("iso_cmp_b_") + item.name);
        installPlugin(dir, "broken", item.library, "broken", 1, item.minor);
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginHost host(dir, true, workerLimits());
        waitFor(host, [&]() { return settled(host, "broken"); }, 5.0);
        CHECK(stateOf(host, "broken") == plain.state);
        CHECK(messageOf(host, "broken") == plain.message);
        const PluginInfo* info = host.find("broken");
        CHECK(info != nullptr);
        host.stopAll();
    }
}

void testIsolatedMemoryLimit() {
    for (const unsigned limit : {512u, 4096u}) {
        const fs::path dir = freshDir("iso_mem_" + std::to_string(limit));
        installPlugin(dir, "broken", NVJ_PLUGIN_MEMHOG, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        PluginLimits limits = workerLimits();
        limits.workerMemoryMiB = limit;
        PluginHost host(dir, true, limits);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        host.assignModulation(0, "broken/mod");
#if defined(__APPLE__) || defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
        const float expected = 0.9f;
#else
        const float expected = limit == 512u ? 0.1f : 0.9f;
#endif
        CHECK(valueReaches(host, 0, expected, 4.0));
        CHECK(stateOf(host, "broken") == PluginState::Loaded);
        CHECK(!host.modulationStats(0).failed && host.modulationStats(0).restarts == 0);
        host.stopAll();
        CHECK(host.waitForThreads(3.0) == 0);
    }
#ifdef __APPLE__
    {
        const fs::path dir = freshDir("iso_mem_touch");
        installPlugin(dir, "broken", NVJ_PLUGIN_MEMHOG, "broken");
        enablePlugins(dir, {"broken"});
        isolate(dir, {"broken"});
        EnvGuard guard("NVJ_MEMHOG_TOUCH", "1");
        const fs::path notes = dir / "touched.txt";
        EnvGuard noted("NVJ_MEMHOG_NOTES", notes.string().c_str());
        PluginLimits limits = workerLimits();
        limits.workerMemoryMiB = 96;
        limits.workerSlack = 5.0;
        PluginHost host(dir, true, limits);
        CHECK(waitFor(host, [&]() { return settled(host, "broken"); }, 5.0));
        host.assignModulation(0, "broken/mod");
        CHECK(waitFor(host, [&]() {
            host.modulation(0);
            return host.modulationStats(0).restarts > 0 || host.modulationStats(0).failed || stateOf(host, "broken") != PluginState::Loaded;
        }, 10.0));
        std::printf("memory limit on macOS: %u restarts, failed %d, message %s\n", static_cast<unsigned>(host.modulationStats(0).restarts), host.modulationStats(0).failed ? 1 : 0, messageOf(host, "broken").c_str());
        std::ifstream touched(notes);
        std::printf("memory touched by the plugin process: %s\n", std::string(std::istreambuf_iterator<char>(touched), std::istreambuf_iterator<char>()).c_str());
        host.stopAll();
        CHECK(host.waitForThreads(3.0) == 0);
    }
#endif
}

void testIsolatedLogLimit() {
    const fs::path dir = freshDir("iso_logspam");
    installPlugin(dir, "broken", NVJ_PLUGIN_LOGSPAM, "broken");
    enablePlugins(dir, {"broken"});
    isolate(dir, {"broken"});
    StderrCapture capture(dir / "stderr.txt");
    {
        PluginHost host(dir, true, workerLimits());
        waitFor(host, [&]() { return settled(host, "broken"); }, 5.0);
        host.assignModulation(0, "broken/mod");
        const double start = now();
        while (now() - start < 1.5) {
            host.update();
            host.modulation(0);
            pause(3);
        }
        host.stopAll();
        host.waitForThreads(3.0);
    }
    const std::string output = capture.finish();
    const size_t lines = countLines(output, "plugin broken info: spam");
    CHECK(lines >= 10);
    CHECK(lines <= 2 * static_cast<size_t>(kPluginLogsPerSecond) + 5);
}

void testIsolatedUnavailable() {
    {
        const fs::path dir = freshDir("iso_missing");
        installPlugin(dir, "legacy", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
        enablePlugins(dir, {"nyrexvj-legacy"});
        isolate(dir, {"nyrexvj-legacy"});
        PluginLimits limits = workerLimits();
        limits.workerExecutable = dir / "no-such-program";
        PluginHost host(dir, true, limits);
        CHECK(waitFor(host, [&]() { return settled(host, "nyrexvj-legacy"); }, 5.0));
        CHECK(stateOf(host, "nyrexvj-legacy") == PluginState::Failed);
        CHECK(contains(messageOf(host, "nyrexvj-legacy"), "was not found"));
        host.assignModulation(0, "nyrexvj-legacy/level");
        host.update();
        CHECK(host.modulation(0) == 0.0f && host.runningInstances() == 0);
        CHECK(host.waitForThreads(3.0) == 0);
    }
#ifndef _WIN32
    {
        const fs::path dir = freshDir("iso_notaworker");
        installPlugin(dir, "legacy", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
        enablePlugins(dir, {"nyrexvj-legacy"});
        isolate(dir, {"nyrexvj-legacy"});
        PluginLimits limits = workerLimits();
#ifdef __APPLE__
        limits.workerExecutable = "/usr/bin/true";
#else
        limits.workerExecutable = "/bin/true";
#endif
        PluginHost host(dir, true, limits);
        CHECK(waitFor(host, [&]() { return settled(host, "nyrexvj-legacy"); }, 5.0));
        CHECK(stateOf(host, "nyrexvj-legacy") == PluginState::Failed);
        CHECK(host.find("nyrexvj-legacy")->errorKind == PluginErrorKind::Crash);
        if (host.find("nyrexvj-legacy")->errorKind != PluginErrorKind::Crash) {
            std::printf("not a worker: kind %d, message %s\n", static_cast<int>(host.find("nyrexvj-legacy")->errorKind), messageOf(host, "nyrexvj-legacy").c_str());
        }
        CHECK(host.waitForThreads(3.0) == 0);
    }
#endif
}

void testIsolationSwitch() {
    const fs::path dir = freshDir("iso_switch");
    installPlugin(dir, "legacy", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
    enablePlugins(dir, {"nyrexvj-legacy"});
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; }, 5.0));
    host.assignModulation(0, "nyrexvj-legacy/level");
    host.setParameter("nyrexvj-legacy/level", 0, 1.0f);
    PluginHostSnapshot snapshot;
    snapshot.level = 0.5f;
    host.publish(snapshot);
    CHECK(valueReaches(host, 0, 0.75f, 3.0));
    CHECK(!host.modulationStats(0).isolated);

    host.setIsolated("nyrexvj-legacy", true);
    CHECK(host.isolated("nyrexvj-legacy"));
    CHECK(readPluginConfig(dir).isIsolated("nyrexvj-legacy"));
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; }, 5.0));
    CHECK(valueReaches(host, 0, 0.75f, 3.0));
    CHECK(waitFor(host, [&]() { host.modulation(0); return host.modulationStats(0).isolated; }, 3.0));

    host.setIsolated("nyrexvj-legacy", false);
    CHECK(!readPluginConfig(dir).isIsolated("nyrexvj-legacy"));
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; }, 5.0));
    CHECK(valueReaches(host, 0, 0.75f, 3.0));
    CHECK(waitFor(host, [&]() { host.modulation(0); return host.modulationStats(0).calls > 2 && !host.modulationStats(0).isolated; }, 3.0));
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
    CHECK(host.abandonedInstances() == 0);
}

void testIsolationSettingsFile() {
    PluginConfig config;
    config.setEnabled("a", true);
    config.setIsolated("a", true);
    config.setIsolated("b", true);
    config.setIsolated("a", true);
    CHECK(config.isolated.size() == 2);
    const PluginConfig back = pluginConfigFromJson(pluginConfigToJson(config));
    CHECK(back.isIsolated("a") && back.isIsolated("b") && !back.isIsolated("c") && back.isEnabled("a"));
    PluginConfig plain;
    plain.setEnabled("a", true);
    CHECK(pluginConfigToJson(plain).find("isolated") == std::string::npos);
    const PluginConfig old = pluginConfigFromJson("{\"format\":\"nyrexvj-plugin-settings\",\"version\":1,\"enabled\":[\"a\"]}");
    CHECK(old.isEnabled("a") && old.isolated.empty());
    const PluginConfig odd = pluginConfigFromJson("{\"format\":\"nyrexvj-plugin-settings\",\"version\":1,\"isolated\":[1,\"Bad Id\",\"good-one\",null,{}]}");
    CHECK(odd.isolated.size() == 1 && odd.isIsolated("good-one"));
    config.setIsolated("a", false);
    CHECK(!config.isIsolated("a") && config.isIsolated("b"));
}

void testWorkerProcessEdges() {
    using namespace nvj::worker;
    CHECK(workerSupported());
    const fs::path self = currentExecutablePath();
    CHECK(!self.empty() && fs::exists(self));
    {
        SpawnOptions options;
        options.executable = self;
        options.sharedBytes = 4096;
        options.memoryMiB = 0;
        options.protocol = 7;
        std::string error;
        std::unique_ptr<Process> process = Process::start(options, error);
        CHECK(process != nullptr);
        if (process) {
            HelloRequest hello;
            hello.apiMajor = 1;
            hello.apiMinor = 1;
            hello.mode = Mode::Describe;
            hello.maxInstances = 12;
            hello.pluginId = "probe";
            hello.library = pathToText(fs::path(NVJ_PLUGIN_PROBE));
            CHECK(process->send(MessageType::Hello, 1, encode(hello)));
            Message reply;
            std::string detail;
            CHECK(process->wait(MessageType::HelloReply, 1, 5.0, reply, detail) == WaitResult::Incompatible);
            CHECK(contains(detail, "protocol"));
        }
    }
    {
        SpawnOptions options;
        options.executable = self;
        options.sharedBytes = 4096;
        std::string error;
        std::unique_ptr<Process> process = Process::start(options, error);
        CHECK(process != nullptr);
        if (process) {
            HelloRequest hello;
            hello.apiMajor = 1;
            hello.apiMinor = 1;
            hello.mode = Mode::Run;
            hello.width = 1280;
            hello.height = 720;
            hello.maxInstances = 12;
            hello.pluginId = "probe";
            hello.library = pathToText(fs::path(NVJ_PLUGIN_PROBE));
            CHECK(process->send(MessageType::Hello, 1, encode(hello)));
            Message reply;
            std::string detail;
            CHECK(process->wait(MessageType::HelloReply, 1, 5.0, reply, detail) == WaitResult::Reply);
            HelloReply decoded;
            CHECK(decode(reply.payload, decoded) && !decoded.ok && decoded.kind == static_cast<uint32_t>(PluginErrorKind::Limit) && contains(decoded.error, "shared memory"));
        }
    }
    {
        SpawnOptions options;
        options.executable = self;
        options.sharedBytes = 4096;
        std::string error;
        std::unique_ptr<NativeProcess> process = spawnNative(options, error);
        CHECK(process != nullptr);
        if (process) {
            const std::vector<uint8_t> garbage(64, 0x5A);
            process->write(garbage.data(), garbage.size());
            std::vector<uint8_t> buffer(256);
            long total = 0;
            long got = 0;
            while ((got = process->read(buffer.data(), buffer.size())) > 0) {
                total += got;
            }
            std::string text;
            CHECK(process->waitExit(5.0, text));
            CHECK(contains(text, "exit code 4"));
            CHECK(total == 0);
        }
    }
    {
        SpawnOptions options;
        options.executable = self;
        options.sharedBytes = 4096;
        std::string error;
        std::unique_ptr<Process> process = Process::start(options, error);
        CHECK(process != nullptr);
        if (process) {
            HelloRequest hello;
            hello.mode = Mode::Describe;
            hello.maxInstances = 12;
            hello.apiMajor = 1;
            hello.apiMinor = 1;
            hello.pluginId = "probe";
            hello.library = pathToText(fs::path(NVJ_PLUGIN_PROBE));
            CHECK(process->send(MessageType::Hello, 1, encode(hello)));
            Message reply;
            std::string detail;
            CHECK(process->wait(MessageType::HelloReply, 1, 5.0, reply, detail) == WaitResult::Reply);
            CHECK(process->wait(MessageType::CallReply, 2, 5.0, reply, detail) == WaitResult::Exited);
            CHECK(contains(process->exitText(), "exit code 0"));
            process->kill();
            CHECK(process->exited());
        }
    }
    {
        SpawnOptions options;
        options.executable = fs::path("definitely-missing-program");
        std::string error;
        CHECK(Process::start(options, error) == nullptr && !error.empty());
    }
    {
        SpawnOptions options;
        std::string error;
        CHECK(Process::start(options, error) == nullptr && !error.empty());
    }
}


double percentile(std::vector<double> values, double fraction) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const size_t index = std::min(values.size() - 1, static_cast<size_t>(fraction * static_cast<double>(values.size())));
    return values[index];
}

void printSeries(const std::string& name, const std::vector<double>& values) {
    std::printf("BENCH %-52s n=%-5zu p50 %.3f ms  p95 %.3f ms  p99 %.3f ms  max %.3f ms\n", name.c_str(), values.size(), percentile(values, 0.50), percentile(values, 0.95), percentile(values, 0.99), percentile(values, 1.0));
}

double processCpuSeconds(bool children) {
#ifdef _WIN32
    (void)children;
    return -1.0;
#else
    struct rusage usage;
    if (getrusage(children ? RUSAGE_CHILDREN : RUSAGE_SELF, &usage) != 0) {
        return -1.0;
    }
    return static_cast<double>(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) + static_cast<double>(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1.0e6;
#endif
}

void benchDirect(const char* label, uint32_t sourceIndex, bool frame, double period, int calls) {
    DynamicLibrary library;
    plugintable::HostContext context;
    context.snapshot = std::make_shared<plugintable::SnapshotBox>();
    context.params = std::make_shared<plugintable::ParamBlock>();
    NvjHost table = plugintable::makeHostTable(&context);
    plugintable::Guarded<NvjPlugin> raw;
    std::string error;
    PluginErrorKind kind = PluginErrorKind::None;
    if (!plugintable::openPlugin(NVJ_PLUGIN_EXAMPLE, table, library, raw, error, kind)) {
        std::printf("BENCH %s: could not open the plugin: %s\n", label, error.c_str());
        return;
    }
    void* instance = raw.value.create(sourceIndex, &table);
    std::vector<uint8_t> image(static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4 + plugintable::kGuardBytes, 0);
    std::vector<double> times;
    double next = now();
    for (int i = 0; i < calls; ++i) {
        next += period;
        while (now() < next) {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        const double begin = now();
        if (frame) {
            NvjImage target{};
            target.size = sizeof(NvjImage);
            target.width = kPluginFrameWidth;
            target.height = kPluginFrameHeight;
            target.stride = kPluginFrameWidth * 4;
            target.data = image.data();
            raw.value.frame(instance, begin, period, &target);
        } else {
            float value = 0.0f;
            raw.value.modulation(instance, begin, period, &value);
        }
        times.push_back((now() - begin) * 1000.0);
    }
    raw.value.destroy(instance);
    printSeries(label, times);
}

void benchWorker(const char* label, uint32_t sourceIndex, bool frame, double period, int calls) {
    using namespace nvj::worker;
    SpawnOptions options;
    options.executable = currentExecutablePath();
    options.sharedBytes = frame ? static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4 + plugintable::kGuardBytes : 4096;
    options.memoryMiB = kPluginWorkerMemoryMiB;
    std::string error;
    const double startBegin = now();
    std::unique_ptr<Process> process = Process::start(options, error);
    if (!process) {
        std::printf("BENCH %s: could not start: %s\n", label, error.c_str());
        return;
    }
    HelloRequest hello;
    hello.apiMajor = 1;
    hello.apiMinor = 1;
    hello.mode = Mode::Run;
    hello.width = frame ? kPluginFrameWidth : 0;
    hello.height = frame ? kPluginFrameHeight : 0;
    hello.maxInstances = 12;
    hello.pluginId = "nyrexvj-example";
    hello.library = pathToText(fs::path(NVJ_PLUGIN_EXAMPLE));
    uint32_t sequence = 1;
    Message message;
    std::string detail;
    process->send(MessageType::Hello, sequence, encode(hello));
    if (process->wait(MessageType::HelloReply, sequence, 5.0, message, detail) != WaitResult::Reply) {
        std::printf("BENCH %s: no hello reply\n", label);
        return;
    }
    CreateRequest create;
    create.sourceIndex = sourceIndex;
    ++sequence;
    process->send(MessageType::Create, sequence, encode(create));
    if (process->wait(MessageType::CreateReply, sequence, 5.0, message, detail) != WaitResult::Reply) {
        std::printf("BENCH %s: no create reply\n", label);
        return;
    }
    std::printf("BENCH %-52s process start to ready: %.1f ms\n", (std::string(label) + " (start)").c_str(), (now() - startBegin) * 1000.0);
    std::vector<double> trips;
    std::vector<double> inside;
    double next = now();
    for (int i = 0; i < calls; ++i) {
        next += period;
        while (now() < next) {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        CallRequest request;
        request.time = now();
        request.delta = period;
        const double begin = now();
        ++sequence;
        process->send(frame ? MessageType::CallFrame : MessageType::CallModulation, sequence, encode(request));
        if (process->wait(MessageType::CallReply, sequence, 2.0, message, detail) != WaitResult::Reply) {
            std::printf("BENCH %s: call %d failed\n", label, i);
            return;
        }
        if (frame) {
            std::vector<uint8_t> copy(process->shared(), process->shared() + static_cast<size_t>(kPluginFrameWidth) * kPluginFrameHeight * 4);
            if (copy.empty()) {
                return;
            }
        }
        trips.push_back((now() - begin) * 1000.0);
        CallReply reply;
        decode(message.payload, reply);
        inside.push_back(static_cast<double>(reply.callMicros) / 1000.0);
    }
    printSeries(label, trips);
    printSeries(std::string(label) + " (time inside the plugin)", inside);
}

struct CpuRun {
    double host = 0.0;
    double workers = 0.0;
    double seconds = 0.0;
};

CpuRun benchHost(bool boxed, double seconds) {
    const fs::path dir = freshDir(boxed ? "bench_boxed" : "bench_plain");
    installPlugin(dir, "example", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
    enablePlugins(dir, {"nyrexvj-example"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example"});
    }
    CpuRun run;
    PluginHost host(dir, true, workerLimits());
    if (!waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 5.0)) {
        std::printf("BENCH host run did not load\n");
        return run;
    }
    host.assignModulation(0, "nyrexvj-example/pulse");
    std::string error;
    std::unique_ptr<LiveSource> source = host.openFrameSource("nyrexvj-example/plasma", error);
    waitFor(host, [&]() { host.modulation(0); return host.runnerStats("nyrexvj-example/plasma").frames > 5; }, 5.0);
    const double hostBefore = processCpuSeconds(false);
    const double childBefore = processCpuSeconds(true);
    const double begin = now();
    unsigned long long taken = 0;
    while (now() - begin < seconds) {
        host.update();
        host.modulation(0);
        LiveFrame frame;
        if (source && source->take(frame)) {
            ++taken;
        }
        pause(4);
    }
    run.seconds = now() - begin;
    const double hostAfter = processCpuSeconds(false);
    source.reset();
    host.stopAll();
    host.waitForThreads(5.0);
    const double childAfter = processCpuSeconds(true);
    run.host = hostAfter - hostBefore;
    run.workers = childAfter - childBefore;
    std::printf("BENCH %s: %.1f s, %llu frames taken, %.1f frames/s\n", boxed ? "host with the plugin in its own process" : "host with the plugin in the program", run.seconds, taken, static_cast<double>(taken) / run.seconds);
    return run;
}

void benchIsolation() {
    std::printf("BENCH plugin: nyrexvj-example, API 1.1, this build, one machine, nothing else tuned\n");
    benchDirect("modulation call in the program, 60 Hz", 0, false, 1.0 / 60.0, 600);
    benchWorker("modulation round trip to the plugin process, 60 Hz", 0, false, 1.0 / 60.0, 600);
    benchWorker("modulation round trip, one after the other", 0, false, 0.0, 3000);
    benchDirect("frame call in the program, 30 fps, 1280x720", 1, true, 1.0 / 30.0, 300);
    benchWorker("frame round trip to the plugin process, 30 fps", 1, true, 1.0 / 30.0, 300);
    const CpuRun plain = benchHost(false, 10.0);
    const CpuRun boxed = benchHost(true, 10.0);
    if (plain.host >= 0.0 && boxed.host >= 0.0) {
        std::printf("BENCH cpu, plugin in the program : host %.3f s over %.1f s = %.1f %% of one core\n", plain.host, plain.seconds, 100.0 * plain.host / plain.seconds);
        std::printf("BENCH cpu, plugin in own process : host %.3f s = %.1f %%, plugin process %.3f s = %.1f %%, together %.1f %%\n", boxed.host, 100.0 * boxed.host / boxed.seconds, boxed.workers, 100.0 * boxed.workers / boxed.seconds, 100.0 * (boxed.host + boxed.workers) / boxed.seconds);
    } else {
        std::printf("BENCH cpu: not measured on this system\n");
    }
}


const char* kSyncExtra = "\"category\":\"sync.provider\",\"requires\":[\"source.sync\",\"parameters.typed\"],";
const char* kTypedExtra = "\"requires\":[\"source.modulation\",\"parameters.typed\"],";

void testParamModel() {
    PluginParamDesc number;
    number.id = "level";
    number.name = "Level";
    number.type = PluginParamType::Float;
    number.minimum = 0.0;
    number.maximum = 2.0;
    number.defaultNumber = 1.0;
    number.unit = "x";
    std::string error;
    CHECK(validateParamDesc(number, error));
    PluginParamDesc broken = number;
    broken.id = "Bad Id";
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.minimum = 2.0;
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.defaultNumber = 3.0;
    CHECK(!validateParamDesc(broken, error) && contains(error, "default outside"));
    broken = number;
    broken.maximum = std::nan("");
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.type = PluginParamType::Integer;
    broken.maximum = 4000000000.0;
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.type = static_cast<PluginParamType>(42);
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.unit = "123456789";
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.description = std::string(81, 'd');
    CHECK(!validateParamDesc(broken, error));
    broken = number;
    broken.name = "bad\nname";
    CHECK(!validateParamDesc(broken, error));

    PluginParamDesc choice;
    choice.id = "mode";
    choice.name = "Mode";
    choice.type = PluginParamType::Enum;
    choice.options = {"a", "b", "c"};
    choice.defaultNumber = 1.0;
    CHECK(validateParamDesc(choice, error));
    broken = choice;
    broken.options.clear();
    CHECK(!validateParamDesc(broken, error));
    broken = choice;
    broken.options.assign(9, "x");
    CHECK(!validateParamDesc(broken, error));
    broken = choice;
    broken.options[1] = std::string(25, 'o');
    CHECK(!validateParamDesc(broken, error));
    broken = choice;
    broken.defaultNumber = 3.0;
    CHECK(!validateParamDesc(broken, error));

    PluginParamDesc text;
    text.id = "label";
    text.name = "Label";
    text.type = PluginParamType::String;
    text.defaultText = std::string(63, 't');
    CHECK(validateParamDesc(text, error));
    text.defaultText = std::string(64, 't');
    CHECK(!validateParamDesc(text, error));

    PluginValue raw;
    raw.number = 7.0;
    CHECK(normalizeParamValue(number, raw).number == 2.0);
    raw.number = -4.0;
    CHECK(normalizeParamValue(number, raw).number == 0.0);
    raw.number = std::nan("");
    CHECK(normalizeParamValue(number, raw).number == 1.0);
    raw.number = std::numeric_limits<double>::infinity();
    CHECK(normalizeParamValue(number, raw).number == 1.0);
    PluginParamDesc whole = number;
    whole.type = PluginParamType::Integer;
    whole.maximum = 10.0;
    raw.number = 3.6;
    CHECK(normalizeParamValue(whole, raw).number == 4.0);
    PluginParamDesc flag;
    flag.id = "on";
    flag.name = "On";
    flag.type = PluginParamType::Boolean;
    raw.number = 0.7;
    CHECK(normalizeParamValue(flag, raw).number == 1.0);
    raw.number = 0.2;
    CHECK(normalizeParamValue(flag, raw).number == 0.0);
    raw.number = 9.0;
    CHECK(normalizeParamValue(choice, raw).number == 2.0);
    raw.number = -1.0;
    CHECK(normalizeParamValue(choice, raw).number == 0.0);
    raw.text = std::string("a\nb\tc") + std::string(100, 'z');
    const PluginValue cleaned = normalizeParamValue(text, raw);
    CHECK(cleaned.text.size() == kPluginMaxStringValue && cleaned.text.find('\n') == std::string::npos && cleaned.text.find('\t') == std::string::npos);

    CHECK(defaultParamValue(number).number == 1.0);
    CHECK(defaultParamValue(choice).number == 1.0);
    CHECK(defaultParamValue(text).text.size() == 63);
    PluginValue shown;
    shown.number = 0.5;
    CHECK(formatParamValue(number, shown) == "0.50 x");
    CHECK(formatParamValue(flag, shown) == "on");
    shown.number = 2.0;
    CHECK(formatParamValue(choice, shown) == "c");
    shown.number = 9.0;
    CHECK(formatParamValue(choice, shown).empty());
    shown.number = 5.0;
    CHECK(formatParamValue(whole, shown) == "5 x");
    PluginValue label;
    label.text = "hello";
    CHECK(formatParamValue(text, label) == "hello");

    const PluginParamDesc legacy = legacyParamDesc(2, "Speed");
    CHECK(legacy.id == "p3" && legacy.name == "Speed" && legacy.type == PluginParamType::Float);
    CHECK(legacy.minimum == 0.0 && legacy.maximum == 1.0 && legacy.defaultNumber == 0.5 && validateParamDesc(legacy, error));
}

void testCategories() {
    const fs::path dir = freshDir("categories");
    const fs::path base = pluginsFolder(dir);
    const auto put = [&](const std::string& folder, const std::string& extra, unsigned minor) {
        writeText(base / folder / "plugin.json", manifestText(folder, 1, minor, extra));
        writeText(base / folder / "plugin.so", "x");
        writeText(base / folder / "plugin.dll", "x");
    };
    put("syncok", "\"category\":\"sync.provider\",", 2);
    put("unknown", "\"category\":\"nonsense\",", 2);
    put("tooold", "\"category\":\"sync.provider\",", 1);
    put("reserved", "\"category\":\"service.background\",", 2);
    put("effectok", "\"category\":\"effect.video\",", 3);
    put("effectold", "\"category\":\"effect.video\",", 2);
    put("notext", "\"category\":5,", 2);
    put("plain", "", 2);
    put("control", "\"category\":\"control.input\",", 2);
    const std::vector<PluginEntry> entries = scanPlugins(base);
    const auto find = [&](const std::string& folder) -> const PluginEntry* {
        for (const PluginEntry& entry : entries) {
            if (entry.directory.filename().string() == folder) {
                return &entry;
            }
        }
        return nullptr;
    };
    CHECK(entries.size() == 9);
    CHECK(find("syncok") != nullptr && find("syncok")->usable() && find("syncok")->manifest.category == "sync.provider");
    CHECK(find("plain") != nullptr && find("plain")->usable() && find("plain")->manifest.category.empty());
    CHECK(find("control") != nullptr && find("control")->usable());
    CHECK(find("unknown") != nullptr && find("unknown")->problem == PluginProblem::BadCategory);
    CHECK(find("tooold") != nullptr && find("tooold")->problem == PluginProblem::BadCategory);
    CHECK(find("notext") != nullptr && find("notext")->problem == PluginProblem::BadCategory);
    CHECK(find("reserved") != nullptr && find("reserved")->problem == PluginProblem::CategoryUnavailable);
    CHECK(find("reserved") != nullptr && contains(pluginProblemName(find("reserved")->problem), "category"));
    CHECK(find("effectok") != nullptr && find("effectok")->usable() && find("effectok")->manifest.category == "effect.video");
    CHECK(find("effectold") != nullptr && find("effectold")->problem == PluginProblem::BadCategory && contains(find("effectold")->detail, "1.3"));
    CHECK(pluginCategories().size() == 8);
    size_t implemented = 0;
    for (const PluginCategory& category : pluginCategories()) {
        implemented += category.implemented ? 1u : 0u;
        CHECK(findPluginCategory(category.name) == &category);
    }
    CHECK(implemented == 4);
    CHECK(findPluginCategory("sync.provider") != nullptr && findPluginCategory("sync.provider")->sourceKind == kPluginSourceKindSync);
    CHECK(findPluginCategory("effect.video") != nullptr && findPluginCategory("effect.video")->sourceKind == kPluginSourceKindEffect && findPluginCategory("effect.video")->minMinor == 3 && findPluginCategory("effect.video")->implemented);
    for (const char* name : {"source.audio", "control.output", "effect.audio", "service.background"}) {
        CHECK(findPluginCategory(name) != nullptr && !findPluginCategory(name)->implemented && findPluginCategory(name)->sourceKind == kSourceKindNone);
    }
    const std::vector<PluginEntry> oldHost = scanPlugins(base, 1, 2);
    const auto findOld = [&](const std::string& folder) -> const PluginEntry* {
        for (const PluginEntry& entry : oldHost) {
            if (entry.directory.filename().string() == folder) {
                return &entry;
            }
        }
        return nullptr;
    };
    CHECK(findOld("effectok") != nullptr && findOld("effectok")->problem == PluginProblem::NewerMinor);
    CHECK(findOld("syncok") != nullptr && findOld("syncok")->usable());
    CHECK(findPluginCategory("nonsense") == nullptr && findPluginCategory("") == nullptr);
}

struct TypedEnv {
    EnvGuard sources;
    EnvGuard fault;
    TypedEnv(const char* count, const char* faultName) : sources("NVJ_TYPED_SOURCES", count), fault("NVJ_TYPED_FAULT", faultName) {}
};

fs::path typedDir(const std::string& name, bool boxed) {
    const fs::path dir = freshDir(name);
    installPlugin(dir, "typed", NVJ_PLUGIN_TYPED, "test-typed", 1, kPluginApiMinor, kTypedExtra);
    enablePlugins(dir, {"test-typed"});
    if (boxed) {
        isolate(dir, {"test-typed"});
    }
    return dir;
}

bool setTyped(PluginHost& host, const std::string& id, double number, const std::string& text = std::string()) {
    PluginValue value;
    value.number = number;
    value.text = text;
    return host.setTypedParameter("test-typed/echo", id, value);
}

void typedParametersRound(bool boxed) {
    const fs::path dir = typedDir(boxed ? "typed_boxed" : "typed_plain", boxed);
    {
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-typed") == PluginState::Loaded; }, 5.0));
        const PluginInfo* info = host.find("test-typed");
        CHECK(info != nullptr && info->sources.size() == 2);
        if (info == nullptr || info->sources.size() != 2) {
            return;
        }
        const PluginSourceDesc& echo = info->sources[0];
        CHECK(echo.typed && echo.params.size() == 6 && echo.parameterCount == 6 && echo.key == "test-typed/echo");
        CHECK(echo.params[0].id == "probe" && echo.params[0].type == PluginParamType::Enum && echo.params[0].options.size() == 6 && echo.params[0].options[5] == "sets");
        CHECK(echo.params[1].id == "level" && echo.params[1].type == PluginParamType::Float && echo.params[1].defaultNumber == 0.25 && echo.params[1].unit == "x" && echo.params[1].description == "A float between 0 and 1");
        CHECK(echo.params[2].type == PluginParamType::Integer && echo.params[2].maximum == 10.0 && echo.params[2].defaultNumber == 3.0);
        CHECK(echo.params[3].type == PluginParamType::Enum && echo.params[3].options.size() == 3 && echo.params[3].defaultNumber == 1.0);
        CHECK(echo.params[4].type == PluginParamType::Boolean);
        CHECK(echo.params[5].type == PluginParamType::String && echo.params[5].defaultText == "hi");
        CHECK(!info->sources[1].typed && info->sources[1].params.empty() && info->sources[1].id == "filler1");

        PluginValue current;
        CHECK(host.typedParameter("test-typed/echo", "level", current) && current.number == 0.25);
        CHECK(host.typedParameter("test-typed/echo", "text", current) && current.text == "hi");
        CHECK(!host.typedParameter("test-typed/echo", "missing", current));
        CHECK(!host.typedParameter("test-typed/nothing", "level", current));
        CHECK(!setTyped(host, "missing", 1.0));
        CHECK(!host.setTypedParameter("test-typed/filler1", "level", current));

        host.assignModulation(0, "test-typed/echo");
        CHECK(setTyped(host, "probe", 0));
        CHECK(valueReaches(host, 0, 0.25f, 3.0));
        CHECK(setTyped(host, "level", 0.8));
        CHECK(valueReaches(host, 0, 0.8f, 3.0));
        CHECK(setTyped(host, "level", 5.0));
        CHECK(valueReaches(host, 0, 1.0f, 3.0));
        CHECK(host.typedParameter("test-typed/echo", "level", current) && current.number == 1.0);
        CHECK(setTyped(host, "probe", 1));
        CHECK(valueReaches(host, 0, 0.3f, 3.0));
        CHECK(setTyped(host, "count", 6.6));
        CHECK(valueReaches(host, 0, 0.7f, 3.0));
        CHECK(setTyped(host, "count", 99));
        CHECK(valueReaches(host, 0, 1.0f, 3.0));
        CHECK(setTyped(host, "probe", 2));
        CHECK(setTyped(host, "choice", 2));
        CHECK(valueReaches(host, 0, 1.0f, 3.0));
        CHECK(setTyped(host, "choice", 0));
        CHECK(valueReaches(host, 0, 0.0f, 3.0));
        CHECK(setTyped(host, "probe", 3));
        CHECK(setTyped(host, "on", 1));
        CHECK(valueReaches(host, 0, 1.0f, 3.0));
        CHECK(setTyped(host, "on", 0));
        CHECK(valueReaches(host, 0, 0.0f, 3.0));
        CHECK(setTyped(host, "probe", 4));
        CHECK(setTyped(host, "text", 0, "abcdefghij"));
        CHECK(valueReaches(host, 0, 10.0f / 63.0f, 3.0));
        CHECK(setTyped(host, "text", 0, std::string("x\ny") + std::string(200, 'q')));
        CHECK(valueReaches(host, 0, 63.0f / 63.0f, 3.0));
        CHECK(host.typedParameter("test-typed/echo", "text", current) && current.text.size() == 63 && current.text.find('\n') == std::string::npos);
        CHECK(setTyped(host, "text", 0, "keep this"));
        CHECK(host.saveConfig());
        CHECK(host.modulationStats(0).isolated == boxed);
        CHECK(!host.modulationStats(0).failed);
        host.stopAll();
    }
    {
        PluginHost again(dir, true, workerLimits());
        CHECK(waitFor(again, [&]() { return stateOf(again, "test-typed") == PluginState::Loaded; }, 5.0));
        PluginValue current;
        CHECK(again.typedParameter("test-typed/echo", "text", current) && current.text == "keep this");
        CHECK(again.typedParameter("test-typed/echo", "level", current) && current.number == 1.0);
        CHECK(again.typedParameter("test-typed/echo", "probe", current) && current.number == 4.0);
        CHECK(again.config().modulation[0] == "test-typed/echo");
        CHECK(valueReaches(again, 0, 9.0f / 63.0f, 3.0));
        CHECK(setTyped(again, "probe", 5));
        CHECK(waitFor(again, [&]() { return again.modulation(0) > 0.0f; }, 3.0));
        again.stopAll();
    }
}

void testTypedParameters() {
    typedParametersRound(false);
    typedParametersRound(true);
}

void testTypedParameterSetsOnlyOnChange() {
    const fs::path dir = typedDir("typed_sets", false);
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-typed") == PluginState::Loaded; }, 5.0));
    host.assignModulation(0, "test-typed/echo");
    CHECK(setTyped(host, "probe", 5));
    CHECK(waitFor(host, [&]() { return host.modulation(0) > 0.0f; }, 3.0));
    const float first = host.modulation(0);
    pause(300);
    host.update();
    CHECK(std::fabs(host.modulation(0) - first) < 0.0001f);
    CHECK(setTyped(host, "level", 0.5));
    CHECK(waitFor(host, [&]() { return host.modulation(0) > first; }, 3.0));
    host.stopAll();
}

void testTypedParameterFaults() {
    struct Case {
        const char* fault;
        const char* sources;
        const char* message;
    };
    const Case cases[] = {
        {"dupid", "2", "two parameters with the id"},
        {"badtype", "2", "unknown type"},
        {"toomanyenum", "2", "more than 8 options"},
        {"toomanyparams", "2", "more than 16 parameters"},
        {"infofail", "2", "get_parameter_info failed"},
        {"overflow", "2", "wrote behind"},
        {"nosetter", "2", "no set_parameter"},
        {"", "33", "33 sources (1 to 32"},
    };
    for (const Case& item : cases) {
        const TypedEnv env(item.sources, item.fault);
        const std::string label = std::string("typed_fault_") + (item.fault[0] != '\0' ? item.fault : "many");
        const fs::path plain = typedDir(label + "_a", false);
        const fs::path boxed = typedDir(label + "_b", true);
        PluginHost one(plain, true, workerLimits());
        PluginHost two(boxed, true, workerLimits());
        CHECK(waitFor(one, [&]() { return settled(one, "test-typed"); }, 5.0));
        CHECK(waitFor(two, [&]() { return settled(two, "test-typed"); }, 5.0));
        CHECK(stateOf(one, "test-typed") == PluginState::Failed);
        CHECK(contains(messageOf(one, "test-typed"), item.message));
        CHECK(stateOf(two, "test-typed") == stateOf(one, "test-typed"));
        CHECK(messageOf(two, "test-typed") == messageOf(one, "test-typed"));
        const PluginInfo* a = one.find("test-typed");
        const PluginInfo* b = two.find("test-typed");
        CHECK(a != nullptr && b != nullptr && a->errorKind == b->errorKind);
        one.stopAll();
        two.stopAll();
    }
    {
        const TypedEnv env("32", "");
        const fs::path plain = typedDir("typed_many_a", false);
        const fs::path boxed = typedDir("typed_many_b", true);
        PluginHost one(plain, true, workerLimits());
        PluginHost two(boxed, true, workerLimits());
        CHECK(waitFor(one, [&]() { return stateOf(one, "test-typed") == PluginState::Loaded; }, 5.0));
        CHECK(waitFor(two, [&]() { return stateOf(two, "test-typed") == PluginState::Loaded; }, 5.0));
        const PluginInfo* a = one.find("test-typed");
        const PluginInfo* b = two.find("test-typed");
        const bool complete = a != nullptr && b != nullptr && a->sources.size() == 32 && b->sources.size() == 32;
        CHECK(complete);
        if (complete) {
            CHECK(b->sources[31].key == "test-typed/filler31");
            one.assignModulation(0, "test-typed/filler31");
            two.assignModulation(0, "test-typed/filler31");
            CHECK(valueReaches(one, 0, 31.0f / 32.0f, 3.0));
            CHECK(valueReaches(two, 0, 31.0f / 32.0f, 3.0));
        }
        one.stopAll();
        two.stopAll();
    }
    {
        const TypedEnv env("2", "setfail");
        const fs::path boxed = typedDir("typed_setfail", true);
        PluginHost host(boxed, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-typed") == PluginState::Loaded; }, 5.0));
        host.assignModulation(0, "test-typed/echo");
        CHECK(waitFor(host, [&]() { host.modulation(0); return stateOf(host, "test-typed") == PluginState::Failed; }, 3.0));
        CHECK(contains(messageOf(host, "test-typed"), "set_parameter returned an error"));
        CHECK(host.modulation(0) == 0.0f);
        host.stopAll();
    }
}

fs::path syncDir(const std::string& name, bool boxed) {
    const fs::path dir = freshDir(name);
    installPlugin(dir, "sync", NVJ_PLUGIN_SYNC, "test-sync", 1, kPluginApiMinor, kSyncExtra);
    enablePlugins(dir, {"test-sync"});
    if (boxed) {
        isolate(dir, {"test-sync"});
    }
    return dir;
}

bool setClock(PluginHost& host, const std::string& id, double number, const std::string& text = std::string()) {
    PluginValue value;
    value.number = number;
    value.text = text;
    return host.setTypedParameter("test-sync/clock", id, value);
}

enum ClockMode { ModeActive = 0, ModeAlone, ModeConnecting, ModeOffline, ModeCrash, ModeHang, ModeBadStatus, ModeNan };

bool providerReaches(const std::shared_ptr<SyncProvider>& provider, PluginHost& host, const std::function<bool(const PluginSyncState&)>& wanted, double seconds) {
    return waitFor(host, [&]() {
        PluginSyncState state;
        double at = 0.0;
        unsigned long long sequence = 0;
        return provider->latest(state, at, sequence) && wanted(state);
    }, seconds);
}

void syncProviderRound(bool boxed) {
    const fs::path dir = syncDir(boxed ? "sync_boxed" : "sync_plain", boxed);
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
    const PluginInfo* info = host.find("test-sync");
    CHECK(info != nullptr && info->sources.size() == 2);
    if (info == nullptr || info->sources.size() != 2) {
        return;
    }
    CHECK(info->sources[0].kind == kPluginSourceKindSync && info->sources[0].typed && info->sources[0].params.size() == 5);
    CHECK(info->sources[1].kind == kPluginSourceKindSync && !info->sources[1].typed);
    CHECK(pluginEffectiveCategory(*info) == "sync.provider");

    std::string error;
    CHECK(host.openSyncProvider("test-sync/missing", error) == nullptr && !error.empty());
    CHECK(host.openSyncProvider("nothing/clock", error) == nullptr);
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
    CHECK(provider != nullptr);
    if (!provider) {
        return;
    }
    CHECK(provider->isolated() == boxed);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE && s.participants == 2 && std::fabs(s.bpm - 120.0) < 0.001; }, 3.0));
    PluginSyncState first;
    double at = 0.0;
    unsigned long long sequence = 0;
    CHECK(provider->latest(first, at, sequence));
    CHECK((first.flags & NVJ_SYNC_HAS_TEMPO) != 0 && (first.flags & NVJ_SYNC_HAS_BEAT) != 0 && (first.flags & NVJ_SYNC_CAN_SET_TEMPO) != 0 && first.playing == 0);
    CHECK(waitFor(host, [&]() { PluginSyncState s; double a; unsigned long long q; return provider->latest(s, a, q) && s.beat > first.beat + 1.0; }, 4.0));
    CHECK(waitFor(host, [&]() { return provider->updates() > 60; }, 3.0));
    CHECK(provider->running() && !provider->failed() && provider->restarts() == 0);

    CHECK(setClock(host, "tempo", 140.0));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return std::fabs(s.bpm - 140.0) < 0.001; }, 3.0));
    CHECK(setClock(host, "peers", 3.0));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.participants == 4; }, 3.0));
    CHECK(setClock(host, "playing", 1.0));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.playing == 1; }, 3.0));

    const unsigned long long tempoBefore = provider->tempoRequests();
    provider->requestTempo(133.5);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return std::fabs(s.bpm - 133.5) < 0.001; }, 3.0));
    CHECK(provider->tempoRequests() == tempoBefore + 1);
    provider->requestTempo(250.0);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return std::fabs(s.bpm - 250.0) < 0.001; }, 3.0));
    const unsigned long long clampedRequests = provider->tempoRequests();
    provider->requestTempo(std::nan(""));
    pause(150);
    host.update();
    CHECK(provider->tempoRequests() == clampedRequests);
    provider->requestTempo(133.5);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return std::fabs(s.bpm - 133.5) < 0.001; }, 3.0));
    const unsigned long long transportBefore = provider->transportRequests();
    provider->requestPlaying(false);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.playing == 0; }, 3.0));
    provider->requestPlaying(true);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.playing == 1; }, 3.0));
    CHECK(provider->transportRequests() == transportBefore + 2);
    provider->setQuantum(8.0);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return std::fabs(s.quantum - 8.0) < 0.001; }, 3.0));

    CHECK(setClock(host, "mode", ModeAlone));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ALONE && s.participants == 1; }, 3.0));
    CHECK(setClock(host, "mode", ModeConnecting));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_CONNECTING && s.flags == 0; }, 3.0));
    CHECK(setClock(host, "mode", ModeOffline));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_OFFLINE; }, 3.0));
    const unsigned long long offlineUpdates = provider->updates();
    CHECK(waitFor(host, [&]() { return provider->updates() > offlineUpdates + 30; }, 3.0));
    CHECK(provider->running() && !provider->failed());
    CHECK(setClock(host, "mode", ModeActive));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE && std::fabs(s.bpm - 133.5) < 0.001; }, 3.0));
    CHECK(setClock(host, "mode", ModeNan));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE && (s.flags & NVJ_SYNC_HAS_TEMPO) == 0 && s.bpm == 0.0; }, 3.0));
    CHECK(provider->running() && !provider->failed());
    CHECK(setClock(host, "mode", ModeActive));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return (s.flags & NVJ_SYNC_HAS_TEMPO) != 0; }, 3.0));

    provider->stop();
    CHECK(waitFor(host, [&]() { return !provider->running(); }, 3.0));
    unsigned long long frozen = provider->updates();
    pause(100);
    CHECK(provider->updates() <= frozen + 1);
    std::shared_ptr<SyncProvider> second = host.openSyncProvider("test-sync/fixed", error);
    CHECK(second != nullptr);
    if (second) {
        CHECK(providerReaches(second, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE && std::fabs(s.bpm - 90.0) < 0.001 && s.playing == 1; }, 3.0));
        second->requestTempo(100.0);
        CHECK(providerReaches(second, host, [](const PluginSyncState& s) { return std::fabs(s.bpm - 90.0) < 0.001; }, 1.0));
        second->stop();
    }
    host.stopAll();
}

void testSyncProvider() {
    syncProviderRound(false);
    syncProviderRound(true);
}

void testSyncProviderValuesBeforeOpen() {
    const fs::path dir = syncDir("sync_values_first", false);
    {
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
        CHECK(setClock(host, "tempo", 150.0));
        CHECK(setClock(host, "peers", 2.0));
        CHECK(setClock(host, "mode", ModeAlone));
        PluginSyncConfig choice;
        choice.source = "test-sync/clock";
        choice.quantum = 8;
        choice.sendTempo = true;
        choice.transport = true;
        CHECK(host.setSyncChoice(choice));
        CHECK(host.saveConfig());
        host.stopAll();
    }
    PluginConfig config = readPluginConfig(dir);
    CHECK(config.sync.source == "test-sync/clock" && config.sync.quantum == 8 && config.sync.sendTempo && config.sync.transport);
    PluginHost host(dir, true, workerLimits());
    CHECK(host.config().sync.source == "test-sync/clock" && host.config().sync.quantum == 8);
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
    std::string error;
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
    CHECK(provider != nullptr);
    if (provider) {
        CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ALONE && std::fabs(s.bpm - 150.0) < 0.001; }, 3.0));
        provider->stop();
    }
    PluginSyncConfig invalid;
    invalid.source = "no slash";
    CHECK(!host.setSyncChoice(invalid));
    invalid.source = "test-sync/clock";
    invalid.quantum = 99;
    CHECK(host.setSyncChoice(invalid) && host.config().sync.quantum == 16);
    host.stopAll();
}

void testSyncProviderFaults() {
    {
        const fs::path dir = syncDir("sync_hang_plain", false);
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
        std::string error;
        std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
        CHECK(provider != nullptr);
        if (provider) {
            CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE; }, 3.0));
            CHECK(setClock(host, "mode", ModeHang));
            CHECK(waitFor(host, [&]() { return provider->failed(); }, 5.0));
            CHECK(contains(provider->error(), "time budget"));
        }
        host.stopAll();
    }
    {
        const fs::path dir = syncDir("sync_hang_boxed", true);
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
        std::string error;
        std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
        CHECK(provider != nullptr);
        if (provider) {
            CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE; }, 3.0));
            CHECK(setClock(host, "mode", ModeHang));
            CHECK(waitFor(host, [&]() { return provider->failed(); }, 8.0));
            CHECK(contains(provider->error(), "the plugin process was stopped"));
            CHECK(stateOf(host, "test-sync") == PluginState::Failed);
        }
        host.stopAll();
    }
    {
        const fs::path dir = syncDir("sync_status_bad", false);
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
        std::string error;
        std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
        CHECK(provider != nullptr);
        if (provider) {
            CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE; }, 3.0));
            CHECK(setClock(host, "mode", ModeBadStatus));
            CHECK(waitFor(host, [&]() { return provider->failed(); }, 3.0));
            CHECK(contains(provider->error(), "unknown status"));
        }
        host.stopAll();
    }
    {
        const fs::path dir = syncDir("sync_crash_boxed", true);
        installPlugin(dir, "good", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
        enablePlugins(dir, {"nyrexvj-example"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded && stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 5.0));
        host.assignModulation(0, "nyrexvj-example/pulse");
        host.setParameter("nyrexvj-example/pulse", 1, 0.0f);
        std::string error;
        std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
        CHECK(provider != nullptr);
        if (provider) {
            CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE; }, 3.0));
            CHECK(setClock(host, "mode", ModeCrash));
            CHECK(waitFor(host, [&]() { host.modulation(0); return provider->failed(); }, 8.0));
            CHECK(contains(provider->error(), "the plugin process stopped"));
            CHECK(provider->restarts() == 3);
            CHECK(host.abandonedInstances() == 0);
            float lowest = 2.0f;
            float highest = -1.0f;
            for (int i = 0; i < 40; ++i) {
                host.update();
                const float value = host.modulation(0);
                lowest = std::min(lowest, value);
                highest = std::max(highest, value);
                pause(10);
            }
            CHECK(highest - lowest > 0.01f);
            CHECK(!host.modulationStats(0).failed);
            CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded);
        }
        host.stopAll();
    }
    {
        EnvGuard fault("NVJ_SYNC_FAULT", "nosync");
        const fs::path dir = syncDir("sync_nosync", false);
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "test-sync"); }, 5.0));
        CHECK(stateOf(host, "test-sync") == PluginState::Failed);
        CHECK(contains(messageOf(host, "test-sync"), "no sync_update function"));
        host.stopAll();
    }
    {
        const fs::path dir = freshDir("sync_no_category");
        installPlugin(dir, "sync", NVJ_PLUGIN_SYNC, "test-sync", 1, kPluginApiMinor, "\"requires\":[\"source.sync\",\"parameters.typed\"],");
        enablePlugins(dir, {"test-sync"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "test-sync"); }, 5.0));
        CHECK(stateOf(host, "test-sync") == PluginState::Failed);
        CHECK(contains(messageOf(host, "test-sync"), "\"category\": \"sync.provider\""));
        host.stopAll();
    }
    {
        const fs::path dir = freshDir("sync_wrong_category");
        installPlugin(dir, "sync", NVJ_PLUGIN_SYNC, "test-sync", 1, kPluginApiMinor, "\"category\":\"control.input\",\"requires\":[\"source.sync\",\"parameters.typed\"],");
        enablePlugins(dir, {"test-sync"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "test-sync"); }, 5.0));
        CHECK(stateOf(host, "test-sync") == PluginState::Failed);
        CHECK(contains(messageOf(host, "test-sync"), "does not fit the category"));
        host.stopAll();
    }
}


struct LiveRig {
    PluginHost& host;
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    nvj::SyncConfig config;
    double last = now();
    bool paused = false;

    explicit LiveRig(PluginHost& owner) : host(owner) {}

    void step() {
        const double t = now();
        const double dt = std::min(t - last, 0.1);
        last = t;
        host.update();
        system.configure(config);
        system.update(dt, {}, clock, t);
        bool playing = !paused;
        if (system.syncTransport(playing)) {
            paused = !playing;
        }
        clock.advance(dt, !paused);
        pause(8);
    }

    bool until(const std::function<bool()>& done, double seconds) {
        const double end = now() + seconds;
        while (now() < end) {
            step();
            if (done()) {
                return true;
            }
        }
        return done();
    }

    void run(double seconds) {
        until([]() { return false; }, seconds);
    }
};

double beatDistance(double a, double b, double modulus) {
    double d = std::fmod(a - b, modulus);
    if (d < 0.0) {
        d += modulus;
    }
    return std::min(d, modulus - d);
}

void syncPluginEndToEnd(bool boxed) {
    const fs::path dir = syncDir(boxed ? "sync_e2e_boxed" : "sync_e2e_plain", boxed);
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded; }, 5.0));
    std::string error;
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
    CHECK(provider != nullptr);
    if (!provider) {
        return;
    }
    LiveRig rig(host);
    rig.system.setPluginSession(std::make_unique<nvj::PluginSyncSession>(provider));
    CHECK(rig.system.pluginSessionPresent());
    rig.config.mode = nvj::SyncMode::Auto;
    rig.config.plugin = true;
    rig.config.pluginQuantum = 4;
    rig.clock.setTempo(100.0);

    CHECK(rig.until([&]() { return rig.clock.active() == nvj::SyncSource::Plugin && rig.clock.locked(); }, 8.0));
    CHECK(std::fabs(rig.clock.bpm() - 120.0) < 0.3);
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Connected);
    std::vector<double> phaseErrors;
    for (int i = 0; i < 120; ++i) {
        rig.step();
        PluginSyncState state;
        double receivedAt = 0.0;
        unsigned long long sequence = 0;
        if (provider->latest(state, receivedAt, sequence)) {
            const double elapsed = std::max(0.0, nvj::pluginSyncClockSeconds() - receivedAt) + state.age;
            const double predicted = state.beat + elapsed * state.bpm / 60.0;
            phaseErrors.push_back(beatDistance(rig.clock.beat(), predicted, 4.0));
        }
    }
    std::sort(phaseErrors.begin(), phaseErrors.end());
    const double p95 = phaseErrors.empty() ? 99.0 : phaseErrors[std::min(phaseErrors.size() - 1, phaseErrors.size() * 95 / 100)];
    std::printf("sync plugin %s: clock %.2f BPM, phase error p95 %.4f beats, best %.4f over %zu frames\n", boxed ? "isolated" : "in process", rig.clock.bpm(), p95, phaseErrors.empty() ? 99.0 : phaseErrors.front(), phaseErrors.size());
    CHECK(phaseErrors.size() > 100);
    CHECK(p95 < 0.02 || !nvj_test::timingTrusted("the sync phase"));

    CHECK(setClock(host, "tempo", 150.0));
    CHECK(rig.until([&]() { return std::fabs(rig.clock.bpm() - 150.0) < 0.5; }, 8.0));
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    rig.config.mode = nvj::SyncMode::Manual;
    rig.config.pluginSendTempo = true;
    rig.run(0.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    rig.clock.setTempo(111.0);
    CHECK(rig.until([&]() {
        PluginSyncState state;
        double at = 0.0;
        unsigned long long seq = 0;
        return provider->latest(state, at, seq) && std::fabs(state.bpm - 111.0) < 0.001;
    }, 6.0));
    CHECK(provider->tempoRequests() >= 1);
    CHECK(std::fabs(rig.clock.bpm() - 111.0) < 0.5);

    rig.config.mode = nvj::SyncMode::Auto;
    rig.config.pluginSendTempo = false;
    rig.config.pluginStartStop = true;
    CHECK(rig.until([&]() { return rig.clock.active() == nvj::SyncSource::Plugin && std::fabs(rig.clock.bpm() - 111.0) < 0.5; }, 8.0));
    CHECK(setClock(host, "playing", 1.0));
    rig.run(1.0);
    CHECK(!rig.paused);
    CHECK(setClock(host, "playing", 0.0));
    CHECK(rig.until([&]() { return rig.paused; }, 4.0));
    CHECK(setClock(host, "playing", 1.0));
    CHECK(rig.until([&]() { return !rig.paused; }, 4.0));
    const unsigned long long transportBefore = provider->transportRequests();
    rig.paused = true;
    CHECK(rig.until([&]() {
        PluginSyncState state;
        double at = 0.0;
        unsigned long long seq = 0;
        return provider->latest(state, at, seq) && state.playing == 0;
    }, 4.0));
    CHECK(provider->transportRequests() > transportBefore);
    CHECK(rig.paused);

    CHECK(setClock(host, "mode", ModeOffline));
    CHECK(rig.until([&]() { return rig.clock.active() != nvj::SyncSource::Plugin; }, 6.0));
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Off);
    CHECK(provider->running() && !provider->failed());
    const double tempoDuringOutage = rig.clock.bpm();
    CHECK(tempoDuringOutage > 40.0 && tempoDuringOutage < 240.0);
    CHECK(setClock(host, "mode", ModeConnecting));
    rig.run(1.0);
    CHECK(rig.clock.active() != nvj::SyncSource::Plugin);
    CHECK(setClock(host, "mode", ModeActive));
    CHECK(rig.until([&]() { return rig.clock.active() == nvj::SyncSource::Plugin; }, 6.0));
    CHECK(setClock(host, "mode", ModeAlone));
    rig.run(2.5);
    CHECK(rig.clock.active() != nvj::SyncSource::Plugin);
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Alone);
    CHECK(setClock(host, "mode", ModeActive));
    CHECK(rig.until([&]() { return rig.clock.active() == nvj::SyncSource::Plugin; }, 6.0));

    CHECK(setClock(host, "mode", boxed ? ModeCrash : ModeHang));
    CHECK(rig.until([&]() { return provider->failed(); }, 10.0));
    CHECK(rig.until([&]() { return rig.clock.active() != nvj::SyncSource::Plugin; }, 6.0));
    CHECK(rig.system.pluginSessionPresent());
    if (boxed) {
        CHECK(provider->restarts() == 3);
        CHECK(contains(provider->error(), "the plugin process stopped"));
    }
    CHECK(rig.clock.bpm() > 40.0 && rig.clock.bpm() < 240.0);
    rig.system.setPluginSession(nullptr);
    CHECK(!provider->running());
    host.stopAll();
}

void testSyncPluginEndToEnd() {
    syncPluginEndToEnd(false);
    syncPluginEndToEnd(true);
}


void exampleSyncRound(bool boxed) {
    const fs::path dir = freshDir(boxed ? "example_sync_boxed" : "example_sync_plain");
    installPlugin(dir, "sync", NVJ_PLUGIN_EXAMPLE_SYNC, "nyrexvj-example-sync", 1, kPluginApiMinor, kSyncExtra);
    enablePlugins(dir, {"nyrexvj-example-sync"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example-sync"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example-sync") == PluginState::Loaded; }, 5.0));
    std::string error;
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("nyrexvj-example-sync/session", error);
    CHECK(provider != nullptr);
    if (!provider) {
        return;
    }
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE && s.participants == 2 && std::fabs(s.bpm - 124.0) < 0.001 && s.playing == 1; }, 3.0));
    PluginSyncState first;
    double at = 0.0;
    unsigned long long sequence = 0;
    CHECK(provider->latest(first, at, sequence));
    CHECK(waitFor(host, [&]() { PluginSyncState s; double a; unsigned long long q; return provider->latest(s, a, q) && s.beat > first.beat + 2.0; }, 4.0));
    provider->requestTempo(99.0);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return std::fabs(s.bpm - 99.0) < 0.001; }, 3.0));
    provider->requestPlaying(false);
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.playing == 0; }, 3.0));
    PluginValue value;
    value.number = 0.0;
    CHECK(host.setTypedParameter("nyrexvj-example-sync/session", "connected", value));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_OFFLINE; }, 3.0));
    value.number = 1.0;
    CHECK(host.setTypedParameter("nyrexvj-example-sync/session", "connected", value));
    value.number = 0.0;
    CHECK(host.setTypedParameter("nyrexvj-example-sync/session", "peers", value));
    CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ALONE && s.participants == 1; }, 3.0));
    provider->stop();
    host.stopAll();
}

void testExampleSyncPlugin() {
    exampleSyncRound(false);
    exampleSyncRound(true);
}

void testCompat11Plugin() {
    const fs::path dir = freshDir("compat11");
    installPlugin(dir, "old", NVJ_PLUGIN_COMPAT11, "nyrexvj-example", 1, 1, "\"requires\":[\"source.modulation\",\"source.frame\",\"host.audio\",\"host.parameters\"],");
    enablePlugins(dir, {"nyrexvj-example"});
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 5.0));
    const PluginInfo* info = host.find("nyrexvj-example");
    CHECK(info != nullptr && !info->sources.empty());
    if (info != nullptr) {
        for (const PluginSourceDesc& source : info->sources) {
            CHECK(!source.typed && source.params.size() == source.parameterCount && source.kind != kPluginSourceKindSync);
        }
        CHECK(pluginEffectiveCategory(*info) != "sync.provider");
    }
    host.assignModulation(0, "nyrexvj-example/pulse");
    host.setParameter("nyrexvj-example/pulse", 1, 0.0f);
    float lowest = 2.0f;
    float highest = -1.0f;
    const double start = now();
    while (now() - start < 0.6) {
        host.update();
        const float value = host.modulation(0);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        pause(5);
    }
    CHECK(highest - lowest > 0.01f);
    CHECK(!host.modulationStats(0).failed);
    PluginValue ignored;
    CHECK(!host.typedParameter("nyrexvj-example/pulse", "p1", ignored));
    host.stopAll();
}

const char* kCompat11Extra = "\"requires\":[\"source.modulation\",\"source.frame\",\"host.audio\",\"host.parameters\"],";

void installOldPlugins(const fs::path& dir) {
    installPlugin(dir, "old11", NVJ_PLUGIN_COMPAT11, "nyrexvj-example", 1, 1, kCompat11Extra);
    installPlugin(dir, "old10", NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 1, 0);
}

bool takeOneFrame(PluginHost& host, const std::string& key, double seconds) {
    std::string error;
    std::unique_ptr<LiveSource> source = host.openFrameSource(key, error);
    if (source == nullptr) {
        return false;
    }
    LiveFrame frame;
    bool got = false;
    const double end = now() + seconds;
    while (now() < end && !got) {
        host.update();
        got = source->take(frame);
        pause(5);
    }
    const bool shaped = got && frame.width == kPluginFrameWidth && frame.height == kPluginFrameHeight;
    source->stop();
    return shaped;
}

void oldPluginsNextToASyncSource(bool boxed) {
    const fs::path dir = syncDir(boxed ? "old_next_to_sync_boxed" : "old_next_to_sync_plain", boxed);
    installOldPlugins(dir);
    enablePlugins(dir, {"nyrexvj-example", "nyrexvj-legacy"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example", "nyrexvj-legacy"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-sync") == PluginState::Loaded && stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; }, 8.0));
    std::string error;
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("test-sync/clock", error);
    CHECK(provider != nullptr);
    if (!provider) {
        return;
    }
    host.assignModulation(0, "nyrexvj-example/pulse");
    host.assignModulation(1, "nyrexvj-legacy/level");
    LiveRig rig(host);
    rig.system.setPluginSession(std::make_unique<nvj::PluginSyncSession>(provider));
    rig.config.mode = nvj::SyncMode::Auto;
    rig.config.plugin = true;
    CHECK(rig.until([&]() { return rig.clock.active() == nvj::SyncSource::Plugin && rig.clock.locked(); }, 8.0));
    float lowest = 2.0f;
    float highest = -1.0f;
    const double end = now() + 1.5;
    while (now() < end) {
        rig.step();
        const float value = host.modulation(0);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        const float legacy = host.modulation(1);
        CHECK(legacy >= 0.0f && legacy <= 1.0f);
    }
    CHECK(highest - lowest > 0.01f);
    CHECK(!host.modulationStats(0).failed && !host.modulationStats(1).failed);
    CHECK(takeOneFrame(host, "nyrexvj-example/plasma", 4.0));
    CHECK(takeOneFrame(host, "nyrexvj-legacy/tone", 4.0));
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    CHECK(provider->running() && !provider->failed());
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-legacy") == PluginState::Loaded && stateOf(host, "test-sync") == PluginState::Loaded);
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Connected);
    rig.system.setPluginSession(nullptr);
    host.stopAll();
}

void oldPluginAsSyncSource(bool boxed) {
    const fs::path dir = freshDir(boxed ? "old_as_sync_boxed" : "old_as_sync_plain");
    installOldPlugins(dir);
    enablePlugins(dir, {"nyrexvj-example", "nyrexvj-legacy"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example", "nyrexvj-legacy"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-legacy") == PluginState::Loaded; }, 8.0));
    std::string error;
    CHECK(host.openSyncProvider("nyrexvj-example/pulse", error) == nullptr);
    CHECK(contains(error, "pulse") && contains(error, "modulation source") && contains(error, "sync source"));
    error.clear();
    CHECK(host.openSyncProvider("nyrexvj-example/plasma", error) == nullptr);
    CHECK(contains(error, "image source") && contains(error, "sync source"));
    error.clear();
    CHECK(host.openSyncProvider("nyrexvj-legacy/level", error) == nullptr);
    CHECK(contains(error, "modulation source") && contains(error, "sync source"));
    error.clear();
    CHECK(host.openSyncProvider("nyrexvj-legacy/nothing", error) == nullptr);
    CHECK(contains(error, "no source called nothing"));
    error.clear();
    CHECK(host.openSyncProvider("not-installed/x", error) == nullptr);
    CHECK(!error.empty());
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-legacy") == PluginState::Loaded);
    host.assignModulation(0, "nyrexvj-example/pulse");
    host.setParameter("nyrexvj-example/pulse", 1, 0.0f);
    float lowest = 2.0f;
    float highest = -1.0f;
    const double end = now() + 0.8;
    while (now() < end) {
        host.update();
        const float value = host.modulation(0);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        pause(5);
    }
    CHECK(highest - lowest > 0.01f);
    CHECK(!host.modulationStats(0).failed);
    host.stopAll();
}

void oldPluginRound(bool boxed) {
    const fs::path dir = freshDir(boxed ? "compat11_boxed" : "compat11_plain");
    installPlugin(dir, "old11", NVJ_PLUGIN_COMPAT11, "nyrexvj-example", 1, 1, kCompat11Extra);
    enablePlugins(dir, {"nyrexvj-example"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 8.0));
    const PluginInfo* info = host.find("nyrexvj-example");
    CHECK(info != nullptr && info->entry.manifest.apiMinor == 1 && info->sources.size() == 2);
    if (info != nullptr) {
        for (const PluginSourceDesc& source : info->sources) {
            CHECK(!source.typed && source.parameterCount <= kPluginParameters && source.kind != kPluginSourceKindSync);
        }
    }
    CHECK(host.isolated("nyrexvj-example") == boxed);
    host.assignModulation(0, "nyrexvj-example/pulse");
    host.setParameter("nyrexvj-example/pulse", 0, 1.0f);
    float lowest = 2.0f;
    float highest = -1.0f;
    const double end = now() + 1.0;
    while (now() < end) {
        host.update();
        const float value = host.modulation(0);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        pause(5);
    }
    CHECK(highest - lowest > 0.01f);
    CHECK(takeOneFrame(host, "nyrexvj-example/plasma", 4.0));
    CHECK(!host.modulationStats(0).failed);
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testOldPluginsInBothModes() {
    oldPluginRound(false);
    oldPluginRound(true);
    oldPluginsNextToASyncSource(false);
    oldPluginsNextToASyncSource(true);
    oldPluginAsSyncSource(false);
    oldPluginAsSyncSource(true);
}

const char* kEffectExtra = "\"category\":\"effect.video\",\"requires\":[\"effect.video\",\"frame.process\",\"parameters.typed\"],";

std::vector<uint8_t> testPicture(int width, int height, unsigned seed, bool translucent) {
    std::vector<uint8_t> pixels(plugintable::effectPictureBytes(width, height));
    unsigned state = seed * 2654435761u + 12345u;
    for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
        state = state * 1664525u + 1013904223u;
        const unsigned alpha = translucent ? 128u + ((state >> 24) % 128u) : 255u;
        pixels[i + 3] = static_cast<uint8_t>(alpha);
        for (size_t c = 0; c < 3; ++c) {
            state = state * 1664525u + 1013904223u;
            pixels[i + c] = static_cast<uint8_t>(((state >> 16) & 255u) * alpha / 255u);
        }
    }
    return pixels;
}

bool pictureWithin(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int tolerance) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])) > tolerance) {
            return false;
        }
    }
    return true;
}

bool pumpEffect(PluginHost& host, PluginEffect& effect, const std::vector<uint8_t>& input, int width, int height, const std::function<bool(const PluginEffectResult&)>& done, double seconds, PluginEffectResult* last = nullptr) {
    const double end = now() + seconds;
    PluginEffectResult result;
    while (now() < end) {
        host.update();
        if (effect.failed()) {
            return false;
        }
        if (effect.wantsInput()) {
            effect.submit(input.data(), width, height);
        }
        if (effect.take(result)) {
            if (last != nullptr) {
                *last = result;
            }
            if (done(result)) {
                return true;
            }
        }
        pause(1);
    }
    return false;
}

bool effectResult(PluginHost& host, PluginEffect& effect, unsigned long long& submitted, const std::vector<uint8_t>& input, int width, int height, PluginEffectResult& out, double seconds) {
    const double end = now() + seconds;
    while (now() < end && !effect.wantsInput() && effect.running()) {
        host.update();
        pause(1);
    }
    if (!effect.submit(input.data(), width, height)) {
        return false;
    }
    ++submitted;
    while (now() < end) {
        host.update();
        if (effect.take(out) && out.sequence >= submitted) {
            return true;
        }
        if (effect.failed()) {
            return false;
        }
        pause(1);
    }
    return false;
}

std::array<float, kPluginParameters> effectSlots(float a, float b, float c, float d) {
    std::array<float, kPluginParameters> values{};
    values[0] = a;
    values[1] = b;
    values[2] = c;
    values[3] = d;
    return values;
}

void testEffectPictureConversion() {
    CHECK(plugintable::effectPictureSizeValid(1, 1));
    CHECK(plugintable::effectPictureSizeValid(kPluginEffectMaxWidth, kPluginEffectMaxHeight));
    CHECK(!plugintable::effectPictureSizeValid(0, 1));
    CHECK(!plugintable::effectPictureSizeValid(1, 0));
    CHECK(!plugintable::effectPictureSizeValid(-1, 4));
    CHECK(!plugintable::effectPictureSizeValid(4, -1));
    CHECK(!plugintable::effectPictureSizeValid(kPluginEffectMaxWidth + 1, 10));
    CHECK(!plugintable::effectPictureSizeValid(10, kPluginEffectMaxHeight + 1));
    CHECK(plugintable::effectPictureBytes(3, 2) == 24);
    CHECK(plugintable::effectPictureBytes(kPluginEffectMaxWidth, kPluginEffectMaxHeight) == static_cast<size_t>(1920) * 1080 * 4);
    std::vector<uint8_t> engine(24, 0);
    for (int x = 0; x < 3; ++x) {
        engine[static_cast<size_t>(x) * 4] = static_cast<uint8_t>(10 + x);
        engine[static_cast<size_t>(x) * 4 + 3] = 255;
        engine[12 + static_cast<size_t>(x) * 4] = static_cast<uint8_t>(40 + x);
        engine[12 + static_cast<size_t>(x) * 4 + 3] = 255;
    }
    std::vector<uint8_t> plugin(24, 0xEE);
    plugintable::pictureToPlugin(engine.data(), 3, 2, plugin.data());
    CHECK(plugin[0] == 40 && plugin[4] == 41 && plugin[8] == 42);
    CHECK(plugin[12] == 10 && plugin[16] == 11 && plugin[20] == 12);
    CHECK(plugin[3] == 255 && plugin[15] == 255);
    std::vector<uint8_t> back(24, 0xEE);
    plugintable::pictureFromPlugin(plugin.data(), 3, 2, back.data());
    CHECK(back == engine);
    const uint8_t soft[8] = {64, 32, 0, 128, 9, 9, 9, 0};
    uint8_t straight[8] = {};
    plugintable::pictureToPlugin(soft, 2, 1, straight);
    CHECK(std::abs(static_cast<int>(straight[0]) - 128) <= 1 && std::abs(static_cast<int>(straight[1]) - 64) <= 1 && straight[2] == 0 && straight[3] == 128);
    CHECK(straight[4] == 0 && straight[5] == 0 && straight[6] == 0 && straight[7] == 0);
    uint8_t again[8] = {};
    plugintable::pictureFromPlugin(straight, 2, 1, again);
    CHECK(std::abs(static_cast<int>(again[0]) - 64) <= 1 && std::abs(static_cast<int>(again[1]) - 32) <= 1 && again[3] == 128);
    CHECK(again[4] == 0 && again[5] == 0 && again[6] == 0 && again[7] == 0);
    unsigned state = 7;
    int bad = 0;
    for (int round = 0; round < 300; ++round) {
        state = state * 1664525u + 1013904223u;
        const int width = 1 + static_cast<int>((state >> 8) % 40u);
        state = state * 1664525u + 1013904223u;
        const int height = 1 + static_cast<int>((state >> 8) % 40u);
        const bool translucent = (round % 2) == 1;
        const std::vector<uint8_t> input = testPicture(width, height, static_cast<unsigned>(round), translucent);
        std::vector<uint8_t> middle(input.size());
        std::vector<uint8_t> output(input.size());
        plugintable::pictureToPlugin(input.data(), width, height, middle.data());
        plugintable::pictureFromPlugin(middle.data(), width, height, output.data());
        if (!pictureWithin(input, output, translucent ? 2 : 0)) {
            ++bad;
        }
    }
    CHECK(bad == 0);
}

void effectLoadChecks() {
    const fs::path dir = freshDir("effect_load");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 5.0));
    const PluginInfo* info = host.find("test-effect");
    CHECK(info != nullptr && info->sources.size() == 1);
    if (info != nullptr && info->sources.size() == 1) {
        const PluginSourceDesc& source = info->sources[0];
        CHECK(source.kind == kPluginSourceKindEffect && source.typed && source.params.size() == 5 && source.key == "test-effect/mix");
        CHECK(pluginEffectiveCategory(*info) == "effect.video");
        CHECK(info->entry.manifest.category == "effect.video" && info->entry.manifest.apiMinor == kPluginApiMinor);
    }
    std::string error;
    CHECK(host.openFrameSource("test-effect/mix", error) == nullptr);
    CHECK(contains(error, "video effect") && contains(error, "image source"));
    error.clear();
    CHECK(host.openSyncProvider("test-effect/mix", error) == nullptr);
    CHECK(contains(error, "video effect") && contains(error, "sync source"));
    error.clear();
    CHECK(host.openEffect("test-effect/nothing", error) == nullptr);
    CHECK(contains(error, "no source called nothing"));
    error.clear();
    CHECK(host.openEffect("not-installed/x", error) == nullptr);
    CHECK(!error.empty());
    host.assignModulation(0, "test-effect/mix");
    CHECK(host.modulation(0) == 0.0f);
    host.stopAll();
}

void effectManifestChecks() {
    struct Case {
        const char* name;
        const char* extra;
        unsigned minor;
        const char* message;
    };
    const Case cases[] = {
        {"nocategory", "\"requires\":[\"effect.video\",\"frame.process\",\"parameters.typed\"],", kPluginApiMinor, "effect.video"},
        {"wrongcategory", "\"category\":\"control.input\",\"requires\":[\"effect.video\",\"frame.process\",\"parameters.typed\"],", kPluginApiMinor, "control.input"},
        {"oldminor", "\"category\":\"effect.video\",\"requires\":[\"effect.video\",\"frame.process\",\"parameters.typed\"],", 2, "1.3"},
    };
    for (const Case& item : cases) {
        const fs::path dir = freshDir(std::string("effect_manifest_") + item.name);
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, item.minor, item.extra);
        enablePlugins(dir, {"test-effect"});
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return settled(host, "test-effect"); }, 5.0));
        CHECK(stateOf(host, "test-effect") != PluginState::Loaded);
        CHECK(contains(messageOf(host, "test-effect"), item.message));
        std::string error;
        CHECK(host.openEffect("test-effect/mix", error) == nullptr);
        CHECK(!error.empty());
        host.stopAll();
    }
    const char* tableFaults[] = {"noprocess", "entryfail"};
    for (const char* fault : tableFaults) {
        for (const bool boxed : {false, true}) {
            const fs::path dir = freshDir(std::string("effect_table_") + fault + (boxed ? "_boxed" : "_plain"));
            installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
            enablePlugins(dir, {"test-effect"});
            if (boxed) {
                isolate(dir, {"test-effect"});
            }
            EnvGuard guard("NVJ_EFFECT_FAULT", fault);
            PluginHost host(dir, true, workerLimits());
            CHECK(waitFor(host, [&]() { return settled(host, "test-effect"); }, 5.0));
            CHECK(stateOf(host, "test-effect") == PluginState::Failed);
            CHECK(!messageOf(host, "test-effect").empty());
            std::string error;
            CHECK(host.openEffect("test-effect/mix", error) == nullptr);
            host.stopAll();
        }
    }
}

void effectRoundTrip(bool boxed) {
    const fs::path dir = freshDir(boxed ? "effect_round_boxed" : "effect_round_plain");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    if (boxed) {
        isolate(dir, {"test-effect"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
    CHECK(host.isolated("test-effect") == boxed);
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    CHECK(effect->running() && !effect->failed());
    const int width = 64;
    const int height = 36;
    const std::vector<uint8_t> input = testPicture(width, height, 3, false);
    unsigned long long submitted = 0;
    PluginEffectResult result;
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    CHECK(result.width == width && result.height == height && result.pixels == input);
    effect->setParameters(effectSlots(0.5f, 0.0f, 0.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    std::vector<uint8_t> half = input;
    for (size_t i = 0; i < half.size(); i += 4) {
        for (size_t c = 0; c < 3; ++c) {
            half[i + c] = static_cast<uint8_t>(static_cast<double>(input[i + c]) * 0.5 + 0.5);
        }
    }
    CHECK(pictureWithin(result.pixels, half, 1));
    effect->setParameters(effectSlots(1.0f, 1.0f, 0.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    bool lastRowMarked = true;
    bool restKept = true;
    const size_t rowBytes = static_cast<size_t>(width) * 4u;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t at = static_cast<size_t>(y) * rowBytes + static_cast<size_t>(x) * 4u;
            if (y == height - 1) {
                lastRowMarked = lastRowMarked && result.pixels[at] == 255 && result.pixels[at + 1] == 0 && result.pixels[at + 2] == 255 && result.pixels[at + 3] == 255;
            } else {
                restKept = restKept && std::equal(result.pixels.begin() + static_cast<std::ptrdiff_t>(at), result.pixels.begin() + static_cast<std::ptrdiff_t>(at) + 4, input.begin() + static_cast<std::ptrdiff_t>(at));
            }
        }
    }
    CHECK(lastRowMarked);
    CHECK(restKept);
    effect->setParameters(effectSlots(1.0f, 0.0f, 0.3f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    bool blueRaised = true;
    for (size_t i = 0; i < input.size(); i += 4) {
        const int expected = std::min(255, static_cast<int>(input[i + 2]) + 3);
        blueRaised = blueRaised && result.pixels[i + 2] == expected && result.pixels[i] == input[i] && result.pixels[i + 1] == input[i + 1];
    }
    CHECK(blueRaised);
    PluginValue mode;
    mode.number = 1.0;
    CHECK(host.setTypedParameter("test-effect/mix", "mode", mode));
    effect->setParameters(effectSlots(1.0f, 0.0f, 0.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    bool swapped = true;
    for (size_t i = 0; i < input.size(); i += 4) {
        swapped = swapped && result.pixels[i] == input[i + 2] && result.pixels[i + 2] == input[i] && result.pixels[i + 1] == input[i + 1];
    }
    CHECK(swapped);
    const PluginRunStats stats = effect->stats();
    CHECK(stats.frames >= 5 && !stats.failed && stats.restarts == 0 && stats.isolated == boxed);
    CHECK(stats.lastLatencyMs > 0.0 && stats.maxLatencyMs >= stats.lastLatencyMs);
    CHECK(effect->wantsInput());
    CHECK(effect->submit(input.data(), width, height));
    effect->stop();
    CHECK(!effect->running() && !effect->submit(input.data(), width, height) && !effect->wantsInput());
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testEffectRoundTrip() {
    effectRoundTrip(false);
    effectRoundTrip(true);
}

void effectLatestWins(bool boxed) {
    if (!nvj_test::timingTrusted("the effect queue")) {
        return;
    }
    const fs::path dir = freshDir(boxed ? "effect_latest_boxed" : "effect_latest_plain");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    if (boxed) {
        isolate(dir, {"test-effect"});
    }
    EnvGuard guard("NVJ_EFFECT_FAULT", "delay");
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    const std::vector<uint8_t> first = testPicture(16, 8, 1, false);
    const std::vector<uint8_t> second = testPicture(16, 8, 2, false);
    const std::vector<uint8_t> third = testPicture(16, 8, 3, false);
    CHECK(effect->submit(first.data(), 16, 8));
    CHECK(waitFor(host, [&]() { return effect->wantsInput(); }, 5.0));
    CHECK(effect->submit(second.data(), 16, 8));
    CHECK(effect->submit(third.data(), 16, 8));
    CHECK(!effect->wantsInput());
    bool sawSecond = false;
    bool sawThird = false;
    PluginEffectResult result;
    const double end = now() + 6.0;
    while (now() < end && !sawThird) {
        host.update();
        if (effect->take(result)) {
            sawSecond = sawSecond || result.sequence == 2;
            if (result.sequence == 3) {
                sawThird = true;
                CHECK(result.pixels == third);
            }
        }
        pause(1);
    }
    CHECK(sawThird);
    CHECK(!sawSecond);
    CHECK(effect->stats().frames == 2);
    effect->stop();
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void testEffectLatestWins() {
    effectLatestWins(false);
    effectLatestWins(true);
}

void effectFaultRound(bool boxed) {
    struct Fault {
        const char* mode;
        PluginErrorKind kind;
        const char* text;
        bool both;
    };
    const Fault faults[] = {
        {"fail", PluginErrorKind::CallFailed, "process_frame returned an error", true},
        {"slow", PluginErrorKind::Timeout, "", true},
        {"framechange", PluginErrorKind::BadOutput, "frame", true},
        {"pixelformat", PluginErrorKind::BadOutput, "frame", true},
        {"guard", PluginErrorKind::Guard, "outside", true},
        {"crash", PluginErrorKind::Crash, "", false},
        {"createfail", PluginErrorKind::CallFailed, "create", true},
    };
    for (const Fault& fault : faults) {
        if (!fault.both && !boxed) {
            continue;
        }
        const fs::path dir = freshDir(std::string("effect_fault_") + fault.mode + (boxed ? "_boxed" : "_plain"));
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
        installPlugin(dir, "good", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example");
        enablePlugins(dir, {"test-effect", "nyrexvj-example"});
        if (boxed) {
            isolate(dir, {"test-effect"});
        }
        PluginLimits limits = workerLimits();
        limits.workerRestarts = 2;
        PluginHost host(dir, true, limits);
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded && stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 8.0));
        EnvGuard guard("NVJ_EFFECT_FAULT", fault.mode);
        std::string error;
        std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
        CHECK(effect != nullptr);
        if (!effect) {
            continue;
        }
        const std::vector<uint8_t> input = testPicture(16, 8, 5, false);
        const bool produced = pumpEffect(host, *effect, input, 16, 8, [](const PluginEffectResult&) { return true; }, 3.0);
        CHECK(!produced);
        CHECK(waitFor(host, [&]() { return effect->failed(); }, 8.0));
        CHECK(effect->errorKind() == fault.kind);
        CHECK(contains(effect->error(), fault.text));
        CHECK(!effect->running() && !effect->wantsInput() && !effect->submit(input.data(), 16, 8));
        CHECK(effect->stats().failed);
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Failed; }, 5.0));
        CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded);
        error.clear();
        CHECK(host.openEffect("test-effect/mix", error) == nullptr);
        CHECK(!error.empty());
        effect->stop();
        host.stopAll();
        CHECK(host.waitForThreads(5.0) == 0);
    }
}

void testEffectFaults() {
    effectFaultRound(false);
    effectFaultRound(true);
}

void testEffectFaultsDoNotStick() {
    const fs::path dir = freshDir("effect_fault_restart");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    const std::vector<uint8_t> input = testPicture(16, 8, 9, false);
    {
        EnvGuard guard("NVJ_EFFECT_FAULT", "fail");
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 5.0));
        std::string error;
        std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
        CHECK(effect != nullptr);
        if (effect) {
            CHECK(!pumpEffect(host, *effect, input, 16, 8, [](const PluginEffectResult&) { return true; }, 3.0));
            CHECK(effect->failed());
        }
        host.stopAll();
    }
    PluginHost again(dir, true, workerLimits());
    CHECK(waitFor(again, [&]() { return stateOf(again, "test-effect") == PluginState::Loaded; }, 5.0));
    std::string error;
    std::unique_ptr<PluginEffect> effect = again.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    if (effect) {
        CHECK(pumpEffect(again, *effect, input, 16, 8, [&](const PluginEffectResult& r) { return r.pixels == input; }, 4.0));
        effect->stop();
    }
    again.stopAll();
}

void testEffectParameterFault() {
    for (const bool boxed : {false, true}) {
        const fs::path dir = freshDir(boxed ? "effect_setfail_boxed" : "effect_setfail_plain");
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
        enablePlugins(dir, {"test-effect"});
        if (boxed) {
            isolate(dir, {"test-effect"});
        }
        EnvGuard guard("NVJ_EFFECT_FAULT", "setfail");
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
        std::string error;
        std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
        CHECK(effect != nullptr);
        if (!effect) {
            continue;
        }
        const std::vector<uint8_t> input = testPicture(16, 8, 4, false);
        effect->setParameters(effectSlots(1.0f, 0.0f, 0.2f, 0.0f));
        CHECK(pumpEffect(host, *effect, input, 16, 8, [](const PluginEffectResult&) { return true; }, 4.0));
        effect->setParameters(effectSlots(1.0f, 0.0f, 0.9f, 0.0f));
        pumpEffect(host, *effect, input, 16, 8, [](const PluginEffectResult&) { return false; }, 1.5);
        CHECK(waitFor(host, [&]() { return effect->failed(); }, 5.0));
        CHECK(contains(effect->error(), "set_parameter"));
        effect->stop();
        host.stopAll();
        CHECK(host.waitForThreads(5.0) == 0);
    }
}

void testEffectUntouchedOutputIsZero() {
    for (const bool boxed : {false, true}) {
        const fs::path dir = freshDir(boxed ? "effect_zero_boxed" : "effect_zero_plain");
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
        enablePlugins(dir, {"test-effect"});
        if (boxed) {
            isolate(dir, {"test-effect"});
        }
        EnvGuard guard("NVJ_EFFECT_FAULT", "untouched");
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
        std::string error;
        std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
        CHECK(effect != nullptr);
        if (!effect) {
            continue;
        }
        const std::vector<uint8_t> input = testPicture(16, 8, 6, false);
        unsigned long long submitted = 0;
        PluginEffectResult result;
        CHECK(effectResult(host, *effect, submitted, input, 16, 8, result, 6.0));
        CHECK(result.pixels.size() == input.size() && std::all_of(result.pixels.begin(), result.pixels.end(), [](uint8_t v) { return v == 0; }));
        effect->stop();
        host.stopAll();
    }
}

void testEffectCrashRecovers() {
    const fs::path dir = freshDir("effect_crashonce");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    isolate(dir, {"test-effect"});
    const std::string marker = (dir / "marker.txt").string();
    EnvGuard mode("NVJ_EFFECT_FAULT", "crashonce");
    EnvGuard guard("NVJ_EFFECT_MARKER", marker.c_str());
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    const std::vector<uint8_t> input = testPicture(16, 8, 8, false);
    CHECK(pumpEffect(host, *effect, input, 16, 8, [&](const PluginEffectResult& r) { return r.pixels == input; }, 8.0));
    CHECK(effect->stats().restarts == 1);
    CHECK(!effect->failed());
    CHECK(fs::exists(marker));
    CHECK(stateOf(host, "test-effect") == PluginState::Loaded);
    effect->stop();
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
}

void testEffectLimits() {
    for (const bool boxed : {false, true}) {
        const fs::path dir = freshDir(boxed ? "effect_limits_boxed" : "effect_limits_plain");
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
        enablePlugins(dir, {"test-effect"});
        if (boxed) {
            isolate(dir, {"test-effect"});
        }
        PluginLimits limits = workerLimits();
        limits.instancesPerPlugin = 2;
        PluginHost host(dir, true, limits);
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
        std::string error;
        std::unique_ptr<PluginEffect> one = host.openEffect("test-effect/mix", error);
        std::unique_ptr<PluginEffect> two = host.openEffect("test-effect/mix", error);
        CHECK(one != nullptr && two != nullptr);
        error.clear();
        std::unique_ptr<PluginEffect> three = host.openEffect("test-effect/mix", error);
        CHECK(three == nullptr && contains(error, "limit") && contains(error, "2"));
        if (!one) {
            continue;
        }
        const uint8_t pixel[4] = {1, 2, 3, 255};
        CHECK(!one->submit(nullptr, 1, 1));
        CHECK(!one->submit(pixel, 0, 1));
        CHECK(!one->submit(pixel, 1, 0));
        CHECK(!one->submit(pixel, -4, 1));
        CHECK(!one->submit(pixel, kPluginEffectMaxWidth + 1, 1));
        CHECK(!one->submit(pixel, 1, kPluginEffectMaxHeight + 1));
        CHECK(one->wantsInput());
        unsigned long long submitted = 0;
        PluginEffectResult result;
        const std::vector<uint8_t> tiny = testPicture(1, 1, 2, false);
        CHECK(effectResult(host, *one, submitted, tiny, 1, 1, result, 5.0));
        CHECK(result.width == 1 && result.height == 1 && result.pixels == tiny);
        const std::vector<uint8_t> odd = testPicture(7, 5, 2, true);
        CHECK(effectResult(host, *one, submitted, odd, 7, 5, result, 5.0));
        CHECK(result.width == 7 && result.height == 5 && pictureWithin(result.pixels, odd, 2));
        const std::vector<uint8_t> wide = testPicture(kPluginEffectMaxWidth, kPluginEffectMaxHeight, 4, false);
        const double begin = now();
        CHECK(effectResult(host, *one, submitted, wide, kPluginEffectMaxWidth, kPluginEffectMaxHeight, result, 10.0));
        const double took = now() - begin;
        CHECK(result.width == kPluginEffectMaxWidth && result.height == kPluginEffectMaxHeight && result.pixels == wide);
        std::fprintf(stderr, "  [info] effect 1920x1080 round trip %s: %.1f ms, last latency %.1f ms\n", boxed ? "isolated" : "in-process", took * 1000.0, one->stats().lastLatencyMs);
        const std::vector<uint8_t> small = testPicture(32, 18, 4, false);
        CHECK(effectResult(host, *one, submitted, small, 32, 18, result, 5.0));
        CHECK(result.width == 32 && result.height == 18 && result.pixels == small);
        one->stop();
        two->stop();
        host.stopAll();
        CHECK(host.waitForThreads(5.0) == 0);
    }
}

void testEffectRandomPictures() {
    const fs::path dir = freshDir("effect_random");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    unsigned state = 99;
    unsigned long long submitted = 0;
    int bad = 0;
    for (int round = 0; round < 120; ++round) {
        state = state * 1664525u + 1013904223u;
        const int width = 1 + static_cast<int>((state >> 8) % 70u);
        state = state * 1664525u + 1013904223u;
        const int height = 1 + static_cast<int>((state >> 8) % 70u);
        const bool translucent = (round % 3) == 1;
        const std::vector<uint8_t> input = testPicture(width, height, static_cast<unsigned>(round) + 40u, translucent);
        PluginEffectResult result;
        if (!effectResult(host, *effect, submitted, input, width, height, result, 5.0) || result.width != width || result.height != height || !pictureWithin(result.pixels, input, translucent ? 2 : 0)) {
            ++bad;
        }
    }
    CHECK(bad == 0);
    CHECK(!effect->failed());
    effect->stop();
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void exampleEffectRound(bool boxed) {
    const fs::path dir = freshDir(boxed ? "example_effect_boxed" : "example_effect_plain");
    const fs::path folder = pluginsFolder(dir) / "example-effect";
    std::error_code ec;
    fs::create_directories(folder, ec);
    fs::copy_file(NVJ_PLUGIN_EXAMPLE_EFFECT, folder / fs::path(NVJ_PLUGIN_EXAMPLE_EFFECT).filename(), fs::copy_options::overwrite_existing, ec);
    fs::copy_file(NVJ_PLUGIN_EXAMPLE_EFFECT_MANIFEST, folder / "plugin.json", fs::copy_options::overwrite_existing, ec);
    enablePlugins(dir, {"nyrexvj-example-effect"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example-effect"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example-effect") == PluginState::Loaded; }, 8.0));
    const PluginInfo* info = host.find("nyrexvj-example-effect");
    CHECK(info != nullptr && info->sources.size() == 1);
    if (info == nullptr || info->sources.size() != 1) {
        return;
    }
    CHECK(info->sources[0].kind == kPluginSourceKindEffect && info->sources[0].params.size() == 4);
    CHECK(pluginEffectiveCategory(*info) == "effect.video");
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("nyrexvj-example-effect/tone", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    const int width = 24;
    const int height = 10;
    const std::vector<uint8_t> input = testPicture(width, height, 11, false);
    unsigned long long submitted = 0;
    PluginEffectResult result;
    effect->setParameters(effectSlots(0.5f, 0.0f, 0.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    CHECK(result.pixels == input);
    effect->setParameters(effectSlots(0.5f, 1.0f, 0.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    bool inverted = true;
    for (size_t i = 0; i < input.size(); i += 4) {
        for (size_t c = 0; c < 3; ++c) {
            inverted = inverted && std::abs(static_cast<int>(result.pixels[i + c]) - (255 - static_cast<int>(input[i + c]))) <= 1;
        }
    }
    CHECK(inverted);
    effect->setParameters(effectSlots(0.5f, 0.0f, 1.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    bool flipped = true;
    const size_t rowBytes = static_cast<size_t>(width) * 4u;
    for (int y = 0; y < height; ++y) {
        flipped = flipped && std::equal(result.pixels.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(y) * rowBytes), result.pixels.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(y + 1) * rowBytes), input.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(height - 1 - y) * rowBytes));
    }
    CHECK(flipped);
    PluginValue channel;
    channel.number = 1.0;
    CHECK(host.setTypedParameter("nyrexvj-example-effect/tone", "channels", channel));
    effect->setParameters(effectSlots(0.5f, 0.0f, 0.0f, 0.0f));
    CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
    bool onlyRed = true;
    for (size_t i = 0; i < input.size(); i += 4) {
        onlyRed = onlyRed && result.pixels[i] == input[i] && result.pixels[i + 1] == 0 && result.pixels[i + 2] == 0 && result.pixels[i + 3] == input[i + 3];
    }
    CHECK(onlyRed);
    effect->stop();
    host.stopAll();
    CHECK(host.waitForThreads(3.0) == 0);
}

void gpuEffectRound(bool boxed) {
    const fs::path dir = freshDir(boxed ? "example_gpu_effect_boxed" : "example_gpu_effect_plain");
    const fs::path folder = pluginsFolder(dir) / "example-gpu-effect";
    std::error_code ec;
    fs::create_directories(folder, ec);
    fs::copy_file(NVJ_PLUGIN_EXAMPLE_GPU_EFFECT, folder / fs::path(NVJ_PLUGIN_EXAMPLE_GPU_EFFECT).filename(), fs::copy_options::overwrite_existing, ec);
    fs::copy_file(fs::path(NVJ_PLUGIN_EXAMPLE_GPU_EFFECT).parent_path() / "plugin.json", folder / "plugin.json", fs::copy_options::overwrite_existing, ec);
    enablePlugins(dir, {"nyrexvj-example-gpu-effect"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example-gpu-effect"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example-gpu-effect") == PluginState::Loaded; }, 8.0));
    const PluginInfo* info = host.find("nyrexvj-example-gpu-effect");
    CHECK(info != nullptr && info->sources.size() == 1);
    if (info == nullptr || info->sources.size() != 1) {
        return;
    }
    const PluginSourceDesc& source = info->sources[0];
    CHECK(source.kind == kPluginSourceKindEffect && source.params.size() == 2);
    const std::vector<std::string> used = pluginUsedCapabilities(*info);
    const bool usesGpu = std::find(used.begin(), used.end(), std::string(NYREXVJ_CAP_EFFECT_GPU_PASSES)) != used.end();
    if (boxed) {
        CHECK(source.gpuPasses.empty() && contains(source.gpuNote, "process of its own"));
        CHECK(!usesGpu);
    } else {
        CHECK(source.gpuPasses.size() == 1 && source.gpuNote.empty());
        if (source.gpuPasses.size() == 1) {
            CHECK(source.gpuPasses[0].feedback && source.gpuPasses[0].scale == 1.0f && contains(source.gpuPasses[0].fragment, "vec4 pass(vec2 uv)"));
        }
        CHECK(usesGpu);
    }
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("nyrexvj-example-gpu-effect/split", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    const int width = 24;
    const int height = 10;
    const std::vector<uint8_t> input = testPicture(width, height, 7, false);
    PluginEffectResult result;
    bool got = false;
    for (int i = 0; i < 400 && !got; ++i) {
        if (effect->wantsInput()) {
            effect->submit(input.data(), width, height);
        }
        got = effect->take(result);
        if (!got) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    CHECK(got && result.width == width && result.height == height && result.pixels.size() == input.size());
    effect->stop();
}

void testGpuEffectContract() {
    CHECK(pluginHostHasCapability(NYREXVJ_CAP_EFFECT_GPU_PASSES));
    CHECK(std::string(NYREXVJ_CAP_EFFECT_GPU_PASSES) == "effect.gpu.passes");
    std::vector<PluginGpuPass> passes(1);
    passes[0].fragment = "vec4 pass(vec2 uv) { return texture(uPrevious, uv); }";
    std::string problem;
    CHECK(validateGpuPasses(passes, problem));
    CHECK(!validateGpuPasses({}, problem));
    std::vector<PluginGpuPass> many(NYREXVJ_PLUGIN_MAX_GPU_PASSES + 1, passes[0]);
    CHECK(!validateGpuPasses(many, problem));
    std::vector<PluginGpuPass> bad = passes;
    bad[0].fragment = "vec4 other(vec2 uv) { return vec4(1.0); }";
    CHECK(!validateGpuPasses(bad, problem) && contains(problem, "pass(vec2 uv)"));
    bad = passes;
    bad[0].fragment = "#version 450\n" + passes[0].fragment;
    CHECK(!validateGpuPasses(bad, problem) && contains(problem, "#version"));
    bad = passes;
    bad[0].fragment += "\xc3\xa9";
    CHECK(!validateGpuPasses(bad, problem) && contains(problem, "ASCII"));
    bad = passes;
    bad[0].scale = 0.05f;
    CHECK(!validateGpuPasses(bad, problem) && contains(problem, "scale"));
    bad = passes;
    bad[0].scale = std::nanf("");
    CHECK(!validateGpuPasses(bad, problem));
    bad = passes;
    bad[0].fragment = std::string(NYREXVJ_PLUGIN_MAX_GPU_SOURCE + 1, ' ') + "pass(";
    CHECK(!validateGpuPasses(bad, problem));
    gpuEffectRound(false);
    gpuEffectRound(true);
}

void testExampleEffectPlugin() {
    std::string text;
    CHECK(readWholeFile(NVJ_PLUGIN_EXAMPLE_EFFECT_MANIFEST, text));
    const PluginEntry shipped = parseManifest(text, fs::path(NVJ_PLUGIN_EXAMPLE_EFFECT_MANIFEST).parent_path(), 1, kPluginApiMinor, "linux-x64");
    CHECK(shipped.manifest.id == "nyrexvj-example-effect" && shipped.manifest.category == "effect.video");
    CHECK(shipped.manifest.apiMajor == 1 && shipped.manifest.apiMinor == 4 && shipped.manifest.apiMinor == kPluginApiMinor);
    CHECK(shipped.manifest.library == "nyrexvj_example_effect.so");
    CHECK(shipped.problem == PluginProblem::MissingLibrary || shipped.usable());
    exampleEffectRound(false);
    exampleEffectRound(true);
}

const char* kCompat12Extra = "\"requires\":[\"source.modulation\",\"source.frame\",\"host.audio\",\"host.parameters\"],";

void compat12Round(bool boxed) {
    const fs::path dir = freshDir(boxed ? "compat12_boxed" : "compat12_plain");
    installPlugin(dir, "old12", NVJ_PLUGIN_COMPAT12, "nyrexvj-example", 1, 2, kCompat12Extra);
    installPlugin(dir, "old12sync", NVJ_PLUGIN_COMPAT12_SYNC, "nyrexvj-example-sync", 1, 2, kSyncExtra);
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"nyrexvj-example", "nyrexvj-example-sync", "test-effect"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example", "nyrexvj-example-sync", "test-effect"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-example-sync") == PluginState::Loaded && stateOf(host, "test-effect") == PluginState::Loaded; }, 10.0));
    const PluginInfo* old = host.find("nyrexvj-example");
    const PluginInfo* sync = host.find("nyrexvj-example-sync");
    CHECK(old != nullptr && old->entry.manifest.apiMinor == 2 && pluginEffectiveCategory(*old) != "effect.video");
    CHECK(sync != nullptr && sync->entry.manifest.apiMinor == 2 && pluginEffectiveCategory(*sync) == "sync.provider");
    CHECK(host.isolated("nyrexvj-example") == boxed && host.isolated("test-effect") == boxed);
    std::string error;
    CHECK(host.openEffect("nyrexvj-example/pulse", error) == nullptr);
    CHECK(contains(error, "modulation source") && contains(error, "video effect"));
    error.clear();
    CHECK(host.openEffect("nyrexvj-example/plasma", error) == nullptr);
    CHECK(contains(error, "image source") && contains(error, "video effect"));
    error.clear();
    CHECK(host.openEffect("nyrexvj-example-sync/session", error) == nullptr);
    CHECK(contains(error, "sync source") && contains(error, "video effect"));
    error.clear();
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("nyrexvj-example-sync/session", error);
    CHECK(provider != nullptr);
    host.assignModulation(0, "nyrexvj-example/pulse");
    host.setParameter("nyrexvj-example/pulse", 0, 1.0f);
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    const std::vector<uint8_t> input = testPicture(32, 16, 12, false);
    if (effect) {
        CHECK(pumpEffect(host, *effect, input, 32, 16, [&](const PluginEffectResult& r) { return r.pixels == input; }, 6.0));
    }
    if (provider) {
        CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE && s.participants == 2; }, 4.0));
    }
    float lowest = 2.0f;
    float highest = -1.0f;
    const double end = now() + 1.0;
    while (now() < end) {
        host.update();
        const float value = host.modulation(0);
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
        pause(5);
    }
    CHECK(highest - lowest > 0.01f);
    CHECK(takeOneFrame(host, "nyrexvj-example/plasma", 4.0));
    CHECK(!host.modulationStats(0).failed);
    CHECK(stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-example-sync") == PluginState::Loaded && stateOf(host, "test-effect") == PluginState::Loaded);
    if (effect) {
        effect->stop();
    }
    if (provider) {
        provider->stop();
    }
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
}

void testCompat12Plugins() {
    compat12Round(false);
    compat12Round(true);
}

void testEffectsAlongsideOldSources() {
    for (const bool boxed : {false, true}) {
        const fs::path dir = freshDir(boxed ? "effect_old_boxed" : "effect_old_plain");
        installOldPlugins(dir);
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
        enablePlugins(dir, {"nyrexvj-example", "nyrexvj-legacy", "test-effect"});
        if (boxed) {
            isolate(dir, {"nyrexvj-example", "nyrexvj-legacy", "test-effect"});
        }
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-legacy") == PluginState::Loaded && stateOf(host, "test-effect") == PluginState::Loaded; }, 10.0));
        std::string error;
        std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
        CHECK(effect != nullptr);
        host.assignModulation(0, "nyrexvj-example/pulse");
        host.assignModulation(1, "nyrexvj-legacy/level");
        const std::vector<uint8_t> input = testPicture(48, 27, 13, false);
        if (effect) {
            CHECK(pumpEffect(host, *effect, input, 48, 27, [&](const PluginEffectResult& r) { return r.pixels == input; }, 6.0));
        }
        CHECK(takeOneFrame(host, "nyrexvj-example/plasma", 4.0));
        CHECK(takeOneFrame(host, "nyrexvj-legacy/tone", 4.0));
        CHECK(!host.modulationStats(0).failed && !host.modulationStats(1).failed);
        CHECK(waitFor(host, [&]() { host.modulation(0); host.modulation(1); return host.runningInstances() >= 3; }, 4.0));
        if (effect) {
            effect->stop();
        }
        host.stopAll();
        CHECK(host.waitForThreads(5.0) == 0);
    }
}

bool changedContains(const PluginEffectScan& scan, int slot) {
    return std::find(scan.changed.begin(), scan.changed.end(), static_cast<size_t>(slot)) != scan.changed.end();
}

void testEffectLibraryEntries() {
    std::string key;
    CHECK(pluginEffectKey("plugin:test-effect/mix", key) && key == "test-effect/mix");
    CHECK(pluginEffectName("test-effect/mix") == "plugin:test-effect/mix");
    CHECK(!pluginEffectKey("Blur", key));
    CHECK(!pluginEffectKey("plugin:", key));
    CHECK(!pluginEffectKey("plugin:nosource", key));
    CHECK(registerPluginEffectPlaceholder("Blur") == -1);
    const size_t before = effectLibrary().size();
    const int slot = registerPluginEffectPlaceholder("plugin:test-effect/mix");
    CHECK(slot >= 0 && static_cast<size_t>(slot) == before);
    CHECK(registerPluginEffectPlaceholder("plugin:test-effect/mix") == slot);
    CHECK(effectLibrary().size() == before + 1);
    if (slot < 0) {
        return;
    }
    {
        const EffectDef& def = effectLibrary()[static_cast<size_t>(slot)];
        CHECK(def.isPlugin && def.pluginKey == "test-effect/mix" && def.name == "plugin:test-effect/mix");
        CHECK(def.error == "The plugin for this effect is not loaded");
        CHECK(def.paramNames[0] == nullptr && def.defaults[0] == 0.5f);
    }
    const fs::path emptyDir = freshDir("effect_library_empty");
    {
        PluginHost host(emptyDir, true, workerLimits());
        const PluginEffectScan scan = refreshPluginEffects(&host);
        CHECK(scan.added == 0 && changedContains(scan, slot));
        CHECK(effectLibrary()[static_cast<size_t>(slot)].error == "The plugin for this effect is not installed");
        CHECK(refreshPluginEffects(&host).changed.empty());
        host.stopAll();
    }
    const fs::path dir = freshDir("effect_library_plugin");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    {
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
        const PluginEffectScan scan = refreshPluginEffects(&host);
        CHECK(scan.added == 0 && changedContains(scan, slot));
        const EffectDef& def = effectLibrary()[static_cast<size_t>(slot)];
        CHECK(def.error.empty());
        CHECK(def.paramNames[0] != nullptr && std::string(def.paramNames[0]).size() > 0);
        CHECK(def.paramNames[1] != nullptr && def.paramNames[2] != nullptr && def.paramNames[3] == nullptr);
        CHECK(refreshPluginEffects(&host).changed.empty());
        CHECK(effectLibrary().size() == before + 1);
        host.stopAll();
        CHECK(host.waitForThreads(3.0) == 0);
    }
    {
        PluginHost host(emptyDir, true, workerLimits());
        const PluginEffectScan scan = refreshPluginEffects(&host);
        CHECK(changedContains(scan, slot));
        CHECK(effectLibrary()[static_cast<size_t>(slot)].error == "The plugin for this effect is not installed");
        CHECK(effectLibrary().size() == before + 1);
        host.stopAll();
    }
    int accepted = 1;
    int refused = 0;
    for (int i = 0; i < 80; ++i) {
        const int index = registerPluginEffectPlaceholder("plugin:filler" + std::to_string(i) + "/mix");
        if (index >= 0) {
            ++accepted;
        } else {
            ++refused;
        }
    }
    CHECK(accepted == static_cast<int>(kMaxPluginEffects));
    CHECK(refused == 81 - static_cast<int>(kMaxPluginEffects));
}


void testVersionMatrixCurrentHost() {
    const fs::path dir = dummyPluginFolder("matrix_current");
    CHECK(kPluginApiMajor == 1 && kPluginApiMinor == 4);
    struct Row {
        unsigned minor;
        PluginProblem expected;
    };
    const Row rows[] = {{0, PluginProblem::None}, {1, PluginProblem::None}, {2, PluginProblem::None}, {3, PluginProblem::None}, {4, PluginProblem::None}, {5, PluginProblem::NewerMinor}, {65535, PluginProblem::NewerMinor}};
    for (const Row& row : rows) {
        const PluginEntry entry = parseManifest(manifestWith("matrix", 1, row.minor, ""), dir, kPluginApiMajor, kPluginApiMinor, "linux-x64");
        CHECK(entry.problem == row.expected);
    }
    CHECK(parseManifest(manifestWith("matrix", 2, 0, ""), dir, kPluginApiMajor, kPluginApiMinor, "linux-x64").problem == PluginProblem::WrongMajor);
    for (unsigned minor = 0; minor < 3; ++minor) {
        const std::string extra = "\"category\":\"effect.video\",";
        const std::string text = std::string("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"matrix\",\"name\":\"M\",\"api\":{\"major\":1,\"minor\":") + std::to_string(minor) + "}," + extra + "\"library\":{\"linux-x64\":\"plugin.so\",\"windows-x64\":\"plugin.dll\"}}";
        const PluginEntry refused = parseManifest(text, dir, kPluginApiMajor, kPluginApiMinor, "linux-x64");
        CHECK(refused.problem == PluginProblem::BadCategory && contains(refused.detail, "API 1.3"));
    }
    const std::string current = std::string("{\"format\":\"nyrexvj-plugin\",\"version\":1,\"id\":\"matrix\",\"name\":\"M\",\"api\":{\"major\":1,\"minor\":3},\"category\":\"effect.video\",\"library\":{\"linux-x64\":\"plugin.so\",\"windows-x64\":\"plugin.dll\"}}");
    CHECK(parseManifest(current, dir, kPluginApiMajor, kPluginApiMinor, "linux-x64").usable());
}

std::vector<std::string> usedCapabilitiesOf(const std::string& library, const std::string& id, unsigned minor, const std::string& extra, bool boxed) {
    const fs::path dir = freshDir(std::string("used_") + id + (boxed ? "_boxed" : "_plain") + "_" + std::to_string(minor));
    installPlugin(dir, "plugin", library, id, 1, minor, extra);
    enablePlugins(dir, {id});
    if (boxed) {
        isolate(dir, {id});
    }
    std::vector<std::string> used;
    {
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, id) == PluginState::Loaded; }, 10.0));
        const PluginInfo* info = host.find(id);
        CHECK(info != nullptr && info->entry.manifest.apiMinor == minor);
        if (info != nullptr) {
            used = pluginUsedCapabilities(*info);
        }
        host.stopAll();
        CHECK(host.waitForThreads(5.0) == 0);
    }
    std::sort(used.begin(), used.end());
    for (const std::string& name : used) {
        CHECK(pluginHostHasCapability(name));
    }
    return used;
}

void testUsedCapabilities() {
    const std::vector<std::string> plain = {"frame.rgba8", "source.frame", "source.modulation"};
    const std::vector<std::string> sync = {"parameters.typed", "source.sync"};
    const std::vector<std::string> effect = {"effect.video", "frame.process", "parameters.typed"};
    const std::vector<std::string> effectFive = {"effect.video", "frame.process", "parameters.typed", "sources.dynamic"};
    const std::vector<std::string> typed = {"parameters.typed", "source.modulation", "sources.dynamic"};
    for (const bool boxed : {false, true}) {
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_LEGACY, "nyrexvj-legacy", 0, "", boxed) == plain);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_COMPAT11, "nyrexvj-example", 1, kCompat11Extra, boxed) == plain);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_COMPAT12, "nyrexvj-example", 2, kCompat12Extra, boxed) == plain);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_EXAMPLE, "nyrexvj-example", kPluginApiMinor, kCompat12Extra, boxed) == plain);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_COMPAT12_SYNC, "nyrexvj-example-sync", 2, kSyncExtra, boxed) == sync);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_EXAMPLE_SYNC, "nyrexvj-example-sync", kPluginApiMinor, kSyncExtra, boxed) == sync);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_EFFECT, "test-effect", kPluginApiMinor, kEffectExtra, boxed) == effectFive);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_COMPAT13_EFFECT, "nyrexvj-example-effect", 3, kEffectExtra, boxed) == effect);
        CHECK(usedCapabilitiesOf(NVJ_PLUGIN_TYPED, "test-typed", kPluginApiMinor, kTypedExtra, boxed) == typed);
    }
    PluginInfo empty;
    CHECK(pluginUsedCapabilities(empty).empty());
    PluginInfo many;
    many.sources.resize(NYREXVJ_PLUGIN_MAX_SOURCES + 1);
    for (PluginSourceDesc& source : many.sources) {
        source.kind = kPluginSourceKindModulation;
    }
    const std::vector<std::string> manyUsed = pluginUsedCapabilities(many);
    CHECK(std::find(manyUsed.begin(), manyUsed.end(), "sources.dynamic") != manyUsed.end());
    CHECK(std::find(manyUsed.begin(), manyUsed.end(), "parameters.typed") == manyUsed.end());
    PluginInfo few;
    few.sources.resize(NYREXVJ_PLUGIN_MAX_SOURCES);
    for (PluginSourceDesc& source : few.sources) {
        source.kind = kPluginSourceKindModulation;
    }
    const std::vector<std::string> fewUsed = pluginUsedCapabilities(few);
    CHECK(fewUsed.size() == 1 && fewUsed[0] == "source.modulation");
}

void testFutureCapabilityNames() {
    const char* const future[] = {"effect.gpu", "effect.gpu.pass", "texture.host", "texture.shared", "gl.context", "effect.audio", "audio.process", "control.output", "source.audio", "service.background", "frame.process.gpu", "effect.video.gpu"};
    const fs::path dir = dummyPluginFolder("future_names");
    plugintable::HostContext context;
    context.pluginId = "future";
    NvjHost table = plugintable::makeHostTable(&context);
    CHECK(table.has_capability != nullptr);
    for (const char* name : future) {
        CHECK(!pluginHostHasCapability(name));
        CHECK(table.has_capability(table.context, name) == 0);
        const PluginEntry entry = parseManifest(manifestWith("future", 1, kPluginApiMinor, std::string("[\"") + name + "\"]"), dir, kPluginApiMajor, kPluginApiMinor, "linux-x64");
        CHECK(entry.problem == PluginProblem::MissingCapability);
        CHECK(contains(entry.detail, name));
    }
    for (const std::string& name : pluginHostCapabilities()) {
        CHECK(table.has_capability(table.context, name.c_str()) == 1);
    }
    CHECK(table.has_capability(table.context, nullptr) == 0);
    CHECK(table.has_capability(table.context, "") == 0);
    CHECK(table.has_capability(nullptr, "host.log") == 0);
    CHECK(table.has_capability(table.context, std::string(300, 'a').c_str()) == 0);
    CHECK(table.has_capability(table.context, "isolation.process") == 0);
    CHECK(table.has_capability(table.context, "effect.gpu.passes") == 1);
    context.isolated = true;
    CHECK(table.has_capability(table.context, "isolation.process") == 1);
    CHECK(table.has_capability(table.context, "effect.gpu") == 0);
    CHECK(table.has_capability(table.context, "effect.gpu.passes") == 0);
    const std::vector<std::string>& list = pluginHostCapabilities();
    CHECK(list.size() == 15);
    for (const char* name : future) {
        CHECK(std::find(list.begin(), list.end(), name) == list.end());
    }
    for (const PluginCategory& category : pluginCategories()) {
        const std::string name = category.name;
        if (!category.implemented) {
            CHECK(name == "source.audio" || name == "control.output" || name == "effect.audio" || name == "service.background");
        }
    }
}

void compat13Round(bool boxed) {
    const fs::path dir = freshDir(boxed ? "compat13_boxed" : "compat13_plain");
    installPlugin(dir, "effect13", NVJ_PLUGIN_COMPAT13_EFFECT, "nyrexvj-example-effect", 1, 3, "\"category\":\"effect.video\",\"requires\":[\"effect.video\",\"frame.process\",\"parameters.typed\"],");
    installPlugin(dir, "old12", NVJ_PLUGIN_COMPAT12, "nyrexvj-example", 1, 2, kCompat12Extra);
    installPlugin(dir, "old11sync", NVJ_PLUGIN_COMPAT12_SYNC, "nyrexvj-example-sync", 1, 2, kSyncExtra);
    enablePlugins(dir, {"nyrexvj-example-effect", "nyrexvj-example", "nyrexvj-example-sync"});
    if (boxed) {
        isolate(dir, {"nyrexvj-example-effect", "nyrexvj-example", "nyrexvj-example-sync"});
    }
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "nyrexvj-example-effect") == PluginState::Loaded && stateOf(host, "nyrexvj-example") == PluginState::Loaded && stateOf(host, "nyrexvj-example-sync") == PluginState::Loaded; }, 12.0));
    const PluginInfo* info = host.find("nyrexvj-example-effect");
    CHECK(info != nullptr && info->entry.manifest.apiMinor == 3 && pluginEffectiveCategory(*info) == "effect.video");
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("nyrexvj-example-effect/tone", error);
    CHECK(effect != nullptr);
    const int width = 24;
    const int height = 10;
    const std::vector<uint8_t> input = testPicture(width, height, 21, false);
    if (effect) {
        unsigned long long submitted = 0;
        PluginEffectResult result;
        effect->setParameters(effectSlots(0.5f, 0.0f, 0.0f, 0.0f));
        CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
        CHECK(result.pixels == input);
        effect->setParameters(effectSlots(0.5f, 1.0f, 0.0f, 0.0f));
        CHECK(effectResult(host, *effect, submitted, input, width, height, result, 6.0));
        bool inverted = true;
        for (size_t i = 0; i < input.size(); i += 4) {
            for (size_t c = 0; c < 3; ++c) {
                inverted = inverted && std::abs(static_cast<int>(result.pixels[i + c]) - (255 - static_cast<int>(input[i + c]))) <= 1;
            }
        }
        CHECK(inverted);
        CHECK(effect->stats().isolated == boxed);
    }
    host.assignModulation(0, "nyrexvj-example/pulse");
    CHECK(takeOneFrame(host, "nyrexvj-example/plasma", 5.0));
    std::shared_ptr<SyncProvider> provider = host.openSyncProvider("nyrexvj-example-sync/session", error);
    CHECK(provider != nullptr);
    if (provider) {
        CHECK(providerReaches(provider, host, [](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE; }, 5.0));
        provider->stop();
    }
    if (effect) {
        effect->stop();
    }
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
}

void testCompat13EffectPlugin() {
    compat13Round(false);
    compat13Round(true);
}

struct OsCounts {
    int threads = -1;
    int descriptors = -1;
    int children = -1;
};

OsCounts osCounts() {
    OsCounts counts;
#ifdef __linux__
    std::error_code ec;
    int threads = 0;
    for (const fs::directory_entry& entry : fs::directory_iterator("/proc/self/task", ec)) {
        (void)entry;
        ++threads;
    }
    int descriptors = 0;
    for (const fs::directory_entry& entry : fs::directory_iterator("/proc/self/fd", ec)) {
        (void)entry;
        ++descriptors;
    }
    counts.threads = threads;
    counts.descriptors = descriptors;
    counts.children = childProcessCount();
#endif
    return counts;
}

bool settleTo(const std::function<bool()>& reached, double seconds) {
    const double end = now() + seconds;
    while (now() < end) {
        if (reached()) {
            return true;
        }
        pause(20);
    }
    return reached();
}

void effectResourceCycle(const fs::path& dir, bool boxed, const std::string& marker) {
    PluginLimits limits = workerLimits();
    limits.workerRestarts = 2;
    PluginHost host(dir, true, limits);
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded && stateOf(host, "nyrexvj-example") == PluginState::Loaded; }, 10.0));
    std::error_code ec;
    fs::remove(marker, ec);
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    host.assignModulation(0, "nyrexvj-example/pulse");
    if (effect) {
        const std::vector<uint8_t> input = testPicture(64, 36, 3, false);
        pumpEffect(host, *effect, input, 64, 36, [](const PluginEffectResult&) { return true; }, 3.0);
        CHECK(!boxed || effect->stats().isolated || effect->failed());
        effect->stop();
    }
    takeOneFrame(host, "nyrexvj-example/plasma", 3.0);
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
}

void testEffectResourceCycles() {
    struct Case {
        const char* name;
        bool boxed;
        const char* fault;
    };
    const Case cases[] = {{"plain", false, ""}, {"plain_fail", false, "fail"}, {"boxed", true, ""}, {"boxed_crashonce", true, "crashonce"}, {"boxed_crash", true, "crash"}};
    for (const Case& item : cases) {
        const fs::path dir = freshDir(std::string("effect_cycles_") + item.name);
        installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
        installPlugin(dir, "example", NVJ_PLUGIN_EXAMPLE, "nyrexvj-example", 1, kPluginApiMinor, kCompat12Extra);
        enablePlugins(dir, {"test-effect", "nyrexvj-example"});
        if (item.boxed) {
            isolate(dir, {"test-effect", "nyrexvj-example"});
        }
        const std::string marker = (dir / "marker.txt").string();
        EnvGuard mode("NVJ_EFFECT_FAULT", item.fault);
        EnvGuard markerGuard("NVJ_EFFECT_MARKER", marker.c_str());
        effectResourceCycle(dir, item.boxed, marker);
        const PluginLeakCounts before = pluginLeakCounts();
        const OsCounts osBefore = osCounts();
        constexpr int kCycles = 4;
        for (int round = 0; round < kCycles; ++round) {
            effectResourceCycle(dir, item.boxed, marker);
            CHECK(pluginThreadsAlive() == before.runnerThreads);
        }
        CHECK(settleTo([&]() { const OsCounts now = osCounts(); return osBefore.threads < 0 || now.threads <= osBefore.threads; }, 5.0));
        const PluginLeakCounts after = pluginLeakCounts();
        const OsCounts osAfter = osCounts();
        CHECK(after.runnerThreads == before.runnerThreads);
        CHECK(after.workerProcesses == before.workerProcesses);
        CHECK(after.workerReaders == before.workerReaders);
        if (osBefore.threads >= 0) {
            CHECK(osBefore.threads >= 1 && osBefore.descriptors >= 3);
            CHECK(osAfter.threads <= osBefore.threads);
            CHECK(osAfter.descriptors <= osBefore.descriptors);
            CHECK(osAfter.children == osBefore.children);
        }
    }
}

void testEffectResourcesWhileRunning() {
    const fs::path dir = freshDir("effect_resources_running");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    isolate(dir, {"test-effect"});
    const PluginLeakCounts before = pluginLeakCounts();
    {
        PluginHost host(dir, true, workerLimits());
        CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
        std::string error;
        std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
        CHECK(effect != nullptr);
        if (effect) {
            const std::vector<uint8_t> input = testPicture(32, 18, 4, false);
            CHECK(pumpEffect(host, *effect, input, 32, 18, [](const PluginEffectResult&) { return true; }, 6.0));
            const PluginLeakCounts running = pluginLeakCounts();
            CHECK(running.workerProcesses == before.workerProcesses + 1);
            CHECK(running.workerReaders == before.workerReaders + 1);
            CHECK(running.runnerThreads > before.runnerThreads);
            effect->stop();
        }
        host.stopAll();
        CHECK(host.waitForThreads(5.0) == 0);
    }
    CHECK(pluginLeakCounts().workerProcesses == before.workerProcesses);
    CHECK(pluginLeakCounts().workerReaders == before.workerReaders);
    CHECK(pluginLeakCounts().runnerThreads == before.runnerThreads);
    CHECK(childProcessCount() <= 0);
}

void testEffectSequenceAcrossRestart() {
    const fs::path dir = freshDir("effect_sequence_restart");
    installPlugin(dir, "effect", NVJ_PLUGIN_EFFECT, "test-effect", 1, kPluginApiMinor, kEffectExtra);
    enablePlugins(dir, {"test-effect"});
    isolate(dir, {"test-effect"});
    const std::string marker = (dir / "marker.txt").string();
    EnvGuard mode("NVJ_EFFECT_FAULT", "crashonce");
    EnvGuard markerGuard("NVJ_EFFECT_MARKER", marker.c_str());
    PluginHost host(dir, true, workerLimits());
    CHECK(waitFor(host, [&]() { return stateOf(host, "test-effect") == PluginState::Loaded; }, 8.0));
    std::string error;
    std::unique_ptr<PluginEffect> effect = host.openEffect("test-effect/mix", error);
    CHECK(effect != nullptr);
    if (!effect) {
        return;
    }
    const std::vector<uint8_t> input = testPicture(16, 8, 9, false);
    unsigned long long submitted = 0;
    unsigned long long lastSequence = 0;
    bool increasing = true;
    bool withinSubmitted = true;
    unsigned long long results = 0;
    const double end = now() + 10.0;
    while (now() < end && (results < 6 || effect->stats().restarts == 0)) {
        host.update();
        if (effect->failed()) {
            break;
        }
        if (effect->wantsInput() && effect->submit(input.data(), 16, 8)) {
            ++submitted;
        }
        PluginEffectResult result;
        if (effect->take(result)) {
            increasing = increasing && result.sequence > lastSequence;
            withinSubmitted = withinSubmitted && result.sequence >= 1 && result.sequence <= submitted;
            lastSequence = result.sequence;
            ++results;
        }
        pause(1);
    }
    CHECK(!effect->failed());
    CHECK(effect->stats().restarts == 1);
    CHECK(results >= 6);
    CHECK(increasing && withinSubmitted);
    effect->stop();
    host.stopAll();
    CHECK(host.waitForThreads(5.0) == 0);
}

void letIsolatedPluginsDieAtOnce() {
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
    for (const char* name : {"ASAN_OPTIONS", "TSAN_OPTIONS"}) {
        const char* given = std::getenv(name);
        setEnv(name, (std::string(given != nullptr ? given : "") + ":handle_segv=0").c_str());
    }
#endif
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
#endif
    if (nvj::worker::isWorkerCommand(argc, argv)) {
        return nvj::worker::runPluginWorker(argc, argv);
    }
    letIsolatedPluginsDieAtOnce();
    gSelf = fs::absolute(argv[0]).string();
    if (argc >= 2 && std::string(argv[1]) == "--bench") {
        benchIsolation();
        return 0;
    }
    if (argc >= 3 && std::string(argv[1]) == "--crash-child") {
        return crashChild(argv[2]);
    }
#if defined(__GLIBC__) && !defined(__SANITIZE_ADDRESS__)
    if (argc >= 3 && std::string(argv[1]) == "--heap-crash-child") {
        return heapCrashChild(argv[2]);
    }
#endif
    testManifest();
    testConfigAndSafeList();
    testCrashMarkers();
    testAbiLayout();
    testCapabilityList();
    testRequires();
    testVersionMatrix();
    testVersionMatrixCurrentHost();
    testFutureCapabilityNames();
    testCompatibilityBeforeCode();
    testLibraryAndManifestMustAgree();
    testBrokenLoads();
    testTableGuardsAndErrorKinds();
    testExamplePlugin();
    testLegacyPlugin();
    testCapabilityQueries();
    testPluginErrorText();
    testPluginErrorTextLimits();
    testEntryOncePerProcess();
    testDisableWhileLoading();
    testEnableTwiceWhileLoading();
    testReenableWaitsForOldInstances();
    testFailedStaysFailed();
    testInstanceLimits();
    testSlowAndFailing();
    testRuntimeErrorKinds();
    testFailingCalls();
    testFrameSourceGuards();
    testLogLimit();
    testDutyLimit();
    testFuzzManifest();
    testFuzzSettingsFiles();
    testFuzzCrashReports();
    testFuzzPluginTables();
    testParamModel();
    testCategories();
    testTypedParameters();
    testTypedParameterSetsOnlyOnChange();
    testTypedParameterFaults();
    testSyncProvider();
    testSyncProviderValuesBeforeOpen();
    testSyncProviderFaults();
    testSyncPluginEndToEnd();
    testExampleSyncPlugin();
    testCompat11Plugin();
    testOldPluginsInBothModes();
    testEffectPictureConversion();
    effectLoadChecks();
    effectManifestChecks();
    testEffectRoundTrip();
    testEffectLatestWins();
    testEffectParameterFault();
    testEffectUntouchedOutputIsZero();
    testEffectLimits();
    testEffectRandomPictures();
    testExampleEffectPlugin();
    testGpuEffectContract();
    testCompat12Plugins();
    testCompat13EffectPlugin();
    testUsedCapabilities();
    testEffectsAlongsideOldSources();
    testEffectLibraryEntries();
    testEffectFaults();
    testEffectFaultsDoNotStick();
    testWorkerProtocol();
    testIsolationSettingsFile();
    testWorkerProcessEdges();
    testIsolatedProbeAndDescription();
    testIsolatedCrash();
    testIsolatedCrashAtCreateAndLoad();
    testIsolatedRestartRecovers();
    testEffectCrashRecovers();
    testIsolatedHangIsStopped();
    testIsolatedSlowAndLoadHang();
    testIsolatedBrokenOutput();
    testIsolatedLoadErrorsMatchInProcess();
    testIsolatedMemoryLimit();
    testIsolatedLogLimit();
    testIsolatedUnavailable();
    testIsolationSwitch();
    testCrashLeadsToSafeMode();
#if defined(__GLIBC__) && !defined(__SANITIZE_ADDRESS__)
    testCrashInsideTheMemoryManager();
#endif
    testEffectResourcesWhileRunning();
    testEffectSequenceAcrossRestart();
    testEffectResourceCycles();
    testSlowLoadStaysResponsive();
    testHangStaysResponsive();
    testAbandonedLimit();
    return testing::finish();
}
