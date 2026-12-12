#include "core/problem_report.hpp"

#include "core/redact.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace nvj::report {

namespace {

std::string lower(const std::string& text) {
    std::string out = text;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool containsAny(const std::string& text, std::initializer_list<const char*> words) {
    for (const char* word : words) {
        if (text.find(word) != std::string::npos) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    std::istringstream in(text);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

void replaceAll(std::string& text, const std::string& from, const std::string& to) {
    if (from.empty()) {
        return;
    }
    size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
}

bool userNameBoundary(const std::string& text, size_t at, size_t size) {
    const auto word = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-' || c == '.'; };
    const bool left = at == 0 || !word(text[at - 1]);
    const bool right = at + size >= text.size() || !word(text[at + size]);
    return left && right;
}

void section(std::ostringstream& out, const char* title) {
    out << "\n== " << title << " ==\n";
}

}

bool isErrorLine(const std::string& line) {
    const std::string text = lower(line);
    if (containsAny(text, {" 0 errors", "no errors", "0 failed", "without error", "error: none"})) {
        return false;
    }
    return containsAny(text, {"error", "failed", "failure", "could not", "cannot ", "can't ", "crash", "exception", "fatal", "abort"});
}

bool isWarningLine(const std::string& line) {
    if (isErrorLine(line)) {
        return false;
    }
    const std::string text = lower(line);
    return containsAny(text, {"warning", "warn ", "warn:", "missing", "not found", "timed out", "timeout", "dropped", "too slow", "skipped"});
}

LogCounts countProblems(const std::string& logText) {
    LogCounts counts;
    for (const std::string& line : splitLines(logText)) {
        if (isErrorLine(line)) {
            ++counts.errors;
        } else if (isWarningLine(line)) {
            ++counts.warnings;
        }
    }
    return counts;
}

std::vector<std::string> problemLines(const std::string& logText, size_t limit) {
    std::vector<std::string> found;
    for (const std::string& line : splitLines(logText)) {
        if (isErrorLine(line) || isWarningLine(line)) {
            found.push_back(line);
        }
    }
    if (found.size() > limit) {
        found.erase(found.begin(), found.end() - static_cast<std::ptrdiff_t>(limit));
    }
    return found;
}

std::string lastLines(const std::string& text, size_t count) {
    std::vector<std::string> lines = splitLines(text);
    const size_t start = lines.size() > count ? lines.size() - count : 0;
    std::string out;
    if (start > 0) {
        out += "[" + std::to_string(start) + " earlier lines left out]\n";
    }
    for (size_t i = start; i < lines.size(); ++i) {
        out += lines[i];
        out += '\n';
    }
    return out;
}

std::string anonymize(const std::string& text, const std::string& homeDir, const std::string& userName) {
    std::string out = text;
    std::string home = homeDir;
    while (home.size() > 1 && (home.back() == '/' || home.back() == '\\')) {
        home.pop_back();
    }
    if (home.size() > 1) {
        replaceAll(out, home, "~");
        std::string flipped = home;
        std::replace(flipped.begin(), flipped.end(), '\\', '/');
        replaceAll(out, flipped, "~");
        std::replace(flipped.begin(), flipped.end(), '/', '\\');
        replaceAll(out, flipped, "~");
    }
    if (userName.size() >= 3) {
        size_t at = 0;
        while ((at = out.find(userName, at)) != std::string::npos) {
            if (userNameBoundary(out, at, userName.size())) {
                out.replace(at, userName.size(), "[user]");
                at += 6;
            } else {
                at += userName.size();
            }
        }
    }
    return redact::redactSecrets(out);
}

std::string build(const Input& input) {
    std::ostringstream out;
    out << "NyrexVJ problem report\n";
    out << "Version: " << input.version;
    if (input.build > 0) {
        out << " (build " << input.build << ")";
    }
    out << "\n";
    if (!input.createdAt.empty()) {
        out << "Created: " << input.createdAt << "\n";
    }
    section(out, "System");
    for (const auto& [name, value] : input.facts) {
        out << name << ": " << (value.empty() ? "-" : value) << "\n";
    }
    if (!input.note.empty()) {
        section(out, "What happened");
        out << input.note << "\n";
    }
    const LogCounts counts = countProblems(input.currentLog);
    section(out, "Problems in this session");
    out << "Errors: " << counts.errors << ", warnings: " << counts.warnings << "\n";
    for (const std::string& line : problemLines(input.currentLog)) {
        out << line << "\n";
    }
    section(out, "Previous session");
    out << (input.previousCrashed ? "The previous session ended with a crash.\n" : "The previous session ended normally or there was none.\n");
    if (!input.crashReport.empty()) {
        out << "\n-- Crash report --\n" << input.crashReport;
        if (input.crashReport.back() != '\n') {
            out << "\n";
        }
    }
    if (!input.previousLog.empty()) {
        out << "\n-- End of the previous log --\n" << lastLines(input.previousLog, kPreviousLogTailLines);
    }
    section(out, "Log of this session");
    out << lastLines(input.currentLog, kLogTailLines);
    return anonymize(out.str(), input.homeDir, input.userName);
}

std::string fileName(std::time_t when) {
    std::tm parts{};
#ifdef _WIN32
    localtime_s(&parts, &when);
#else
    localtime_r(&when, &parts);
#endif
    char name[64];
    std::snprintf(name, sizeof(name), "NyrexVJ-report-%04d%02d%02d-%02d%02d%02d.txt", parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min, parts.tm_sec);
    return name;
}

std::string urlEncode(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char c : text) {
        if (std::isalnum(c) != 0 || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

std::string issueUrl(const std::string& repoUrl, const std::string& version, const std::string& system, const std::string& title) {
    std::string base = repoUrl;
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    std::string url = base + "/issues/new?template=bug_report.yml";
    if (!title.empty()) {
        url += "&title=" + urlEncode(title);
    }
    if (!version.empty()) {
        url += "&version=" + urlEncode(version);
    }
    if (!system.empty()) {
        url += "&system=" + urlEncode(system);
    }
    return url;
}

}
