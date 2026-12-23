#include "media/ffmpeg_log.hpp"

#include "core/redact.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace nvj {

namespace {

thread_local const std::vector<std::string>* secretsOfThisThread = nullptr;

bool endsAddress(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '"' || c == '\'' || c == '<' || c == '>';
}

std::string hostOf(const std::string& address) {
    const size_t end = std::min(address.find_first_of("/?#"), address.size());
    const std::string authority = address.substr(0, end);
    const size_t at = authority.rfind('@');
    return (at == std::string::npos ? authority : authority.substr(at + 1)) + (end < address.size() ? "/..." : "");
}

std::string hostsOnly(const std::string& text) {
    std::string out;
    size_t from = 0;
    while (from < text.size()) {
        const size_t mark = text.find("://", from);
        if (mark == std::string::npos) {
            break;
        }
        const size_t begin = mark + 3;
        size_t end = begin;
        while (end < text.size() && !endsAddress(text[end])) {
            ++end;
        }
        out.append(text, from, begin - from);
        out += hostOf(text.substr(begin, end - begin));
        from = end;
    }
    out.append(text, std::min(from, text.size()), std::string::npos);
    return out;
}

}

std::string cleanFfmpegLine(const std::string& line, const std::vector<std::string>& secrets) {
    std::string text = line;
    for (const std::string& secret : secrets) {
        size_t at = secret.empty() ? std::string::npos : text.find(secret);
        while (at != std::string::npos) {
            text.replace(at, secret.size(), redact::kMask);
            at = text.find(secret, at + std::strlen(redact::kMask));
        }
    }
    text = hostsOnly(redact::redactSecrets(text));
    for (char& c : text) {
        const unsigned char code = static_cast<unsigned char>(c);
        if ((code < 0x20 && c != '\n' && c != '\r' && c != '\t') || code == 0x7f) {
            c = '?';
        }
    }
    return text;
}

FfmpegLogSecrets::FfmpegLogSecrets(std::vector<std::string> values) : values_(std::move(values)), outer_(secretsOfThisThread) {
    std::sort(values_.begin(), values_.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    secretsOfThisThread = &values_;
}

FfmpegLogSecrets::~FfmpegLogSecrets() {
    secretsOfThisThread = outer_;
}

const std::vector<std::string>& FfmpegLogSecrets::current() {
    static const std::vector<std::string> none;
    return secretsOfThisThread != nullptr ? *secretsOfThisThread : none;
}

}
