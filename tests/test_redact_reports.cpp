#include "check.hpp"

#include "control/api_security.hpp"
#include "core/collab_session.hpp"
#include "core/crash_handler.hpp"
#include "core/exposure.hpp"
#include "core/log.hpp"
#include "core/mixxx_bridge.hpp"
#include "core/recovery.hpp"
#include "core/redact.hpp"
#include "core/settings.hpp"
#include "media/video_path.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <fcntl.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#ifndef NYREXVJ_TEST_DATA
#error NYREXVJ_TEST_DATA is not defined
#endif

namespace fs = std::filesystem;

namespace {

const std::string kApiToken = "5d41402abc4b2a76b9719d911017c5925d41402abc4b2a76b9719d911017c592";
const std::string kPasswordOne = "FixturePasswordOne";
const std::string kPassphraseOne = "FixturePassphraseOne";
const std::string kStreamId = "fixture-stream-id-live";
const std::string kPasswordTwo = "FixturePasswordTwo";
const std::string kOutPassphrase = "FixtureOutputPassphrase";
const std::string kStreamKey = "live_FixtureStreamKey";

fs::path gLogDir;

std::string logText() {
    std::ifstream file(gLogDir / "nyrexvj.log", std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

fs::path compatDirectory() {
    return fs::path(NYREXVJ_TEST_DATA) / "compat";
}

void setDataDirectory(const fs::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

std::string readText(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

bool writeText(const fs::path& path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
    return static_cast<bool>(file);
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

std::string withoutCarriageReturns(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

fs::path freshDirectory(const char* name) {
    const fs::path dir = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);
    return dir;
}

std::vector<fs::path> allFiles(const fs::path& dir) {
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec)) {
            files.push_back(it->path());
        }
    }
    return files;
}

#ifndef _WIN32
int modeOf(const fs::path& path) {
    struct stat info {};
    if (::stat(path.c_str(), &info) != 0) {
        return -1;
    }
    return static_cast<int>(info.st_mode & 0777);
}
#endif

void testExposure() {
    using namespace nvj::exposure;
    Input off;
    CHECK(reachableFromOthers(off).empty());
    CHECK(!anyUnencrypted(reachableFromOthers(off)));

    Input closedForOthers;
    closedForOthers.web = {true, false, 9020};
    closedForOthers.collaboration = {true, false, 9040};
    closedForOthers.sync = {true, false, 9030};
    closedForOthers.osc = {true, false, 9010};
    closedForOthers.dmx = {true, false, 6454};
    CHECK(reachableFromOthers(closedForOthers).empty());

    Input notListening;
    notListening.web = {false, true, 9020};
    notListening.collaboration = {false, true, 9040};
    notListening.osc = {false, true, 9010};
    CHECK(reachableFromOthers(notListening).empty());

    Input all;
    all.web = {true, true, 9020};
    all.webSocket = true;
    all.collaboration = {true, true, 9040};
    all.sync = {true, true, 9030};
    all.osc = {true, true, 9010};
    all.dmx = {true, true, 6454};
    const std::vector<Entry> entries = reachableFromOthers(all);
    CHECK(entries.size() == 5);
    CHECK(entries[0].channel == Channel::WebInterface && entries[0].port == 9020 && entries[0].protection == Protection::Token && entries[0].webSocket);
    CHECK(entries[1].channel == Channel::Collaboration && entries[1].port == 9040 && entries[1].protection == Protection::SignedFrames);
    CHECK(entries[2].channel == Channel::NetworkSync && entries[2].protection == Protection::SignedFrames);
    CHECK(entries[3].channel == Channel::OscInput && entries[3].protection == Protection::None);
    CHECK(entries[4].channel == Channel::DmxInput && entries[4].protection == Protection::None);
    CHECK(anyUnencrypted(entries));
    for (const Entry& entry : entries) {
        CHECK(!entry.encrypted);
    }

    Input onlyCollaboration;
    onlyCollaboration.collaboration = {true, true, 9041};
    const std::vector<Entry> one = reachableFromOthers(onlyCollaboration);
    CHECK(one.size() == 1 && one[0].port == 9041 && !one[0].webSocket);
}

void testSecretFileRights() {
    const fs::path dir = freshDirectory("nyrexvj_secret_rights");
    nvj::redact::forgetAllSecrets();
    const std::string token = kApiToken;
    CHECK(nvj::api::saveToken(token));
    CHECK(nvj::api::secretFileRights(nvj::api::tokenPath()) != nvj::api::SecretFileRights::Missing);
    CHECK(nvj::api::secretFileRights((dir / "does_not_exist").string()) == nvj::api::SecretFileRights::Missing);
#ifndef _WIN32
    CHECK(modeOf(nvj::api::tokenPath()) == 0600);
    CHECK(nvj::api::secretFileRights(nvj::api::tokenPath()) == nvj::api::SecretFileRights::Private);

    CHECK(::chmod(nvj::api::tokenPath().c_str(), 0644) == 0);
    CHECK(nvj::api::secretFileRights(nvj::api::tokenPath()) == nvj::api::SecretFileRights::TooOpen);
    std::string loaded;
    CHECK(nvj::api::loadToken(loaded) && loaded == token);
    CHECK(modeOf(nvj::api::tokenPath()) == 0600);
    CHECK(contains(logText(), "Secret file api_token could be read by other users and was made private"));
    CHECK(!contains(logText(), token));

    const fs::path users = dir / "collab_users.json";
    CHECK(writeText(users, "{\"users\":[]}\n"));
    CHECK(::chmod(users.c_str(), 0666) == 0);
    std::string text;
    CHECK(nvj::api::loadSecretFile(users.string(), text));
    CHECK(modeOf(users) == 0600);

    const fs::path leftover = dir / "leftover.tmp";
    CHECK(writeText(leftover, "old"));
    CHECK(::chmod(leftover.c_str(), 0666) == 0);
    const fs::path target = dir / "leftover";
    const mode_t previousMask = ::umask(0);
    CHECK(nvj::api::saveSecretFile(target.string(), "value-one"));
    CHECK(modeOf(target) == 0600);
    CHECK(!fs::exists(leftover));
    CHECK(nvj::api::saveSecretFile(target.string(), "value-two"));
    CHECK(modeOf(target) == 0600);
    ::umask(previousMask);

    nvj::Settings settings;
    settings.streamInputEnabled = true;
    settings.streamInputs[0] = "rtsp://admin:" + kPasswordOne + "@192.168.1.20/live";
    CHECK(nvj::saveSettings(settings));
    const fs::path secrets = dir / "stream_secrets.json";
    CHECK(fs::exists(secrets));
    CHECK(modeOf(secrets) == 0600);
    CHECK(::chmod(secrets.c_str(), 0644) == 0);
    nvj::Settings again;
    CHECK(nvj::loadSettings(again));
    CHECK(again.streamInputs[0] == settings.streamInputs[0]);
    CHECK(modeOf(secrets) == 0600);
    CHECK(::chmod(secrets.c_str(), 0640) == 0);
    CHECK(::chmod(users.c_str(), 0600) == 0);
    CHECK(nvj::api::loadSecretFile(users.string(), text));
    CHECK(modeOf(users) == 0600);
#else
    CHECK(nvj::api::secretFileRights(nvj::api::tokenPath()) == nvj::api::SecretFileRights::NotChecked);
#endif
    nvj::redact::forgetAllSecrets();
    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testReportsHideSecrets() {
    nvj::redact::forgetAllSecrets();
    nvj::redact::registerSecret(kApiToken);

    const std::string address = "rtsp://admin:" + kPasswordOne + "@192.168.1.20/live?token=" + kApiToken;
    nvj::RendererIdentity renderer;
    renderer.vendor = "Mesa";
    renderer.renderer = "llvmpipe";
    std::vector<std::pair<std::string, nvj::VideoPathReport>> clips;
    clips.emplace_back(address, nvj::VideoPathReport{});
    clips.emplace_back("clip with Authorization: Bearer " + kApiToken, nvj::VideoPathReport{});
    clips.emplace_back("srt://host:9000?passphrase=" + kPassphraseOne + "&streamid=" + kStreamId, nvj::VideoPathReport{});
    const std::string videoReport = nvj::videoPathReportText("0.0.0-test", "Linux", renderer, clips);
    CHECK(contains(videoReport, "NyrexVJ video path report, version 0.0.0-test"));
    CHECK(contains(videoReport, "Clip: "));
    for (const std::string& secret : {kPasswordOne, kApiToken, kPassphraseOne, kStreamId}) {
        CHECK(!contains(videoReport, secret));
    }
    CHECK(contains(videoReport, "[hidden]"));

    nvj::MixxxDiagnostics diagnostics;
    diagnostics.enabled = true;
    diagnostics.portChosen = true;
    diagnostics.port = "port?password=" + kPasswordTwo;
    diagnostics.openError = "could not open " + address;
    const std::string mixxx = nvj::mixxxDiagnosticsText(diagnostics, "0.0.0-test", "Linux");
    CHECK(contains(mixxx, "NyrexVJ Mixxx bridge diagnostics"));
    for (const std::string& secret : {kPasswordOne, kApiToken, kPasswordTwo}) {
        CHECK(!contains(mixxx, secret));
    }

    const std::string plainVideo = nvj::videoPathReportText("0.0.0-test", "Linux", renderer, {{"movie.mp4", nvj::VideoPathReport{}}});
    CHECK(contains(plainVideo, "Clip: movie.mp4"));
    CHECK(!contains(plainVideo, "[hidden]"));
    nvj::redact::forgetAllSecrets();
}

void testPlantedEverywhere() {
    const fs::path dir = freshDirectory("nyrexvj_secret_everywhere");
    nvj::redact::forgetAllSecrets();

    nvj::collab::UserTable users;
    nvj::collab::UserRecord created;
    std::string error;
    CHECK(users.add("Ada", nvj::collab::Role::Editor, nvj::collab::systemRandom(), created, error));
    const std::string invite = nvj::collab::UserTable::inviteText(created);
    const std::string keyHex = invite.substr(invite.size() - 64);
    CHECK(keyHex.size() == 64);

    CHECK(nvj::api::saveToken(kApiToken));
    CHECK(nvj::api::saveSecretFile((dir / "collab_users.json").string(), users.toJson()));
    nvj::redact::registerSecret(kApiToken);
    nvj::redact::registerSecret(keyHex);

    nvj::logLine("API token loaded: " + kApiToken);
    nvj::logLine("Header Authorization: Bearer " + kApiToken);
    nvj::logLine("Collaboration: guest used " + invite);
    nvj::logLine("Collaboration: key " + keyHex + " was imported");
    nvj::logLine("Stream open failed for rtsp://admin:" + kPasswordOne + "@192.168.1.20/live");
    nvj::logLine("Connection to srt://203.0.113.5:9000?passphrase=" + kPassphraseOne + "&streamid=" + kStreamId + " failed");
    nvj::logLine("{\"password\": \"" + kPasswordTwo + "\", \"proof\": \"" + keyHex + "\"}");
    nvj::logLine("Collaboration hosting started on port 9040 on this computer only");

    nvj::Settings settings;
    settings.streamInputEnabled = true;
    settings.streamInputs[0] = "rtsp://admin:" + kPasswordOne + "@192.168.1.20/live";
    settings.streamInputs[1] = "srt://203.0.113.5:9000?mode=caller&passphrase=" + kPassphraseOne + "&streamid=" + kStreamId;
    settings.streamOut.setFirstUrl("srt://203.0.113.9:9000?passphrase=" + kOutPassphrase);
    settings.streamOut.targets.push_back({"Second", "rtmp://203.0.113.9/live/" + kStreamKey, "", true});
    CHECK(nvj::saveSettings(settings));
    nvj::logLine("The server said: unknown key " + kStreamKey);
    nvj::Settings loadedAgain;
    CHECK(nvj::loadSettings(loadedAgain));
    CHECK(loadedAgain.streamOut.targets.size() == 2 && loadedAgain.streamOut.targets[1].url == "rtmp://203.0.113.9/live" && loadedAgain.streamOut.targets[1].key == kStreamKey);

    std::string clipboard = nvj::videoPathReportText("0.0.0-test", "Linux", nvj::RendererIdentity{}, {{settings.streamInputs[0], nvj::VideoPathReport{}}, {settings.streamInputs[1], nvj::VideoPathReport{}}});
    clipboard += nvj::mixxxDiagnosticsText([&] {
        nvj::MixxxDiagnostics d;
        d.portChosen = true;
        d.port = settings.streamOut.firstUrl();
        d.openError = invite;
        return d;
    }(), "0.0.0-test", "Linux");

    const std::vector<std::string> planted = {kApiToken, keyHex, kPasswordOne, kPasswordTwo, kPassphraseOne, kStreamId, kOutPassphrase, kStreamKey};
    CHECK(contains(logText(), "Collaboration hosting started on port 9040 on this computer only"));
    CHECK(contains(logText(), "nvjc1-"));
    CHECK(contains(logText(), "[hidden]"));
    for (const std::string& secret : planted) {
        CHECK(!contains(clipboard, secret));
        CHECK(!contains(logText(), secret));
    }

    const std::set<std::string> holdSecrets = {"stream_secrets.json", "api_token", "collab_users.json"};
    size_t scanned = 0;
    std::set<std::string> held;
    for (const fs::path& file : allFiles(dir)) {
        const std::string name = file.filename().string();
        const std::string text = readText(file);
        if (holdSecrets.count(name) != 0) {
            held.insert(name);
            continue;
        }
        ++scanned;
        for (const std::string& secret : planted) {
            if (contains(text, secret)) {
                std::fprintf(stderr, "secret %s found in %s\n", secret.c_str(), name.c_str());
            }
            CHECK(!contains(text, secret));
        }
    }
    CHECK(scanned >= 1);
    CHECK(held.size() == 3);

    nvj::PreviousSession previous;
    CHECK(nvj::beginSession(dir, 424242UL, "0.0.0-test", 1000));
    CHECK(nvj::writeFileAtomic(nvj::crashReportPath(dir), "signal 11\nwhile opening rtsp://admin:" + kPasswordOne + "@cam/live\nAuthorization: Bearer " + kApiToken + "\nkey " + keyHex + "\n"));
    CHECK(nvj::writeFileAtomic(nvj::previousLogPath(dir), logText() + "[ 1.0] joined with " + invite + "\n[ 1.1] srt://h:1?passphrase=" + kPassphraseOne + "\n"));
    previous = nvj::inspectPreviousSession(dir, 1UL, [](unsigned long) { return false; });
    CHECK(previous.crashed);
    for (const std::string& secret : planted) {
        CHECK(!contains(previous.crashReport, secret));
        CHECK(!contains(previous.logTail, secret));
    }
    CHECK(contains(previous.crashReport, "signal 11"));

    nvj::redact::forgetAllSecrets();
    std::error_code ec;
    fs::remove_all(dir, ec);
}

#ifndef _WIN32
void testRealCrashReport() {
    const fs::path dir = freshDirectory("nyrexvj_secret_crash");
    nvj::redact::forgetAllSecrets();
    const std::string secretOne = "CrashPlantedSecretNumberOne";
    const std::string consoleFile = (dir / "console.txt").string();
    std::error_code madeEc;
    fs::create_directories(nvj::crashReportPath(dir).parent_path(), madeEc);

    const pid_t child = ::fork();
    CHECK(child >= 0);
    if (child == 0) {
        struct rlimit noCore {};
        ::setrlimit(RLIMIT_CORE, &noCore);
        const int out = ::open(consoleFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (out >= 0) {
            ::dup2(out, 2);
            ::dup2(out, 1);
        }
        nvj::redact::registerSecret(secretOne);
        nvj::logLine("Planted before the crash: " + secretOne + " and rtsp://admin:" + secretOne + "@cam/live");
        nvj::installCrashHandler(nvj::crashReportPath(dir).string(), "0.0.0-test");
        const int slot = nvj::crashMarkerAcquire("test-plugin");
        nvj::crashMarkerEnter(slot);
        std::abort();
    }
    int status = 0;
    CHECK(::waitpid(child, &status, 0) == child);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);

    const std::string report = readText(nvj::crashReportPath(dir));
    CHECK(contains(report, "NyrexVJ 0.0.0-test"));
    CHECK(contains(report, "reason: program aborted (SIGABRT)"));
    CHECK(contains(report, "plugin: test-plugin"));
    CHECK(!contains(report, secretOne));
    std::istringstream lines(report);
    std::string line;
    size_t counted = 0;
    while (std::getline(lines, line)) {
        const bool place = line.rfind("frame: ", 0) == 0;
        const bool known = place || line.rfind("NyrexVJ ", 0) == 0 || line.rfind("reason: ", 0) == 0 || line.rfind("code: ", 0) == 0 || line.rfind("time: ", 0) == 0 || line.rfind("plugin: ", 0) == 0;
        CHECK(known);
        counted += place ? 0 : 1;
    }
    CHECK(counted == 5);

    const std::string console = readText(consoleFile);
    CHECK(contains(console, "Planted before the crash: "));
    CHECK(!contains(console, secretOne));
    const std::string log = logText();
    CHECK(contains(log, "Planted before the crash: "));
    CHECK(!contains(log, secretOne));

    std::error_code ec;
    CHECK(nvj::writeFileAtomic(nvj::previousLogPath(dir), log));
    CHECK(nvj::beginSession(dir, static_cast<unsigned long>(child), "0.0.0-test", 1000));
    const nvj::PreviousSession previous = nvj::inspectPreviousSession(dir, static_cast<unsigned long>(::getpid()), [](unsigned long) { return false; });
    CHECK(previous.crashed);
    CHECK(contains(previous.crashReport, "program aborted (SIGABRT)"));
    CHECK(!contains(previous.crashReport, secretOne));
    CHECK(!contains(previous.logTail, secretOne));
    CHECK(contains(previous.logTail, "Planted before the crash"));

    for (const fs::path& file : allFiles(dir)) {
        CHECK(!contains(readText(file), secretOne));
    }
    fs::remove_all(dir, ec);
}
#endif

nvj::Settings loadFrom(const fs::path& dir, const std::string& text, bool& ok) {
    setDataDirectory(dir);
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    ok = writeText(dir / "settings.json", text);
    nvj::Settings settings;
    ok = ok && nvj::loadSettings(settings);
    return settings;
}

nlohmann::json parsed(const std::string& text) {
    return nlohmann::json::parse(text, nullptr, false);
}

nlohmann::json withoutSavedBy(nlohmann::json doc) {
    doc.erase("savedBy");
    return doc;
}

void testOldNetworkSettingsKeepTheirBehaviour() {
    const std::string older = readText(compatDirectory() / "settings_network_older.json");
    CHECK(!older.empty());
    CHECK(parsed(older).is_object());
    CHECK(contains(older, kPasswordOne) && contains(older, kPassphraseOne) && contains(older, kOutPassphrase));
    CHECK(!parsed(older).contains("savedBy") && !parsed(older).contains("apiAllowedOrigins") && !parsed(older).contains("streamListenAnyAddress"));

    const fs::path dir = fs::temp_directory_path() / "nyrexvj_secret_migration";
    nvj::redact::forgetAllSecrets();
    bool ok = false;
    nvj::Settings settings = loadFrom(dir, older, ok);
    CHECK(ok);
    CHECK(settings.apiEnabled && settings.apiAllowRemote && settings.apiWebSocket && settings.apiWebSocketWrite);
    CHECK(settings.apiPort == 9120);
    CHECK(settings.apiAllowedOrigins.empty());
    CHECK(settings.collabEnabled && settings.collabAllowRemote && settings.collabPort == 9140);
    CHECK(settings.oscEnabled && settings.oscAllowRemote && settings.dmxInEnabled && settings.dmxInAllowRemote);
    CHECK(settings.netSyncAllowRemote);
    CHECK(settings.streamInputEnabled);
    CHECK(settings.streamListenAnyAddress);
    CHECK(settings.streamInputs[0] == "rtsp://admin:" + kPasswordOne + "@192.168.1.20/live");
    CHECK(settings.streamInputs[1] == "srt://203.0.113.5:9000?mode=caller&passphrase=" + kPassphraseOne + "&streamid=" + kStreamId);
    CHECK(settings.streamInputs[2] == "udp://@:5000");
    CHECK(settings.streamOut.firstUrl() == "srt://203.0.113.9:9000?passphrase=" + kOutPassphrase);

    CHECK(nvj::saveSettings(settings));
    const std::string saved = readText(dir / "settings.json");
    CHECK(!contains(saved, kPasswordOne) && !contains(saved, kPassphraseOne) && !contains(saved, kStreamId) && !contains(saved, kOutPassphrase));
    CHECK(contains(readText(dir / "stream_secrets.json"), kPasswordOne));
    const nlohmann::json doc = parsed(saved);
    CHECK(doc.value("apiAllowRemote", false) && doc.value("collabAllowRemote", false) && doc.value("oscAllowRemote", false) && doc.value("dmxInAllowRemote", false) && doc.value("netSyncAllowRemote", false));
    CHECK(doc.value("streamListenAnyAddress", false));
    CHECK(!doc.contains("apiAllowedOrigins"));
    CHECK(doc.contains("savedBy"));

    nvj::Settings reloaded;
    CHECK(nvj::loadSettings(reloaded));
    CHECK(reloaded.apiAllowRemote && reloaded.collabAllowRemote && reloaded.streamListenAnyAddress);
    CHECK(reloaded.streamInputs[0] == settings.streamInputs[0] && reloaded.streamInputs[1] == settings.streamInputs[1]);
    CHECK(reloaded.streamOut.firstUrl() == settings.streamOut.firstUrl());

    nvj::Settings explicitOff = settings;
    explicitOff.streamListenAnyAddress = false;
    explicitOff.streamInputs[2].clear();
    CHECK(nvj::saveSettings(explicitOff));
    nvj::Settings offLoaded;
    CHECK(nvj::loadSettings(offLoaded));
    CHECK(!offLoaded.streamListenAnyAddress);

    std::error_code ec;
    fs::remove_all(dir, ec);
}

void printDifferences(const nlohmann::json& expected, const nlohmann::json& actual) {
    for (auto it = expected.begin(); it != expected.end(); ++it) {
        if (!actual.contains(it.key())) {
            std::fprintf(stderr, "missing key %s\n", it.key().c_str());
        } else if (actual[it.key()] != it.value()) {
            std::fprintf(stderr, "key %s differs: %s against %s\n", it.key().c_str(), it.value().dump().substr(0, 200).c_str(), actual[it.key()].dump().substr(0, 200).c_str());
        }
    }
    for (auto it = actual.begin(); it != actual.end(); ++it) {
        if (!expected.contains(it.key())) {
            std::fprintf(stderr, "extra key %s\n", it.key().c_str());
        }
    }
}

void testFrozenNetworkSettingsRoundTrip() {
    const std::string frozen = readText(compatDirectory() / "settings_network_v0.131.0.json");
    const std::string frozenSecrets = readText(compatDirectory() / "stream_secrets_v0.111.0.json");
    CHECK(!frozen.empty() && !frozenSecrets.empty());
    const nlohmann::json expected = parsed(frozen);
    CHECK(expected.is_object());
    CHECK(!contains(frozen, kPasswordOne) && !contains(frozen, kPassphraseOne) && !contains(frozen, kOutPassphrase));
    CHECK(contains(frozenSecrets, kPasswordOne) && contains(frozenSecrets, kPassphraseOne) && contains(frozenSecrets, kOutPassphrase));
    CHECK(!expected.contains("apiAllowedOrigins"));

    const fs::path dir = fs::temp_directory_path() / "nyrexvj_secret_frozen";
    nvj::redact::forgetAllSecrets();

    bool ok = false;
    nvj::Settings withoutSecrets = loadFrom(dir, withoutCarriageReturns(frozen), ok);
    CHECK(ok);
    nvj::Settings fromHundredEleven = loadFrom(dir, withoutCarriageReturns(readText(compatDirectory() / "settings_network_v0.111.0.json")), ok);
    CHECK(ok);
    CHECK(fromHundredEleven.apiAllowRemote && !fromHundredEleven.linkBridgeEnabled && fromHundredEleven.linkBridgeConsent.empty());
    nvj::Settings fromHundredTwentySeven = loadFrom(dir, withoutCarriageReturns(readText(compatDirectory() / "settings_network_v0.127.0.json")), ok);
    CHECK(ok);
    CHECK(!fromHundredTwentySeven.oscQueryEnabled && fromHundredTwentySeven.oscQueryPort == 9012 && !fromHundredTwentySeven.twitchEnabled && fromHundredTwentySeven.twitchCommands.empty());
    CHECK(fromHundredTwentySeven.apiEnabled && fromHundredTwentySeven.oscEnabled);
    nvj::Settings fromHundredTwentySix = loadFrom(dir, withoutCarriageReturns(readText(compatDirectory() / "settings_network_v0.126.0.json")), ok);
    CHECK(ok);
    CHECK(!fromHundredTwentySix.oscZeroconf && !fromHundredTwentySix.oscOutClips && fromHundredTwentySix.confirmQuit);
    nvj::Settings fromHundredTwentyFive = loadFrom(dir, withoutCarriageReturns(readText(compatDirectory() / "settings_network_v0.125.0.json")), ok);
    CHECK(ok);
    CHECK(fromHundredTwentyFive.keyBindings.empty() && fromHundredTwentyFive.monitors[0] == -1 && fromHundredTwentyFive.ltcDevice2.empty());
    nvj::Settings fromHundredTwenty = loadFrom(dir, withoutCarriageReturns(readText(compatDirectory() / "settings_network_v0.120.0.json")), ok);
    CHECK(ok);
    CHECK(fromHundredTwenty.collabEnabled && fromHundredTwenty.collabAllowRemote && fromHundredTwenty.collabTls && !fromHundredTwenty.collabJoinTls);
    CHECK(fromHundredTwenty.collabTlsCert.empty() && fromHundredTwenty.collabTlsKey.empty());
    CHECK(!fromHundredTwenty.videoZeroCopy && !fromHundredTwenty.hardwareSwapGroup && !fromHundredTwenty.swapGroupBarrier);
    CHECK(withoutSecrets.apiAllowRemote && withoutSecrets.apiWebSocket && withoutSecrets.collabAllowRemote && withoutSecrets.netSyncAllowRemote && withoutSecrets.oscAllowRemote && withoutSecrets.dmxInAllowRemote);
    CHECK(withoutSecrets.streamListenAnyAddress);
    CHECK(withoutSecrets.apiAllowedOrigins.empty());
    CHECK(withoutSecrets.streamInputs[0] == "rtsp://admin@192.168.1.20/live");
    CHECK(withoutSecrets.streamInputs[1] == "srt://203.0.113.5:9000?mode=caller");
    CHECK(withoutSecrets.streamInputs[2] == "udp://@:5000");
    CHECK(withoutSecrets.streamOut.firstUrl() == "srt://203.0.113.9:9000");
    CHECK(!fs::exists(dir / "stream_secrets.json"));

    nvj::Settings settings = loadFrom(dir, withoutCarriageReturns(frozen), ok);
    CHECK(ok);
    CHECK(writeText(dir / "stream_secrets.json", withoutCarriageReturns(frozenSecrets)));
    CHECK(nvj::loadSettings(settings));
    CHECK(settings.streamInputs[0] == "rtsp://admin:" + kPasswordOne + "@192.168.1.20/live");
    CHECK(settings.streamInputs[1] == "srt://203.0.113.5:9000?mode=caller&passphrase=" + kPassphraseOne + "&streamid=" + kStreamId);
    CHECK(settings.streamOut.firstUrl() == "srt://203.0.113.9:9000?passphrase=" + kOutPassphrase);
    CHECK(nvj::saveSettings(settings));
    const nlohmann::json written = withoutSavedBy(parsed(readText(dir / "settings.json")));
    if (written != withoutSavedBy(expected)) {
        printDifferences(withoutSavedBy(expected), written);
    }
    CHECK(written == withoutSavedBy(expected));
    CHECK(parsed(readText(dir / "stream_secrets.json")) == parsed(frozenSecrets));

    settings.apiAllowedOrigins = "https://control.example.com";
    CHECK(nvj::saveSettings(settings));
    const nlohmann::json withOrigins = parsed(readText(dir / "settings.json"));
    CHECK(withOrigins.value("apiAllowedOrigins", std::string()) == "https://control.example.com");
    nvj::Settings back;
    CHECK(nvj::loadSettings(back));
    CHECK(back.apiAllowedOrigins == "https://control.example.com");
    CHECK(back.streamInputs[0] == settings.streamInputs[0]);
    settings.apiAllowedOrigins.clear();
    CHECK(nvj::saveSettings(settings));
    CHECK(!parsed(readText(dir / "settings.json")).contains("apiAllowedOrigins"));
    CHECK(withoutSavedBy(parsed(readText(dir / "settings.json"))) == withoutSavedBy(expected));

    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testOriginSettingIsReadCarefully() {
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_secret_origin_setting";
    nvj::redact::forgetAllSecrets();
    bool ok = false;
    nvj::Settings number = loadFrom(dir, "{\"apiAllowedOrigins\": 5}", ok);
    CHECK(ok && number.apiAllowedOrigins.empty());
    nvj::Settings list = loadFrom(dir, "{\"apiAllowedOrigins\": [\"https://a.example\"]}", ok);
    CHECK(ok && list.apiAllowedOrigins.empty());
    nvj::Settings missing = loadFrom(dir, "{\"apiEnabled\": true}", ok);
    CHECK(ok && missing.apiAllowedOrigins.empty());
    nvj::Settings text = loadFrom(dir, "{\"apiAllowedOrigins\": \"https://a.example http://b.example:8080\"}", ok);
    CHECK(ok && text.apiAllowedOrigins == "https://a.example http://b.example:8080");
    nvj::Settings longText = loadFrom(dir, "{\"apiAllowedOrigins\": \"" + std::string(5000, 'a') + "\"}", ok);
    CHECK(ok && longText.apiAllowedOrigins.size() == 1024);
    const nvj::api::OriginList parsedList = nvj::api::parseAllowedOrigins(text.apiAllowedOrigins);
    CHECK(parsedList.origins.size() == 2 && parsedList.invalid.empty());
    std::error_code ec;
    fs::remove_all(dir, ec);
}

int writeFixtures(const fs::path& target) {
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_secret_fixture_writer";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);
    nvj::Settings settings;
    settings.apiEnabled = true;
    settings.apiPort = 9120;
    settings.apiAllowRemote = true;
    settings.apiWebSocket = true;
    settings.apiWebSocketWrite = true;
    settings.collabEnabled = true;
    settings.collabPort = 9140;
    settings.collabAllowRemote = true;
    settings.oscEnabled = true;
    settings.oscAllowRemote = true;
    settings.dmxInEnabled = true;
    settings.dmxInAllowRemote = true;
    settings.netSyncRole = "master";
    settings.netSyncAllowRemote = true;
    settings.streamInputEnabled = true;
    settings.streamListenAnyAddress = true;
    settings.streamInputs[0] = "rtsp://admin:" + kPasswordOne + "@192.168.1.20/live";
    settings.streamInputs[1] = "srt://203.0.113.5:9000?mode=caller&passphrase=" + kPassphraseOne + "&streamid=" + kStreamId;
    settings.streamInputs[2] = "udp://@:5000";
    settings.streamOut.setFirstUrl("srt://203.0.113.9:9000?passphrase=" + kOutPassphrase);
    settings.oscQueryEnabled = true;
    settings.oscQueryPort = 9111;
    settings.twitchEnabled = true;
    settings.twitchChannel = "fixturechannel";
    settings.twitchCommands = {{"!strobe", "master/blackout"}};
    if (!nvj::saveSettings(settings)) {
        return 1;
    }
    fs::create_directories(target, ec);
    fs::copy_file(dir / "settings.json", target / "settings_network_v0.131.0.json", fs::copy_options::overwrite_existing, ec);
    fs::copy_file(dir / "stream_secrets.json", target / "stream_secrets_v0.121.0.json", fs::copy_options::overwrite_existing, ec);
    fs::remove_all(dir, ec);
    return ec ? 1 : 0;
}

}

void testRepeatedLinesAreCounted() {
    const std::string line = "Fixture sound device lost";
    for (int i = 0; i < 40; ++i) {
        nvj::logLine(line);
    }
    nvj::logLine("Fixture sound device back");
    const std::string text = logText();
    int written = 0;
    for (size_t at = text.find(line); at != std::string::npos; at = text.find(line, at + line.size())) {
        ++written;
    }
    CHECK(written == 5);
    CHECK(contains(text, "The line above came 40 times"));
    CHECK(text.find("The line above came 40 times") < text.find("Fixture sound device back"));
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--write-fixtures") {
        return writeFixtures(argv[2]);
    }
    gLogDir = freshDirectory("nyrexvj_secret_log");
    nvj::logInit();
    testRepeatedLinesAreCounted();
    testExposure();
    testSecretFileRights();
    testReportsHideSecrets();
    testPlantedEverywhere();
#ifndef _WIN32
    testRealCrashReport();
#endif
    testOldNetworkSettingsKeepTheirBehaviour();
    testFrozenNetworkSettingsRoundTrip();
    testOriginSettingIsReadCarefully();
    return testing::finish();
}
