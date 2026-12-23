#include "check.hpp"

#include "control/control_system.hpp"
#include "control/sync_system.hpp"
#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/recovery.hpp"
#include "core/settings.hpp"
#include "core/shortcuts.hpp"
#include "core/venue_setup.hpp"
#include "core/workspace.hpp"
#include "platform/platform.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

#ifndef _WIN32
#include <csignal>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

std::string readText(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

bool writeText(const fs::path& file, const std::string& text) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    stream << text;
    stream.close();
    return static_cast<bool>(stream);
}

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / ("nvj-atomic-" + name);
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

void useDataDir(const fs::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

fs::path withSuffix(const fs::path& file, const char* suffix) {
    fs::path result = file;
    result += suffix;
    return result;
}

bool present(const fs::path& file) {
    std::error_code ec;
    return fs::exists(file, ec);
}

std::size_t entries(const fs::path& folder) {
    std::size_t count = 0;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec)) {
        (void)entry;
        ++count;
    }
    return count;
}

void blockTemporary(const fs::path& file) {
    const fs::path blocker = withSuffix(file, ".tmp");
    std::error_code ec;
    fs::remove_all(blocker, ec);
    fs::create_directories(blocker, ec);
    writeText(blocker / "occupied.txt", "this keeps the folder from being removed");
}

void unblockTemporary(const fs::path& file) {
    std::error_code ec;
    fs::remove_all(withSuffix(file, ".tmp"), ec);
}

struct StepLog {
    int stores = 0;
    int replaces = 0;
};

nvj::AtomicWriteSteps failingReplace(StepLog& log, const std::vector<int>& failOn) {
    nvj::AtomicWriteSteps steps = nvj::defaultAtomicWriteSteps();
    const auto real = steps.replace;
    steps.replace = [&log, failOn, real](const fs::path& from, const fs::path& to) {
        ++log.replaces;
        for (const int call : failOn) {
            if (call == log.replaces) {
                return false;
            }
        }
        return real(from, to);
    };
    return steps;
}

void testPlainWrite() {
    const fs::path folder = scratch("plain");
    const fs::path file = folder / "deeper" / "file.json";
    CHECK(nvj::writeFileAtomic(file, "first"));
    CHECK(readText(file) == "first");
    CHECK(nvj::writeFileAtomic(file, "second, longer than the first"));
    CHECK(readText(file) == "second, longer than the first");
    CHECK(nvj::writeFileAtomic(file, ""));
    CHECK(present(file) && readText(file).empty());
    CHECK(!present(withSuffix(file, ".tmp")) && !present(withSuffix(file, ".old")));
    CHECK(entries(folder / "deeper") == 1);
}

void testDurableWrite() {
    const fs::path folder = scratch("durable");
    const fs::path file = folder / "deeper" / "show.json";
    const std::string large(300000, 'x');
    CHECK(nvj::writeFileDurable(file, large));
    CHECK(readText(file) == large);
    CHECK(nvj::writeFileDurable(file, "second"));
    CHECK(readText(file) == "second");
    CHECK(entries(folder / "deeper") == 1);
    CHECK(nvj::platform::flushToDisk(file) && readText(file) == "second");
    CHECK(!nvj::platform::flushToDisk(folder / "missing.json") && !present(folder / "missing.json"));
}

void testStoreFailureKeepsTheOldFile() {
    const fs::path folder = scratch("store-failure");
    const fs::path file = folder / "file.json";
    CHECK(nvj::writeFileAtomic(file, "the old content"));

    nvj::AtomicWriteSteps diskFull = nvj::defaultAtomicWriteSteps();
    int stores = 0;
    diskFull.store = [&stores](const fs::path& target, const std::string& text) {
        ++stores;
        writeText(target, text.substr(0, text.size() / 2));
        return false;
    };
    CHECK(!nvj::writeFileAtomicThrough(file, "the new content that does not fit", diskFull));
    CHECK(stores == 1);
    CHECK(readText(file) == "the old content");
    CHECK(!present(withSuffix(file, ".tmp")));

    nvj::AtomicWriteSteps broken = nvj::defaultAtomicWriteSteps();
    broken.store = [](const fs::path&, const std::string&) { return false; };
    CHECK(!nvj::writeFileAtomicThrough(file, "x", broken));
    CHECK(readText(file) == "the old content");

    CHECK(!nvj::writeFileAtomicThrough(folder / "never.json", "x", broken));
    CHECK(!present(folder / "never.json") && !present(folder / "never.json.tmp"));
}

void testAbortInTheMiddleOfTheWrite() {
    const fs::path folder = scratch("abort");
    const fs::path file = folder / "file.json";
    CHECK(nvj::writeFileAtomic(file, "{\"version\":1,\"value\":\"old\"}"));

    nvj::AtomicWriteSteps crash = nvj::defaultAtomicWriteSteps();
    crash.store = [](const fs::path& target, const std::string& text) -> bool {
        writeText(target, text.substr(0, 10));
        throw std::runtime_error("the process stopped in the middle of the write");
    };
    bool stopped = false;
    try {
        nvj::writeFileAtomicThrough(file, "{\"version\":1,\"value\":\"new and complete\"}", crash);
    } catch (const std::runtime_error&) {
        stopped = true;
    }
    CHECK(stopped);
    CHECK(readText(file) == "{\"version\":1,\"value\":\"old\"}");
    CHECK(present(withSuffix(file, ".tmp")) && readText(withSuffix(file, ".tmp")).size() == 10);
    const nlohmann::json afterCrash = nlohmann::json::parse(readText(file), nullptr, false);
    CHECK(afterCrash.is_object() && afterCrash["value"] == "old");

    CHECK(nvj::writeFileAtomic(file, "{\"version\":1,\"value\":\"next\"}"));
    CHECK(readText(file) == "{\"version\":1,\"value\":\"next\"}");
    CHECK(!present(withSuffix(file, ".tmp")));
}

void testReplaceThatFailsOnce() {
    const fs::path folder = scratch("replace-once");
    const fs::path file = folder / "file.json";
    CHECK(nvj::writeFileAtomic(file, "old"));
    StepLog log;
    CHECK(nvj::writeFileAtomicThrough(file, "new", failingReplace(log, {1})));
    CHECK(log.replaces == 3);
    CHECK(readText(file) == "new");
    CHECK(!present(withSuffix(file, ".tmp")) && !present(withSuffix(file, ".old")));
    CHECK(entries(folder) == 1);
}

void testReplaceThatNeverWorks() {
    const fs::path folder = scratch("replace-never");
    const fs::path file = folder / "file.json";
    CHECK(nvj::writeFileAtomic(file, "old"));
    StepLog log;
    CHECK(!nvj::writeFileAtomicThrough(file, "new", failingReplace(log, {1, 2, 3, 4, 5, 6})));
    CHECK(readText(file) == "old");
    CHECK(!present(withSuffix(file, ".tmp")) && !present(withSuffix(file, ".old")));

    StepLog onlyAside;
    CHECK(!nvj::writeFileAtomicThrough(file, "new", failingReplace(onlyAside, {1, 2})));
    CHECK(readText(file) == "old");
    CHECK(onlyAside.replaces == 2);
    CHECK(!present(withSuffix(file, ".tmp")) && !present(withSuffix(file, ".old")));

    StepLog lastFails;
    CHECK(!nvj::writeFileAtomicThrough(file, "new", failingReplace(lastFails, {1, 3})));
    CHECK(readText(file) == "old");
    CHECK(lastFails.replaces == 4);
    CHECK(!present(withSuffix(file, ".tmp")) && !present(withSuffix(file, ".old")));
    CHECK(entries(folder) == 1);

    const fs::path fresh = folder / "fresh.json";
    StepLog noOldFile;
    CHECK(!nvj::writeFileAtomicThrough(fresh, "new", failingReplace(noOldFile, {1})));
    CHECK(!present(fresh) && !present(withSuffix(fresh, ".tmp")) && !present(withSuffix(fresh, ".old")));
    CHECK(noOldFile.replaces == 1);
}

void testBlockedTemporaryFile() {
    const fs::path folder = scratch("blocked");
    const fs::path file = folder / "file.json";
    CHECK(nvj::writeFileAtomic(file, "old"));
    blockTemporary(file);
    CHECK(!nvj::writeFileAtomic(file, "new"));
    CHECK(readText(file) == "old");
    unblockTemporary(file);
    CHECK(nvj::writeFileAtomic(file, "new"));
    CHECK(readText(file) == "new");
}

std::string killDocument(int number, std::size_t bytes) {
    std::string text = "BEGIN " + std::to_string(number) + "\n";
    text.append(bytes, static_cast<char>('a' + number % 26));
    text += "\nEND " + std::to_string(number) + "\n";
    return text;
}

bool killDocumentIsComplete(const std::string& text, std::size_t bytes) {
    if (text.compare(0, 6, "BEGIN ") != 0) {
        return false;
    }
    const std::size_t lineEnd = text.find('\n');
    if (lineEnd == std::string::npos) {
        return false;
    }
    const int number = std::atoi(text.substr(6, lineEnd - 6).c_str());
    return text == killDocument(number, bytes);
}

void testKillDuringTheWrite() {
#ifdef _WIN32
    std::printf("kill test skipped: no fork on Windows\n");
#else
    const fs::path folder = scratch("kill");
    const fs::path file = folder / "file.json";
    const std::size_t bytes = 6u * 1024u * 1024u;
    CHECK(nvj::writeFileAtomic(file, killDocument(0, bytes)));
    int interrupted = 0;
    int rounds = 0;
    unsigned seed = 12345u;
    for (int round = 0; round < 40; ++round) {
        int started[2] = {-1, -1};
        CHECK(pipe(started) == 0);
        const pid_t child = fork();
        if (child < 0) {
            CHECK(false);
            break;
        }
        if (child == 0) {
            const std::string first = killDocument(1, bytes);
            const char ready = 1;
            if (write(started[1], &ready, 1) != 1) {
                _exit(1);
            }
            nvj::writeFileAtomic(file, first);
            for (int number = 2;; ++number) {
                nvj::writeFileAtomic(file, killDocument(number, bytes));
            }
        }
        close(started[1]);
        char ready = 0;
        CHECK(read(started[0], &ready, 1) == 1);
        close(started[0]);
        seed = seed * 1103515245u + 12345u;
        const int waitMs = 3 + static_cast<int>((seed >> 16) % 45u);
        std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
        kill(child, SIGKILL);
        int status = 0;
        waitpid(child, &status, 0);
        ++rounds;
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);
        const std::string now = readText(file);
        CHECK(killDocumentIsComplete(now, bytes));
        if (present(withSuffix(file, ".tmp"))) {
            ++interrupted;
        }
    }
    CHECK(rounds == 40);
    CHECK(interrupted > 0);
    std::printf("kill test: %d of %d kills left a temporary file behind, the target was complete every time\n", interrupted, rounds);
    CHECK(nvj::writeFileAtomic(file, killDocument(7, bytes)));
    CHECK(killDocumentIsComplete(readText(file), bytes));
    CHECK(!present(withSuffix(file, ".tmp")));
#endif
}

void testSettingsKeepASafetyCopyWhenWrittenInPlace() {
    const fs::path data = scratch("settings");
    useDataDir(data);
    nvj::Settings first;
    first.fpsLimit = 75;
    CHECK(nvj::saveSettings(first));
    CHECK(!present(data / "settings.json.bak"));
    const std::string before = readText(data / "settings.json");

    blockTemporary(data / "settings.json");
    nvj::Settings second;
    second.fpsLimit = 90;
    CHECK(nvj::saveSettings(second));
    CHECK(present(data / "settings.json.bak") && readText(data / "settings.json.bak") == before);
    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.fpsLimit == 90);
    unblockTemporary(data / "settings.json");

    nvj::Settings third;
    third.fpsLimit = 120;
    CHECK(nvj::saveSettings(third));
    CHECK(nvj::loadSettings(loaded) && loaded.fpsLimit == 120);
    CHECK(readText(data / "settings.json.bak") == before);
    CHECK(!present(data / "settings.json.tmp"));
}

nvj::Composition namedComposition(const std::string& name, float opacity) {
    nvj::Composition comp;
    comp.name = name;
    comp.layers[0].opacity = opacity;
    return comp;
}

void testPresetWriteIsAtomic() {
    const fs::path data = scratch("preset");
    useDataDir(data);
    std::string error;
    CHECK(nvj::saveUserPreset(namedComposition("Show", 0.4f), "Show", error));
    const fs::path file = fs::path(nvj::presetsDirectory()) / "Show.json";
    const std::string before = readText(file);
    CHECK(!before.empty());

    blockTemporary(file);
    error.clear();
    CHECK(!nvj::saveUserPreset(namedComposition("Show", 0.9f), "Show", error));
    CHECK(error == "Could not write the preset file");
    CHECK(readText(file) == before);
    nvj::Composition loaded;
    CHECK(nvj::loadUserPreset("Show", loaded, error) && loaded.layers[0].opacity == 0.4f);
    unblockTemporary(file);

    CHECK(nvj::saveUserPreset(namedComposition("Show", 0.9f), "Show", error));
    CHECK(nvj::loadUserPreset("Show", loaded, error) && loaded.layers[0].opacity == 0.9f);
    CHECK(!present(withSuffix(file, ".tmp")));
    CHECK(nvj::listUserPresets().size() == 1);
}

void testPresetFromANewerVersionIsKept() {
    const fs::path data = scratch("preset-newer");
    useDataDir(data);
    const fs::path file = fs::path(nvj::presetsDirectory()) / "Future.json";
    const std::string newer = "{\"format\":3,\"layers\":[],\"fromTheFuture\":{\"a\":1}}";
    CHECK(writeText(file, newer));
    std::string error;
    nvj::Composition loaded;
    CHECK(!nvj::loadUserPreset("Future", loaded, error));
    CHECK(error == "This preset was made with a newer version of NyrexVJ");

    CHECK(nvj::saveUserPreset(namedComposition("Future", 0.5f), "Future", error));
    CHECK(readText(withSuffix(file, ".newer")) == newer);
    CHECK(nvj::loadUserPreset("Future", loaded, error) && loaded.layers[0].opacity == 0.5f);
    CHECK(nvj::listUserPresets().size() == 1);

    CHECK(nvj::saveUserPreset(namedComposition("Future", 0.6f), "Future", error));
    CHECK(readText(withSuffix(file, ".newer")) == newer);

    CHECK(nvj::saveUserPreset(namedComposition("Plain", 0.6f), "Plain", error));
    CHECK(!present(withSuffix(fs::path(nvj::presetsDirectory()) / "Plain.json", ".newer")));
    CHECK(writeText(fs::path(nvj::presetsDirectory()) / "Old.json", "{\"layers\":[]}"));
    CHECK(nvj::saveUserPreset(namedComposition("Old", 0.6f), "Old", error));
    CHECK(!present(withSuffix(fs::path(nvj::presetsDirectory()) / "Old.json", ".newer")));
}

void testSessionFromANewerVersionIsKept() {
    const fs::path data = scratch("session");
    useDataDir(data);
    const std::string newer = "{\"format\":9,\"layers\":[]}";
    CHECK(writeText(data / "autosave.json", newer));
    nvj::Composition loaded;
    CHECK(!nvj::loadSession(loaded));
    CHECK(nvj::saveSession(namedComposition("Session", 0.3f)));
    CHECK(readText(data / "autosave.json.newer") == newer);
    CHECK(nvj::loadSession(loaded) && loaded.layers[0].opacity == 0.3f);
    CHECK(nvj::saveSession(namedComposition("Session", 0.2f)));
    CHECK(readText(data / "autosave.json.newer") == newer);
    CHECK(!present(data / "autosave.json.tmp"));

    const fs::path second = scratch("session-plain");
    useDataDir(second);
    CHECK(nvj::saveSession(namedComposition("Plain", 0.3f)));
    CHECK(!present(second / "autosave.json.newer"));
}

const char* kLayout =
    "[Window][deck]\n"
    "Pos=0,23\n"
    "Size=1600,466\n"
    "Collapsed=0\n"
    "DockId=0x00000001,0\n"
    "\n"
    "[Docking][Data]\n"
    "DockSpace   ID=0x7C6B3D9B Window=0xA87D555D Pos=0,23 Size=1600,848 Split=Y\n"
    "  DockNode  ID=0x00000001 Parent=0x7C6B3D9B SizeRef=1600,466 Selected=0x1\n";

void testWorkspaceWriteAndNewerFile() {
    const fs::path data = scratch("workspace");
    const nvj::workspace::Result saved = nvj::workspace::save(data, "Stage", kLayout, 1920, 1080, "0.108.0");
    CHECK(saved.ok);
    const fs::path file = nvj::workspace::folder(data) / "Stage.ini";
    CHECK(present(file) && !present(withSuffix(file, ".tmp")));
    const std::string before = readText(file);

    blockTemporary(file);
    CHECK(!nvj::workspace::save(data, "Stage", kLayout, 1280, 720, "0.108.0").ok);
    CHECK(readText(file) == before);
    unblockTemporary(file);

    std::string newer = before;
    const std::size_t at = newer.find("format=1");
    CHECK(at != std::string::npos);
    newer.replace(at, 8, "format=9");
    CHECK(writeText(file, newer));
    CHECK(!nvj::workspace::list(data).empty() && !nvj::workspace::list(data)[0].valid);
    CHECK(nvj::workspace::save(data, "Stage", kLayout, 1280, 720, "0.108.0").ok);
    CHECK(readText(withSuffix(file, ".newer")) == newer);
    const std::vector<nvj::workspace::Entry> after = nvj::workspace::list(data);
    CHECK(after.size() == 1 && after[0].valid);
    std::string layout;
    CHECK(nvj::workspace::load(data, "Stage", layout).ok);

    CHECK(nvj::workspace::save(data, "Stage", kLayout, 1280, 720, "0.108.0").ok);
    CHECK(readText(withSuffix(file, ".newer")) == newer);
    CHECK(nvj::workspace::save(data, "Other", kLayout, 1280, 720, "0.108.0").ok);
    CHECK(!present(withSuffix(nvj::workspace::folder(data) / "Other.ini", ".newer")));
}

void testShortcutFileWrite() {
    const fs::path folder = scratch("shortcuts");
    const fs::path file = folder / "shortcuts.json";
    nvj::shortcuts::Table table;
    CHECK(nvj::shortcuts::saveFile(file, table));
    const std::string before = readText(file);
    CHECK(!before.empty() && !present(withSuffix(file, ".tmp")));
    blockTemporary(file);
    CHECK(!nvj::shortcuts::saveFile(file, table));
    CHECK(readText(file) == before);
    unblockTemporary(file);
    nvj::shortcuts::Table loaded;
    CHECK(nvj::shortcuts::loadFile(file, loaded).state == nvj::shortcuts::LoadState::Loaded);
}

void testVenueFromANewerVersionIsKept() {
    const fs::path folder = scratch("venue");
    const std::string newer = "{\"format\":\"nyrexvj-venue\",\"version\":9,\"outputs\":[{}]}";
    const fs::path file = folder / "Hall.json";
    CHECK(writeText(file, newer));
    std::string error;
    CHECK(nvj::saveVenue(folder, "Hall", nvj::defaultOutputs(), error));
    CHECK(readText(withSuffix(file, ".newer")) == newer);
    nvj::OutputSet outputs;
    CHECK(nvj::loadVenue(folder, "Hall", outputs, error));
    CHECK(nvj::saveVenue(folder, "Hall", nvj::defaultOutputs(), error));
    CHECK(readText(withSuffix(file, ".newer")) == newer);
}

void testCueFileWrite() {
    const fs::path data = scratch("cues");
    useDataDir(data);
    {
        nvj::SyncSystem system;
        nvj::Cue cue;
        cue.seconds = 4.0;
        cue.target = "deck/next";
        system.cues().push_back(cue);
        CHECK(system.saveCues());
    }
    const std::string before = readText(data / "cues.json");
    CHECK(!before.empty() && !present(data / "cues.json.tmp"));
    blockTemporary(data / "cues.json");
    {
        nvj::SyncSystem system;
        CHECK(system.loadCues());
        nvj::Cue cue;
        cue.seconds = 9.0;
        cue.target = "tap";
        system.cues().push_back(cue);
        CHECK(!system.saveCues());
    }
    CHECK(readText(data / "cues.json") == before);
    unblockTemporary(data / "cues.json");
    {
        nvj::SyncSystem system;
        CHECK(system.loadCues() && system.cues().size() == 1);
        nvj::Cue cue;
        cue.seconds = 9.0;
        cue.target = "tap";
        system.cues().push_back(cue);
        CHECK(system.saveCues());
    }
    nvj::SyncSystem again;
    CHECK(again.loadCues() && again.cues().size() == 2);
}

class QuietHost : public nvj::ControlHost {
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

void testControlFileWriteAndNewerFile() {
    const fs::path data = scratch("controls");
    useDataDir(data);
    nvj::Composition comp;
    QuietHost host;
    const std::string valid = "{\"version\":1,\"bindings\":[{\"type\":\"cc\",\"channel\":1,\"number\":7,\"target\":\"master/level\",\"low\":0.0,\"high\":1.0}]}";
    CHECK(writeText(data / "controls.json", valid));
    {
        nvj::ControlSystem system(comp, host);
        CHECK(system.loadBindings() && system.bindings().size() == 1);
        CHECK(system.saveBindings());
        CHECK(!present(data / "controls.json.tmp"));
        blockTemporary(data / "controls.json");
        const std::string before = readText(data / "controls.json");
        CHECK(!system.saveBindings());
        CHECK(readText(data / "controls.json") == before);
        unblockTemporary(data / "controls.json");
    }

    const std::string newer = "{\"version\":2,\"bindings\":[],\"fromTheFuture\":true}";
    CHECK(writeText(data / "controls.json", newer));
    {
        nvj::ControlSystem system(comp, host);
        CHECK(!system.loadBindings());
        CHECK(system.bindings().empty());
        CHECK(readText(data / "controls.json.newer") == newer);
        CHECK(!present(data / "controls.json.damaged"));
    }
    CHECK(readText(data / "controls.json") == newer);

    CHECK(writeText(data / "controls.json", "{ this is not json"));
    {
        nvj::ControlSystem system(comp, host);
        CHECK(!system.loadBindings());
        CHECK(readText(data / "controls.json.damaged") == "{ this is not json");
    }

    CHECK(writeText(data / "controls.json", "{\"bindings\":[{\"type\":\"note\",\"channel\":2,\"number\":36,\"target\":\"deck/next\"}]}"));
    {
        nvj::ControlSystem system(comp, host);
        CHECK(system.loadBindings() && system.bindings().size() == 1);
    }

    std::vector<nvj::MidiBinding> bindings;
    CHECK(!nvj::bindingsFromJson("{\"version\":2,\"bindings\":[]}", bindings));
    CHECK(nvj::bindingsFromJson("{\"version\":1,\"bindings\":[]}", bindings));
    CHECK(nvj::bindingsFromJson("{\"version\":\"2\",\"bindings\":[]}", bindings));
    CHECK(nvj::bindingsFromJson("{\"bindings\":[]}", bindings));
}

void testProfileFromANewerVersionIsKept() {
    const fs::path data = scratch("profile");
    useDataDir(data);
    nvj::Composition comp;
    QuietHost host;
    nvj::ControlSystem system(comp, host);
    const fs::path file = nvj::ControlSystem::profileDirectory() / "Pad.json";
    const std::string newer = "{\"format\":\"nyrexvj-midi-profile\",\"version\":5,\"bindings\":[]}";
    CHECK(writeText(file, newer));
    std::string error;
    CHECK(system.saveProfile("Pad", error));
    CHECK(readText(withSuffix(file, ".newer")) == newer);
    CHECK(system.loadProfile("Pad", error));
}

void testRotatingAutosavesStayComplete() {
    const fs::path data = scratch("rotating");
    for (int i = 0; i < 14; ++i) {
        CHECK(nvj::writeRotatingAutosave(data, "autosave number " + std::to_string(i), 1700000000 + i * 100, 10));
    }
    const std::vector<nvj::AutosaveEntry> saves = nvj::listAutosaves(data);
    CHECK(saves.size() == 10);
    for (const nvj::AutosaveEntry& save : saves) {
        CHECK(readText(save.path).rfind("autosave number ", 0) == 0);
    }
    std::size_t temporary = 0;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(nvj::recoveryDirectory(data), ec)) {
        temporary += entry.path().extension() == ".tmp" ? 1u : 0u;
    }
    CHECK(temporary == 0);
}

void testNewerFileHelpers() {
    const fs::path folder = scratch("helpers");
    const fs::path file = folder / "file.json";
    CHECK(!nvj::jsonFileIsNewer(folder / "missing.json", "version", 1));
    CHECK(writeText(file, "{\"version\":2}"));
    CHECK(nvj::jsonFileIsNewer(file, "version", 1));
    CHECK(!nvj::jsonFileIsNewer(file, "version", 2));
    CHECK(!nvj::jsonFileIsNewer(file, "format", 1));
    CHECK(writeText(file, "{\"version\":\"9\"}"));
    CHECK(!nvj::jsonFileIsNewer(file, "version", 1));
    CHECK(writeText(file, "{\"version\":2.5}"));
    CHECK(!nvj::jsonFileIsNewer(file, "version", 1));
    CHECK(writeText(file, "[1,2,3]"));
    CHECK(!nvj::jsonFileIsNewer(file, "version", 1));
    CHECK(writeText(file, "garbage"));
    CHECK(!nvj::jsonFileIsNewer(file, "version", 1));
    CHECK(!nvj::keepNewerCopy(file, "version", 1));
    CHECK(!present(withSuffix(file, ".newer")));

    CHECK(writeText(file, "{\"version\":3}"));
    CHECK(nvj::keepNewerCopy(file, "version", 1));
    CHECK(readText(withSuffix(file, ".newer")) == "{\"version\":3}");
    CHECK(nvj::keepNewerCopy(file, "version", 1, ".copy"));
    CHECK(readText(withSuffix(file, ".copy")) == "{\"version\":3}");
}

}

int main() {
    testPlainWrite();
    testDurableWrite();
    testStoreFailureKeepsTheOldFile();
    testAbortInTheMiddleOfTheWrite();
    testReplaceThatFailsOnce();
    testReplaceThatNeverWorks();
    testBlockedTemporaryFile();
    testKillDuringTheWrite();
    testSettingsKeepASafetyCopyWhenWrittenInPlace();
    testPresetWriteIsAtomic();
    testPresetFromANewerVersionIsKept();
    testSessionFromANewerVersionIsKept();
    testWorkspaceWriteAndNewerFile();
    testShortcutFileWrite();
    testVenueFromANewerVersionIsKept();
    testCueFileWrite();
    testControlFileWriteAndNewerFile();
    testProfileFromANewerVersionIsKept();
    testRotatingAutosavesStayComplete();
    testNewerFileHelpers();
    return testing::finish();
}
