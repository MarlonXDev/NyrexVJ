#include "core/redact.hpp"

#include "core/stream_url.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <mutex>
#include <vector>

namespace nvj {
namespace redact {

namespace {

std::mutex gMutex;
std::vector<std::string> gSecrets;

constexpr const char kInvitePrefix[] = "nvjc1-";
constexpr size_t kInviteIdChars = 8;
constexpr size_t kInviteMinKeyChars = 16;
constexpr size_t kBearerMinChars = 16;

const char* const kPairNames[] = {"passphrase", "password", "passwd", "pwd", "token", "secret", "apikey", "api_key", "api-key", "streamid", "proof", "invitation", "invite"};

bool isAlnum(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0;
}

bool isHex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool isSpace(char c) {
    return c == ' ' || c == '\t';
}

char lowerChar(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

bool equalsAt(const std::string& text, size_t at, const char* word) {
    const size_t length = std::strlen(word);
    if (at + length > text.size()) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (lowerChar(text[at + i]) != word[i]) {
            return false;
        }
    }
    return true;
}

bool alreadyMasked(const std::string& value) {
    return value.empty() || value == kMask || value.find_first_not_of('*') == std::string::npos;
}

bool tokenChar(char c) {
    return isAlnum(c) || c == '.' || c == '_' || c == '~' || c == '+' || c == '/' || c == '=' || c == '-';
}

std::string replaceRegistered(std::string text) {
    std::vector<std::string> secrets;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        secrets = gSecrets;
    }
    const size_t maskLength = std::strlen(kMask);
    for (const std::string& secret : secrets) {
        size_t at = 0;
        while ((at = text.find(secret, at)) != std::string::npos) {
            text.replace(at, secret.size(), kMask);
            at += maskLength;
        }
    }
    return text;
}

std::string maskInvitations(const std::string& text) {
    const size_t prefix = sizeof(kInvitePrefix) - 1;
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        const size_t found = text.find(kInvitePrefix, i);
        if (found == std::string::npos) {
            out.append(text, i, std::string::npos);
            break;
        }
        out.append(text, i, found - i);
        const size_t idStart = found + prefix;
        size_t idEnd = idStart;
        while (idEnd < text.size() && isHex(text[idEnd])) {
            ++idEnd;
        }
        if (idEnd - idStart == kInviteIdChars && idEnd < text.size() && text[idEnd] == '-') {
            const size_t keyStart = idEnd + 1;
            size_t keyEnd = keyStart;
            while (keyEnd < text.size() && isHex(text[keyEnd])) {
                ++keyEnd;
            }
            if (keyEnd - keyStart >= kInviteMinKeyChars) {
                out.append(text, found, keyStart - found);
                out += kMask;
                i = keyEnd;
                continue;
            }
        }
        out.append(text, found, prefix);
        i = found + prefix;
    }
    return out;
}

std::string maskBearer(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        if ((lowerChar(text[i]) == 'b') && (i == 0 || !isAlnum(text[i - 1])) && equalsAt(text, i, "bearer") && i + 6 < text.size() && isSpace(text[i + 6])) {
            size_t valueStart = i + 6;
            while (valueStart < text.size() && isSpace(text[valueStart])) {
                ++valueStart;
            }
            size_t valueEnd = valueStart;
            while (valueEnd < text.size() && tokenChar(text[valueEnd])) {
                ++valueEnd;
            }
            if (valueEnd - valueStart >= kBearerMinChars && text.compare(valueStart, valueEnd - valueStart, kMask) != 0) {
                out.append(text, i, valueStart - i);
                out += kMask;
                i = valueEnd;
                continue;
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    return out;
}

std::string maskAuthorization(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        if (lowerChar(text[i]) == 'a' && (i == 0 || !isAlnum(text[i - 1])) && equalsAt(text, i, "authorization")) {
            size_t p = i + 13;
            if (p < text.size() && (text[p] == '"' || text[p] == '\'')) {
                ++p;
            }
            while (p < text.size() && isSpace(text[p])) {
                ++p;
            }
            if (p < text.size() && (text[p] == ':' || text[p] == '=')) {
                ++p;
                while (p < text.size() && isSpace(text[p])) {
                    ++p;
                }
                char quote = 0;
                if (p < text.size() && (text[p] == '"' || text[p] == '\'')) {
                    quote = text[p];
                    ++p;
                }
                size_t schemeEnd = p;
                while (schemeEnd < text.size() && !isSpace(text[schemeEnd]) && text[schemeEnd] != '\n' && text[schemeEnd] != '\r' && text[schemeEnd] != quote) {
                    ++schemeEnd;
                }
                size_t valueStart = schemeEnd;
                while (valueStart < text.size() && isSpace(text[valueStart])) {
                    ++valueStart;
                }
                size_t valueEnd = valueStart;
                while (valueEnd < text.size() && text[valueEnd] != '\n' && text[valueEnd] != '\r' && (quote == 0 || text[valueEnd] != quote)) {
                    ++valueEnd;
                }
                if (valueEnd == valueStart && schemeEnd > p && !equalsAt(text, p, "bearer") && !equalsAt(text, p, "basic") && !equalsAt(text, p, "digest")) {
                    valueStart = p;
                    valueEnd = schemeEnd;
                }
                if (valueEnd > valueStart && text.compare(valueStart, valueEnd - valueStart, kMask) != 0) {
                    out.append(text, i, valueStart - i);
                    out += kMask;
                    i = valueEnd;
                    continue;
                }
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    return out;
}

std::string maskQuery(const std::string& query) {
    std::string out;
    size_t start = 0;
    while (start <= query.size()) {
        size_t end = query.find('&', start);
        if (end == std::string::npos) {
            end = query.size();
        }
        std::string part = query.substr(start, end - start);
        const size_t equals = part.find('=');
        if (equals != std::string::npos && stream::isSecretKey(part.substr(0, equals)) && !alreadyMasked(part.substr(equals + 1))) {
            part = part.substr(0, equals + 1) + kMask;
        }
        if (start > 0) {
            out.push_back('&');
        }
        out += part;
        if (end >= query.size()) {
            break;
        }
        start = end + 1;
    }
    return out;
}

std::string maskUrlBody(const std::string& body) {
    size_t authorityEnd = body.find_first_of("/?#");
    if (authorityEnd == std::string::npos) {
        authorityEnd = body.size();
    }
    std::string authority = body.substr(0, authorityEnd);
    std::string rest = body.substr(authorityEnd);
    const size_t at = authority.rfind('@');
    if (at != std::string::npos) {
        const std::string userInfo = authority.substr(0, at);
        const size_t colon = userInfo.find(':');
        if (colon != std::string::npos && !alreadyMasked(userInfo.substr(colon + 1))) {
            authority = userInfo.substr(0, colon + 1) + kMask + authority.substr(at);
        }
    }
    const size_t question = rest.find('?');
    if (question != std::string::npos) {
        size_t fragment = rest.find('#', question);
        if (fragment == std::string::npos) {
            fragment = rest.size();
        }
        const std::string query = rest.substr(question + 1, fragment - question - 1);
        rest = rest.substr(0, question + 1) + maskQuery(query) + rest.substr(fragment);
    }
    return authority + rest;
}

bool urlStop(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '"' || c == '\'' || c == '<' || c == '>';
}

std::string maskUrls(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        const size_t found = text.find("://", i);
        if (found == std::string::npos) {
            out.append(text, i, std::string::npos);
            break;
        }
        const size_t begin = found + 3;
        size_t end = begin;
        while (end < text.size() && !urlStop(text[end])) {
            ++end;
        }
        out.append(text, i, begin - i);
        out += maskUrlBody(text.substr(begin, end - begin));
        i = end;
    }
    return out;
}

bool valueStop(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '&' || c == ',' || c == ';' || c == '"' || c == '\'' || c == '}' || c == ')';
}

std::string maskPairs(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        bool replaced = false;
        const char first = lowerChar(text[i]);
        const bool candidate = first == 'p' || first == 't' || first == 's' || first == 'a' || first == 'i';
        if (candidate && (i == 0 || !isAlnum(text[i - 1]))) {
            for (const char* name : kPairNames) {
                if (!equalsAt(text, i, name)) {
                    continue;
                }
                size_t p = i + std::strlen(name);
                if (p < text.size() && (isAlnum(text[p]) || text[p] == '_')) {
                    continue;
                }
                bool quotedName = false;
                if (p < text.size() && (text[p] == '"' || text[p] == '\'')) {
                    quotedName = true;
                    ++p;
                }
                while (p < text.size() && isSpace(text[p])) {
                    ++p;
                }
                if (p >= text.size() || (text[p] != '=' && !(text[p] == ':' && quotedName))) {
                    continue;
                }
                ++p;
                while (p < text.size() && isSpace(text[p])) {
                    ++p;
                }
                size_t valueStart = p;
                size_t valueEnd = p;
                if (p < text.size() && (text[p] == '"' || text[p] == '\'')) {
                    const char quote = text[p];
                    valueStart = p + 1;
                    valueEnd = valueStart;
                    while (valueEnd < text.size() && text[valueEnd] != quote && text[valueEnd] != '\n') {
                        ++valueEnd;
                    }
                } else {
                    while (valueEnd < text.size() && !valueStop(text[valueEnd])) {
                        ++valueEnd;
                    }
                }
                const std::string value = text.substr(valueStart, valueEnd - valueStart);
                if (alreadyMasked(value)) {
                    continue;
                }
                out.append(text, i, valueStart - i);
                out += kMask;
                i = valueEnd;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            out.push_back(text[i]);
            ++i;
        }
    }
    return out;
}

}

std::string redactSecrets(const std::string& text) {
    if (text.empty()) {
        return text;
    }
    std::string out = replaceRegistered(text);
    out = maskInvitations(out);
    out = maskAuthorization(out);
    out = maskBearer(out);
    out = maskUrls(out);
    out = maskPairs(out);
    return out;
}

void registerSecret(const std::string& value) {
    if (value.size() < kMinRegisteredBytes) {
        return;
    }
    std::lock_guard<std::mutex> lock(gMutex);
    if (std::find(gSecrets.begin(), gSecrets.end(), value) != gSecrets.end()) {
        return;
    }
    if (gSecrets.size() >= kMaxRegistered) {
        gSecrets.erase(gSecrets.begin());
    }
    const auto place = std::find_if(gSecrets.begin(), gSecrets.end(), [&value](const std::string& other) { return other.size() < value.size(); });
    gSecrets.insert(place, value);
}

void forgetSecret(const std::string& value) {
    std::lock_guard<std::mutex> lock(gMutex);
    gSecrets.erase(std::remove(gSecrets.begin(), gSecrets.end(), value), gSecrets.end());
}

void forgetAllSecrets() {
    std::lock_guard<std::mutex> lock(gMutex);
    gSecrets.clear();
}

size_t registeredSecretCount() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSecrets.size();
}

}
}
