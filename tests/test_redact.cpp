#include "check.hpp"

#include "core/log.hpp"
#include "core/recovery.hpp"
#include "core/redact.hpp"
#include "core/settings.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using nvj::redact::redactSecrets;

namespace fs = std::filesystem;

const std::string kToken = "9f3a7c1e5b2d4a60817c93e0d5b4a2f1c8e7d6b5a49382716f5e4d3c2b1a0f9e";
const std::string kKey = "0f1e2d3c4b5a69788796a5b4c3d2e1f00112233445566778899aabbccddeeff0";
const std::string kInvite = "nvjc1-1a2b3c4d-" + kKey.substr(0, 64);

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

void writeText(const fs::path& path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void checkUnchanged(const std::string& text) {
    CHECK(redactSecrets(text) == text);
}

void checkIdempotent(const std::string& text) {
    const std::string once = redactSecrets(text);
    CHECK(redactSecrets(once) == once);
}

void testPlainTextStaysAsItIs() {
    checkUnchanged("");
    checkUnchanged("Collaboration hosting started on port 9040 on this computer only");
    checkUnchanged("API: listening on 127.0.0.1 port 9020");
    checkUnchanged("Stream address in0 was loaded without its password or passphrase: stream_secrets.json is missing: rtsp://user:@host/live");
    checkUnchanged("srt://host:9000?passphrase=&streamid=");
    checkUnchanged("udp://@127.0.0.1:5000");
    checkUnchanged("rtsp://admin:****@cam.local/live?token=****");
    checkUnchanged("Bearer of the news");
    checkUnchanged("the token file could not be written to /home/x/api_token");
    checkUnchanged("max_token_count=3 and tokenizer=on and password manager");
    checkUnchanged("Basic settings were loaded");
    checkUnchanged("nvjc1-short");
    checkUnchanged("nvjc1-1a2b3c4d-abcd");
    checkUnchanged("[ 12.345] Frame 14: 16.6 ms, key frames 3, sig 4");
}

void testInvitations() {
    CHECK(redactSecrets(kInvite) == "nvjc1-1a2b3c4d-[hidden]");
    const std::string line = redactSecrets("Joining with " + kInvite + " now");
    CHECK(line == "Joining with nvjc1-1a2b3c4d-[hidden] now");
    CHECK(!contains(line, kKey.substr(0, 64)));
    CHECK(redactSecrets(kInvite + " and " + kInvite) == "nvjc1-1a2b3c4d-[hidden] and nvjc1-1a2b3c4d-[hidden]");
    CHECK(redactSecrets("{\"invite\":\"" + kInvite + "\"}") == "{\"invite\":\"[hidden]\"}");
    checkIdempotent(kInvite);
}

void testBearerAndAuthorization() {
    CHECK(redactSecrets("Authorization: Bearer " + kToken) == "Authorization: Bearer [hidden]");
    CHECK(redactSecrets("authorization: bearer " + kToken + "\nHost: x") == "authorization: bearer [hidden]\nHost: x");
    CHECK(redactSecrets("{\"Authorization\":\"Bearer " + kToken + "\"}") == "{\"Authorization\":\"Bearer [hidden]\"}");
    CHECK(redactSecrets("sent Bearer " + kToken + " to the server") == "sent Bearer [hidden] to the server");
    CHECK(redactSecrets("Authorization: Basic dXNlcjpwYXNzd29yZA==") == "Authorization: Basic [hidden]");
    CHECK(redactSecrets("Authorization: plainsecretvalue") == "Authorization: [hidden]");
    CHECK(!contains(redactSecrets("Authorization: Digest username=\"a\", response=\"b\""), "response"));
    checkIdempotent("Authorization: Bearer " + kToken);
    checkIdempotent("Authorization: plainsecretvalue");
}

void testUrls() {
    CHECK(redactSecrets("rtsp://admin:s3cret@cam.local/live?token=abc&x=1") == "rtsp://admin:[hidden]@cam.local/live?token=[hidden]&x=1");
    CHECK(redactSecrets("srt://host:9000?passphrase=0123456789&streamid=live/main&mode=caller") == "srt://host:9000?passphrase=[hidden]&streamid=[hidden]&mode=caller");
    CHECK(redactSecrets("opened \"rtsp://u:p@h/x\" ok") == "opened \"rtsp://u:[hidden]@h/x\" ok");
    CHECK(redactSecrets("http://127.0.0.1:9020/#token=" + kToken) == "http://127.0.0.1:9020/#token=[hidden]");
    CHECK(redactSecrets("ws://127.0.0.1:9020/api/v1/ws?token=" + kToken) == "ws://127.0.0.1:9020/api/v1/ws?token=[hidden]");
    CHECK(redactSecrets("rtsp://user@host/live") == "rtsp://user@host/live");
    CHECK(redactSecrets("srt://[::1]:9000?mode=listener&apikey=abcdef") == "srt://[::1]:9000?mode=listener&apikey=[hidden]");
    CHECK(redactSecrets("two urls rtsp://a:b@h/x and srt://h:1?passphrase=zzzzzzzzzz") == "two urls rtsp://a:[hidden]@h/x and srt://h:1?passphrase=[hidden]");
    checkIdempotent("rtsp://admin:s3cret@cam.local/live?token=abc&x=1");
    checkIdempotent("http://127.0.0.1:9020/#token=" + kToken);
}

void testPairs() {
    CHECK(redactSecrets("token=abc123 next") == "token=[hidden] next");
    CHECK(redactSecrets("api_token=abc123") == "api_token=[hidden]");
    CHECK(redactSecrets("password = hunter2hunter2") == "password = [hidden]");
    CHECK(redactSecrets("{\"token\":\"abc\",\"name\":\"x\"}") == "{\"token\":\"[hidden]\",\"name\":\"x\"}");
    CHECK(redactSecrets("{\"passphrase\": \"abc def\"}") == "{\"passphrase\": \"[hidden]\"}");
    CHECK(redactSecrets("proof=" + kToken + ", user=ada") == "proof=[hidden], user=ada");
    CHECK(redactSecrets("secret='a b c' done") == "secret='[hidden]' done");
    CHECK(redactSecrets("Token=") == "Token=");
    CHECK(redactSecrets("Passphrase=****") == "Passphrase=****");
    CHECK(redactSecrets("a token: no equals sign here") == "a token: no equals sign here");
    checkIdempotent("{\"token\":\"abc\",\"name\":\"x\"}");
    checkIdempotent("proof=" + kToken);
}

void testRegisteredValues() {
    nvj::redact::forgetAllSecrets();
    CHECK(nvj::redact::registeredSecretCount() == 0);
    CHECK(redactSecrets("the value " + kToken + " appears") == "the value " + kToken + " appears");
    nvj::redact::registerSecret(kToken);
    nvj::redact::registerSecret(kToken);
    nvj::redact::registerSecret("short");
    CHECK(nvj::redact::registeredSecretCount() == 1);
    CHECK(redactSecrets("the value " + kToken + " appears") == "the value [hidden] appears");
    CHECK(redactSecrets("twice " + kToken + kToken) == "twice [hidden][hidden]");
    CHECK(redactSecrets("short stays") == "short stays");
    nvj::redact::registerSecret(kKey.substr(0, 64));
    nvj::redact::registerSecret("0123456789abcdef");
    CHECK(redactSecrets("Joining " + kInvite) == "Joining nvjc1-1a2b3c4d-[hidden]");
    CHECK(redactSecrets("with a pass 0123456789abcdef in it") == "with a pass [hidden] in it");
    nvj::redact::forgetSecret("0123456789abcdef");
    CHECK(redactSecrets("with a pass 0123456789abcdef in it") == "with a pass 0123456789abcdef in it");
    for (int i = 0; i < 100; ++i) {
        nvj::redact::registerSecret("registered-secret-" + std::to_string(1000 + i));
    }
    CHECK(nvj::redact::registeredSecretCount() == nvj::redact::kMaxRegistered);
    nvj::redact::forgetAllSecrets();
    CHECK(nvj::redact::registeredSecretCount() == 0);
}

void testLongAndOddInput() {
    const std::string big(200000, 'x');
    CHECK(redactSecrets(big) == big);
    std::string odd;
    for (int i = 0; i < 256; ++i) {
        odd.push_back(static_cast<char>(i));
    }
    odd += "token=Zq9xK7mP";
    const std::string result = redactSecrets(odd);
    CHECK(contains(result, "token=[hidden]") && !contains(result, "Zq9xK7mP"));
    const std::string cut = "rtsp://user:pass";
    CHECK(redactSecrets(cut) == "rtsp://user:pass");
    CHECK(redactSecrets("rtsp://user:pass@") == "rtsp://user:[hidden]@");
    CHECK(redactSecrets("://") == "://");
    CHECK(redactSecrets("token=") == "token=");
    CHECK(redactSecrets("Authorization:") == "Authorization:");
    CHECK(redactSecrets("Bearer ") == "Bearer ");
    const std::vector<std::string> samples = {
        "rtsp://admin:hunter22@cam.local/live?token=abc123&mode=x failed",
        "Authorization: Bearer 0123456789abcdef0123456789abcdef and invitation nvjc1-1a2b3c4d-0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "{\"password\": \"s3cret\", \"token\": \"abc\"}",
        "passphrase=abc&streamid=def token=[hidden] password=****",
        odd,
    };
    for (const std::string& sample : samples) {
        checkIdempotent(sample);
    }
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

void testLogAndFilesOfTheDataFolder() {
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_redact_data";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    setDataDirectory(dir);
    nvj::redact::forgetAllSecrets();
    nvj::redact::registerSecret(kToken);

    nvj::logInit();
    nvj::logLine("Joining with " + kInvite);
    nvj::logLine("Header was Authorization: Bearer " + kToken);
    nvj::logLine("Opened rtsp://admin:s3cret@cam.local/live?token=abc123&mode=x");
    nvj::logLine("Plain token value " + kToken + " by accident");
    nvj::logLine("Collaboration hosting started on port 9040 on this computer only");

    const std::string log = readText(dir / "nyrexvj.log");
    CHECK(contains(log, "Collaboration hosting started on port 9040 on this computer only"));
    CHECK(contains(log, "nvjc1-1a2b3c4d-[hidden]"));
    CHECK(contains(log, "Bearer [hidden]"));
    CHECK(contains(log, "rtsp://admin:[hidden]@cam.local/live?token=[hidden]&mode=x"));
    CHECK(!contains(log, kKey.substr(0, 64)));
    CHECK(!contains(log, kToken));
    CHECK(!contains(log, "s3cret"));
    CHECK(!contains(log, "abc123"));

    nvj::Settings settings;
    settings.streamInputEnabled = true;
    settings.streamInputs[0] = "srt://host:9000?mode=caller&passphrase=PassphraseNumberOne&streamid=live/main";
    settings.streamInputs[1] = "rtsp://admin:PasswordNumberTwo@192.168.1.20/live";
    settings.streamOut.setFirstUrl("srt://203.0.113.5:9000?passphrase=PassphraseOfTheOutput");
    CHECK(nvj::saveSettings(settings));

    const std::vector<std::string> planted = {"PassphraseNumberOne", "PasswordNumberTwo", "PassphraseOfTheOutput", kToken, kKey.substr(0, 64), "s3cret", "abc123"};
    const std::set<std::string> secretFiles = {"stream_secrets.json"};
    size_t scanned = 0;
    bool secretFilePresent = false;
    for (const fs::path& file : allFiles(dir)) {
        const std::string name = file.filename().string();
        if (secretFiles.count(name) != 0) {
            secretFilePresent = true;
            continue;
        }
        const std::string text = readText(file);
        ++scanned;
        for (const std::string& value : planted) {
            if (contains(text, value)) {
                std::fprintf(stderr, "secret %s found in %s\n", value.c_str(), name.c_str());
            }
            CHECK(!contains(text, value));
        }
    }
    CHECK(scanned >= 2);
    CHECK(secretFilePresent);

    nvj::redact::forgetAllSecrets();
    fs::remove_all(dir, ec);
}

void testRecoveryDetails() {
    const fs::path dir = fs::temp_directory_path() / "nyrexvj_redact_recovery";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    nvj::redact::forgetAllSecrets();

    CHECK(nvj::beginSession(dir, 424242UL, "0.0.0-test", 1000));
    CHECK(nvj::writeFileAtomic(nvj::crashReportPath(dir), "signal 11\nwhile opening rtsp://admin:s3cret@cam/live\nAuthorization: Bearer " + kToken + "\n"));
    std::string log;
    for (int i = 0; i < 10; ++i) {
        log += "[ 1.000] line " + std::to_string(i) + "\n";
    }
    log += "[ 2.000] joined with " + kInvite + "\n[ 2.100] srt://h:1?passphrase=PassphraseNumberOne\n";
    CHECK(nvj::writeFileAtomic(nvj::previousLogPath(dir), log));

    const nvj::PreviousSession previous = nvj::inspectPreviousSession(dir, 1UL, [](unsigned long) { return false; });
    CHECK(previous.crashed);
    CHECK(!previous.crashReport.empty() && !previous.logTail.empty());
    CHECK(contains(previous.crashReport, "signal 11"));
    CHECK(contains(previous.logTail, "line 9"));
    for (const std::string& value : {std::string("s3cret"), kToken, kKey.substr(0, 64), std::string("PassphraseNumberOne")}) {
        CHECK(!contains(previous.crashReport, value));
        CHECK(!contains(previous.logTail, value));
    }
    CHECK(contains(previous.logTail, "nvjc1-1a2b3c4d-[hidden]"));
    fs::remove_all(dir, ec);
}

}

int main() {
    testPlainTextStaysAsItIs();
    testInvitations();
    testBearerAndAuthorization();
    testUrls();
    testPairs();
    testRegisteredValues();
    testLongAndOddInput();
    testRecoveryDetails();
    testLogAndFilesOfTheDataFolder();
    return testing::finish();
}
