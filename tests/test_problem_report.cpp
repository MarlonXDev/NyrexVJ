#include "check.hpp"

#include "core/problem_report.hpp"
#include "core/redact.hpp"

#include <string>

namespace {

void testLineKinds() {
    using namespace nvj::report;
    CHECK(isErrorLine("[  1.000] Shader compile failed for Plasma"));
    CHECK(isErrorLine("[  1.000] Could not open the output window"));
    CHECK(isErrorLine("OpenGL ERROR 1282"));
    CHECK(!isErrorLine("[  1.000] Shader check: 0 failed"));
    CHECK(!isErrorLine("[  1.000] Loaded 190 effects with no errors"));
    CHECK(!isErrorLine("[  1.000] Renderer llvmpipe"));
    CHECK(isWarningLine("[  2.000] Warning: the frame took too long"));
    CHECK(isWarningLine("[  2.000] Font file missing, using the built-in one"));
    CHECK(!isWarningLine("[  2.000] Could not load the font, file missing"));
    CHECK(!isWarningLine("[  2.000] Started"));
}

void testCountsAndLines() {
    using namespace nvj::report;
    const std::string log = "[0] start\n[1] error one\n[2] warning one\n[3] fine\n[4] failed two\r\n[5] timeout three\n";
    const LogCounts counts = countProblems(log);
    CHECK(counts.errors == 2);
    CHECK(counts.warnings == 2);
    const auto lines = problemLines(log, 3);
    CHECK(lines.size() == 3);
    CHECK(lines.front() == "[2] warning one");
    CHECK(lines.back() == "[5] timeout three");
    CHECK(lastLines("a\nb\nc\n", 2) == "[1 earlier lines left out]\nb\nc\n");
    CHECK(lastLines("a\nb\n", 5) == "a\nb\n");
}

void testAnonymize() {
    using namespace nvj::report;
    CHECK(anonymize("/home/marlon/.config/NyrexVJ/nyrexvj.log", "/home/marlon", "marlon") == "~/.config/NyrexVJ/nyrexvj.log");
    CHECK(anonymize("C:\\Users\\Marlon\\AppData\\Roaming\\NyrexVJ", "C:\\Users\\Marlon", "Marlon") == "~\\AppData\\Roaming\\NyrexVJ");
    CHECK(anonymize("C:/Users/Marlon/Videos/a.mp4", "C:\\Users\\Marlon", "Marlon") == "~/Videos/a.mp4");
    CHECK(anonymize("signed in as marlon today", "/home/marlon/", "marlon") == "signed in as [user] today");
    CHECK(anonymize("marlonx stays", "/home/marlon", "marlon") == "marlonx stays");
    CHECK(anonymize("ab is short", "", "ab") == "ab is short");
    nvj::redact::registerSecret("supersecretvalue123");
    CHECK(anonymize("key supersecretvalue123 used", "", "") == std::string("key ") + nvj::redact::kMask + " used");
    nvj::redact::forgetAllSecrets();
}

void testBuild() {
    using namespace nvj::report;
    Input input;
    input.version = "0.130.0";
    input.build = 42;
    input.createdAt = "2026-12-12 04:00";
    input.facts = {{"System", "macOS 15.1 arm64"}, {"Graphics", ""}};
    input.currentLog = "[0] start in /Users/nyrex/Library\n[1] failed to open camera\n";
    input.previousLog = "[0] old\n";
    input.previousCrashed = true;
    input.crashReport = "signal 11";
    input.note = "It froze";
    input.homeDir = "/Users/nyrex";
    input.userName = "nyrex";
    const std::string text = build(input);
    CHECK(text.find("Version: 0.130.0 (build 42)") != std::string::npos);
    CHECK(text.find("System: macOS 15.1 arm64") != std::string::npos);
    CHECK(text.find("Graphics: -") != std::string::npos);
    CHECK(text.find("Errors: 1, warnings: 0") != std::string::npos);
    CHECK(text.find("The previous session ended with a crash.") != std::string::npos);
    CHECK(text.find("signal 11\n") != std::string::npos);
    CHECK(text.find("It froze") != std::string::npos);
    CHECK(text.find("/Users/nyrex") == std::string::npos);
    CHECK(text.find("~/Library") != std::string::npos);
}

void testNamesAndUrls() {
    using namespace nvj::report;
    const std::string name = fileName(0);
    CHECK(name.rfind("NyrexVJ-report-", 0) == 0);
    CHECK(name.size() == std::string("NyrexVJ-report-19700101-000000.txt").size());
    CHECK(urlEncode("a b&c/ä") == "a%20b%26c%2F%C3%A4");
    CHECK(issueUrl("https://github.com/MarlonXDev/NyrexVJ/", "0.130.0", "macOS 15", "Crash on start") == "https://github.com/MarlonXDev/NyrexVJ/issues/new?template=bug_report.yml&title=Crash%20on%20start&version=0.130.0&system=macOS%2015");
    CHECK(issueUrl("https://github.com/x/y", "", "", "") == "https://github.com/x/y/issues/new?template=bug_report.yml");
}

}

int main() {
    testLineKinds();
    testCountsAndLines();
    testAnonymize();
    testBuild();
    testNamesAndUrls();
    return testing::finish();
}
