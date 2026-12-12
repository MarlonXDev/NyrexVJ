#pragma once

#include <cstddef>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

namespace nvj::report {

constexpr size_t kLogTailLines = 600;
constexpr size_t kPreviousLogTailLines = 200;
constexpr size_t kProblemLines = 60;

struct LogCounts {
    int errors = 0;
    int warnings = 0;
};

struct Input {
    std::string version;
    int build = 0;
    std::string createdAt;
    std::vector<std::pair<std::string, std::string>> facts;
    std::string currentLog;
    std::string previousLog;
    bool previousCrashed = false;
    std::string crashReport;
    std::string note;
    std::string homeDir;
    std::string userName;
};

bool isErrorLine(const std::string& line);
bool isWarningLine(const std::string& line);
LogCounts countProblems(const std::string& logText);
std::vector<std::string> problemLines(const std::string& logText, size_t limit = kProblemLines);
std::string lastLines(const std::string& text, size_t count);
std::string anonymize(const std::string& text, const std::string& homeDir, const std::string& userName);
std::string build(const Input& input);
std::string fileName(std::time_t when);
std::string urlEncode(const std::string& text);
std::string issueUrl(const std::string& repoUrl, const std::string& version, const std::string& system, const std::string& title);

}
